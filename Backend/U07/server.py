"""Multi-threaded HTTP/JSON server for AnimeMMORPG U07 (stdlib ThreadingHTTPServer, strict 3-namespace RBAC)."""

from __future__ import annotations

import argparse
import json
import logging
import os
import pathlib
import re
import threading
import time
import urllib.parse
import uuid
from dataclasses import dataclass
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any, Callable, Optional

from .catalog import StaticCatalog
from .coordination import U09CoordinationService
from .errors import ApiError
from .repository import U07Repository
from .security import constant_time_equals, redact_text

MAX_BODY_BYTES = 65536
LOCALHOST_ADDRS = frozenset({"127.0.0.1", "::1"})

RE_CHAR_ID = re.compile(r"^/api/v1/characters/([A-Za-z0-9-]+)$")
RE_CHAR_TICKET = re.compile(r"^/api/v1/characters/([A-Za-z0-9-]+)/join-ticket$")
RE_CHAR_ASSIGNMENT = re.compile(r"^/api/v1/characters/([A-Za-z0-9-]+)/active-assignment$")
RE_INTERNAL_INSTANCE_GET = re.compile(r"^/internal/v1/instances/([A-Za-z0-9_-]+)$")
RE_INTERNAL_INSTANCE_STATE = re.compile(r"^/internal/v1/instances/([A-Za-z0-9_-]+)/state$")
RE_INTERNAL_INSTANCE_MEMBER = re.compile(r"^/internal/v1/instances/([A-Za-z0-9_-]+)/member-event$")
RE_ADMIN_INVITE_REVOKE = re.compile(r"^/admin/v1/invites/([A-Za-z0-9-]+)/revoke$")
RE_ADMIN_CHAR_HISTORY = re.compile(r"^/admin/v1/audit/characters/([A-Za-z0-9-]+)/history$")
RE_ADMIN_FORCE_RELEASE = re.compile(r"^/admin/v1/sessions/([A-Za-z0-9-]+)/force-release$")


@dataclass(frozen=True)
class ServerConfig:
    host: str
    port: int
    db_path: pathlib.Path
    server_key: str
    admin_key: str
    ticket_hmac_secret: str
    backup_dir: pathlib.Path
    default_server_address: str = "127.0.0.1:7777"
    session_ttl_seconds: int = 86400
    ticket_ttl_seconds: int = 30
    default_lease_ttl_seconds: int = 30
    log_file: Optional[pathlib.Path] = None

    def validate(self) -> None:
        for name, val in (
            ("U07_SERVER_KEY", self.server_key),
            ("U07_ADMIN_KEY", self.admin_key),
            ("U07_TICKET_HMAC_SECRET", self.ticket_hmac_secret),
        ):
            if not isinstance(val, str) or len(val) < 16:
                raise ValueError(f"{name} must be configured and at least 16 characters long.")
        if constant_time_equals(self.server_key, self.admin_key):
            raise ValueError("U07_SERVER_KEY and U07_ADMIN_KEY must be strictly distinct secrets.")

    def all_secrets(self) -> tuple[str, ...]:
        return (self.server_key, self.admin_key, self.ticket_hmac_secret)


class U07HTTPServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(
        self,
        config: ServerConfig,
        *,
        catalog: Optional[StaticCatalog] = None,
        migrations_dir: Optional[pathlib.Path] = None,
        clock: Callable[[], float] = time.time,
    ) -> None:
        config.validate()
        self.config = config
        self.repo = U07Repository(
            config.db_path,
            ticket_hmac_secret=config.ticket_hmac_secret,
            catalog=catalog,
            migrations_dir=migrations_dir,
            clock=clock,
            default_server_address=config.default_server_address,
            session_ttl_seconds=config.session_ttl_seconds,
            ticket_ttl_seconds=config.ticket_ttl_seconds,
            default_lease_ttl_seconds=config.default_lease_ttl_seconds,
            secret_values_for_redaction=list(config.all_secrets()),
        )
        self.coordination = U09CoordinationService(
            clock=clock,
            default_server_address=config.default_server_address,
        )
        self.logger = logging.getLogger(f"u07.server.{id(self)}")
        self.logger.setLevel(logging.INFO)
        self.logger.propagate = False
        self._log_lock = threading.Lock()
        self._log_file_handle = None
        if config.log_file is not None:
            config.log_file.parent.mkdir(parents=True, exist_ok=True)
            self._log_file_handle = open(config.log_file, "a", encoding="utf-8")
        super().__init__((config.host, config.port), U07RequestHandler)

    def emit_log(self, level: str, message: str, extra_secrets: tuple[str, ...] = ()) -> None:
        redacted = redact_text(message, self.config.all_secrets() + extra_secrets)
        line = f"[{level}] {redacted}\n"
        with self._log_lock:
            if self._log_file_handle is not None:
                self._log_file_handle.write(line)
                self._log_file_handle.flush()

    def server_close(self) -> None:
        super().server_close()
        with self._log_lock:
            if self._log_file_handle is not None:
                self._log_file_handle.close()
                self._log_file_handle = None


class U07RequestHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    server: U07HTTPServer

    def log_message(self, format: str, *args: Any) -> None:
        # Suppress default stderr logging to prevent unredacted header/path leakage.
        return

    def do_GET(self) -> None:
        self._dispatch("GET")

    def do_POST(self) -> None:
        self._dispatch("POST")

    def do_DELETE(self) -> None:
        self._dispatch("DELETE")

    def _read_json_body(self) -> dict[str, Any]:
        raw_len = self.headers.get("Content-Length")
        if raw_len is None or raw_len.strip() == "":
            return {}
        try:
            length = int(raw_len)
        except ValueError as exc:
            raise ApiError("ERR_BAD_JSON", "Content-Length không hợp lệ.") from exc
        if length < 0:
            raise ApiError("ERR_BAD_JSON")
        if length > MAX_BODY_BYTES:
            raise ApiError("ERR_PAYLOAD_TOO_LARGE")
        if length == 0:
            return {}
        raw = self.rfile.read(length)
        try:
            parsed = json.loads(raw.decode("utf-8"))
        except Exception as exc:
            raise ApiError("ERR_BAD_JSON") from exc
        if not isinstance(parsed, dict):
            raise ApiError("ERR_BAD_JSON", "Body phải là JSON object.")
        return parsed

    def _send_json(self, status: int, payload: dict[str, Any], request_id: str) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("X-Request-Id", request_id)
        self.send_header("Cache-Control", "no-store")
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)

    def _require_bearer_session(self) -> tuple[dict[str, Any], str]:
        auth = self.headers.get("Authorization", "")
        if not auth.startswith("Bearer "):
            raise ApiError("ERR_SESSION_INVALID")
        raw_token = auth[7:].strip()
        if not raw_token:
            raise ApiError("ERR_SESSION_INVALID")
        return self.server.repo.authenticate_session(raw_token), raw_token

    def _require_server_auth(self) -> str:
        key = self.headers.get("X-Server-Key", "")
        srv_id = self.headers.get("X-Server-Instance-Id", "").strip()
        if not key or not constant_time_equals(key, self.server.config.server_key) or not srv_id or len(srv_id) > 64:
            raise ApiError("ERR_FORBIDDEN", "Yêu cầu khóa máy chủ nội bộ hợp lệ.", audit_severity="SECURITY")
        return srv_id

    def _require_admin_auth(self) -> None:
        client_ip = self.client_address[0] if self.client_address else ""
        if client_ip not in LOCALHOST_ADDRS:
            raise ApiError("ERR_FORBIDDEN", "Cổng quản trị chỉ chấp nhận kết nối localhost.", audit_severity="SECURITY")
        key = self.headers.get("X-Admin-Key", "")
        if not key or not constant_time_equals(key, self.server.config.admin_key):
            raise ApiError("ERR_FORBIDDEN", "Khóa quản trị nội bộ không hợp lệ.", audit_severity="SECURITY")

    def _dispatch(self, method: str) -> None:
        request_id = f"req_{uuid.uuid4().hex[:16]}"
        parsed_url = urllib.parse.urlsplit(self.path)
        path = parsed_url.path
        query = urllib.parse.parse_qs(parsed_url.query, keep_blank_values=False)

        audit_ctx: dict[str, Optional[str]] = {"account_id": None, "character_id": None, "server_id": None}
        transient_secrets: list[str] = []
        for hdr in ("Authorization", "X-Server-Key", "X-Admin-Key"):
            hv = self.headers.get(hdr)
            if hv:
                transient_secrets.append(hv)
                if hv.startswith("Bearer "):
                    transient_secrets.append(hv[7:].strip())

        try:
            status, data = self._route(method, path, query, request_id, audit_ctx, transient_secrets)
            self._send_json(status, {"ok": True, "request_id": request_id, "data": data}, request_id)
            self.server.emit_log("INFO", f"{request_id} {method} {path} -> {status}", tuple(transient_secrets))
        except ApiError as err:
            if err.audit_severity:
                try:
                    self.server.repo.record_audit_error(
                        severity=err.audit_severity,
                        error_code=err.code,
                        request_id=request_id,
                        endpoint=f"{method} {path}",
                        summary=err.message,
                        account_id=audit_ctx["account_id"],
                        character_id=audit_ctx["character_id"],
                        server_id=audit_ctx["server_id"],
                        detail=err.audit_detail,
                        extra_secrets=tuple(transient_secrets),
                    )
                except Exception:
                    pass
            self._send_json(err.status, err.to_payload(request_id), request_id)
            self.server.emit_log("WARN", f"{request_id} {method} {path} -> {err.status} {err.code}", tuple(transient_secrets))
        except Exception as exc:
            try:
                self.server.repo.record_audit_error(
                    severity="ERROR",
                    error_code="ERR_INTERNAL",
                    request_id=request_id,
                    endpoint=f"{method} {path}",
                    summary=f"Unhandled {type(exc).__name__}",
                    account_id=audit_ctx["account_id"],
                    character_id=audit_ctx["character_id"],
                    server_id=audit_ctx["server_id"],
                    detail={"exc_type": type(exc).__name__},
                    extra_secrets=tuple(transient_secrets),
                )
            except Exception:
                pass
            internal = ApiError("ERR_INTERNAL")
            self._send_json(internal.status, internal.to_payload(request_id), request_id)
            self.server.emit_log("ERROR", f"{request_id} {method} {path} -> 500 {type(exc).__name__}", tuple(transient_secrets))

    def _route(
        self,
        method: str,
        path: str,
        query: dict[str, list[str]],
        request_id: str,
        audit_ctx: dict[str, Optional[str]],
        transient_secrets: list[str],
    ) -> tuple[int, dict[str, Any]]:
        repo = self.server.repo

        # ---------------- Public Client API (/api/v1/*) ----------------
        if path == "/api/v1/health" and method == "GET":
            return 200, {
                "status": "ok",
                "schema_version": repo.schema_version,
                "manifest_version": repo.catalog.manifest_version,
            }

        if path == "/api/v1/auth/register" and method == "POST":
            body = self._read_json_body()
            for k in ("password", "invite_code"):
                if isinstance(body.get(k), str):
                    transient_secrets.append(body[k])
            res = repo.register_with_invite(
                invite_code=body.get("invite_code"),
                username=body.get("username"),
                password=body.get("password"),
                client_version=str(body.get("client_version", "")),
            )
            transient_secrets.append(res["session_token"])
            audit_ctx["account_id"] = res["account_id"]
            return 201, res

        if path == "/api/v1/auth/login" and method == "POST":
            body = self._read_json_body()
            if isinstance(body.get("password"), str):
                transient_secrets.append(body["password"])
            res = repo.login(
                username=body.get("username"),
                password=body.get("password"),
                client_version=str(body.get("client_version", "")),
            )
            transient_secrets.append(res["session_token"])
            audit_ctx["account_id"] = res["account_id"]
            return 200, res

        if path == "/api/v1/auth/logout" and method == "POST":
            session, _ = self._require_bearer_session()
            audit_ctx["account_id"] = session["account_id"]
            return 200, repo.logout(session["session_id"])

        if path == "/api/v1/auth/me" and method == "GET":
            session, _ = self._require_bearer_session()
            audit_ctx["account_id"] = session["account_id"]
            return 200, session

        if path == "/api/v1/characters" and method == "GET":
            session, _ = self._require_bearer_session()
            audit_ctx["account_id"] = session["account_id"]
            return 200, {"characters": repo.list_characters(session["account_id"])}

        if path == "/api/v1/characters" and method == "POST":
            session, _ = self._require_bearer_session()
            audit_ctx["account_id"] = session["account_id"]
            body = self._read_json_body()
            char = repo.create_character(
                account_id=session["account_id"],
                name=body.get("name"),
                profession=body.get("profession"),
                appearance=body.get("appearance"),
            )
            audit_ctx["character_id"] = char["character_id"]
            return 201, {"character": char}

        m_char = RE_CHAR_ID.match(path)
        if m_char and method == "DELETE":
            session, _ = self._require_bearer_session()
            cid = m_char.group(1)
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            return 200, repo.soft_delete_character(account_id=session["account_id"], character_id=cid)

        m_assign = RE_CHAR_ASSIGNMENT.match(path)
        if m_assign and method == "GET":
            session, _ = self._require_bearer_session()
            cid = m_assign.group(1)
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, {"assignment": self.server.coordination.get_active_assignment(cid)}

        m_ticket = RE_CHAR_TICKET.match(path)
        if m_ticket and method == "POST":
            session, _ = self._require_bearer_session()
            cid = m_ticket.group(1)
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            body = self._read_json_body()
            requested_inst = body.get("requested_instance_id")
            assignment = self.server.coordination.get_active_assignment(cid)
            if requested_inst:
                if not assignment or assignment["instance_id"] != str(requested_inst):
                    raise ApiError("ERR_INSTANCE_MISMATCH")
            if assignment:
                res = repo.issue_join_ticket(
                    account_id=session["account_id"],
                    session_id=session["session_id"],
                    character_id=cid,
                    target_server_id=str(assignment["server_id"]),
                    instance_id=str(assignment["instance_id"]),
                    party_id=str(assignment["party_id"] or ""),
                    instance_mode=str(assignment["mode"]),
                    server_address_override=str(assignment["server_address"]),
                )
            else:
                res = repo.issue_join_ticket(
                    account_id=session["account_id"],
                    session_id=session["session_id"],
                    character_id=cid,
                    target_server_id=str(body.get("target_server_id") or "srv_local_01"),
                )
            transient_secrets.append(res["ticket"])
            return 200, res

        # ---------------- U09 Party / Dungeon / PvP Queue (/api/v1/*) ----------------
        if path == "/api/v1/party/create" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            cinfo = repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 201, self.server.coordination.create_party(cinfo)

        if path == "/api/v1/party/invite" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            sender = repo.get_character_summary(cid, expected_account_id=session["account_id"])
            target = repo.find_character_by_name(body.get("target_character_name"))
            return 200, self.server.coordination.invite_to_party(sender, target)

        if path == "/api/v1/party/respond" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            invite_id = str(body.get("invite_id") or "")
            accept = bool(body.get("accept", False))
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            cinfo = repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.respond_invite(cinfo, invite_id, accept)

        if path == "/api/v1/party/leave" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.leave_party(cid)

        if path == "/api/v1/party/kick" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            target_cid = str(body.get("target_character_id") or "")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.kick_member(cid, target_cid)

        if path == "/api/v1/party/disband" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.disband_party(cid)

        if path == "/api/v1/party/me" and method == "GET":
            session, _ = self._require_bearer_session()
            cid = str(query.get("character_id", [""])[0])
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.get_party_snapshot(cid)

        if path == "/api/v1/instances/dungeon/start" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            mode = body.get("mode", "group4")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            cinfo = repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 201, self.server.coordination.start_dungeon(cinfo, mode)

        if path == "/api/v1/pvp/queue/join" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            cinfo = repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.join_pvp_queue(cinfo)

        if path == "/api/v1/pvp/queue/leave" and method == "POST":
            session, _ = self._require_bearer_session()
            body = self._read_json_body()
            cid = str(body.get("character_id") or "")
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.leave_pvp_queue(cid)

        if path == "/api/v1/pvp/queue/status" and method == "GET":
            session, _ = self._require_bearer_session()
            cid = str(query.get("character_id", [""])[0])
            audit_ctx["account_id"] = session["account_id"]
            audit_ctx["character_id"] = cid
            repo.get_character_summary(cid, expected_account_id=session["account_id"])
            return 200, self.server.coordination.get_pvp_queue_status(cid)

        # ---------------- Internal Game Server API (/internal/v1/*) ----------------
        if path.startswith("/internal/v1/"):
            srv_id = self._require_server_auth()
            audit_ctx["server_id"] = srv_id

            if path == "/internal/v1/sessions/claim-character" and method == "POST":
                body = self._read_json_body()
                audit_ctx["account_id"] = body.get("account_id")
                audit_ctx["character_id"] = body.get("character_id")
                return 200, repo.claim_character(
                    server_id=srv_id,
                    jti=str(body.get("jti", "")),
                    character_id=str(body.get("character_id", "")),
                    account_id=str(body.get("account_id", "")),
                    session_id=str(body.get("session_id", "")),
                    lease_ttl_seconds=body.get("lease_ttl_seconds"),
                )

            if path == "/internal/v1/sessions/heartbeat" and method == "POST":
                body = self._read_json_body()
                audit_ctx["character_id"] = body.get("character_id")
                return 200, repo.heartbeat_lease(
                    server_id=srv_id,
                    character_id=str(body.get("character_id", "")),
                    lease_id=str(body.get("lease_id", "")),
                    lease_epoch=int(body.get("lease_epoch", 0)),
                    lease_ttl_seconds=body.get("lease_ttl_seconds"),
                )

            if path == "/internal/v1/sessions/release-character" and method == "POST":
                body = self._read_json_body()
                audit_ctx["character_id"] = body.get("character_id")
                return 200, repo.release_character(
                    server_id=srv_id,
                    character_id=str(body.get("character_id", "")),
                    lease_id=str(body.get("lease_id", "")),
                    lease_epoch=int(body.get("lease_epoch", 0)),
                    reason=str(body.get("reason") or "logout"),
                    respawn_update=body.get("respawn_update"),
                )

            if path == "/internal/v1/transactions/commit" and method == "POST":
                body = self._read_json_body()
                audit_ctx["character_id"] = body.get("character_id")
                return 200, repo.commit_transaction(
                    server_id=srv_id,
                    idempotency_key=body.get("idempotency_key"),
                    character_id=body.get("character_id"),
                    lease_id=body.get("lease_id"),
                    lease_epoch=body.get("lease_epoch"),
                    tx_type=body.get("tx_type"),
                    reason=body.get("reason"),
                    operations=body.get("operations"),
                )

            if path in ("/internal/v1/servers/register", "/internal/v1/servers/heartbeat") and method == "POST":
                body = self._read_json_body()
                return 200, self.server.coordination.register_or_heartbeat_server(
                    server_id=srv_id,
                    address=str(body.get("server_address") or self.server.config.default_server_address),
                    role=str(body.get("role") or "hub"),
                    capacity=body.get("capacity", 16),
                    active_instance_ids=body.get("active_instance_ids"),
                )

            m_inst_get = RE_INTERNAL_INSTANCE_GET.match(path)
            if m_inst_get and method == "GET":
                return 200, self.server.coordination.get_instance(m_inst_get.group(1))

            m_inst_state = RE_INTERNAL_INSTANCE_STATE.match(path)
            if m_inst_state and method == "POST":
                body = self._read_json_body()
                return 200, self.server.coordination.update_instance_state(
                    instance_id=m_inst_state.group(1),
                    state=str(body.get("state") or ""),
                    summary=body.get("summary"),
                    boss_combat=body.get("boss_combat"),
                )

            m_inst_member = RE_INTERNAL_INSTANCE_MEMBER.match(path)
            if m_inst_member and method == "POST":
                body = self._read_json_body()
                audit_ctx["character_id"] = body.get("character_id")
                return 200, self.server.coordination.record_member_event(
                    instance_id=m_inst_member.group(1),
                    character_id=str(body.get("character_id") or ""),
                    event=str(body.get("event") or ""),
                    grace_seconds=float(body.get("grace_seconds", 45.0)),
                )

            raise ApiError("ERR_NOT_FOUND")

        # ---------------- Internal Admin API (/admin/v1/*) ----------------
        if path.startswith("/admin/v1/"):
            self._require_admin_auth()

            if path == "/admin/v1/invites" and method == "POST":
                body = self._read_json_body()
                res = repo.create_invite(
                    max_uses=body.get("max_uses", 1),
                    expires_in_hours=body.get("expires_in_hours"),
                    note=str(body.get("note", "")),
                    created_by=str(body.get("created_by", "admin")),
                    custom_code=body.get("custom_code"),
                )
                transient_secrets.append(res["invite_code"])
                return 201, res

            if path == "/admin/v1/invites" and method == "GET":
                return 200, {"invites": repo.list_invites()}

            m_rev = RE_ADMIN_INVITE_REVOKE.match(path)
            if m_rev and method == "POST":
                return 200, repo.revoke_invite(m_rev.group(1))

            m_hist = RE_ADMIN_CHAR_HISTORY.match(path)
            if m_hist and method == "GET":
                cid = m_hist.group(1)
                audit_ctx["character_id"] = cid
                limit = int(query.get("limit", ["100"])[0])
                return 200, repo.get_character_history(cid, limit=limit)

            if path == "/admin/v1/audit/errors" and method == "GET":
                cid = query.get("character_id", [None])[0]
                code = query.get("code", [None])[0]
                limit = int(query.get("limit", ["100"])[0])
                return 200, {"errors": repo.query_audit_errors(character_id=cid, error_code=code, limit=limit)}

            if path == "/admin/v1/sessions/active" and method == "GET":
                return 200, {"sessions": repo.list_active_sessions()}

            m_force = RE_ADMIN_FORCE_RELEASE.match(path)
            if m_force and method == "POST":
                cid = m_force.group(1)
                audit_ctx["character_id"] = cid
                body = self._read_json_body()
                return 200, repo.force_release_lease(
                    cid,
                    reason=str(body.get("reason") or "admin_force_release"),
                    request_id=request_id,
                )

            if path == "/admin/v1/backup" and method == "POST":
                body = self._read_json_body()
                out_dir = pathlib.Path(body["out_dir"]) if body.get("out_dir") else self.server.config.backup_dir
                return 200, repo.trigger_hot_backup(out_dir)

            if path == "/admin/v1/instances" and method == "GET":
                return 200, self.server.coordination.admin_summary()

            raise ApiError("ERR_NOT_FOUND")

        raise ApiError("ERR_NOT_FOUND")


def load_config_from_args(argv: Optional[list[str]] = None) -> ServerConfig:
    parser = argparse.ArgumentParser(description="AnimeMMORPG U07 Auth & Persistence Server")
    parser.add_argument("--host", default=os.environ.get("U07_HOST", "127.0.0.1"))
    parser.add_argument("--port", type=int, default=int(os.environ.get("U07_PORT", "8787")))
    parser.add_argument("--db", required=True, help="Path to SQLite database file")
    parser.add_argument("--backup-dir", default=None, help="Directory for hot backups")
    parser.add_argument("--server-address", default=os.environ.get("U07_GAME_SERVER_ADDR", "127.0.0.1:7777"))
    parser.add_argument("--secrets-file", default=os.environ.get("U07_SECRETS_FILE"), help="Optional server-only JSON secrets file")
    parser.add_argument("--log-file", default=os.environ.get("U07_LOG_FILE"))
    args = parser.parse_args(argv)

    file_secrets: dict[str, str] = {}
    if args.secrets_file:
        file_secrets = json.loads(pathlib.Path(args.secrets_file).read_text(encoding="utf-8"))

    server_key = os.environ.get("U07_SERVER_KEY") or file_secrets.get("U07_SERVER_KEY", "")
    admin_key = os.environ.get("U07_ADMIN_KEY") or file_secrets.get("U07_ADMIN_KEY", "")
    hmac_secret = os.environ.get("U07_TICKET_HMAC_SECRET") or file_secrets.get("U07_TICKET_HMAC_SECRET", "")

    db_path = pathlib.Path(args.db)
    backup_dir = pathlib.Path(args.backup_dir) if args.backup_dir else (db_path.parent / "backups")
    log_file = pathlib.Path(args.log_file) if args.log_file else None
    return ServerConfig(
        host=args.host,
        port=args.port,
        db_path=db_path,
        server_key=server_key,
        admin_key=admin_key,
        ticket_hmac_secret=hmac_secret,
        backup_dir=backup_dir,
        default_server_address=args.server_address,
        log_file=log_file,
    )


def main(argv: Optional[list[str]] = None) -> int:
    cfg = load_config_from_args(argv)
    srv = U07HTTPServer(cfg)
    actual_host, actual_port = srv.server_address[:2]
    print(f"U07_BACKEND_READY http://{actual_host}:{actual_port} schema={srv.repo.schema_version}", flush=True)
    try:
        srv.serve_forever(poll_interval=0.25)
    except KeyboardInterrupt:
        pass
    finally:
        srv.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

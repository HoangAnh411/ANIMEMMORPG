"""Authoritative U07 Persistence & Session Repository (SQLite 3.50.4 WAL, Repository boundary ready for U13 PostgreSQL)."""

from __future__ import annotations

import contextlib
import json
import pathlib
import random
import sqlite3
import time
import uuid
from typing import Any, Callable, Iterator, Optional

from .catalog import StaticCatalog
from .db import hot_backup, initialize_and_migrate, open_sqlite_connection
from .errors import ApiError
from .security import (
    canonical_json,
    format_utc,
    generate_invite_code,
    generate_token,
    hash_password,
    invite_code_hint,
    normalize_invite_code,
    redact_object,
    redact_text,
    sha256_hex,
    sign_join_ticket,
    verify_password,
)

VALID_TX_TYPES = frozenset({
    "reward_grant",
    "currency_delta",
    "item_grant",
    "item_consume",
    "item_move",
    "xp_grant",
    "build_switch",
    "quest_update",
    "respawn_update",
    "composite",
})


class U07Repository:
    """Single source of durable truth for U07.01–U07.07."""

    def __init__(
        self,
        db_path: pathlib.Path,
        *,
        ticket_hmac_secret: str,
        catalog: Optional[StaticCatalog] = None,
        migrations_dir: Optional[pathlib.Path] = None,
        clock: Callable[[], float] = time.time,
        default_server_address: str = "127.0.0.1:7777",
        session_ttl_seconds: int = 86400,
        ticket_ttl_seconds: int = 30,
        default_lease_ttl_seconds: int = 30,
        secret_values_for_redaction: Optional[list[str]] = None,
    ) -> None:
        self.db_path = pathlib.Path(db_path)
        self.ticket_hmac_secret = ticket_hmac_secret
        self.catalog = catalog or StaticCatalog()
        self.migrations_dir = migrations_dir
        self.clock = clock
        self.default_server_address = default_server_address
        self.session_ttl_seconds = int(session_ttl_seconds)
        self.ticket_ttl_seconds = int(ticket_ttl_seconds)
        self.default_lease_ttl_seconds = int(default_lease_ttl_seconds)
        self._redaction_secrets = list(secret_values_for_redaction or [])
        if ticket_hmac_secret not in self._redaction_secrets:
            self._redaction_secrets.append(ticket_hmac_secret)

        init_info = initialize_and_migrate(
            self.db_path,
            migrations_dir=self.migrations_dir,
            now_epoch=self.clock(),
        )
        self.schema_version: int = int(init_info["schema_version"])

    def _now_epoch(self) -> float:
        return float(self.clock())

    def _now_utc(self) -> str:
        return format_utc(self._now_epoch())

    @contextlib.contextmanager
    def _read_conn(self) -> Iterator[sqlite3.Connection]:
        conn = open_sqlite_connection(self.db_path)
        try:
            yield conn
        finally:
            conn.close()

    @contextlib.contextmanager
    def _write_tx(self) -> Iterator[sqlite3.Connection]:
        conn = open_sqlite_connection(self.db_path)
        try:
            for attempt in range(60):
                try:
                    conn.execute("BEGIN IMMEDIATE;")
                    break
                except sqlite3.OperationalError as exc:
                    msg = str(exc).lower()
                    if ("locked" in msg or "busy" in msg) and attempt < 59:
                        time.sleep(0.005 + random.uniform(0.0, 0.02))
                        continue
                    raise
            try:
                yield conn
                conn.execute("COMMIT;")
            except Exception:
                if conn.in_transaction:
                    conn.execute("ROLLBACK;")
                raise
        finally:
            conn.close()

    # ------------------------------------------------------------------
    # Audit Errors (U07.07) — ALWAYS redacted before DB storage
    # ------------------------------------------------------------------

    def record_audit_error(
        self,
        *,
        severity: str,
        error_code: str,
        request_id: str,
        endpoint: str,
        summary: str,
        account_id: Optional[str] = None,
        character_id: Optional[str] = None,
        server_id: Optional[str] = None,
        detail: Optional[dict[str, Any]] = None,
        extra_secrets: tuple[str, ...] = (),
    ) -> None:
        all_secrets = tuple(self._redaction_secrets) + extra_secrets
        safe_summary = redact_text(summary, all_secrets)[:500]
        safe_detail = redact_object(detail or {}, all_secrets)
        sev = severity if severity in ("INFO", "WARN", "ERROR", "SECURITY") else "ERROR"
        with self._write_tx() as conn:
            conn.execute(
                """
                INSERT INTO audit_errors(
                    occurred_at_utc, severity, error_code, request_id,
                    account_id, character_id, server_id, endpoint, summary, detail_json
                ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                """,
                (
                    self._now_utc(),
                    sev,
                    str(error_code),
                    str(request_id),
                    account_id,
                    character_id,
                    server_id,
                    str(endpoint),
                    safe_summary,
                    canonical_json(safe_detail),
                ),
            )

    def query_audit_errors(
        self,
        *,
        character_id: Optional[str] = None,
        error_code: Optional[str] = None,
        limit: int = 100,
    ) -> list[dict[str, Any]]:
        capped = max(1, min(int(limit), 500))
        clauses: list[str] = []
        params: list[Any] = []
        if character_id:
            clauses.append("character_id = ?")
            params.append(character_id)
        if error_code:
            clauses.append("error_code = ?")
            params.append(error_code)
        where = ("WHERE " + " AND ".join(clauses)) if clauses else ""
        params.append(capped)
        with self._read_conn() as conn:
            rows = conn.execute(
                f"SELECT * FROM audit_errors {where} ORDER BY error_id DESC LIMIT ?",
                params,
            ).fetchall()
        out: list[dict[str, Any]] = []
        for r in rows:
            out.append({
                "error_id": int(r["error_id"]),
                "occurred_at_utc": r["occurred_at_utc"],
                "severity": r["severity"],
                "error_code": r["error_code"],
                "request_id": r["request_id"],
                "account_id": r["account_id"],
                "character_id": r["character_id"],
                "server_id": r["server_id"],
                "endpoint": r["endpoint"],
                "summary": r["summary"],
                "detail": json.loads(r["detail_json"]),
            })
        return out

    # ------------------------------------------------------------------
    # Invites (U07.01)
    # ------------------------------------------------------------------

    def create_invite(
        self,
        *,
        max_uses: int = 1,
        expires_in_hours: Optional[float] = None,
        note: str = "",
        created_by: str = "admin",
        custom_code: Optional[str] = None,
    ) -> dict[str, Any]:
        if isinstance(max_uses, bool) or not isinstance(max_uses, int) or max_uses < 1 or max_uses > 1000:
            raise ApiError("ERR_VALIDATION", "max_uses phải nằm trong [1, 1000].")
        if expires_in_hours is not None and (isinstance(expires_in_hours, bool) or float(expires_in_hours) <= 0):
            raise ApiError("ERR_VALIDATION", "expires_in_hours phải > 0.")

        raw_code = normalize_invite_code(custom_code) if custom_code else generate_invite_code()
        if len(raw_code) < 6 or len(raw_code) > 64:
            raise ApiError("ERR_VALIDATION", "Độ dài mã mời không hợp lệ.")
        code_hash = sha256_hex(raw_code)
        hint = invite_code_hint(raw_code)
        invite_id = str(uuid.uuid4())
        now_ep = self._now_epoch()
        now_utc = format_utc(now_ep)
        exp_utc = format_utc(now_ep + float(expires_in_hours) * 3600.0) if expires_in_hours is not None else None

        with self._write_tx() as conn:
            try:
                conn.execute(
                    """
                    INSERT INTO invites(
                        invite_id, code_hash, code_hint, max_uses, used_count,
                        expires_at_utc, revoked_at_utc, created_by, note, created_at_utc
                    ) VALUES (?, ?, ?, ?, 0, ?, NULL, ?, ?, ?)
                    """,
                    (invite_id, code_hash, hint, max_uses, exp_utc, created_by, str(note)[:200], now_utc),
                )
            except sqlite3.IntegrityError as exc:
                raise ApiError("ERR_VALIDATION", "Mã mời trùng lặp.") from exc

        return {
            "invite_id": invite_id,
            "invite_code": raw_code,  # Returned once on creation; DB only stores SHA-256 hash.
            "code_hint": hint,
            "max_uses": max_uses,
            "used_count": 0,
            "expires_at_utc": exp_utc,
            "note": str(note)[:200],
            "created_at_utc": now_utc,
        }

    def list_invites(self) -> list[dict[str, Any]]:
        with self._read_conn() as conn:
            rows = conn.execute("SELECT * FROM invites ORDER BY created_at_utc DESC").fetchall()
        return [
            {
                "invite_id": r["invite_id"],
                "code_hint": r["code_hint"],
                "max_uses": int(r["max_uses"]),
                "used_count": int(r["used_count"]),
                "expires_at_utc": r["expires_at_utc"],
                "revoked_at_utc": r["revoked_at_utc"],
                "created_by": r["created_by"],
                "note": r["note"],
                "created_at_utc": r["created_at_utc"],
            }
            for r in rows
        ]

    def revoke_invite(self, invite_id: str) -> dict[str, Any]:
        now_utc = self._now_utc()
        with self._write_tx() as conn:
            row = conn.execute("SELECT invite_id, revoked_at_utc FROM invites WHERE invite_id = ?", (invite_id,)).fetchone()
            if not row:
                raise ApiError("ERR_INVITE_NOT_FOUND")
            if row["revoked_at_utc"] is None:
                conn.execute("UPDATE invites SET revoked_at_utc = ? WHERE invite_id = ?", (now_utc, invite_id))
        return {"invite_id": invite_id, "revoked": True, "revoked_at_utc": row["revoked_at_utc"] or now_utc}

    # ------------------------------------------------------------------
    # Auth & Account Sessions (U07.01)
    # ------------------------------------------------------------------

    def register_with_invite(
        self,
        *,
        invite_code: Any,
        username: Any,
        password: Any,
        client_version: str = "",
    ) -> dict[str, Any]:
        if not isinstance(invite_code, str) or not invite_code.strip():
            raise ApiError("ERR_INVITE_INVALID", audit_severity="SECURITY")
        clean_user, norm_user = self.catalog.validate_username(username)
        clean_pass = self.catalog.validate_password(password)
        inv_hash = sha256_hex(normalize_invite_code(invite_code))

        # Hash password outside SQLite write lock to keep lock hold minimal under concurrency.
        pw_hash = hash_password(clean_pass)
        account_id = str(uuid.uuid4())
        session_id = str(uuid.uuid4())
        raw_token = generate_token(32)
        token_hash = sha256_hex(raw_token)
        now_ep = self._now_epoch()
        now_utc = format_utc(now_ep)
        exp_utc = format_utc(now_ep + self.session_ttl_seconds)

        with self._write_tx() as conn:
            inv = conn.execute("SELECT * FROM invites WHERE code_hash = ?", (inv_hash,)).fetchone()
            if not inv or inv["revoked_at_utc"] is not None:
                raise ApiError("ERR_INVITE_INVALID", audit_severity="SECURITY")
            if inv["expires_at_utc"] is not None and inv["expires_at_utc"] <= now_utc:
                raise ApiError("ERR_INVITE_EXPIRED", audit_severity="WARN")
            if int(inv["used_count"]) >= int(inv["max_uses"]):
                raise ApiError("ERR_INVITE_EXHAUSTED", audit_severity="WARN")

            dup = conn.execute("SELECT 1 FROM accounts WHERE username_normalized = ?", (norm_user,)).fetchone()
            if dup is not None:
                raise ApiError("ERR_USERNAME_TAKEN")

            conn.execute(
                "UPDATE invites SET used_count = used_count + 1 WHERE invite_id = ?",
                (inv["invite_id"],),
            )
            conn.execute(
                """
                INSERT INTO accounts(
                    account_id, username, username_normalized, password_hash,
                    invite_id, status, created_at_utc, last_login_utc
                ) VALUES (?, ?, ?, ?, ?, 'active', ?, ?)
                """,
                (account_id, clean_user, norm_user, pw_hash, inv["invite_id"], now_utc, now_utc),
            )
            conn.execute(
                """
                INSERT INTO account_sessions(
                    session_id, account_id, token_hash, client_version,
                    created_at_utc, expires_at_utc, revoked_at_utc
                ) VALUES (?, ?, ?, ?, ?, ?, NULL)
                """,
                (session_id, account_id, token_hash, str(client_version)[:64], now_utc, exp_utc),
            )

        return {
            "account_id": account_id,
            "username": clean_user,
            "session_id": session_id,
            "session_token": raw_token,
            "expires_at_utc": exp_utc,
        }

    def login(self, *, username: Any, password: Any, client_version: str = "") -> dict[str, Any]:
        if not isinstance(username, str) or not isinstance(password, str):
            raise ApiError("ERR_INVALID_CREDENTIALS")
        norm_user = username.strip().lower()
        with self._read_conn() as conn:
            acc = conn.execute("SELECT * FROM accounts WHERE username_normalized = ?", (norm_user,)).fetchone()
        if not acc or not verify_password(password, acc["password_hash"]):
            raise ApiError("ERR_INVALID_CREDENTIALS", audit_severity="WARN")
        if acc["status"] != "active":
            raise ApiError("ERR_ACCOUNT_SUSPENDED", audit_severity="SECURITY")

        session_id = str(uuid.uuid4())
        raw_token = generate_token(32)
        token_hash = sha256_hex(raw_token)
        now_ep = self._now_epoch()
        now_utc = format_utc(now_ep)
        exp_utc = format_utc(now_ep + self.session_ttl_seconds)

        with self._write_tx() as conn:
            conn.execute("UPDATE accounts SET last_login_utc = ? WHERE account_id = ?", (now_utc, acc["account_id"]))
            conn.execute(
                """
                INSERT INTO account_sessions(
                    session_id, account_id, token_hash, client_version,
                    created_at_utc, expires_at_utc, revoked_at_utc
                ) VALUES (?, ?, ?, ?, ?, ?, NULL)
                """,
                (session_id, acc["account_id"], token_hash, str(client_version)[:64], now_utc, exp_utc),
            )

        return {
            "account_id": acc["account_id"],
            "username": acc["username"],
            "session_id": session_id,
            "session_token": raw_token,
            "expires_at_utc": exp_utc,
        }

    def authenticate_session(self, raw_token: str) -> dict[str, Any]:
        if not raw_token or not isinstance(raw_token, str):
            raise ApiError("ERR_SESSION_INVALID")
        tok_hash = sha256_hex(raw_token.strip())
        now_utc = self._now_utc()
        with self._read_conn() as conn:
            row = conn.execute(
                """
                SELECT s.session_id, s.account_id, s.expires_at_utc, s.revoked_at_utc,
                       a.username, a.status
                FROM account_sessions s
                JOIN accounts a ON a.account_id = s.account_id
                WHERE s.token_hash = ?
                """,
                (tok_hash,),
            ).fetchone()
        if not row:
            raise ApiError("ERR_SESSION_INVALID")
        if row["revoked_at_utc"] is not None or row["expires_at_utc"] <= now_utc:
            raise ApiError("ERR_SESSION_EXPIRED")
        if row["status"] != "active":
            raise ApiError("ERR_ACCOUNT_SUSPENDED")
        return {
            "session_id": row["session_id"],
            "account_id": row["account_id"],
            "username": row["username"],
            "status": row["status"],
            "expires_at_utc": row["expires_at_utc"],
            "max_characters": int(self.catalog.account_limits["max_active_characters_per_account"]),
        }

    def logout(self, session_id: str) -> dict[str, Any]:
        now_utc = self._now_utc()
        with self._write_tx() as conn:
            conn.execute(
                "UPDATE account_sessions SET revoked_at_utc = ? WHERE session_id = ? AND revoked_at_utc IS NULL",
                (now_utc, session_id),
            )
        return {"revoked": True}

    # ------------------------------------------------------------------
    # Characters (U07.02, U07.03)
    # ------------------------------------------------------------------

    def _fetch_character_items(self, conn: sqlite3.Connection, cid: str) -> list[dict[str, Any]]:
        return [
            {
                "item_instance_id": r["item_instance_id"],
                "item_def_id": r["item_def_id"],
                "container": r["container"],
                "slot_index": r["slot_index"],
                "quantity": int(r["quantity"]),
                "enhance_level": int(r["enhance_level"]),
                "bound_to_character": bool(r["bound_to_character"]),
                "instance_meta": json.loads(r["instance_meta_json"]),
            }
            for r in conn.execute(
                """
                SELECT * FROM character_items
                WHERE character_id = ?
                ORDER BY container ASC, COALESCE(slot_index, 999999) ASC, created_at_utc ASC
                """,
                (cid,),
            )
        ]

    def _fetch_character_quests(self, conn: sqlite3.Connection, cid: str) -> list[dict[str, Any]]:
        return [
            {
                "quest_def_id": r["quest_def_id"],
                "status": r["status"],
                "progress": json.loads(r["progress_json"]),
                "accepted_at_utc": r["accepted_at_utc"],
                "completed_at_utc": r["completed_at_utc"],
                "updated_at_utc": r["updated_at_utc"],
            }
            for r in conn.execute("SELECT * FROM character_quests WHERE character_id = ? ORDER BY quest_def_id", (cid,))
        ]

    def _build_character_snapshot(self, conn: sqlite3.Connection, char_row: sqlite3.Row, now_utc: str) -> dict[str, Any]:
        cid = char_row["character_id"]
        wallets = {
            r["currency_code"]: int(r["balance"])
            for r in conn.execute("SELECT currency_code, balance FROM character_wallets WHERE character_id = ?", (cid,))
        }
        items = self._fetch_character_items(conn, cid)
        quests = self._fetch_character_quests(conn, cid)
        lease_row = conn.execute("SELECT * FROM character_leases WHERE character_id = ?", (cid,)).fetchone()
        active_session = bool(
            lease_row and lease_row["released_at_utc"] is None and lease_row["expires_at_utc"] > now_utc
        )
        return {
            "character_id": cid,
            "account_id": char_row["account_id"],
            "name": char_row["name"],
            "appearance": json.loads(char_row["appearance_json"]),
            "profession": int(char_row["profession"]),
            "spec_tag": int(char_row["spec_tag"]),
            "slot_codes": json.loads(char_row["slot_codes_json"]),
            "build_revision": int(char_row["build_revision"]),
            "level": int(char_row["level"]),
            "xp": int(char_row["xp"]),
            "skill_points_unspent": int(char_row["skill_points_unspent"]),
            "skill_ranks": json.loads(char_row["skill_ranks_json"]),
            "respawn_map": char_row["respawn_map"],
            "respawn_anchor_id": char_row["respawn_anchor_id"],
            "last_safe_pos_cm": json.loads(char_row["last_safe_pos_cm_json"]) if char_row["last_safe_pos_cm_json"] else None,
            "state_version": int(char_row["state_version"]),
            "active_session": active_session,
            "wallets": wallets,
            "items": items,
            "quests": quests,
            "created_at_utc": char_row["created_at_utc"],
            "updated_at_utc": char_row["updated_at_utc"],
        }

    def list_characters(self, account_id: str) -> list[dict[str, Any]]:
        now_utc = self._now_utc()
        with self._read_conn() as conn:
            rows = conn.execute(
                "SELECT * FROM characters WHERE account_id = ? AND deleted_at_utc IS NULL ORDER BY created_at_utc ASC",
                (account_id,),
            ).fetchall()
            return [self._build_character_snapshot(conn, r, now_utc) for r in rows]

    def get_character_summary(self, character_id: str, *, expected_account_id: Optional[str] = None) -> dict[str, Any]:
        if not isinstance(character_id, str) or not character_id.strip():
            raise ApiError("ERR_CHAR_NOT_FOUND")
        with self._read_conn() as conn:
            row = conn.execute(
                "SELECT character_id, account_id, name, profession, level, deleted_at_utc FROM characters WHERE character_id = ?",
                (character_id.strip(),),
            ).fetchone()
        if not row or row["deleted_at_utc"] is not None:
            raise ApiError("ERR_CHAR_NOT_FOUND")
        if expected_account_id is not None and row["account_id"] != expected_account_id:
            raise ApiError("ERR_FORBIDDEN")
        return {
            "character_id": row["character_id"],
            "account_id": row["account_id"],
            "name": row["name"],
            "profession": int(row["profession"]),
            "level": int(row["level"]),
        }

    def find_character_by_name(self, name: Any) -> dict[str, Any]:
        if not isinstance(name, str) or not name.strip():
            raise ApiError("ERR_CHAR_NOT_FOUND")
        norm = name.strip().casefold()
        with self._read_conn() as conn:
            row = conn.execute(
                "SELECT character_id, account_id, name, profession, level FROM characters WHERE name_normalized = ? AND deleted_at_utc IS NULL",
                (norm,),
            ).fetchone()
        if not row:
            raise ApiError("ERR_CHAR_NOT_FOUND")
        return {
            "character_id": row["character_id"],
            "account_id": row["account_id"],
            "name": row["name"],
            "profession": int(row["profession"]),
            "level": int(row["level"]),
        }

    def create_character(
        self,
        *,
        account_id: str,
        name: Any,
        profession: Any,
        appearance: Any = None,
    ) -> dict[str, Any]:
        clean_name, norm_name = self.catalog.validate_character_name(name)
        prof_id = self.catalog.validate_profession(profession)
        clean_app = self.catalog.validate_appearance(appearance)
        slots = self.catalog.default_slots(prof_id, 0)
        weapon_def = self.catalog.starting_weapon_def_id(prof_id)
        anchor_id = "SAFE_HUB_DEFAULT"
        anchor = self.catalog.validate_respawn_anchor(anchor_id)
        max_chars = int(self.catalog.account_limits["max_active_characters_per_account"])

        char_id = str(uuid.uuid4())
        weapon_instance_id = str(uuid.uuid4())
        tx_id = str(uuid.uuid4())
        idem_key = f"char_create:{char_id}"
        now_utc = self._now_utc()
        req_hash = sha256_hex(canonical_json({
            "character_id": char_id,
            "account_id": account_id,
            "name": clean_name,
            "profession": prof_id,
            "appearance": clean_app,
        }))

        with self._write_tx() as conn:
            cnt = int(conn.execute(
                "SELECT COUNT(*) FROM characters WHERE account_id = ? AND deleted_at_utc IS NULL",
                (account_id,),
            ).fetchone()[0])
            if cnt >= max_chars:
                raise ApiError("ERR_CHAR_LIMIT_REACHED")
            try:
                conn.execute(
                    """
                    INSERT INTO characters(
                        character_id, account_id, name, name_normalized, appearance_json,
                        profession, spec_tag, slot_codes_json, build_revision,
                        level, xp, skill_points_unspent, skill_ranks_json,
                        respawn_map, respawn_anchor_id, last_safe_pos_cm_json,
                        state_version, created_at_utc, updated_at_utc, deleted_at_utc
                    ) VALUES (?, ?, ?, ?, ?, ?, 0, ?, 1, 1, 0, 0, '{}', ?, ?, ?, 1, ?, ?, NULL)
                    """,
                    (
                        char_id,
                        account_id,
                        clean_name,
                        norm_name,
                        canonical_json(clean_app),
                        prof_id,
                        canonical_json(slots),
                        anchor["map"],
                        anchor_id,
                        canonical_json(anchor["fallback_pos_cm"]),
                        now_utc,
                        now_utc,
                    ),
                )
            except sqlite3.IntegrityError as exc:
                raise ApiError("ERR_CHAR_NAME_TAKEN") from exc

            conn.execute(
                "INSERT INTO character_wallets(character_id, currency_code, balance, updated_at_utc) VALUES (?, 'gold', 0, ?)",
                (char_id, now_utc),
            )
            conn.execute(
                """
                INSERT INTO character_items(
                    item_instance_id, character_id, item_def_id, container, slot_index,
                    quantity, enhance_level, bound_to_character, instance_meta_json,
                    created_at_utc, updated_at_utc
                ) VALUES (?, ?, ?, 'equipped', 0, 1, 0, 1, '{}', ?, ?)
                """,
                (weapon_instance_id, char_id, weapon_def, now_utc, now_utc),
            )

            char_row = conn.execute("SELECT * FROM characters WHERE character_id = ?", (char_id,)).fetchone()
            snapshot = self._build_character_snapshot(conn, char_row, now_utc)
            tx_resp = {"tx_id": tx_id, "character_id": char_id, "state_version": 1}
            conn.execute(
                """
                INSERT INTO asset_transactions(
                    idempotency_key, tx_id, character_id, account_id, server_id,
                    lease_id, lease_epoch, tx_type, request_hash, status, response_json, created_at_utc
                ) VALUES (?, ?, ?, ?, 'backend', NULL, 0, 'char_create', ?, 'committed', ?, ?)
                """,
                (idem_key, tx_id, char_id, account_id, req_hash, canonical_json(tx_resp), now_utc),
            )
            ledger_rows = [
                ("build", "loadout", {"profession": prof_id, "spec_tag": 0, "slot_codes": slots}, None, {"profession": prof_id, "spec_tag": 0, "slot_codes": slots}),
                ("currency", "gold", {"delta": 0}, {"balance": 0}, {"balance": 0}),
                ("item", weapon_instance_id, {"action": "create", "item_def_id": weapon_def, "quantity": 1}, None, {"item_def_id": weapon_def, "container": "equipped", "slot_index": 0, "quantity": 1}),
            ]
            for kind, ref, delta, before, after in ledger_rows:
                conn.execute(
                    """
                    INSERT INTO asset_ledger_entries(
                        tx_id, idempotency_key, character_id, account_id, asset_kind,
                        asset_ref, delta_json, before_json, after_json, reason, created_at_utc
                    ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 'character_created', ?)
                    """,
                    (tx_id, idem_key, char_id, account_id, kind, ref, canonical_json(delta), canonical_json(before), canonical_json(after), now_utc),
                )
        return snapshot

    def soft_delete_character(self, *, account_id: str, character_id: str) -> dict[str, Any]:
        now_utc = self._now_utc()
        with self._write_tx() as conn:
            row = conn.execute(
                "SELECT character_id, account_id, deleted_at_utc FROM characters WHERE character_id = ?",
                (character_id,),
            ).fetchone()
            if not row or row["deleted_at_utc"] is not None:
                raise ApiError("ERR_CHAR_NOT_FOUND")
            if row["account_id"] != account_id:
                raise ApiError("ERR_FORBIDDEN")
            lease = conn.execute("SELECT * FROM character_leases WHERE character_id = ?", (character_id,)).fetchone()
            if lease and lease["released_at_utc"] is None and lease["expires_at_utc"] > now_utc:
                raise ApiError("ERR_CHARACTER_ALREADY_ACTIVE")
            conn.execute(
                "UPDATE characters SET deleted_at_utc = ?, updated_at_utc = ? WHERE character_id = ?",
                (now_utc, now_utc, character_id),
            )
        return {"deleted": True, "character_id": character_id}

    # ------------------------------------------------------------------
    # Join Ticket & Single Active Session Lease (U07.04, U07-Q2 Strict Reject)
    # ------------------------------------------------------------------

    def issue_join_ticket(
        self,
        *,
        account_id: str,
        session_id: str,
        character_id: str,
        target_server_id: str = "srv_local_01",
        instance_id: Optional[str] = None,
        party_id: Optional[str] = None,
        instance_mode: Optional[str] = None,
        server_address_override: Optional[str] = None,
    ) -> dict[str, Any]:
        if not isinstance(target_server_id, str) or not target_server_id.strip():
            raise ApiError("ERR_VALIDATION", "target_server_id không hợp lệ.")
        srv_id = target_server_id.strip()[:64]
        jti = str(uuid.uuid4())
        now_ep = self._now_epoch()
        exp_ep = now_ep + self.ticket_ttl_seconds
        now_utc = format_utc(now_ep)
        exp_utc = format_utc(exp_ep)

        with self._write_tx() as conn:
            char_row = conn.execute(
                "SELECT character_id, account_id, deleted_at_utc FROM characters WHERE character_id = ?",
                (character_id,),
            ).fetchone()
            if not char_row or char_row["deleted_at_utc"] is not None:
                raise ApiError("ERR_CHAR_NOT_FOUND")
            if char_row["account_id"] != account_id:
                raise ApiError("ERR_FORBIDDEN")

            lease = conn.execute("SELECT * FROM character_leases WHERE character_id = ?", (character_id,)).fetchone()
            if lease and lease["released_at_utc"] is None and lease["expires_at_utc"] > now_utc:
                raise ApiError("ERR_CHARACTER_ALREADY_ACTIVE", audit_severity="WARN")

            conn.execute(
                """
                INSERT INTO join_tickets(
                    jti, account_id, session_id, character_id, target_server_id,
                    issued_at_utc, expires_at_utc, consumed_at_utc, consumed_by_server_id
                ) VALUES (?, ?, ?, ?, ?, ?, ?, NULL, NULL)
                """,
                (jti, account_id, session_id, character_id, srv_id, now_utc, exp_utc),
            )

        payload: dict[str, Any] = {
            "v": 1,
            "jti": jti,
            "acc": account_id,
            "sid": session_id,
            "cid": character_id,
            "srv": srv_id,
            "iat": int(now_ep),
            "exp": int(exp_ep),
        }
        if instance_id:
            payload["inst"] = str(instance_id)
        if party_id:
            payload["pty"] = str(party_id)
        if instance_mode:
            payload["mode"] = str(instance_mode)
        ticket = sign_join_ticket(payload, self.ticket_hmac_secret)
        return {
            "ticket": ticket,
            "jti": jti,
            "expires_at_utc": exp_utc,
            "server_address": server_address_override or self.default_server_address,
            "target_server_id": srv_id,
            "instance_id": str(instance_id or ""),
            "party_id": str(party_id or ""),
            "mode": str(instance_mode or ""),
        }

    def claim_character(
        self,
        *,
        server_id: str,
        jti: str,
        character_id: str,
        account_id: str,
        session_id: str,
        lease_ttl_seconds: Optional[int] = None,
    ) -> dict[str, Any]:
        ttl = int(lease_ttl_seconds or self.default_lease_ttl_seconds)
        if ttl < 5 or ttl > 300:
            raise ApiError("ERR_VALIDATION", "lease_ttl_seconds phải trong [5, 300].")

        now_ep = self._now_epoch()
        now_utc = format_utc(now_ep)
        exp_utc = format_utc(now_ep + ttl)
        lease_id = str(uuid.uuid4())

        with self._write_tx() as conn:
            trow = conn.execute("SELECT * FROM join_tickets WHERE jti = ?", (jti,)).fetchone()
            if not trow:
                raise ApiError("ERR_TICKET_INVALID", audit_severity="SECURITY")
            if trow["consumed_at_utc"] is not None:
                raise ApiError("ERR_TICKET_REPLAYED", audit_severity="SECURITY")
            if trow["expires_at_utc"] <= now_utc:
                raise ApiError("ERR_TICKET_EXPIRED", audit_severity="WARN")
            if (
                trow["character_id"] != character_id
                or trow["account_id"] != account_id
                or trow["session_id"] != session_id
                or trow["target_server_id"] != server_id
            ):
                raise ApiError("ERR_TICKET_INVALID", audit_severity="SECURITY")

            srow = conn.execute("SELECT * FROM account_sessions WHERE session_id = ?", (session_id,)).fetchone()
            if not srow or srow["revoked_at_utc"] is not None or srow["expires_at_utc"] <= now_utc:
                raise ApiError("ERR_SESSION_EXPIRED")

            char_row = conn.execute(
                "SELECT * FROM characters WHERE character_id = ? AND deleted_at_utc IS NULL",
                (character_id,),
            ).fetchone()
            if not char_row:
                raise ApiError("ERR_CHAR_NOT_FOUND")

            lease = conn.execute("SELECT * FROM character_leases WHERE character_id = ?", (character_id,)).fetchone()
            if lease and lease["released_at_utc"] is None and lease["expires_at_utc"] > now_utc:
                raise ApiError("ERR_CHARACTER_ALREADY_ACTIVE", audit_severity="WARN")

            # Consume single-use jti and atomically acquire/advance lease_epoch.
            conn.execute(
                "UPDATE join_tickets SET consumed_at_utc = ?, consumed_by_server_id = ? WHERE jti = ?",
                (now_utc, server_id, jti),
            )
            if lease is None:
                new_epoch = 1
                conn.execute(
                    """
                    INSERT INTO character_leases(
                        character_id, account_id, session_id, server_id,
                        lease_id, lease_epoch, acquired_at_utc, heartbeat_at_utc,
                        expires_at_utc, released_at_utc, release_reason
                    ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, NULL, NULL)
                    """,
                    (character_id, account_id, session_id, server_id, lease_id, new_epoch, now_utc, now_utc, exp_utc),
                )
            else:
                new_epoch = int(lease["lease_epoch"]) + 1
                conn.execute(
                    """
                    UPDATE character_leases
                    SET account_id = ?, session_id = ?, server_id = ?, lease_id = ?,
                        lease_epoch = ?, acquired_at_utc = ?, heartbeat_at_utc = ?,
                        expires_at_utc = ?, released_at_utc = NULL, release_reason = NULL
                    WHERE character_id = ?
                    """,
                    (account_id, session_id, server_id, lease_id, new_epoch, now_utc, now_utc, exp_utc, character_id),
                )
            snapshot = self._build_character_snapshot(conn, char_row, now_utc)

        return {
            "lease": {
                "lease_id": lease_id,
                "lease_epoch": new_epoch,
                "server_id": server_id,
                "expires_at_utc": exp_utc,
            },
            "character": snapshot,
        }

    def _require_active_lease(
        self,
        conn: sqlite3.Connection,
        *,
        character_id: str,
        server_id: str,
        lease_id: str,
        lease_epoch: int,
        now_utc: str,
    ) -> sqlite3.Row:
        lease = conn.execute("SELECT * FROM character_leases WHERE character_id = ?", (character_id,)).fetchone()
        if not lease:
            raise ApiError("ERR_LEASE_FENCED", audit_severity="SECURITY")
        if (
            lease["released_at_utc"] is not None
            or lease["server_id"] != server_id
            or lease["lease_id"] != lease_id
            or int(lease["lease_epoch"]) != int(lease_epoch)
        ):
            raise ApiError("ERR_LEASE_FENCED", audit_severity="SECURITY")
        if lease["expires_at_utc"] <= now_utc:
            raise ApiError("ERR_LEASE_EXPIRED", audit_severity="WARN")
        return lease

    def heartbeat_lease(
        self,
        *,
        server_id: str,
        character_id: str,
        lease_id: str,
        lease_epoch: int,
        lease_ttl_seconds: Optional[int] = None,
    ) -> dict[str, Any]:
        ttl = int(lease_ttl_seconds or self.default_lease_ttl_seconds)
        if ttl < 5 or ttl > 300:
            raise ApiError("ERR_VALIDATION", "lease_ttl_seconds phải trong [5, 300].")
        now_ep = self._now_epoch()
        now_utc = format_utc(now_ep)
        exp_utc = format_utc(now_ep + ttl)
        with self._write_tx() as conn:
            self._require_active_lease(
                conn,
                character_id=character_id,
                server_id=server_id,
                lease_id=lease_id,
                lease_epoch=lease_epoch,
                now_utc=now_utc,
            )
            conn.execute(
                "UPDATE character_leases SET heartbeat_at_utc = ?, expires_at_utc = ? WHERE character_id = ?",
                (now_utc, exp_utc, character_id),
            )
        return {"lease_id": lease_id, "lease_epoch": int(lease_epoch), "expires_at_utc": exp_utc}

    def release_character(
        self,
        *,
        server_id: str,
        character_id: str,
        lease_id: str,
        lease_epoch: int,
        reason: str = "logout",
        respawn_update: Optional[dict[str, Any]] = None,
    ) -> dict[str, Any]:
        now_utc = self._now_utc()
        with self._write_tx() as conn:
            lease = conn.execute("SELECT * FROM character_leases WHERE character_id = ?", (character_id,)).fetchone()
            if (
                not lease
                or lease["server_id"] != server_id
                or lease["lease_id"] != lease_id
                or int(lease["lease_epoch"]) != int(lease_epoch)
            ):
                raise ApiError("ERR_LEASE_FENCED", audit_severity="SECURITY")

            if respawn_update is not None:
                anchor_id = respawn_update.get("respawn_anchor_id")
                anchor = self.catalog.validate_respawn_anchor(anchor_id)
                rmap = str(respawn_update.get("respawn_map") or anchor["map"])
                pos = respawn_update.get("last_safe_pos_cm", anchor["fallback_pos_cm"])
                conn.execute(
                    """
                    UPDATE characters
                    SET respawn_map = ?, respawn_anchor_id = ?, last_safe_pos_cm_json = ?,
                        state_version = state_version + 1, updated_at_utc = ?
                    WHERE character_id = ?
                    """,
                    (rmap, anchor_id, canonical_json(pos) if pos is not None else None, now_utc, character_id),
                )

            if lease["released_at_utc"] is None:
                conn.execute(
                    "UPDATE character_leases SET released_at_utc = ?, release_reason = ? WHERE character_id = ?",
                    (now_utc, str(reason)[:120], character_id),
                )
        return {"released": True, "character_id": character_id, "lease_epoch": int(lease_epoch)}

    def list_active_sessions(self) -> list[dict[str, Any]]:
        now_utc = self._now_utc()
        with self._read_conn() as conn:
            rows = conn.execute(
                """
                SELECT l.*, c.name AS character_name, a.username
                FROM character_leases l
                JOIN characters c ON c.character_id = l.character_id
                JOIN accounts a ON a.account_id = l.account_id
                WHERE l.released_at_utc IS NULL AND l.expires_at_utc > ?
                ORDER BY l.acquired_at_utc DESC
                """,
                (now_utc,),
            ).fetchall()
        return [
            {
                "character_id": r["character_id"],
                "character_name": r["character_name"],
                "account_id": r["account_id"],
                "username": r["username"],
                "server_id": r["server_id"],
                "lease_id": r["lease_id"],
                "lease_epoch": int(r["lease_epoch"]),
                "acquired_at_utc": r["acquired_at_utc"],
                "heartbeat_at_utc": r["heartbeat_at_utc"],
                "expires_at_utc": r["expires_at_utc"],
            }
            for r in rows
        ]

    def force_release_lease(self, character_id: str, *, reason: str = "admin_force_release", request_id: str = "") -> dict[str, Any]:
        now_utc = self._now_utc()
        with self._write_tx() as conn:
            lease = conn.execute("SELECT * FROM character_leases WHERE character_id = ?", (character_id,)).fetchone()
            if not lease:
                raise ApiError("ERR_CHAR_NOT_FOUND", "Không có lease cho nhân vật này.")
            conn.execute(
                "UPDATE character_leases SET released_at_utc = ?, release_reason = ? WHERE character_id = ?",
                (now_utc, str(reason)[:120], character_id),
            )
            epoch = int(lease["lease_epoch"])
        self.record_audit_error(
            severity="WARN",
            error_code="ADMIN_FORCE_RELEASE",
            request_id=request_id or f"req_{uuid.uuid4().hex[:12]}",
            endpoint=f"/admin/v1/sessions/{character_id}/force-release",
            summary=f"Admin force-released lease epoch={epoch}: {reason}",
            character_id=character_id,
            detail={"lease_epoch": epoch, "reason": reason},
        )
        return {"released": True, "character_id": character_id, "lease_epoch": epoch}

    # ------------------------------------------------------------------
    # Atomic Transaction & Idempotency Engine (U07.05, CONTRACTS.md §4.2)
    # ------------------------------------------------------------------

    def commit_transaction(
        self,
        *,
        server_id: str,
        idempotency_key: Any,
        character_id: Any,
        lease_id: Any,
        lease_epoch: Any,
        tx_type: Any,
        reason: Any,
        operations: Any,
        fault_inject_hook: Optional[Callable[[str], None]] = None,
    ) -> dict[str, Any]:
        if not isinstance(idempotency_key, str) or len(idempotency_key) < 8 or len(idempotency_key) > 160:
            raise ApiError("ERR_VALIDATION", "idempotency_key phải dài 8..160 ký tự.")
        if not isinstance(character_id, str) or not character_id:
            raise ApiError("ERR_VALIDATION", "character_id bắt buộc.")
        if not isinstance(lease_id, str) or not lease_id:
            raise ApiError("ERR_VALIDATION", "lease_id bắt buộc.")
        if isinstance(lease_epoch, bool) or not isinstance(lease_epoch, int) or lease_epoch < 1:
            raise ApiError("ERR_VALIDATION", "lease_epoch phải >= 1.")
        if tx_type not in VALID_TX_TYPES:
            raise ApiError("ERR_VALIDATION", f"tx_type không hợp lệ: {tx_type}")
        if not isinstance(reason, str) or not reason.strip():
            raise ApiError("ERR_VALIDATION", "reason bắt buộc.")
        if not isinstance(operations, list) or len(operations) == 0 or len(operations) > 64:
            raise ApiError("ERR_VALIDATION", "operations phải là mảng từ 1 đến 64 thao tác.")

        # Canonical request hash intentionally excludes lease_id/lease_epoch so post-restart replays match cleanly.
        request_hash = sha256_hex(
            canonical_json({
                "character_id": character_id,
                "tx_type": tx_type,
                "reason": reason.strip(),
                "operations": operations,
            })
        )
        now_utc = self._now_utc()

        with self._write_tx() as conn:
            # Step 4: Verify Active Lease & Fencing Token FIRST.
            lease = self._require_active_lease(
                conn,
                character_id=character_id,
                server_id=server_id,
                lease_id=lease_id,
                lease_epoch=lease_epoch,
                now_utc=now_utc,
            )
            account_id = str(lease["account_id"])

            # Step 5: Idempotency check (same key + same hash -> replay; different hash -> 409 conflict).
            existing = conn.execute(
                "SELECT * FROM asset_transactions WHERE idempotency_key = ?",
                (idempotency_key,),
            ).fetchone()
            if existing is not None:
                if existing["request_hash"] != request_hash or existing["character_id"] != character_id:
                    raise ApiError(
                        "ERR_IDEMPOTENCY_CONFLICT",
                        audit_severity="SECURITY",
                        audit_detail={"idempotency_key": idempotency_key},
                    )
                cached = json.loads(existing["response_json"])
                cached["idempotent_replay"] = True
                return cached

            char_row = conn.execute(
                "SELECT * FROM characters WHERE character_id = ? AND deleted_at_utc IS NULL",
                (character_id,),
            ).fetchone()
            if not char_row:
                raise ApiError("ERR_CHAR_NOT_FOUND")

            # Step 6: Execute all operations atomically inside this single BEGIN IMMEDIATE transaction.
            tx_id = str(uuid.uuid4())
            ledger_entries: list[tuple[str, str, Any, Any, Any]] = []
            op_results: list[dict[str, Any]] = []

            for raw_op in operations:
                if not isinstance(raw_op, dict) or not isinstance(raw_op.get("op"), str):
                    raise ApiError("ERR_VALIDATION", "Mỗi phần tử trong operations phải có trường 'op'.")
                op_name = raw_op["op"]
                res = self._apply_operation(
                    conn,
                    character_id=character_id,
                    tx_type=tx_type,
                    op_name=op_name,
                    op=raw_op,
                    now_utc=now_utc,
                    ledger_entries=ledger_entries,
                )
                op_results.append(res)

            # Optional test-only fault injection BEFORE COMMIT (verifies atomic rollback).
            if fault_inject_hook is not None:
                fault_inject_hook("before_commit")

            # Step 7: Advance character state_version.
            conn.execute(
                "UPDATE characters SET state_version = state_version + 1, updated_at_utc = ? WHERE character_id = ?",
                (now_utc, character_id),
            )
            updated_char = conn.execute("SELECT * FROM characters WHERE character_id = ?", (character_id,)).fetchone()
            wallets = {
                r["currency_code"]: int(r["balance"])
                for r in conn.execute("SELECT currency_code, balance FROM character_wallets WHERE character_id = ?", (character_id,))
            }

            response_data = {
                "tx_id": tx_id,
                "idempotency_key": idempotency_key,
                "idempotent_replay": False,
                "character_id": character_id,
                "state_version": int(updated_char["state_version"]),
                "build_revision": int(updated_char["build_revision"]),
                "level": int(updated_char["level"]),
                "xp": int(updated_char["xp"]),
                "skill_points_unspent": int(updated_char["skill_points_unspent"]),
                "skill_ranks": json.loads(updated_char["skill_ranks_json"]),
                "respawn_map": updated_char["respawn_map"],
                "respawn_anchor_id": updated_char["respawn_anchor_id"],
                "last_safe_pos_cm": json.loads(updated_char["last_safe_pos_cm_json"]) if updated_char["last_safe_pos_cm_json"] else None,
                "wallets": wallets,
                "items": self._fetch_character_items(conn, character_id),
                "quests": self._fetch_character_quests(conn, character_id),
                "results": op_results,
            }

            # Step 8: Persist transaction receipt + immutable audit ledger in the same transaction.
            conn.execute(
                """
                INSERT INTO asset_transactions(
                    idempotency_key, tx_id, character_id, account_id, server_id,
                    lease_id, lease_epoch, tx_type, request_hash, status, response_json, created_at_utc
                ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 'committed', ?, ?)
                """,
                (
                    idempotency_key,
                    tx_id,
                    character_id,
                    account_id,
                    server_id,
                    lease_id,
                    int(lease_epoch),
                    tx_type,
                    request_hash,
                    canonical_json(response_data),
                    now_utc,
                ),
            )
            for asset_kind, asset_ref, delta, before, after in ledger_entries:
                conn.execute(
                    """
                    INSERT INTO asset_ledger_entries(
                        tx_id, idempotency_key, character_id, account_id, asset_kind,
                        asset_ref, delta_json, before_json, after_json, reason, created_at_utc
                    ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                    """,
                    (
                        tx_id,
                        idempotency_key,
                        character_id,
                        account_id,
                        asset_kind,
                        asset_ref,
                        canonical_json(delta),
                        canonical_json(before),
                        canonical_json(after),
                        reason.strip()[:200],
                        now_utc,
                    ),
                )

        # Optional test-only fault injection AFTER COMMIT (simulates crash before caller gets 200 OK).
        if fault_inject_hook is not None:
            fault_inject_hook("after_commit")

        return response_data

    def _apply_operation(
        self,
        conn: sqlite3.Connection,
        *,
        character_id: str,
        tx_type: str,
        op_name: str,
        op: dict[str, Any],
        now_utc: str,
        ledger_entries: list[tuple[str, str, Any, Any, Any]],
    ) -> dict[str, Any]:
        if op_name == "grant_currency":
            code = self.catalog.validate_currency(op.get("currency_code"))
            amount = op.get("amount")
            if isinstance(amount, bool) or not isinstance(amount, int) or amount <= 0:
                raise ApiError("ERR_VALIDATION", "grant_currency.amount phải là số nguyên > 0.")
            row = conn.execute(
                "SELECT balance FROM character_wallets WHERE character_id = ? AND currency_code = ?",
                (character_id, code),
            ).fetchone()
            before_bal = int(row["balance"]) if row else 0
            after_bal = before_bal + amount
            conn.execute(
                """
                INSERT INTO character_wallets(character_id, currency_code, balance, updated_at_utc)
                VALUES (?, ?, ?, ?)
                ON CONFLICT(character_id, currency_code) DO UPDATE SET balance = excluded.balance, updated_at_utc = excluded.updated_at_utc
                """,
                (character_id, code, after_bal, now_utc),
            )
            ledger_entries.append(("currency", code, {"delta": +amount}, {"balance": before_bal}, {"balance": after_bal}))
            return {"op": op_name, "currency_code": code, "balance": after_bal}

        if op_name == "spend_currency":
            code = self.catalog.validate_currency(op.get("currency_code"))
            amount = op.get("amount")
            if isinstance(amount, bool) or not isinstance(amount, int) or amount <= 0:
                raise ApiError("ERR_VALIDATION", "spend_currency.amount phải là số nguyên > 0.")
            row = conn.execute(
                "SELECT balance FROM character_wallets WHERE character_id = ? AND currency_code = ?",
                (character_id, code),
            ).fetchone()
            before_bal = int(row["balance"]) if row else 0
            if before_bal < amount:
                raise ApiError("ERR_INSUFFICIENT_FUNDS", f"Không đủ {code} (có {before_bal}, cần {amount}).")
            after_bal = before_bal - amount
            conn.execute(
                "UPDATE character_wallets SET balance = ?, updated_at_utc = ? WHERE character_id = ? AND currency_code = ?",
                (after_bal, now_utc, character_id, code),
            )
            ledger_entries.append(("currency", code, {"delta": -amount}, {"balance": before_bal}, {"balance": after_bal}))
            return {"op": op_name, "currency_code": code, "balance": after_bal}

        if op_name == "grant_item":
            item_def_id = op.get("item_def_id")
            item_def = self.catalog.get_item_def(item_def_id)
            qty = op.get("quantity")
            if isinstance(qty, bool) or not isinstance(qty, int) or qty <= 0 or qty > 99900:
                raise ApiError("ERR_VALIDATION", "grant_item.quantity không hợp lệ.")
            allow_overflow = bool(op.get("allow_overflow", tx_type == "reward_grant"))
            bound = 1 if (op.get("bound") or item_def["category"] == "quest_item") else 0
            meta = op.get("instance_meta") if isinstance(op.get("instance_meta"), dict) else {}
            meta_json = canonical_json(meta)
            max_stack = int(item_def["max_stack"])
            category = str(item_def["category"])

            created_or_updated: list[dict[str, Any]] = []
            remaining = qty

            if category == "quest_item":
                # Quest items never consume normal bag slots (Description.md §11).
                existing_stacks = conn.execute(
                    """
                    SELECT * FROM character_items
                    WHERE character_id = ? AND container = 'quest_bag' AND item_def_id = ? AND quantity < ?
                    ORDER BY created_at_utc ASC
                    """,
                    (character_id, item_def_id, max_stack),
                ).fetchall()
                for st in existing_stacks:
                    if remaining <= 0:
                        break
                    space = max_stack - int(st["quantity"])
                    add = min(space, remaining)
                    new_q = int(st["quantity"]) + add
                    conn.execute(
                        "UPDATE character_items SET quantity = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                        (new_q, now_utc, st["item_instance_id"]),
                    )
                    ledger_entries.append((
                        "item", st["item_instance_id"],
                        {"action": "stack_add", "item_def_id": item_def_id, "delta_quantity": +add},
                        {"container": "quest_bag", "quantity": int(st["quantity"])},
                        {"container": "quest_bag", "quantity": new_q},
                    ))
                    created_or_updated.append({"item_instance_id": st["item_instance_id"], "container": "quest_bag", "slot_index": None, "quantity": new_q})
                    remaining -= add
                while remaining > 0:
                    chunk = min(max_stack, remaining)
                    iid = str(uuid.uuid4())
                    conn.execute(
                        """
                        INSERT INTO character_items(
                            item_instance_id, character_id, item_def_id, container, slot_index,
                            quantity, enhance_level, bound_to_character, instance_meta_json,
                            created_at_utc, updated_at_utc
                        ) VALUES (?, ?, ?, 'quest_bag', NULL, ?, 0, 1, ?, ?, ?)
                        """,
                        (iid, character_id, item_def_id, chunk, meta_json, now_utc, now_utc),
                    )
                    ledger_entries.append((
                        "item", iid,
                        {"action": "grant", "item_def_id": item_def_id, "delta_quantity": +chunk},
                        None,
                        {"item_def_id": item_def_id, "container": "quest_bag", "slot_index": None, "quantity": chunk},
                    ))
                    created_or_updated.append({"item_instance_id": iid, "container": "quest_bag", "slot_index": None, "quantity": chunk})
                    remaining -= chunk
            else:
                if max_stack > 1:
                    existing_stacks = conn.execute(
                        """
                        SELECT * FROM character_items
                        WHERE character_id = ? AND container = 'bag' AND item_def_id = ?
                          AND bound_to_character = ? AND instance_meta_json = ? AND quantity < ?
                        ORDER BY slot_index ASC
                        """,
                        (character_id, item_def_id, bound, meta_json, max_stack),
                    ).fetchall()
                    for st in existing_stacks:
                        if remaining <= 0:
                            break
                        space = max_stack - int(st["quantity"])
                        add = min(space, remaining)
                        new_q = int(st["quantity"]) + add
                        conn.execute(
                            "UPDATE character_items SET quantity = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                            (new_q, now_utc, st["item_instance_id"]),
                        )
                        ledger_entries.append((
                            "item", st["item_instance_id"],
                            {"action": "stack_add", "item_def_id": item_def_id, "delta_quantity": +add},
                            {"container": "bag", "slot_index": st["slot_index"], "quantity": int(st["quantity"])},
                            {"container": "bag", "slot_index": st["slot_index"], "quantity": new_q},
                        ))
                        created_or_updated.append({"item_instance_id": st["item_instance_id"], "container": "bag", "slot_index": st["slot_index"], "quantity": new_q})
                        remaining -= add

                bag_cap = int(self.catalog.containers["bag"]["capacity"])
                used_slots = {
                    int(r["slot_index"])
                    for r in conn.execute(
                        "SELECT slot_index FROM character_items WHERE character_id = ? AND container = 'bag' AND slot_index IS NOT NULL",
                        (character_id,),
                    )
                }
                free_slots = [s for s in range(bag_cap) if s not in used_slots]

                while remaining > 0:
                    chunk = min(max_stack, remaining)
                    if free_slots:
                        slot_idx: Optional[int] = free_slots.pop(0)
                        target_container = "bag"
                    elif allow_overflow:
                        slot_idx = None
                        target_container = "reward_overflow"
                    else:
                        raise ApiError("ERR_INVENTORY_FULL", "Kho nhân vật (80 ô) đã đầy.")

                    iid = str(uuid.uuid4())
                    conn.execute(
                        """
                        INSERT INTO character_items(
                            item_instance_id, character_id, item_def_id, container, slot_index,
                            quantity, enhance_level, bound_to_character, instance_meta_json,
                            created_at_utc, updated_at_utc
                        ) VALUES (?, ?, ?, ?, ?, ?, 0, ?, ?, ?, ?)
                        """,
                        (iid, character_id, item_def_id, target_container, slot_idx, chunk, bound, meta_json, now_utc, now_utc),
                    )
                    ledger_entries.append((
                        "item", iid,
                        {"action": "grant", "item_def_id": item_def_id, "delta_quantity": +chunk, "overflow": target_container == "reward_overflow"},
                        None,
                        {"item_def_id": item_def_id, "container": target_container, "slot_index": slot_idx, "quantity": chunk},
                    ))
                    created_or_updated.append({"item_instance_id": iid, "container": target_container, "slot_index": slot_idx, "quantity": chunk})
                    remaining -= chunk

            return {"op": op_name, "item_def_id": item_def_id, "affected": created_or_updated}

        if op_name == "consume_item":
            iid = op.get("item_instance_id")
            qty = op.get("quantity")
            if not isinstance(iid, str) or not iid:
                raise ApiError("ERR_VALIDATION", "consume_item.item_instance_id bắt buộc.")
            if isinstance(qty, bool) or not isinstance(qty, int) or qty <= 0:
                raise ApiError("ERR_VALIDATION", "consume_item.quantity phải > 0.")
            row = conn.execute(
                "SELECT * FROM character_items WHERE item_instance_id = ? AND character_id = ?",
                (iid, character_id),
            ).fetchone()
            if not row:
                raise ApiError("ERR_ITEM_NOT_FOUND")
            before_q = int(row["quantity"])
            if before_q < qty:
                raise ApiError("ERR_INSUFFICIENT_FUNDS", f"Không đủ số lượng vật phẩm (có {before_q}, cần {qty}).")
            after_q = before_q - qty
            if after_q == 0:
                conn.execute("DELETE FROM character_items WHERE item_instance_id = ?", (iid,))
            else:
                conn.execute(
                    "UPDATE character_items SET quantity = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                    (after_q, now_utc, iid),
                )
            ledger_entries.append((
                "item", iid,
                {"action": "consume", "item_def_id": row["item_def_id"], "delta_quantity": -qty},
                {"container": row["container"], "slot_index": row["slot_index"], "quantity": before_q},
                {"deleted": after_q == 0, "quantity": after_q},
            ))
            return {"op": op_name, "item_instance_id": iid, "remaining_quantity": after_q}

        if op_name == "move_item":
            iid = op.get("item_instance_id")
            target_container = op.get("target_container")
            target_slot = op.get("target_slot_index")
            if not isinstance(iid, str) or target_container not in ("equipped", "bag", "bank"):
                raise ApiError("ERR_VALIDATION", "move_item tham số không hợp lệ.")
            cap = int(self.catalog.containers[target_container]["capacity"])
            if isinstance(target_slot, bool) or not isinstance(target_slot, int) or target_slot < 0 or target_slot >= cap:
                raise ApiError("ERR_VALIDATION", f"target_slot_index ngoài biên [0, {cap - 1}].")
            row = conn.execute(
                "SELECT * FROM character_items WHERE item_instance_id = ? AND character_id = ?",
                (iid, character_id),
            ).fetchone()
            if not row:
                raise ApiError("ERR_ITEM_NOT_FOUND")
            item_def = self.catalog.get_item_def(row["item_def_id"])
            if item_def["category"] == "quest_item":
                raise ApiError("ERR_VALIDATION", "Vật phẩm nhiệm vụ không thể di chuyển sang túi thường/trang bị.")
            new_bound = int(row["bound_to_character"])
            if target_container == "equipped":
                if item_def["category"] != "equipment":
                    raise ApiError("ERR_VALIDATION", "Chỉ trang bị mới có thể lắp vào ô trang bị.")
                expected_slot = item_def.get("equip_slot")
                valid_slot = (target_slot == expected_slot) or (expected_slot in (6, 7) and target_slot in (6, 7))
                if not valid_slot:
                    raise ApiError("ERR_VALIDATION", "Ô trang bị không phù hợp với loại vật phẩm.")
                char_prof = int(conn.execute("SELECT profession FROM characters WHERE character_id = ?", (character_id,)).fetchone()["profession"])
                if char_prof not in item_def.get("allowed_professions", []):
                    raise ApiError("ERR_VALIDATION", "Trang bị không tương thích với nghề hiện tại.")
                if item_def.get("bind_on_equip", False):
                    new_bound = 1
            occupied = conn.execute(
                "SELECT item_instance_id FROM character_items WHERE character_id = ? AND container = ? AND slot_index = ? AND item_instance_id != ?",
                (character_id, target_container, target_slot, iid),
            ).fetchone()
            if occupied:
                raise ApiError("ERR_INVENTORY_FULL", "Ô đích đã có vật phẩm.")
            conn.execute(
                "UPDATE character_items SET container = ?, slot_index = ?, bound_to_character = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                (target_container, target_slot, new_bound, now_utc, iid),
            )
            ledger_entries.append((
                "item", iid,
                {"action": "move", "to_container": target_container, "to_slot": target_slot},
                {"container": row["container"], "slot_index": row["slot_index"], "bound": bool(row["bound_to_character"])},
                {"container": target_container, "slot_index": target_slot, "bound": bool(new_bound)},
            ))
            return {"op": op_name, "item_instance_id": iid, "container": target_container, "slot_index": target_slot, "bound_to_character": bool(new_bound)}

        if op_name == "grant_xp":
            amount = op.get("amount")
            if isinstance(amount, bool) or not isinstance(amount, int) or amount <= 0:
                raise ApiError("ERR_VALIDATION", "grant_xp.amount phải là số nguyên > 0.")
            crow = conn.execute("SELECT level, xp, skill_points_unspent FROM characters WHERE character_id = ?", (character_id,)).fetchone()
            b_lvl, b_xp, b_pts = int(crow["level"]), int(crow["xp"]), int(crow["skill_points_unspent"])
            a_lvl, a_xp, a_pts = self.catalog.apply_xp_gain(b_lvl, b_xp, b_pts, amount)
            conn.execute(
                "UPDATE characters SET level = ?, xp = ?, skill_points_unspent = ? WHERE character_id = ?",
                (a_lvl, a_xp, a_pts, character_id),
            )
            ledger_entries.append(("xp", "xp", {"delta": +amount}, {"level": b_lvl, "xp": b_xp}, {"level": a_lvl, "xp": a_xp}))
            if a_lvl != b_lvl:
                ledger_entries.append(("level", "level", {"delta": a_lvl - b_lvl}, {"level": b_lvl}, {"level": a_lvl}))
                ledger_entries.append(("skill_points", "unspent", {"delta": a_pts - b_pts}, {"unspent": b_pts}, {"unspent": a_pts}))
            return {"op": op_name, "level": a_lvl, "xp": a_xp, "skill_points_unspent": a_pts}

        if op_name == "update_build":
            prof_id, spec_id, slots = self.catalog.validate_loadout(
                op.get("profession"),
                op.get("spec_tag"),
                op.get("slot_codes"),
            )
            crow = conn.execute(
                "SELECT profession, spec_tag, slot_codes_json, build_revision, level, skill_points_unspent, skill_ranks_json FROM characters WHERE character_id = ?",
                (character_id,),
            ).fetchone()
            cur_rev = int(crow["build_revision"])
            exp_rev = op.get("expected_build_revision")
            if exp_rev is not None and int(exp_rev) != cur_rev:
                raise ApiError("ERR_VALIDATION", f"build_revision không khớp (expected {exp_rev}, actual {cur_rev}).", status=409)

            new_rev = cur_rev + 1
            before_build = {
                "profession": int(crow["profession"]),
                "spec_tag": int(crow["spec_tag"]),
                "slot_codes": json.loads(crow["slot_codes_json"]),
                "build_revision": cur_rev,
            }
            new_pts = int(crow["skill_points_unspent"])
            new_ranks = crow["skill_ranks_json"]
            # Description.md §3: Changing profession keeps level and refunds skill points for reallocation.
            if int(crow["profession"]) != prof_id:
                new_pts = max(0, int(crow["level"]) - 1)
                new_ranks = "{}"

            conn.execute(
                """
                UPDATE characters
                SET profession = ?, spec_tag = ?, slot_codes_json = ?, build_revision = ?,
                    skill_points_unspent = ?, skill_ranks_json = ?
                WHERE character_id = ?
                """,
                (prof_id, spec_id, canonical_json(slots), new_rev, new_pts, new_ranks, character_id),
            )
            after_build = {
                "profession": prof_id,
                "spec_tag": spec_id,
                "slot_codes": slots,
                "build_revision": new_rev,
            }
            ledger_entries.append(("build", "loadout", {"profession_changed": int(crow["profession"]) != prof_id}, before_build, after_build))
            return {"op": op_name, **after_build}

        if op_name == "update_quest":
            qid = self.catalog.validate_quest_id(op.get("quest_def_id"))
            status = op.get("status")
            if status not in ("active", "completed", "rewarded"):
                raise ApiError("ERR_VALIDATION", "Trạng thái nhiệm vụ không hợp lệ.")
            progress = op.get("progress") if isinstance(op.get("progress"), dict) else {}
            qrow = conn.execute(
                "SELECT * FROM character_quests WHERE character_id = ? AND quest_def_id = ?",
                (character_id, qid),
            ).fetchone()
            qdef = self.catalog.quest_definitions.get(qid, {})
            if qrow is None:
                prereq = qdef.get("prereq_quest_id")
                if prereq:
                    prow = conn.execute(
                        "SELECT status FROM character_quests WHERE character_id = ? AND quest_def_id = ?",
                        (character_id, prereq),
                    ).fetchone()
                    if not prow or prow["status"] != "rewarded":
                        raise ApiError("ERR_QUEST_PREREQ", f"Cần hoàn thành và trả nhiệm vụ trước ({prereq}).")
            if qrow and qrow["status"] == "rewarded" and status != "rewarded" and not qdef.get("repeatable", False):
                raise ApiError("ERR_VALIDATION", "Không thể hoàn ngược nhiệm vụ đã nhận thưởng.")
            before_q = None if not qrow else {"status": qrow["status"], "progress": json.loads(qrow["progress_json"])}
            accepted_at = qrow["accepted_at_utc"] if qrow else now_utc
            completed_at = qrow["completed_at_utc"] if qrow and qrow["completed_at_utc"] else (now_utc if status in ("completed", "rewarded") else None)
            conn.execute(
                """
                INSERT INTO character_quests(
                    character_id, quest_def_id, status, progress_json,
                    accepted_at_utc, completed_at_utc, updated_at_utc
                ) VALUES (?, ?, ?, ?, ?, ?, ?)
                ON CONFLICT(character_id, quest_def_id) DO UPDATE SET
                    status = excluded.status,
                    progress_json = excluded.progress_json,
                    completed_at_utc = COALESCE(character_quests.completed_at_utc, excluded.completed_at_utc),
                    updated_at_utc = excluded.updated_at_utc
                """,
                (character_id, qid, status, canonical_json(progress), accepted_at, completed_at, now_utc),
            )
            after_q = {"status": status, "progress": progress}
            ledger_entries.append(("quest", qid, {"status": status}, before_q, after_q))
            return {"op": op_name, "quest_def_id": qid, **after_q}

        if op_name == "update_respawn":
            anchor_id = op.get("respawn_anchor_id")
            anchor = self.catalog.validate_respawn_anchor(anchor_id)
            rmap = str(op.get("respawn_map") or anchor["map"])
            pos = op.get("last_safe_pos_cm", anchor["fallback_pos_cm"])
            crow = conn.execute(
                "SELECT respawn_map, respawn_anchor_id, last_safe_pos_cm_json FROM characters WHERE character_id = ?",
                (character_id,),
            ).fetchone()
            before_r = {
                "respawn_map": crow["respawn_map"],
                "respawn_anchor_id": crow["respawn_anchor_id"],
                "last_safe_pos_cm": json.loads(crow["last_safe_pos_cm_json"]) if crow["last_safe_pos_cm_json"] else None,
            }
            conn.execute(
                "UPDATE characters SET respawn_map = ?, respawn_anchor_id = ?, last_safe_pos_cm_json = ? WHERE character_id = ?",
                (rmap, anchor_id, canonical_json(pos) if pos is not None else None, character_id),
            )
            after_r = {"respawn_map": rmap, "respawn_anchor_id": anchor_id, "last_safe_pos_cm": pos}
            ledger_entries.append(("respawn", "checkpoint", {"anchor": anchor_id}, before_r, after_r))
            return {"op": op_name, **after_r}

        if op_name == "upgrade_skill":
            skill_code = op.get("skill_code")
            delta_rank = op.get("delta_rank", 1)
            if isinstance(skill_code, bool) or not isinstance(skill_code, int):
                raise ApiError("ERR_VALIDATION", "upgrade_skill.skill_code phải là số nguyên.")
            if isinstance(delta_rank, bool) or not isinstance(delta_rank, int) or delta_rank < 1:
                raise ApiError("ERR_VALIDATION", "upgrade_skill.delta_rank phải >= 1.")
            crow = conn.execute(
                "SELECT profession, skill_points_unspent, skill_ranks_json FROM characters WHERE character_id = ?",
                (character_id,),
            ).fetchone()
            char_prof = int(crow["profession"])
            if skill_code not in self.catalog.upgradeable_skill_pool(char_prof):
                raise ApiError("ERR_VALIDATION", f"Kỹ năng {skill_code} không thể nâng bậc cho nghề hiện tại.")
            rules = self.catalog.skill_upgrade_rules
            default_rank = int(rules.get("default_rank", 1))
            max_rank = int(rules.get("max_rank", 3))
            cost_per_rank = int(rules.get("point_cost_per_rank", 1))
            ranks: dict[str, int] = json.loads(crow["skill_ranks_json"])
            cur_rank = int(ranks.get(str(skill_code), default_rank))
            new_rank = cur_rank + delta_rank
            if new_rank > max_rank:
                raise ApiError("ERR_SKILL_MAX_RANK", f"Kỹ năng {skill_code} đã đạt bậc tối đa ({max_rank}/{max_rank}).")
            cost = delta_rank * cost_per_rank
            before_sp = int(crow["skill_points_unspent"])
            if before_sp < cost:
                raise ApiError("ERR_INSUFFICIENT_SKILL_POINTS", f"Không đủ điểm kỹ năng (có {before_sp}, cần {cost}).")
            after_sp = before_sp - cost
            ranks[str(skill_code)] = new_rank
            conn.execute(
                "UPDATE characters SET skill_points_unspent = ?, skill_ranks_json = ? WHERE character_id = ?",
                (after_sp, canonical_json(ranks), character_id),
            )
            ledger_entries.append((
                "skill_points",
                str(skill_code),
                {"delta": -cost, "skill_code": skill_code},
                {"unspent": before_sp},
                {"unspent": after_sp},
            ))
            ledger_entries.append((
                "build",
                f"skill_rank:{skill_code}",
                {"skill_code": skill_code, "delta_rank": +delta_rank},
                {"rank": cur_rank},
                {"rank": new_rank},
            ))
            return {"op": op_name, "skill_code": skill_code, "rank": new_rank, "skill_points_unspent": after_sp}

        if op_name == "respec_skills":
            crow = conn.execute(
                "SELECT level, skill_points_unspent, skill_ranks_json FROM characters WHERE character_id = ?",
                (character_id,),
            ).fetchone()
            before_sp = int(crow["skill_points_unspent"])
            before_ranks = json.loads(crow["skill_ranks_json"])
            refunded_sp = max(0, int(crow["level"]) - 1)
            conn.execute(
                "UPDATE characters SET skill_points_unspent = ?, skill_ranks_json = '{}' WHERE character_id = ?",
                (refunded_sp, character_id),
            )
            ledger_entries.append((
                "skill_points",
                "respec",
                {"delta": refunded_sp - before_sp},
                {"unspent": before_sp, "skill_ranks": before_ranks},
                {"unspent": refunded_sp, "skill_ranks": {}},
            ))
            return {"op": op_name, "skill_points_unspent": refunded_sp, "skill_ranks": {}}

        if op_name == "equip_item":
            iid = op.get("item_instance_id")
            if not isinstance(iid, str) or not iid:
                raise ApiError("ERR_VALIDATION", "equip_item.item_instance_id bắt buộc.")
            row = conn.execute(
                "SELECT * FROM character_items WHERE item_instance_id = ? AND character_id = ?",
                (iid, character_id),
            ).fetchone()
            if not row:
                raise ApiError("ERR_ITEM_NOT_FOUND")
            src_container = str(row["container"])
            src_slot = row["slot_index"]
            if src_container not in ("bag", "equipped"):
                raise ApiError("ERR_VALIDATION", "Chỉ có thể trang bị vật phẩm đang nằm trong túi đồ.")
            item_def = self.catalog.get_item_def(row["item_def_id"])
            if item_def["category"] != "equipment":
                raise ApiError("ERR_VALIDATION", "Chỉ trang bị mới có thể lắp vào ô trang bị.")
            char_prof = int(conn.execute("SELECT profession FROM characters WHERE character_id = ?", (character_id,)).fetchone()["profession"])
            if char_prof not in item_def.get("allowed_professions", []):
                raise ApiError("ERR_WRONG_PROFESSION", "Trang bị không tương thích với nghề hiện tại.")

            expected_slot = item_def.get("equip_slot")
            req_slot = op.get("target_slot_index")
            if req_slot is None:
                if expected_slot in (6, 7):
                    occ6 = conn.execute(
                        "SELECT 1 FROM character_items WHERE character_id = ? AND container = 'equipped' AND slot_index = 6 AND item_instance_id != ?",
                        (character_id, iid),
                    ).fetchone()
                    occ7 = conn.execute(
                        "SELECT 1 FROM character_items WHERE character_id = ? AND container = 'equipped' AND slot_index = 7 AND item_instance_id != ?",
                        (character_id, iid),
                    ).fetchone()
                    target_slot = 6 if not occ6 else (7 if not occ7 else 6)
                else:
                    target_slot = int(expected_slot)
            else:
                if isinstance(req_slot, bool) or not isinstance(req_slot, int):
                    raise ApiError("ERR_VALIDATION", "target_slot_index không hợp lệ.")
                valid_slot = (req_slot == expected_slot) or (expected_slot in (6, 7) and req_slot in (6, 7))
                if not valid_slot:
                    raise ApiError("ERR_VALIDATION", "Ô trang bị không phù hợp với loại vật phẩm.")
                target_slot = req_slot

            new_bound = 1 if (int(row["bound_to_character"]) == 1 or item_def.get("bind_on_equip", False)) else 0
            occupied = conn.execute(
                "SELECT * FROM character_items WHERE character_id = ? AND container = 'equipped' AND slot_index = ? AND item_instance_id != ?",
                (character_id, target_slot, iid),
            ).fetchone()
            if occupied is not None:
                occ_id = str(occupied["item_instance_id"])
                conn.execute(
                    "UPDATE character_items SET slot_index = NULL, updated_at_utc = ? WHERE item_instance_id = ?",
                    (now_utc, occ_id),
                )
                conn.execute(
                    "UPDATE character_items SET container = 'equipped', slot_index = ?, bound_to_character = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                    (target_slot, new_bound, now_utc, iid),
                )
                conn.execute(
                    "UPDATE character_items SET container = ?, slot_index = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                    (src_container, src_slot, now_utc, occ_id),
                )
                ledger_entries.append((
                    "item",
                    occ_id,
                    {"action": "unequip_swap", "to_container": src_container, "to_slot": src_slot},
                    {"container": "equipped", "slot_index": target_slot},
                    {"container": src_container, "slot_index": src_slot},
                ))
            else:
                conn.execute(
                    "UPDATE character_items SET container = 'equipped', slot_index = ?, bound_to_character = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                    (target_slot, new_bound, now_utc, iid),
                )
            ledger_entries.append((
                "item",
                iid,
                {"action": "equip", "to_container": "equipped", "to_slot": target_slot},
                {"container": src_container, "slot_index": src_slot, "bound": bool(row["bound_to_character"])},
                {"container": "equipped", "slot_index": target_slot, "bound": bool(new_bound)},
            ))
            return {
                "op": op_name,
                "item_instance_id": iid,
                "container": "equipped",
                "slot_index": target_slot,
                "bound_to_character": bool(new_bound),
                "swapped_item_instance_id": str(occupied["item_instance_id"]) if occupied is not None else None,
            }

        if op_name == "claim_overflow_item":
            iid = op.get("item_instance_id")
            if not isinstance(iid, str) or not iid:
                raise ApiError("ERR_VALIDATION", "claim_overflow_item.item_instance_id bắt buộc.")
            row = conn.execute(
                "SELECT * FROM character_items WHERE item_instance_id = ? AND character_id = ?",
                (iid, character_id),
            ).fetchone()
            if not row:
                raise ApiError("ERR_ITEM_NOT_FOUND")
            if row["container"] != "reward_overflow":
                raise ApiError("ERR_VALIDATION", "Vật phẩm không nằm trong Kho Nhận Thưởng.")
            item_def_id = str(row["item_def_id"])
            item_def = self.catalog.get_item_def(item_def_id)
            max_stack = int(item_def["max_stack"])
            total_qty = int(row["quantity"])
            bound = int(row["bound_to_character"])
            enhance = int(row["enhance_level"])
            meta_json = str(row["instance_meta_json"])

            remaining = total_qty
            affected: list[dict[str, Any]] = []
            if max_stack > 1 and enhance == 0:
                existing_stacks = conn.execute(
                    """
                    SELECT * FROM character_items
                    WHERE character_id = ? AND container = 'bag' AND item_def_id = ?
                      AND bound_to_character = ? AND enhance_level = 0 AND instance_meta_json = ? AND quantity < ?
                    ORDER BY slot_index ASC
                    """,
                    (character_id, item_def_id, bound, meta_json, max_stack),
                ).fetchall()
                for st in existing_stacks:
                    if remaining <= 0:
                        break
                    space = max_stack - int(st["quantity"])
                    add = min(space, remaining)
                    new_q = int(st["quantity"]) + add
                    conn.execute(
                        "UPDATE character_items SET quantity = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                        (new_q, now_utc, st["item_instance_id"]),
                    )
                    ledger_entries.append((
                        "item",
                        st["item_instance_id"],
                        {"action": "claim_overflow_stack", "from_instance_id": iid, "delta_quantity": +add},
                        {"container": "bag", "slot_index": st["slot_index"], "quantity": int(st["quantity"])},
                        {"container": "bag", "slot_index": st["slot_index"], "quantity": new_q},
                    ))
                    affected.append({"item_instance_id": st["item_instance_id"], "container": "bag", "slot_index": st["slot_index"], "quantity": new_q})
                    remaining -= add

            if remaining == 0:
                conn.execute("DELETE FROM character_items WHERE item_instance_id = ?", (iid,))
                ledger_entries.append((
                    "item",
                    iid,
                    {"action": "claim_overflow_merged", "delta_quantity": -total_qty},
                    {"container": "reward_overflow", "slot_index": None, "quantity": total_qty},
                    {"deleted": True, "quantity": 0},
                ))
            else:
                bag_cap = int(self.catalog.containers["bag"]["capacity"])
                used_slots = {
                    int(r["slot_index"])
                    for r in conn.execute(
                        "SELECT slot_index FROM character_items WHERE character_id = ? AND container = 'bag' AND slot_index IS NOT NULL",
                        (character_id,),
                    )
                }
                free_slots = [s for s in range(bag_cap) if s not in used_slots]
                slots_needed = (remaining + max_stack - 1) // max_stack
                if len(free_slots) < slots_needed:
                    raise ApiError("ERR_INVENTORY_FULL", "Kho nhân vật (80 ô) đã đầy — không thể rút từ Kho Nhận Thưởng.")

                first_chunk = min(max_stack, remaining)
                first_slot = free_slots.pop(0)
                conn.execute(
                    "UPDATE character_items SET container = 'bag', slot_index = ?, quantity = ?, updated_at_utc = ? WHERE item_instance_id = ?",
                    (first_slot, first_chunk, now_utc, iid),
                )
                ledger_entries.append((
                    "item",
                    iid,
                    {"action": "claim_overflow", "to_container": "bag", "to_slot": first_slot},
                    {"container": "reward_overflow", "slot_index": None, "quantity": total_qty},
                    {"container": "bag", "slot_index": first_slot, "quantity": first_chunk},
                ))
                affected.append({"item_instance_id": iid, "container": "bag", "slot_index": first_slot, "quantity": first_chunk})
                remaining -= first_chunk

                while remaining > 0:
                    chunk = min(max_stack, remaining)
                    slot_idx = free_slots.pop(0)
                    new_iid = str(uuid.uuid4())
                    conn.execute(
                        """
                        INSERT INTO character_items(
                            item_instance_id, character_id, item_def_id, container, slot_index,
                            quantity, enhance_level, bound_to_character, instance_meta_json,
                            created_at_utc, updated_at_utc
                        ) VALUES (?, ?, ?, 'bag', ?, ?, ?, ?, ?, ?, ?)
                        """,
                        (new_iid, character_id, item_def_id, slot_idx, chunk, enhance, bound, meta_json, now_utc, now_utc),
                    )
                    ledger_entries.append((
                        "item",
                        new_iid,
                        {"action": "claim_overflow_split", "from_instance_id": iid, "delta_quantity": +chunk},
                        None,
                        {"item_def_id": item_def_id, "container": "bag", "slot_index": slot_idx, "quantity": chunk},
                    ))
                    affected.append({"item_instance_id": new_iid, "container": "bag", "slot_index": slot_idx, "quantity": chunk})
                    remaining -= chunk

            return {"op": op_name, "item_instance_id": iid, "claimed_quantity": total_qty, "affected": affected}

        raise ApiError("ERR_VALIDATION", f"Thao tác không được hỗ trợ: {op_name}")

    # ------------------------------------------------------------------
    # Audit History & Backup (U07.06, U07.07)
    # ------------------------------------------------------------------

    def get_character_history(self, character_id: str, *, limit: int = 100) -> dict[str, Any]:
        capped = max(1, min(int(limit), 500))
        with self._read_conn() as conn:
            crow = conn.execute("SELECT character_id, account_id, name, state_version FROM characters WHERE character_id = ?", (character_id,)).fetchone()
            if not crow:
                raise ApiError("ERR_CHAR_NOT_FOUND")
            tx_rows = conn.execute(
                "SELECT * FROM asset_transactions WHERE character_id = ? ORDER BY created_at_utc DESC LIMIT ?",
                (character_id, capped),
            ).fetchall()
            ledger_rows = conn.execute(
                "SELECT * FROM asset_ledger_entries WHERE character_id = ? ORDER BY ledger_id DESC LIMIT ?",
                (character_id, capped),
            ).fetchall()

        return {
            "character_id": crow["character_id"],
            "account_id": crow["account_id"],
            "name": crow["name"],
            "state_version": int(crow["state_version"]),
            "transactions": [
                {
                    "tx_id": r["tx_id"],
                    "idempotency_key": r["idempotency_key"],
                    "server_id": r["server_id"],
                    "lease_epoch": int(r["lease_epoch"]),
                    "tx_type": r["tx_type"],
                    "status": r["status"],
                    "created_at_utc": r["created_at_utc"],
                }
                for r in tx_rows
            ],
            "ledger": [
                {
                    "ledger_id": int(r["ledger_id"]),
                    "tx_id": r["tx_id"],
                    "idempotency_key": r["idempotency_key"],
                    "asset_kind": r["asset_kind"],
                    "asset_ref": r["asset_ref"],
                    "delta": json.loads(r["delta_json"]),
                    "before": json.loads(r["before_json"]),
                    "after": json.loads(r["after_json"]),
                    "reason": r["reason"],
                    "created_at_utc": r["created_at_utc"],
                }
                for r in ledger_rows
            ],
        }

    def trigger_hot_backup(self, out_dir: pathlib.Path) -> dict[str, Any]:
        return hot_backup(self.db_path, out_dir, now_epoch=self._now_epoch())

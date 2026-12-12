"""Complete U07-A1 automated test suite implementing Docs/U07/TEST-MATRIX.md T_A1_01..T_A1_09."""

from __future__ import annotations

import concurrent.futures
import json
import os
import pathlib
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from typing import Any, Optional

from Backend.U07.db import hot_backup, initialize_and_migrate, open_sqlite_connection, restore_backup, verify_backup
from Backend.U07.errors import ApiError
from Backend.U07.security import verify_join_ticket
from Backend.U07.server import ServerConfig, U07HTTPServer

TEST_SERVER_KEY = "srv_secret_key_u07_test_only_123456"
TEST_ADMIN_KEY = "adm_secret_key_u07_test_only_987654"
TEST_HMAC_SECRET = "hmac_ticket_secret_u07_test_only_abcdef"
TEST_SERVER_ID = "srv_local_01"

_DIRECT_OPENER = urllib.request.build_opener(urllib.request.ProxyHandler({}))


class FakeClock:
    def __init__(self, start: float = 1797100000.0) -> None:
        self._now = float(start)
        self._lock = threading.Lock()

    def __call__(self) -> float:
        with self._lock:
            return self._now

    def advance(self, seconds: float) -> float:
        with self._lock:
            self._now += float(seconds)
            return self._now


class U07BackendTestBase(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp_dir = pathlib.Path(tempfile.mkdtemp(prefix="u07_a1_test_"))
        self.db_path = self.tmp_dir / "u07_test.sqlite"
        self.backup_dir = self.tmp_dir / "backups"
        self.log_file = self.tmp_dir / "server.log"
        self.clock = FakeClock()
        self.config = ServerConfig(
            host="127.0.0.1",
            port=0,
            db_path=self.db_path,
            server_key=TEST_SERVER_KEY,
            admin_key=TEST_ADMIN_KEY,
            ticket_hmac_secret=TEST_HMAC_SECRET,
            backup_dir=self.backup_dir,
            log_file=self.log_file,
        )
        self.server: Optional[U07HTTPServer] = None
        self.server_thread: Optional[threading.Thread] = None
        self.base_url = ""
        self._start_server()

    def _start_server(self) -> None:
        self.server = U07HTTPServer(self.config, clock=self.clock)
        host, port = self.server.server_address[:2]
        self.base_url = f"http://{host}:{port}"
        self.server_thread = threading.Thread(target=self.server.serve_forever, kwargs={"poll_interval": 0.02}, daemon=True)
        self.server_thread.start()

    def _stop_server(self) -> None:
        if self.server is not None:
            self.server.shutdown()
            self.server.server_close()
            self.server = None
        if self.server_thread is not None:
            self.server_thread.join(timeout=5.0)
            self.server_thread = None

    def tearDown(self) -> None:
        self._stop_server()
        shutil.rmtree(self.tmp_dir, ignore_errors=True)

    def req(
        self,
        method: str,
        path: str,
        body: Optional[dict[str, Any]] = None,
        *,
        token: Optional[str] = None,
        server_key: Optional[str] = None,
        server_id: str = TEST_SERVER_ID,
        admin_key: Optional[str] = None,
        extra_headers: Optional[dict[str, str]] = None,
    ) -> tuple[int, dict[str, Any]]:
        url = self.base_url + path
        headers: dict[str, str] = {}
        if token is not None:
            headers["Authorization"] = f"Bearer {token}"
        if server_key is not None:
            headers["X-Server-Key"] = server_key
            headers["X-Server-Instance-Id"] = server_id
        if admin_key is not None:
            headers["X-Admin-Key"] = admin_key
        if extra_headers:
            headers.update(extra_headers)
        data = None
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            headers["Content-Type"] = "application/json; charset=utf-8"
        request = urllib.request.Request(url, data=data, headers=headers, method=method)
        try:
            with _DIRECT_OPENER.open(request, timeout=15) as resp:
                return resp.status, json.loads(resp.read().decode("utf-8"))
        except urllib.error.HTTPError as err:
            return err.code, json.loads(err.read().decode("utf-8"))

    def create_invite(self, max_uses: int = 5, expires_in_hours: Optional[float] = None, note: str = "test") -> dict[str, Any]:
        payload: dict[str, Any] = {"max_uses": max_uses, "note": note}
        if expires_in_hours is not None:
            payload["expires_in_hours"] = expires_in_hours
        st, res = self.req("POST", "/admin/v1/invites", payload, admin_key=TEST_ADMIN_KEY)
        self.assertEqual(st, 201, res)
        return res["data"]

    def register_account(self, invite_code: str, username: str, password: str = "StrongPass!2026") -> dict[str, Any]:
        st, res = self.req(
            "POST",
            "/api/v1/auth/register",
            {"invite_code": invite_code, "username": username, "password": password, "client_version": "0.7.0-test"},
        )
        self.assertEqual(st, 201, res)
        return res["data"]

    def create_char(self, token: str, name: str, profession: int = 0, appearance: Optional[dict[str, int]] = None) -> dict[str, Any]:
        st, res = self.req(
            "POST",
            "/api/v1/characters",
            {"name": name, "profession": profession, "appearance": appearance or {"body_preset": 1, "primary_tint_id": 2, "accent_tint_id": 3, "hair_preset": 1}},
            token=token,
        )
        self.assertEqual(st, 201, res)
        return res["data"]["character"]

    def claim_char(self, token: str, character_id: str) -> tuple[dict[str, Any], dict[str, Any]]:
        st, t_res = self.req("POST", f"/api/v1/characters/{character_id}/join-ticket", {"target_server_id": TEST_SERVER_ID}, token=token)
        self.assertEqual(st, 200, t_res)
        ticket = t_res["data"]["ticket"]
        payload = verify_join_ticket(ticket, TEST_HMAC_SECRET, expected_server_id=TEST_SERVER_ID, now_epoch=self.clock())
        st2, c_res = self.req(
            "POST",
            "/internal/v1/sessions/claim-character",
            {
                "jti": payload["jti"],
                "character_id": payload["cid"],
                "account_id": payload["acc"],
                "session_id": payload["sid"],
                "lease_ttl_seconds": 30,
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st2, 200, c_res)
        return c_res["data"]["lease"], c_res["data"]["character"]


class TestU07BackendA1(U07BackendTestBase):
    def test_T_A1_01_InviteAndRegister(self) -> None:
        st, health = self.req("GET", "/api/v1/health")
        self.assertEqual(st, 200)
        self.assertEqual(health["data"]["schema_version"], 1)

        inv = self.create_invite(max_uses=2)
        raw_pass = "UltraSecretPass#99"
        u1 = self.register_account(inv["invite_code"], "PlayerOne", raw_pass)
        self.assertTrue(u1["session_token"])

        # Case-insensitive duplicate username rejected without consuming invite use.
        st_dup, r_dup = self.req(
            "POST",
            "/api/v1/auth/register",
            {"invite_code": inv["invite_code"], "username": "playerone", "password": "AnotherPass#99"},
        )
        self.assertEqual(st_dup, 409)
        self.assertEqual(r_dup["error"]["code"], "ERR_USERNAME_TAKEN")

        # Second valid account consumes last invite use.
        self.register_account(inv["invite_code"], "PlayerTwo", "SecondPass#99")

        # Third attempt exhausted.
        st_exh, r_exh = self.req(
            "POST",
            "/api/v1/auth/register",
            {"invite_code": inv["invite_code"], "username": "PlayerThree", "password": "ThirdPass#99"},
        )
        self.assertEqual(st_exh, 403)
        self.assertEqual(r_exh["error"]["code"], "ERR_INVITE_EXHAUSTED")

        # Invalid & revoked & expired invites.
        st_bad, r_bad = self.req("POST", "/api/v1/auth/register", {"invite_code": "INV-FAKE-0000", "username": "Ghost1", "password": "Password#123"})
        self.assertEqual(st_bad, 403)
        self.assertEqual(r_bad["error"]["code"], "ERR_INVITE_INVALID")

        inv_rev = self.create_invite(max_uses=3)
        st_rv, _ = self.req("POST", f"/admin/v1/invites/{inv_rev['invite_id']}/revoke", {}, admin_key=TEST_ADMIN_KEY)
        self.assertEqual(st_rv, 200)
        st_after_rv, r_after_rv = self.req("POST", "/api/v1/auth/register", {"invite_code": inv_rev["invite_code"], "username": "RevokedUser", "password": "Password#123"})
        self.assertEqual(st_after_rv, 403)
        self.assertEqual(r_after_rv["error"]["code"], "ERR_INVITE_INVALID")

        inv_exp = self.create_invite(max_uses=2, expires_in_hours=1.0)
        self.clock.advance(3601.0)
        st_xp, r_xp = self.req("POST", "/api/v1/auth/register", {"invite_code": inv_exp["invite_code"], "username": "LateUser", "password": "Password#123"})
        self.assertEqual(st_xp, 403)
        self.assertEqual(r_xp["error"]["code"], "ERR_INVITE_EXPIRED")

        # Verify DB stores scrypt hash and NEVER plaintext password / token / invite code.
        conn = open_sqlite_connection(self.db_path)
        try:
            pw_hash = conn.execute("SELECT password_hash FROM accounts WHERE username = 'PlayerOne'").fetchone()[0]
            self.assertTrue(pw_hash.startswith("scrypt$16384$8$1$"))
            self.assertNotIn(raw_pass, pw_hash)
            all_dump = "\n".join(conn.iterdump())
            self.assertNotIn(raw_pass, all_dump)
            self.assertNotIn(u1["session_token"], all_dump)
            self.assertNotIn(inv["invite_code"], all_dump)
        finally:
            conn.close()

    def test_T_A1_02_AuthSessionAndRBAC(self) -> None:
        inv = self.create_invite(max_uses=1)
        self.register_account(inv["invite_code"], "RbacUser", "RbacPass#123")

        st_bad_pw, r_bad_pw = self.req("POST", "/api/v1/auth/login", {"username": "RbacUser", "password": "WrongPassword"})
        self.assertEqual(st_bad_pw, 401)
        self.assertEqual(r_bad_pw["error"]["code"], "ERR_INVALID_CREDENTIALS")

        st_ok, r_ok = self.req("POST", "/api/v1/auth/login", {"username": "RbacUser", "password": "RbacPass#123"})
        self.assertEqual(st_ok, 200)
        token = r_ok["data"]["session_token"]

        st_me, r_me = self.req("GET", "/api/v1/auth/me", token=token)
        self.assertEqual(st_me, 200)
        self.assertEqual(r_me["data"]["username"], "RbacUser")

        # Client bearer token CANNOT touch /internal/v1/* or /admin/v1/*.
        st_c_int, r_c_int = self.req("POST", "/internal/v1/transactions/commit", {"idempotency_key": "fake_key_1234"}, token=token)
        self.assertEqual(st_c_int, 403)
        self.assertEqual(r_c_int["error"]["code"], "ERR_FORBIDDEN")

        st_c_adm, r_c_adm = self.req("GET", "/admin/v1/invites", token=token)
        self.assertEqual(st_c_adm, 403)
        self.assertEqual(r_c_adm["error"]["code"], "ERR_FORBIDDEN")

        # Cross-key isolation: Server Key cannot access Admin, Admin Key cannot access Internal.
        st_s_adm, _ = self.req("GET", "/admin/v1/invites", admin_key=TEST_SERVER_KEY)
        self.assertEqual(st_s_adm, 403)
        st_a_int, _ = self.req("POST", "/internal/v1/sessions/heartbeat", {}, server_key=TEST_ADMIN_KEY)
        self.assertEqual(st_a_int, 403)

        # Logout revokes session immediately.
        st_lo, _ = self.req("POST", "/api/v1/auth/logout", {}, token=token)
        self.assertEqual(st_lo, 200)
        st_after, r_after = self.req("GET", "/api/v1/auth/me", token=token)
        self.assertEqual(st_after, 401)
        self.assertEqual(r_after["error"]["code"], "ERR_SESSION_EXPIRED")

    def test_T_A1_03_CharacterCreateAndLimits(self) -> None:
        inv = self.create_invite(max_uses=2)
        u1 = self.register_account(inv["invite_code"], "CharOwner1")
        u2 = self.register_account(inv["invite_code"], "CharOwner2")
        tok1, tok2 = u1["session_token"], u2["session_token"]

        kv = self.create_char(tok1, "KiemVuHero", profession=0)
        self.assertEqual(kv["slot_codes"], [4001, 4002, 4003, 4004, 4005, 4006, 4007, 4008])
        self.assertEqual(kv["wallets"]["gold"], 0)
        self.assertEqual(kv["items"][0]["item_def_id"], "WPN_KV_TRAIN_01")
        self.assertEqual(kv["items"][0]["container"], "equipped")
        self.assertEqual(kv["items"][0]["slot_index"], 0)

        cx = self.create_char(tok1, "CoXaSniper", profession=1)
        self.assertEqual(cx["slot_codes"], [5001, 5002, 5003, 5004, 5005, 5006, 5007, 5008])
        self.assertEqual(cx["items"][0]["item_def_id"], "WPN_CX_TRAIN_01")

        # Reject Monster profession (2), bad appearance, duplicate name across accounts.
        st_m, r_m = self.req("POST", "/api/v1/characters", {"name": "BadProf", "profession": 2}, token=tok1)
        self.assertEqual(st_m, 400)
        self.assertEqual(r_m["error"]["code"], "ERR_PROFESSION_INVALID")

        st_app, r_app = self.req("POST", "/api/v1/characters", {"name": "BadApp", "profession": 0, "appearance": {"body_preset": 99}}, token=tok1)
        self.assertEqual(st_app, 400)
        self.assertEqual(r_app["error"]["code"], "ERR_APPEARANCE_INVALID")

        st_app2, _ = self.req("POST", "/api/v1/characters", {"name": "BadApp2", "profession": 0, "appearance": {"bonus_hp": 500}}, token=tok1)
        self.assertEqual(st_app2, 400)

        st_dup, r_dup = self.req("POST", "/api/v1/characters", {"name": "kiemvuhero", "profession": 1}, token=tok2)
        self.assertEqual(st_dup, 409)
        self.assertEqual(r_dup["error"]["code"], "ERR_CHAR_NAME_TAKEN")

        # Max 4 characters per account.
        c3 = self.create_char(tok1, "ThirdChar", profession=0)
        c4 = self.create_char(tok1, "FourthChar", profession=1)
        st_5, r_5 = self.req("POST", "/api/v1/characters", {"name": "FifthChar", "profession": 0}, token=tok1)
        self.assertEqual(st_5, 409)
        self.assertEqual(r_5["error"]["code"], "ERR_CHAR_LIMIT_REACHED")

        # Owner isolation on delete, then soft-delete frees slot & name.
        st_forb, _ = self.req("DELETE", f"/api/v1/characters/{c4['character_id']}", token=tok2)
        self.assertEqual(st_forb, 403)
        st_del, _ = self.req("DELETE", f"/api/v1/characters/{c4['character_id']}", token=tok1)
        self.assertEqual(st_del, 200)
        self.create_char(tok1, "FourthChar", profession=0)
        self.assertEqual(len(self.req("GET", "/api/v1/characters", token=tok1)[1]["data"]["characters"]), 4)
        self.assertIsNotNone(c3)

    def test_T_A1_04_SingleSessionLeaseAndFencing(self) -> None:
        inv = self.create_invite(max_uses=1)
        u1 = self.register_account(inv["invite_code"], "LeaseUser")
        tok = u1["session_token"]
        ch = self.create_char(tok, "SoloHero", profession=0)
        cid = ch["character_id"]

        # Issue two tickets before claiming to test both pre-claim and claim-time enforcement.
        st_t1, t1_res = self.req("POST", f"/api/v1/characters/{cid}/join-ticket", {"target_server_id": TEST_SERVER_ID}, token=tok)
        st_t2, t2_res = self.req("POST", f"/api/v1/characters/{cid}/join-ticket", {"target_server_id": TEST_SERVER_ID}, token=tok)
        self.assertEqual(st_t1, 200)
        self.assertEqual(st_t2, 200)
        p1 = verify_join_ticket(t1_res["data"]["ticket"], TEST_HMAC_SECRET, expected_server_id=TEST_SERVER_ID, now_epoch=self.clock())
        p2 = verify_join_ticket(t2_res["data"]["ticket"], TEST_HMAC_SECRET, expected_server_id=TEST_SERVER_ID, now_epoch=self.clock())

        # Verify HMAC rejects tampered ticket and wrong target server.
        with self.assertRaises(ApiError) as cm_bad:
            verify_join_ticket(t1_res["data"]["ticket"] + "A", TEST_HMAC_SECRET, expected_server_id=TEST_SERVER_ID, now_epoch=self.clock())
        self.assertEqual(cm_bad.exception.code, "ERR_TICKET_INVALID")
        with self.assertRaises(ApiError) as cm_srv:
            verify_join_ticket(t1_res["data"]["ticket"], TEST_HMAC_SECRET, expected_server_id="other_srv", now_epoch=self.clock())
        self.assertEqual(cm_srv.exception.code, "ERR_TICKET_INVALID")

        # Claim #1 succeeds with lease_epoch = 1.
        st_c1, c1_res = self.req(
            "POST",
            "/internal/v1/sessions/claim-character",
            {"jti": p1["jti"], "character_id": cid, "account_id": p1["acc"], "session_id": p1["sid"], "lease_ttl_seconds": 30},
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_c1, 200)
        lease1 = c1_res["data"]["lease"]
        self.assertEqual(lease1["lease_epoch"], 1)

        # Replaying same jti -> 409 ERR_TICKET_REPLAYED.
        st_rep, r_rep = self.req(
            "POST",
            "/internal/v1/sessions/claim-character",
            {"jti": p1["jti"], "character_id": cid, "account_id": p1["acc"], "session_id": p1["sid"]},
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_rep, 409)
        self.assertEqual(r_rep["error"]["code"], "ERR_TICKET_REPLAYED")

        # Strict Reject (U07-Q2): requesting new ticket OR claiming pre-issued ticket while lease active -> 409 ERR_CHARACTER_ALREADY_ACTIVE.
        st_t3, r_t3 = self.req("POST", f"/api/v1/characters/{cid}/join-ticket", {"target_server_id": TEST_SERVER_ID}, token=tok)
        self.assertEqual(st_t3, 409)
        self.assertEqual(r_t3["error"]["code"], "ERR_CHARACTER_ALREADY_ACTIVE")

        st_c2, r_c2 = self.req(
            "POST",
            "/internal/v1/sessions/claim-character",
            {"jti": p2["jti"], "character_id": cid, "account_id": p2["acc"], "session_id": p2["sid"]},
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_c2, 409)
        self.assertEqual(r_c2["error"]["code"], "ERR_CHARACTER_ALREADY_ACTIVE")

        # Cannot delete active character.
        st_del, r_del = self.req("DELETE", f"/api/v1/characters/{cid}", token=tok)
        self.assertEqual(st_del, 409)
        self.assertEqual(r_del["error"]["code"], "ERR_CHARACTER_ALREADY_ACTIVE")

        # Heartbeat extends TTL; then advance past TTL so lease1 expires.
        self.clock.advance(15.0)
        st_hb, _ = self.req(
            "POST",
            "/internal/v1/sessions/heartbeat",
            {"character_id": cid, "lease_id": lease1["lease_id"], "lease_epoch": 1, "lease_ttl_seconds": 30},
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_hb, 200)
        self.clock.advance(31.0)

        # Now claim succeeds with lease_epoch = 2.
        lease2, _ = self.claim_char(tok, cid)
        self.assertEqual(lease2["lease_epoch"], 2)

        # Old lease_epoch=1 is FENCED on heartbeat, commit, and release!
        st_f1, r_f1 = self.req(
            "POST",
            "/internal/v1/sessions/heartbeat",
            {"character_id": cid, "lease_id": lease1["lease_id"], "lease_epoch": 1},
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_f1, 409)
        self.assertEqual(r_f1["error"]["code"], "ERR_LEASE_FENCED")

        st_f2, r_f2 = self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": "reward:stale_epoch:char:" + cid,
                "character_id": cid,
                "lease_id": lease1["lease_id"],
                "lease_epoch": 1,
                "tx_type": "reward_grant",
                "reason": "stale_server_write",
                "operations": [{"op": "grant_currency", "currency_code": "gold", "amount": 50}],
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_f2, 409)
        self.assertEqual(r_f2["error"]["code"], "ERR_LEASE_FENCED")

        # Clean release with respawn_update allows immediate next claim (epoch=3) and persists checkpoint.
        st_rel, _ = self.req(
            "POST",
            "/internal/v1/sessions/release-character",
            {
                "character_id": cid,
                "lease_id": lease2["lease_id"],
                "lease_epoch": 2,
                "reason": "clean_logout",
                "respawn_update": {"respawn_anchor_id": "COMBAT_LAB_SAFE"},
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_rel, 200)
        lease3, snap3 = self.claim_char(tok, cid)
        self.assertEqual(lease3["lease_epoch"], 3)
        self.assertEqual(snap3["respawn_anchor_id"], "COMBAT_LAB_SAFE")

    def test_T_A1_05_AtomicTxAndIdempotency(self) -> None:
        inv = self.create_invite(max_uses=1)
        tok = self.register_account(inv["invite_code"], "TxUser")["session_token"]
        cid = self.create_char(tok, "TxHero", profession=0)["character_id"]
        lease1, _ = self.claim_char(tok, cid)

        # 1. Atomic composite reward: gold + item + xp (levels 1->3: 100 + 250 = 350, leaves 50 XP, +2 skill points) + quest.
        reward_ops = [
            {"op": "grant_currency", "currency_code": "gold", "amount": 250},
            {"op": "grant_item", "item_def_id": "MAT_SCRAP_IRON_01", "quantity": 5, "allow_overflow": True},
            {"op": "grant_xp", "amount": 400},
            {"op": "update_quest", "quest_def_id": "Q_U07_SMOKE_01", "status": "rewarded", "progress": {"kills": 3}},
        ]
        idem1 = f"reward:enc:001:char:{cid}"
        st, r1 = self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": idem1,
                "character_id": cid,
                "lease_id": lease1["lease_id"],
                "lease_epoch": lease1["lease_epoch"],
                "tx_type": "reward_grant",
                "reason": "u07_smoke_reward",
                "operations": reward_ops,
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st, 200, r1)
        self.assertFalse(r1["data"]["idempotent_replay"])
        self.assertEqual(r1["data"]["wallets"]["gold"], 250)
        self.assertEqual(r1["data"]["level"], 3)
        self.assertEqual(r1["data"]["xp"], 50)
        self.assertEqual(r1["data"]["skill_points_unspent"], 2)

        # 2. Mid-transaction failure rolls back 100% of earlier operations in the same tx.
        bad_key = f"composite:rollback:char:{cid}"
        st_rb, r_rb = self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": bad_key,
                "character_id": cid,
                "lease_id": lease1["lease_id"],
                "lease_epoch": lease1["lease_epoch"],
                "tx_type": "composite",
                "reason": "must_rollback",
                "operations": [
                    {"op": "grant_currency", "currency_code": "gold", "amount": 900},
                    {"op": "spend_currency", "currency_code": "gold", "amount": 999999},
                ],
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_rb, 422)
        self.assertEqual(r_rb["error"]["code"], "ERR_INSUFFICIENT_FUNDS")

        # 3. Simulated crash BEFORE commit -> rollback clean -> retry succeeds once (0 loss).
        repo = self.server.repo  # type: ignore[union-attr]
        before_key = f"reward:crash_before:char:{cid}"
        before_ops = [{"op": "grant_currency", "currency_code": "gold", "amount": 100}]

        def crash_before(stage: str) -> None:
            if stage == "before_commit":
                raise RuntimeError("simulated_crash_before_commit")

        with self.assertRaises(RuntimeError):
            repo.commit_transaction(
                server_id=TEST_SERVER_ID,
                idempotency_key=before_key,
                character_id=cid,
                lease_id=lease1["lease_id"],
                lease_epoch=lease1["lease_epoch"],
                tx_type="reward_grant",
                reason="crash_before_test",
                operations=before_ops,
                fault_inject_hook=crash_before,
            )
        # Gold must still be 250; retry succeeds cleanly once -> 350.
        res_after_retry = repo.commit_transaction(
            server_id=TEST_SERVER_ID,
            idempotency_key=before_key,
            character_id=cid,
            lease_id=lease1["lease_id"],
            lease_epoch=lease1["lease_epoch"],
            tx_type="reward_grant",
            reason="crash_before_test",
            operations=before_ops,
        )
        self.assertFalse(res_after_retry["idempotent_replay"])
        self.assertEqual(res_after_retry["wallets"]["gold"], 350)

        # 4. Simulated crash AFTER commit -> server restarts & claims NEW lease_epoch=2 -> replay returns cached 200 (0 dup).
        after_key = f"reward:crash_after:char:{cid}"
        after_ops = [{"op": "grant_currency", "currency_code": "gold", "amount": 150}]

        def crash_after(stage: str) -> None:
            if stage == "after_commit":
                raise RuntimeError("simulated_crash_after_commit")

        with self.assertRaises(RuntimeError):
            repo.commit_transaction(
                server_id=TEST_SERVER_ID,
                idempotency_key=after_key,
                character_id=cid,
                lease_id=lease1["lease_id"],
                lease_epoch=lease1["lease_epoch"],
                tx_type="reward_grant",
                reason="crash_after_test",
                operations=after_ops,
                fault_inject_hook=crash_after,
            )

        # Simulate server crash/TTL expiry & fresh login on lease_epoch = 2.
        self.clock.advance(31.0)
        lease2, snap2 = self.claim_char(tok, cid)
        self.assertEqual(lease2["lease_epoch"], 2)
        self.assertEqual(snap2["wallets"]["gold"], 500)

        st_rep, r_rep = self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": after_key,
                "character_id": cid,
                "lease_id": lease2["lease_id"],
                "lease_epoch": lease2["lease_epoch"],
                "tx_type": "reward_grant",
                "reason": "crash_after_test",
                "operations": after_ops,
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_rep, 200, r_rep)
        self.assertTrue(r_rep["data"]["idempotent_replay"])
        self.assertEqual(r_rep["data"]["wallets"]["gold"], 500)

        # 5. Reusing same IdempotencyKey with altered payload -> 409 ERR_IDEMPOTENCY_CONFLICT + audit_errors.
        st_conf, r_conf = self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": after_key,
                "character_id": cid,
                "lease_id": lease2["lease_id"],
                "lease_epoch": lease2["lease_epoch"],
                "tx_type": "reward_grant",
                "reason": "crash_after_test",
                "operations": [{"op": "grant_currency", "currency_code": "gold", "amount": 9999}],
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_conf, 409)
        self.assertEqual(r_conf["error"]["code"], "ERR_IDEMPOTENCY_CONFLICT")

    def test_T_A1_06_InventoryOverflowAndBuildSync(self) -> None:
        inv = self.create_invite(max_uses=1)
        tok = self.register_account(inv["invite_code"], "BagUser")["session_token"]
        cid = self.create_char(tok, "BagHero", profession=0)["character_id"]
        lease, _ = self.claim_char(tok, cid)

        def commit(key: str, tx_type: str, ops: list[dict[str, Any]]) -> tuple[int, dict[str, Any]]:
            return self.req(
                "POST",
                "/internal/v1/transactions/commit",
                {
                    "idempotency_key": key,
                    "character_id": cid,
                    "lease_id": lease["lease_id"],
                    "lease_epoch": lease["lease_epoch"],
                    "tx_type": tx_type,
                    "reason": key,
                    "operations": ops,
                },
                server_key=TEST_SERVER_KEY,
            )

        # Stack 500 + 600 -> 999 in slot 0 and 101 in slot 1.
        self.assertEqual(commit("item:stack1:" + cid, "item_grant", [{"op": "grant_item", "item_def_id": "MAT_SCRAP_IRON_01", "quantity": 500}])[0], 200)
        st2, r2 = commit("item:stack2:" + cid, "item_grant", [{"op": "grant_item", "item_def_id": "MAT_SCRAP_IRON_01", "quantity": 600}])
        self.assertEqual(st2, 200)
        affected = r2["data"]["results"][0]["affected"]
        self.assertEqual([a["quantity"] for a in affected], [999, 101])
        self.assertEqual([a["slot_index"] for a in affected], [0, 1])

        # Fill remaining 78 bag slots with unique equipment (batch of 39 + 39).
        st_f1, r_f1 = commit("item:fill1:" + cid, "item_grant", [{"op": "grant_item", "item_def_id": "EQ_CHARM_TEST_01", "quantity": 39, "allow_overflow": False}])
        st_f2, _ = commit("item:fill2:" + cid, "item_grant", [{"op": "grant_item", "item_def_id": "EQ_CHARM_TEST_01", "quantity": 39, "allow_overflow": False}])
        self.assertEqual(st_f1, 200)
        self.assertEqual(st_f2, 200)

        # Bag is now 80/80 full. Non-overflow grant fails 422; reward overflow routes to reward_overflow; quest item goes to quest_bag!
        st_full, r_full = commit("item:full_reject:" + cid, "item_grant", [{"op": "grant_item", "item_def_id": "EQ_CHARM_TEST_01", "quantity": 1, "allow_overflow": False}])
        self.assertEqual(st_full, 422)
        self.assertEqual(r_full["error"]["code"], "ERR_INVENTORY_FULL")

        st_ovf, r_ovf = commit("reward:overflow:" + cid, "reward_grant", [
            {"op": "grant_item", "item_def_id": "EQ_CHARM_TEST_01", "quantity": 1, "allow_overflow": True},
            {"op": "grant_item", "item_def_id": "QITEM_TOKEN_01", "quantity": 3},
        ])
        self.assertEqual(st_ovf, 200)
        self.assertEqual(r_ovf["data"]["results"][0]["affected"][0]["container"], "reward_overflow")
        self.assertIsNone(r_ovf["data"]["results"][0]["affected"][0]["slot_index"])
        self.assertEqual(r_ovf["data"]["results"][1]["affected"][0]["container"], "quest_bag")

        # Move charm to equipped slot 6 -> binds on equip; consume material stack partially.
        charm_id = r_f1["data"]["results"][0]["affected"][0]["item_instance_id"]
        st_mv, r_mv = commit("item:equip_charm:" + cid, "item_move", [{"op": "move_item", "item_instance_id": charm_id, "target_container": "equipped", "target_slot_index": 6}])
        self.assertEqual(st_mv, 200)
        self.assertTrue(r_mv["data"]["results"][0]["bound_to_character"])

        # Valid build switch: KiemVu SpecA -> CoXa SpecB; reject invalid slots.
        st_b1, r_b1 = commit("build:kv_specA:" + cid, "build_switch", [{
            "op": "update_build",
            "profession": 0,
            "spec_tag": 1,
            "slot_codes": [4001, 4002, 4102, 4101, 4005, 4006, 4007, 4008],
            "expected_build_revision": 1,
        }])
        self.assertEqual(st_b1, 200, r_b1)
        self.assertEqual(r_b1["data"]["build_revision"], 2)

        # Grant XP so level=2 (skill_points=1), then switch profession to CoXa SpecB -> keeps level=2, refunds skill_points=1.
        self.assertEqual(commit("xp:lvl2:" + cid, "xp_grant", [{"op": "grant_xp", "amount": 120}])[0], 200)
        st_b2, r_b2 = commit("build:cx_specB:" + cid, "build_switch", [{
            "op": "update_build",
            "profession": 1,
            "spec_tag": 2,
            "slot_codes": [5001, 5202, 5201, 5004, 5005, 5006, 5007, 5008],
            "expected_build_revision": 2,
        }])
        self.assertEqual(st_b2, 200, r_b2)
        self.assertEqual(r_b2["data"]["level"], 2)
        self.assertEqual(r_b2["data"]["skill_points_unspent"], 1)

        # Reject duplicate skill or SpecA skill when SpecB is selected or basic attack 5000 in skill slots.
        for bad_slots in (
            [5001, 5001, 5201, 5004, 5005, 5006, 5007, 5008],
            [5001, 5101, 5201, 5004, 5005, 5006, 5007, 5008],
            [5000, 5202, 5201, 5004, 5005, 5006, 5007, 5008],
            [4001, 5202, 5201, 5004, 5005, 5006, 5007, 5008],
        ):
            st_bad, r_bad = commit(f"build:bad:{hash(tuple(bad_slots))}", "build_switch", [{
                "op": "update_build",
                "profession": 1,
                "spec_tag": 2,
                "slot_codes": bad_slots,
            }])
            self.assertEqual(st_bad, 400)
            self.assertEqual(r_bad["error"]["code"], "ERR_LOADOUT_INVALID")

    def test_T_A1_07_ConcurrencyRaces(self) -> None:
        # (a) 16 concurrent threads redeeming a single max_uses=1 invite -> strictly 1 succeeds.
        inv1 = self.create_invite(max_uses=1)
        barrier_a = threading.Barrier(16)

        def race_register(i: int) -> int:
            barrier_a.wait()
            st, _ = self.req("POST", "/api/v1/auth/register", {"invite_code": inv1["invite_code"], "username": f"RaceUser{i}", "password": "RacePass#2026"})
            return st

        with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
            statuses_a = list(pool.map(race_register, range(16)))
        self.assertEqual(statuses_a.count(201), 1, statuses_a)
        self.assertEqual(statuses_a.count(403), 15, statuses_a)

        # (b) 16 concurrent threads claiming pre-issued join tickets for the same character -> strictly 1 wins lease.
        inv_b = self.create_invite(max_uses=1)
        tok = self.register_account(inv_b["invite_code"], "RaceLeaseOwner")["session_token"]
        cid = self.create_char(tok, "RaceHero", profession=0)["character_id"]
        tickets = []
        for _ in range(16):
            st_t, r_t = self.req("POST", f"/api/v1/characters/{cid}/join-ticket", {"target_server_id": TEST_SERVER_ID}, token=tok)
            self.assertEqual(st_t, 200)
            tickets.append(verify_join_ticket(r_t["data"]["ticket"], TEST_HMAC_SECRET, expected_server_id=TEST_SERVER_ID, now_epoch=self.clock()))

        barrier_b = threading.Barrier(16)

        def race_claim(p: dict[str, Any]) -> tuple[int, dict[str, Any]]:
            barrier_b.wait()
            return self.req(
                "POST",
                "/internal/v1/sessions/claim-character",
                {"jti": p["jti"], "character_id": cid, "account_id": p["acc"], "session_id": p["sid"]},
                server_key=TEST_SERVER_KEY,
            )

        with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
            claim_results = list(pool.map(race_claim, tickets))
        winners = [r[1]["data"]["lease"] for r in claim_results if r[0] == 200]
        conflicts = [r for r in claim_results if r[0] == 409 and r[1]["error"]["code"] == "ERR_CHARACTER_ALREADY_ACTIVE"]
        self.assertEqual(len(winners), 1)
        self.assertEqual(len(conflicts), 15)
        lease = winners[0]

        # (c) 16 concurrent identical IdempotencyKey commits -> strictly +100 gold & +2 items total.
        idem = f"reward:race16:char:{cid}"
        ops = [
            {"op": "grant_currency", "currency_code": "gold", "amount": 100},
            {"op": "grant_item", "item_def_id": "MAT_SCRAP_IRON_01", "quantity": 2},
        ]
        barrier_c = threading.Barrier(16)

        def race_idem(_: int) -> tuple[int, dict[str, Any]]:
            barrier_c.wait()
            return self.req(
                "POST",
                "/internal/v1/transactions/commit",
                {
                    "idempotency_key": idem,
                    "character_id": cid,
                    "lease_id": lease["lease_id"],
                    "lease_epoch": lease["lease_epoch"],
                    "tx_type": "reward_grant",
                    "reason": "race16",
                    "operations": ops,
                },
                server_key=TEST_SERVER_KEY,
            )

        with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
            idem_results = list(pool.map(race_idem, range(16)))
        self.assertTrue(all(st == 200 for st, _ in idem_results), idem_results)
        replays = [res["data"]["idempotent_replay"] for _, res in idem_results]
        self.assertEqual(replays.count(False), 1)
        self.assertEqual(replays.count(True), 15)

        # (d) 16 concurrent spends of 40 gold from balance 100 -> strictly 2 succeed (balance=20), 14 fail 422.
        barrier_d = threading.Barrier(16)

        def race_spend(i: int) -> int:
            barrier_d.wait()
            st, _ = self.req(
                "POST",
                "/internal/v1/transactions/commit",
                {
                    "idempotency_key": f"spend:race:{i}:char:{cid}",
                    "character_id": cid,
                    "lease_id": lease["lease_id"],
                    "lease_epoch": lease["lease_epoch"],
                    "tx_type": "currency_delta",
                    "reason": "race_spend",
                    "operations": [{"op": "spend_currency", "currency_code": "gold", "amount": 40}],
                },
                server_key=TEST_SERVER_KEY,
            )
            return st

        with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
            spend_statuses = list(pool.map(race_spend, range(16)))
        self.assertEqual(spend_statuses.count(200), 2, spend_statuses)
        self.assertEqual(spend_statuses.count(422), 14, spend_statuses)

        # Confirm final persisted balance == 20 and material == 2.
        chars = self.req("GET", "/api/v1/characters", token=tok)[1]["data"]["characters"]
        self.assertEqual(chars[0]["wallets"]["gold"], 20)
        mats = [it for it in chars[0]["items"] if it["item_def_id"] == "MAT_SCRAP_IRON_01"]
        self.assertEqual(len(mats), 1)
        self.assertEqual(mats[0]["quantity"], 2)

    def test_T_A1_08_MigrationsAndBackupRestore(self) -> None:
        # Populate state T1.
        inv = self.create_invite(max_uses=1)
        tok = self.register_account(inv["invite_code"], "BackupUser")["session_token"]
        cid = self.create_char(tok, "BackupHero", profession=1)["character_id"]
        lease, _ = self.claim_char(tok, cid)
        st, _ = self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": f"reward:t1:char:{cid}",
                "character_id": cid,
                "lease_id": lease["lease_id"],
                "lease_epoch": lease["lease_epoch"],
                "tx_type": "reward_grant",
                "reason": "state_t1",
                "operations": [
                    {"op": "grant_currency", "currency_code": "gold", "amount": 777},
                    {"op": "grant_item", "item_def_id": "MAT_SCRAP_IRON_01", "quantity": 12},
                ],
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st, 200)

        # Hot online backup at T1 via live HTTP /admin/v1/backup.
        st_bk, r_bk = self.req("POST", "/admin/v1/backup", {"out_dir": str(self.backup_dir)}, admin_key=TEST_ADMIN_KEY)
        self.assertEqual(st_bk, 200, r_bk)
        bk_manifest = r_bk["data"]
        self.assertEqual(bk_manifest["schema_version"], 1)
        self.assertEqual(bk_manifest["integrity_check"], "ok")

        # Verify backup integrity and SHA-256.
        v_res = verify_backup(pathlib.Path(bk_manifest["backup_path"]), pathlib.Path(bk_manifest["manifest_path"]))
        self.assertTrue(v_res["ok"])
        self.assertTrue(v_res["sha256_verified"])

        # Advance live DB to T2 (+1000 gold), then verify ledger append-only triggers.
        st_t2, _ = self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": f"reward:t2:char:{cid}",
                "character_id": cid,
                "lease_id": lease["lease_id"],
                "lease_epoch": lease["lease_epoch"],
                "tx_type": "reward_grant",
                "reason": "state_t2",
                "operations": [{"op": "grant_currency", "currency_code": "gold", "amount": 1000}],
            },
            server_key=TEST_SERVER_KEY,
        )
        self.assertEqual(st_t2, 200)
        conn = open_sqlite_connection(self.db_path)
        try:
            for stmt in ("UPDATE asset_ledger_entries SET reason='hack'", "DELETE FROM asset_ledger_entries"):
                with self.assertRaises(sqlite3.IntegrityError):
                    conn.execute(stmt)
        finally:
            conn.close()

        # Stop server, simulate corruption + dirty WAL, restore T1, restart server, verify T1 restored 100%.
        self._stop_server()
        self.db_path.write_bytes(b"CORRUPTED_DB_BYTES")
        pathlib.Path(str(self.db_path) + "-wal").write_bytes(b"STALE_WAL_GARBAGE")
        restored = restore_backup(
            pathlib.Path(bk_manifest["backup_path"]),
            self.db_path,
            manifest_path=pathlib.Path(bk_manifest["manifest_path"]),
        )
        self.assertTrue(restored["restored"])
        self._start_server()

        chars = self.req("GET", "/api/v1/characters", token=tok)[1]["data"]["characters"]
        self.assertEqual(chars[0]["wallets"]["gold"], 777)
        self.assertEqual(chars[0]["name"], "BackupHero")

        # Synthetic forward migration v1 -> v2 test + checksum tamper detection + newer DB mismatch guard.
        mig_tmp = self.tmp_dir / "mig_v2"
        mig_tmp.mkdir()
        orig_m01 = pathlib.Path(__file__).resolve().parent.parent / "migrations" / "0001_initial.sql"
        shutil.copy2(orig_m01, mig_tmp / "0001_initial.sql")
        (mig_tmp / "0002_test_add_note.sql").write_text(
            "ALTER TABLE accounts ADD COLUMN migration_note TEXT NOT NULL DEFAULT 'v2_ok';\n",
            encoding="utf-8",
        )
        mig_db = self.tmp_dir / "mig_target.sqlite"
        shutil.copy2(pathlib.Path(bk_manifest["backup_path"]), mig_db)
        m_res = initialize_and_migrate(mig_db, migrations_dir=mig_tmp, expected_app_version=2)
        self.assertEqual(m_res["schema_version"], 2)
        self.assertEqual(m_res["newly_applied"], [2])

        # Opening v2 DB with v1-only app version -> ERR_SCHEMA_MISMATCH.
        with self.assertRaises(ApiError) as cm_ver:
            initialize_and_migrate(mig_db, migrations_dir=mig_tmp, expected_app_version=1)
        self.assertEqual(cm_ver.exception.code, "ERR_SCHEMA_MISMATCH")

        # Tampering with applied migration file -> checksum mismatch ERR_SCHEMA_MISMATCH.
        (mig_tmp / "0002_test_add_note.sql").write_text("-- tampered\n", encoding="utf-8")
        with self.assertRaises(ApiError) as cm_chk:
            initialize_and_migrate(mig_db, migrations_dir=mig_tmp, expected_app_version=2)
        self.assertEqual(cm_chk.exception.code, "ERR_SCHEMA_MISMATCH")

    def test_T_A1_09_AdminAuditAndSecretRedaction(self) -> None:
        repo_root = pathlib.Path(__file__).resolve().parents[3]
        env = dict(os.environ)
        env["U07_BACKEND_URL"] = self.base_url
        env["U07_ADMIN_KEY"] = TEST_ADMIN_KEY
        env["PYTHONPATH"] = str(repo_root)

        def run_cli(*cli_args: str) -> dict[str, Any]:
            proc = subprocess.run(
                [sys.executable, "-m", "Backend.U07.admin_cli", *cli_args],
                cwd=str(repo_root),
                env=env,
                capture_output=True,
                text=True,
                check=False,
                timeout=15,
            )
            self.assertEqual(proc.returncode, 0, f"CLI failed ({cli_args}): stdout={proc.stdout} stderr={proc.stderr}")
            return json.loads(proc.stdout)

        # Create invite & list via Admin CLI.
        inv_cli = run_cli("invite", "create", "--max-uses", "2", "--note", "cli_test")
        invite_code = inv_cli["data"]["invite_code"]
        inv_list = run_cli("invite", "list")
        self.assertEqual(len(inv_list["data"]["invites"]), 1)

        # Register, create char, claim lease, commit reward, trigger an idempotency conflict error.
        raw_pw = "CliAuditSecretPass!88"
        acc = self.register_account(invite_code, "AuditUser", raw_pw)
        tok = acc["session_token"]
        cid = self.create_char(tok, "AuditHero", profession=0)["character_id"]
        lease, _ = self.claim_char(tok, cid)

        idem = f"reward:audit:char:{cid}"
        self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": idem,
                "character_id": cid,
                "lease_id": lease["lease_id"],
                "lease_epoch": lease["lease_epoch"],
                "tx_type": "reward_grant",
                "reason": "audit_reward",
                "operations": [{"op": "grant_currency", "currency_code": "gold", "amount": 321}],
            },
            server_key=TEST_SERVER_KEY,
        )
        # Trigger conflict error + RBAC error for audit inspection.
        self.req(
            "POST",
            "/internal/v1/transactions/commit",
            {
                "idempotency_key": idem,
                "character_id": cid,
                "lease_id": lease["lease_id"],
                "lease_epoch": lease["lease_epoch"],
                "tx_type": "reward_grant",
                "reason": "audit_reward",
                "operations": [{"op": "grant_currency", "currency_code": "gold", "amount": 999}],
            },
            server_key=TEST_SERVER_KEY,
        )
        self.req("GET", "/admin/v1/invites", token=tok)

        # Inspect via Admin CLI: history, errors, sessions active, force-release, backup, verify-backup.
        hist = run_cli("history", cid)
        self.assertGreaterEqual(len(hist["data"]["transactions"]), 2)
        self.assertTrue(any(e["asset_kind"] == "currency" and e["after"] == {"balance": 321} for e in hist["data"]["ledger"]))

        errs = run_cli("errors", "--character", cid, "--code", "ERR_IDEMPOTENCY_CONFLICT")
        self.assertEqual(len(errs["data"]["errors"]), 1)

        sess = run_cli("sessions", "active")
        self.assertEqual(len(sess["data"]["sessions"]), 1)
        frel = run_cli("sessions", "force-release", cid, "--reason", "ops_recovery_test")
        self.assertTrue(frel["data"]["released"])
        self.assertEqual(len(run_cli("sessions", "active")["data"]["sessions"]), 0)

        bk_cli = run_cli("backup", "--out", str(self.backup_dir))
        vb_cli = run_cli("verify-backup", "--backup", bk_cli["data"]["backup_path"], "--manifest", bk_cli["data"]["manifest_path"])
        self.assertTrue(vb_cli["data"]["ok"])

        # Secret Leak Scan across server.log, audit_errors, history JSON, and entire SQLite DB dump!
        secrets_to_forbid = [raw_pw, tok, invite_code, TEST_SERVER_KEY, TEST_ADMIN_KEY, TEST_HMAC_SECRET]
        log_text = self.log_file.read_text(encoding="utf-8")
        all_errors_text = json.dumps(run_cli("errors"), ensure_ascii=False)
        hist_text = json.dumps(hist, ensure_ascii=False)
        conn = open_sqlite_connection(self.db_path)
        try:
            db_dump = "\n".join(conn.iterdump())
        finally:
            conn.close()

        for secret in secrets_to_forbid:
            self.assertNotIn(secret, log_text, f"Secret leaked in server.log!")
            self.assertNotIn(secret, all_errors_text, f"Secret leaked in audit_errors!")
            self.assertNotIn(secret, hist_text, f"Secret leaked in character history!")
            self.assertNotIn(secret, db_dump, f"Secret leaked in SQLite DB!")

    def test_T_A1_10_ServerCliAndOfflineRestoreCli(self) -> None:
        """Verify standalone CLI startup of Backend.U07.server + live admin_cli backup + offline admin_cli restore."""
        repo_root = pathlib.Path(__file__).resolve().parents[3]
        cli_dir = self.tmp_dir / "cli_e2e"
        cli_dir.mkdir()
        db_file = cli_dir / "cli_live.sqlite"
        bk_dir = cli_dir / "backups"
        env = dict(os.environ)
        env["PYTHONPATH"] = str(repo_root)
        env["U07_SERVER_KEY"] = TEST_SERVER_KEY
        env["U07_ADMIN_KEY"] = TEST_ADMIN_KEY
        env["U07_TICKET_HMAC_SECRET"] = TEST_HMAC_SECRET

        proc = subprocess.Popen(
            [sys.executable, "-m", "Backend.U07.server", "--host", "127.0.0.1", "--port", "0", "--db", str(db_file), "--backup-dir", str(bk_dir)],
            cwd=str(repo_root),
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            assert proc.stdout is not None
            ready_line = proc.stdout.readline().strip()
            self.assertTrue(ready_line.startswith("U07_BACKEND_READY http://127.0.0.1:"), f"Unexpected ready line: {ready_line}")
            live_url = ready_line.split()[1]
            env["U07_BACKEND_URL"] = live_url

            # Create invite via CLI against live standalone server, then hot backup via CLI.
            c_inv = subprocess.run([sys.executable, "-m", "Backend.U07.admin_cli", "invite", "create", "--max-uses", "3", "--note", "standalone"], cwd=str(repo_root), env=env, capture_output=True, text=True, timeout=15)
            self.assertEqual(c_inv.returncode, 0, c_inv.stderr)
            c_bk = subprocess.run([sys.executable, "-m", "Backend.U07.admin_cli", "backup", "--out", str(bk_dir)], cwd=str(repo_root), env=env, capture_output=True, text=True, timeout=15)
            self.assertEqual(c_bk.returncode, 0, c_bk.stderr)
            bk_data = json.loads(c_bk.stdout)["data"]
        finally:
            proc.terminate()
            proc.wait(timeout=10)
            if proc.stdout is not None:
                proc.stdout.close()
            if proc.stderr is not None:
                proc.stderr.close()

        # Offline restore into a brand-new DB target via admin_cli restore.
        restored_db = cli_dir / "restored.sqlite"
        c_rs = subprocess.run(
            [sys.executable, "-m", "Backend.U07.admin_cli", "restore", "--backup", bk_data["backup_path"], "--manifest", bk_data["manifest_path"], "--target", str(restored_db)],
            cwd=str(repo_root),
            env=env,
            capture_output=True,
            text=True,
            timeout=15,
        )
        self.assertEqual(c_rs.returncode, 0, c_rs.stderr)
        rs_data = json.loads(c_rs.stdout)["data"]
        self.assertTrue(rs_data["restored"])
        self.assertEqual(rs_data["row_counts"]["invites"], 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)

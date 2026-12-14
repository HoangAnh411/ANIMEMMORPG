"""U09-A1 Backend automated test suite implementing Docs/U09/TEST-MATRIX.md T_U09_B01..T_U09_B10."""

from __future__ import annotations

import pathlib
from typing import Any

from Backend.U07.catalog import StaticCatalog
from Backend.U07.security import verify_join_ticket
from Backend.U07.tests.test_u07_backend import (
    TEST_ADMIN_KEY,
    TEST_HMAC_SECRET,
    TEST_SERVER_KEY,
    U07BackendTestBase,
)


class TestU09Coordination(U07BackendTestBase):
    def _create_hero(self, username: str, char_name: str, profession: int = 0) -> tuple[str, str, dict[str, Any]]:
        inv = self.create_invite(max_uses=1)
        acc = self.register_account(inv["invite_code"], username)
        tok = acc["session_token"]
        char_obj = self.create_char(tok, char_name, profession=profession)
        return tok, char_obj["character_id"], char_obj

    def _commit(
        self,
        cid: str,
        lease: dict[str, Any],
        key: str,
        tx_type: str,
        ops: list[dict[str, Any]],
    ) -> tuple[int, dict[str, Any]]:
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

    def test_T_U09_B01_CatalogV3ParityAndSchemaV1(self) -> None:
        st, health = self.req("GET", "/api/v1/health")
        self.assertEqual(st, 200)
        self.assertEqual(health["data"]["schema_version"], 1)
        self.assertEqual(health["data"]["manifest_version"], 3)

        backend_dir = pathlib.Path(__file__).resolve().parent.parent
        v1 = StaticCatalog(backend_dir / "catalog_manifest_v1.json")
        v2 = StaticCatalog(backend_dir / "catalog_manifest_v2.json")
        v3 = StaticCatalog(backend_dir / "catalog_manifest_v3.json")
        self.assertEqual(v3.manifest_version, 3)
        self.assertEqual(v3.professions, v1.professions)
        self.assertEqual(v3.progression["xp_to_next_level"], v2.progression["xp_to_next_level"])

        for k, v in v2.item_definitions.items():
            self.assertEqual(v3.item_definitions.get(k), v)
        for k, v in v2.quest_definitions.items():
            self.assertEqual(v3.quest_definitions.get(k), v)
        for k, v in v2.respawn_anchors.items():
            self.assertEqual(v3.respawn_anchors.get(k), v)
        for k, v in v2.monster_archetypes.items():
            self.assertEqual(v3.monster_archetypes.get(k), v)

        self.assertEqual(len(v3.item_definitions), 21)
        self.assertEqual(len(v3.quest_definitions), 7)
        self.assertEqual(len(v3.respawn_anchors), 8)
        self.assertEqual(len(v3.monster_archetypes), 6)
        self.assertIn("group4", v3.dungeon_modes)
        self.assertIn("story_solo", v3.dungeon_modes)
        self.assertEqual(v3.pvp_1v1_rewards["win_xp"], 80)

    def test_T_U09_B02_PartyCreateInviteAcceptDecline(self) -> None:
        heroes = [self._create_hero(f"PUser{i}", f"PHero{i}", profession=i % 2) for i in range(1, 6)]
        t1, c1, _ = heroes[0]

        st_c, r_c = self.req("POST", "/api/v1/party/create", {"character_id": c1}, token=t1)
        self.assertEqual(st_c, 201, r_c)
        self.assertEqual(r_c["data"]["party"]["leader_character_id"], c1)

        # Invite heroes 2..4 -> accept, hero 5 -> party full 409.
        for idx in range(1, 4):
            ti, ci, ci_obj = heroes[idx]
            st_inv, r_inv = self.req(
                "POST",
                "/api/v1/party/invite",
                {"character_id": c1, "target_character_name": ci_obj["name"]},
                token=t1,
            )
            self.assertEqual(st_inv, 200, r_inv)
            inv_id = r_inv["data"]["invite"]["invite_id"]
            if idx == 3:
                # Test decline first, then re-invite & accept.
                st_dec, r_dec = self.req(
                    "POST",
                    "/api/v1/party/respond",
                    {"character_id": ci, "invite_id": inv_id, "accept": False},
                    token=ti,
                )
                self.assertEqual(st_dec, 200)
                self.assertFalse(r_dec["data"]["accepted"])
                st_inv2, r_inv2 = self.req(
                    "POST",
                    "/api/v1/party/invite",
                    {"character_id": c1, "target_character_name": ci_obj["name"]},
                    token=t1,
                )
                self.assertEqual(st_inv2, 200, r_inv2)
                inv_id = r_inv2["data"]["invite"]["invite_id"]

            st_acc, r_acc = self.req(
                "POST",
                "/api/v1/party/respond",
                {"character_id": ci, "invite_id": inv_id, "accept": True},
                token=ti,
            )
            self.assertEqual(st_acc, 200, r_acc)
            self.assertTrue(r_acc["data"]["accepted"])

        # Inviting 5th member when party already 4/4 fails with ERR_PARTY_FULL.
        _, _, h5_obj = heroes[4]
        st_full, r_full = self.req(
            "POST",
            "/api/v1/party/invite",
            {"character_id": c1, "target_character_name": h5_obj["name"]},
            token=t1,
        )
        self.assertEqual(st_full, 409)
        self.assertEqual(r_full["error"]["code"], "ERR_PARTY_FULL")

        # Test invite TTL expiry & rate limit on a fresh party.
        t_spam, c_spam, _ = self._create_hero("SpamLead", "SpamLeadHero")
        self.assertEqual(self.req("POST", "/api/v1/party/create", {"character_id": c_spam}, token=t_spam)[0], 201)
        targets = [self._create_hero(f"Tgt{k}", f"TgtHero{k}") for k in range(1, 8)]
        for k in range(5):
            st_i, _ = self.req(
                "POST",
                "/api/v1/party/invite",
                {"character_id": c_spam, "target_character_name": targets[k][2]["name"]},
                token=t_spam,
            )
            self.assertEqual(st_i, 200)
        st_rl, r_rl = self.req(
            "POST",
            "/api/v1/party/invite",
            {"character_id": c_spam, "target_character_name": targets[5][2]["name"]},
            token=t_spam,
        )
        self.assertEqual(st_rl, 429)
        self.assertEqual(r_rl["error"]["code"], "ERR_RATE_LIMITED")

        # Advance past 60s TTL -> expired invite rejected, rate limit window cleared.
        self.clock.advance(61.0)
        st_ok, r_ok = self.req(
            "POST",
            "/api/v1/party/invite",
            {"character_id": c_spam, "target_character_name": targets[5][2]["name"]},
            token=t_spam,
        )
        self.assertEqual(st_ok, 200)
        inv_exp_id = r_ok["data"]["invite"]["invite_id"]
        self.clock.advance(61.0)
        st_exp, r_exp = self.req(
            "POST",
            "/api/v1/party/respond",
            {"character_id": targets[5][1], "invite_id": inv_exp_id, "accept": True},
            token=targets[5][0],
        )
        self.assertEqual(st_exp, 404)
        self.assertEqual(r_exp["error"]["code"], "ERR_PARTY_INVITE_NOT_FOUND")

    def test_T_U09_B03_PartyLeaveAutoPromoteKickDisband(self) -> None:
        t1, c1, _ = self._create_hero("LUser1", "LHero1")
        t2, c2, h2 = self._create_hero("LUser2", "LHero2")
        t3, c3, h3 = self._create_hero("LUser3", "LHero3")

        self.assertEqual(self.req("POST", "/api/v1/party/create", {"character_id": c1}, token=t1)[0], 201)
        for ti, ci, hi in ((t2, c2, h2), (t3, c3, h3)):
            inv_id = self.req("POST", "/api/v1/party/invite", {"character_id": c1, "target_character_name": hi["name"]}, token=t1)[1]["data"]["invite"]["invite_id"]
            self.assertEqual(self.req("POST", "/api/v1/party/respond", {"character_id": ci, "invite_id": inv_id, "accept": True}, token=ti)[0], 200)

        # Non-leader kick/disband/invite denied with 403 ERR_NOT_PARTY_LEADER.
        st_nl, r_nl = self.req("POST", "/api/v1/party/kick", {"character_id": c2, "target_character_id": c3}, token=t2)
        self.assertEqual(st_nl, 403)
        self.assertEqual(r_nl["error"]["code"], "ERR_NOT_PARTY_LEADER")

        # Leader leaves -> c2 (oldest remaining) auto-promoted.
        st_lv, _ = self.req("POST", "/api/v1/party/leave", {"character_id": c1}, token=t1)
        self.assertEqual(st_lv, 200)
        st_me, r_me = self.req("GET", f"/api/v1/party/me?character_id={c2}", token=t2)
        self.assertEqual(st_me, 200)
        self.assertEqual(r_me["data"]["party"]["leader_character_id"], c2)
        self.assertEqual(len(r_me["data"]["party"]["members"]), 2)

        # New leader kicks c3, then disbands.
        st_k, r_k = self.req("POST", "/api/v1/party/kick", {"character_id": c2, "target_character_id": c3}, token=t2)
        self.assertEqual(st_k, 200)
        self.assertEqual(len(r_k["data"]["party"]["members"]), 1)

        st_d, _ = self.req("POST", "/api/v1/party/disband", {"character_id": c2}, token=t2)
        self.assertEqual(st_d, 200)
        st_me2, r_me2 = self.req("GET", f"/api/v1/party/me?character_id={c2}", token=t2)
        self.assertEqual(st_me2, 200)
        self.assertIsNone(r_me2["data"]["party"])

    def test_T_U09_B04_DungeonStartGroup4AndSoloGuard(self) -> None:
        t1, c1, _ = self._create_hero("DUser1", "DHero1")
        t2, c2, h2 = self._create_hero("DUser2", "DHero2")
        self.assertEqual(self.req("POST", "/api/v1/party/create", {"character_id": c1}, token=t1)[0], 201)
        inv_id = self.req("POST", "/api/v1/party/invite", {"character_id": c1, "target_character_name": h2["name"]}, token=t1)[1]["data"]["invite"]["invite_id"]
        self.req("POST", "/api/v1/party/respond", {"character_id": c2, "invite_id": inv_id, "accept": True}, token=t2)

        # Member cannot launch group4; story_solo blocked while party > 1.
        st_mem, r_mem = self.req("POST", "/api/v1/instances/dungeon/start", {"character_id": c2, "mode": "group4"}, token=t2)
        self.assertEqual(st_mem, 403)
        self.assertEqual(r_mem["error"]["code"], "ERR_NOT_PARTY_LEADER")

        st_solo, r_solo = self.req("POST", "/api/v1/instances/dungeon/start", {"character_id": c1, "mode": "story_solo"}, token=t1)
        self.assertEqual(st_solo, 409)
        self.assertEqual(r_solo["error"]["code"], "ERR_SOLO_REQUIRES_NO_PARTY")

        # Leader launches group4 -> assigns instance_id to both members.
        st_g4, r_g4 = self.req("POST", "/api/v1/instances/dungeon/start", {"character_id": c1, "mode": "group4"}, token=t1)
        self.assertEqual(st_g4, 201, r_g4)
        inst = r_g4["data"]["instance"]
        self.assertEqual(inst["mode"], "group4")
        self.assertEqual(set(inst["member_character_ids"]), {c1, c2})

        # Solo user without party can launch story_solo cleanly.
        t3, c3, _ = self._create_hero("DUser3", "DHero3")
        st_s3, r_s3 = self.req("POST", "/api/v1/instances/dungeon/start", {"character_id": c3, "mode": "story_solo"}, token=t3)
        self.assertEqual(st_s3, 201, r_s3)
        self.assertEqual(r_s3["data"]["instance"]["mode"], "story_solo")
        self.assertEqual(r_s3["data"]["instance"]["member_character_ids"], [c3])

    def test_T_U09_B05_PvPQueueFifoAndDistinctAccount(self) -> None:
        # Two characters on same account must NEVER match against each other.
        inv1 = self.create_invite(max_uses=2)
        t_same = self.register_account(inv1["invite_code"], "SameAccUser")["session_token"]
        c_same1 = self.create_char(t_same, "SameHeroOne", profession=0)["character_id"]
        c_same2 = self.create_char(t_same, "SameHeroTwo", profession=1)["character_id"]

        t_other, c_other, _ = self._create_hero("OtherPvPUser", "OtherPvPHero", profession=1)

        st1, r1 = self.req("POST", "/api/v1/pvp/queue/join", {"character_id": c_same1}, token=t_same)
        self.assertEqual(st1, 200)
        self.assertEqual(r1["data"]["status"], "queued")

        st2, r2 = self.req("POST", "/api/v1/pvp/queue/join", {"character_id": c_same2}, token=t_same)
        self.assertEqual(st2, 200)
        self.assertEqual(r2["data"]["status"], "queued")
        self.assertEqual(r2["data"]["queue_position"], 2)

        # Leave queue works for c_same2.
        st_lv, r_lv = self.req("POST", "/api/v1/pvp/queue/leave", {"character_id": c_same2}, token=t_same)
        self.assertEqual(st_lv, 200)
        self.assertTrue(r_lv["data"]["left"])

        # Distinct account joins -> FIFO matches with c_same1!
        st3, r3 = self.req("POST", "/api/v1/pvp/queue/join", {"character_id": c_other}, token=t_other)
        self.assertEqual(st3, 200, r3)
        self.assertEqual(r3["data"]["status"], "matched")
        inst_id = r3["data"]["instance"]["instance_id"]
        self.assertEqual(r3["data"]["instance"]["mode"], "pvp_1v1")

        st_poll, r_poll = self.req("GET", f"/api/v1/pvp/queue/status?character_id={c_same1}", token=t_same)
        self.assertEqual(st_poll, 200)
        self.assertEqual(r_poll["data"]["status"], "matched")
        self.assertEqual(r_poll["data"]["instance_id"], inst_id)

    def test_T_U09_B06_JoinTicketReconnectRouting(self) -> None:
        self.req(
            "POST",
            "/internal/v1/servers/register",
            {"server_address": "127.0.0.1:7788", "role": "dungeon", "capacity": 8},
            server_key=TEST_SERVER_KEY,
            server_id="srv_dungeon_01",
        )
        t1, c1, _ = self._create_hero("RecUser", "RecHero")
        st_d, r_d = self.req("POST", "/api/v1/instances/dungeon/start", {"character_id": c1, "mode": "story_solo"}, token=t1)
        self.assertEqual(st_d, 201)
        inst_id = r_d["data"]["instance"]["instance_id"]

        st_a, r_a = self.req("GET", f"/api/v1/characters/{c1}/active-assignment", token=t1)
        self.assertEqual(st_a, 200)
        self.assertEqual(r_a["data"]["assignment"]["instance_id"], inst_id)

        # Mismatched requested_instance_id -> 409 ERR_INSTANCE_MISMATCH.
        st_bad, r_bad = self.req(
            "POST",
            f"/api/v1/characters/{c1}/join-ticket",
            {"requested_instance_id": "inst_wrong_999"},
            token=t1,
        )
        self.assertEqual(st_bad, 409)
        self.assertEqual(r_bad["error"]["code"], "ERR_INSTANCE_MISMATCH")

        # Normal join-ticket auto-routes to srv_dungeon_01 & embeds inst/mode.
        st_tk, r_tk = self.req("POST", f"/api/v1/characters/{c1}/join-ticket", {}, token=t1)
        self.assertEqual(st_tk, 200, r_tk)
        self.assertEqual(r_tk["data"]["target_server_id"], "srv_dungeon_01")
        self.assertEqual(r_tk["data"]["server_address"], "127.0.0.1:7788")
        self.assertEqual(r_tk["data"]["instance_id"], inst_id)
        self.assertEqual(r_tk["data"]["mode"], "story_solo")

        verified = verify_join_ticket(
            r_tk["data"]["ticket"],
            hmac_secret=TEST_HMAC_SECRET,
            expected_server_id="srv_dungeon_01",
            now_epoch=self.clock(),
        )
        self.assertEqual(verified["inst"], inst_id)
        self.assertEqual(verified["mode"], "story_solo")

    def test_T_U09_B07_JoinTicketV1BackwardCompatibility(self) -> None:
        t1, c1, _ = self._create_hero("CompatUser", "CompatHero")
        st_tk, r_tk = self.req("POST", f"/api/v1/characters/{c1}/join-ticket", {"target_server_id": "srv_local_01"}, token=t1)
        self.assertEqual(st_tk, 200)
        verified = verify_join_ticket(
            r_tk["data"]["ticket"],
            hmac_secret=TEST_HMAC_SECRET,
            expected_server_id="srv_local_01",
            now_epoch=self.clock(),
        )
        self.assertEqual(verified["v"], 1)
        self.assertNotIn("inst", verified)
        self.assertNotIn("pty", verified)
        self.assertNotIn("mode", verified)

    def test_T_U09_B08_ServerRegisterInstanceStateAndMemberEvent(self) -> None:
        self.req(
            "POST",
            "/internal/v1/servers/register",
            {"server_address": "127.0.0.1:7799", "role": "pvp", "capacity": 4},
            server_key=TEST_SERVER_KEY,
            server_id="srv_pvp_01",
        )
        t1, c1, _ = self._create_hero("EvUser1", "EvHero1")
        t2, c2, _ = self._create_hero("EvUser2", "EvHero2")
        self.req("POST", "/api/v1/pvp/queue/join", {"character_id": c1}, token=t1)
        r_match = self.req("POST", "/api/v1/pvp/queue/join", {"character_id": c2}, token=t2)[1]
        inst_id = r_match["data"]["instance"]["instance_id"]

        st_get, r_get = self.req("GET", f"/internal/v1/instances/{inst_id}", server_key=TEST_SERVER_KEY, server_id="srv_pvp_01")
        self.assertEqual(st_get, 200)
        self.assertEqual(set(r_get["data"]["instance"]["member_character_ids"]), {c1, c2})

        self.req(
            "POST",
            f"/internal/v1/instances/{inst_id}/state",
            {"state": "Active"},
            server_key=TEST_SERVER_KEY,
            server_id="srv_pvp_01",
        )
        # Disconnect keeps assignment within 45s grace, then clears after grace expires.
        self.req(
            "POST",
            f"/internal/v1/instances/{inst_id}/member-event",
            {"character_id": c1, "event": "disconnected", "grace_seconds": 45},
            server_key=TEST_SERVER_KEY,
            server_id="srv_pvp_01",
        )
        self.assertIsNotNone(self.req("GET", f"/api/v1/characters/{c1}/active-assignment", token=t1)[1]["data"]["assignment"])
        self.clock.advance(46.0)
        self.assertIsNone(self.req("GET", f"/api/v1/characters/{c1}/active-assignment", token=t1)[1]["data"]["assignment"])

        # Completing instance clears remaining member assignments.
        self.req(
            "POST",
            f"/internal/v1/instances/{inst_id}/state",
            {"state": "Completed", "summary": {"outcome": "Win_DisconnectTimeout"}},
            server_key=TEST_SERVER_KEY,
            server_id="srv_pvp_01",
        )
        self.assertIsNone(self.req("GET", f"/api/v1/characters/{c2}/active-assignment", token=t2)[1]["data"]["assignment"])

    def test_T_U09_B09_DungeonAndPvPIdempotentRewards(self) -> None:
        t1, c1, _ = self._create_hero("RewUser", "RewHero", profession=0)
        lease, _ = self.claim_char(t1, c1)

        # Fill 80/80 bag slots first to verify Dungeon clear reward safely routes to reward_overflow.
        fill_ops = [{"op": "grant_item", "item_def_id": "EQ_HEAD_01", "quantity": 1, "allow_overflow": False} for _ in range(64)]
        self.assertEqual(self._commit(c1, lease, f"u09:fill64:{c1}", "reward_grant", fill_ops)[0], 200)
        fill_ops2 = [{"op": "grant_item", "item_def_id": "EQ_HEAD_01", "quantity": 1, "allow_overflow": False} for _ in range(16)]
        self.assertEqual(self._commit(c1, lease, f"u09:fill16:{c1}", "reward_grant", fill_ops2)[0], 200)

        d_key = f"dungeon:inst_test_001:clear:char:{c1}"
        d_ops = [
            {"op": "grant_xp", "amount": 600},
            {"op": "grant_currency", "currency_code": "gold", "amount": 250},
            {"op": "grant_item", "item_def_id": "MAT_DUNGEON_CORE_01", "quantity": 2, "allow_overflow": True},
            {"op": "grant_item", "item_def_id": "WPN_KV_U09_DUNGEON_03", "quantity": 1, "allow_overflow": True},
        ]
        st_d1, r_d1 = self._commit(c1, lease, d_key, "reward_grant", d_ops)
        self.assertEqual(st_d1, 200, r_d1)
        self.assertFalse(r_d1["data"]["idempotent_replay"])
        self.assertEqual(r_d1["data"]["wallets"]["gold"], 250)
        ovf = [it for it in r_d1["data"]["items"] if it["container"] == "reward_overflow"]
        self.assertEqual(len(ovf), 2)

        # Replay returns cached receipt with 0 duplication; payload tampering returns 409.
        st_d2, r_d2 = self._commit(c1, lease, d_key, "reward_grant", d_ops)
        self.assertEqual(st_d2, 200)
        self.assertTrue(r_d2["data"]["idempotent_replay"])
        self.assertEqual(r_d2["data"]["wallets"]["gold"], 250)

        st_tamper, r_tamper = self._commit(c1, lease, d_key, "reward_grant", [{"op": "grant_xp", "amount": 999}])
        self.assertEqual(st_tamper, 409)
        self.assertEqual(r_tamper["error"]["code"], "ERR_IDEMPOTENCY_CONFLICT")

        # PvP 1v1 XP grant (80 XP) also strictly idempotent.
        p_key = f"pvp:inst_pvp_001:result:char:{c1}"
        st_p1, r_p1 = self._commit(c1, lease, p_key, "reward_grant", [{"op": "grant_xp", "amount": 80}])
        self.assertEqual(st_p1, 200, r_p1)
        self.assertFalse(r_p1["data"]["idempotent_replay"])
        st_p2, r_p2 = self._commit(c1, lease, p_key, "reward_grant", [{"op": "grant_xp", "amount": 80}])
        self.assertEqual(st_p2, 200)
        self.assertTrue(r_p2["data"]["idempotent_replay"])

    def test_T_U09_B10_AdminInstancesZeroSecrets(self) -> None:
        t1, c1, _ = self._create_hero("AdmUser", "AdmHero")
        self.req("POST", "/api/v1/party/create", {"character_id": c1}, token=t1)
        self.req("POST", "/api/v1/instances/dungeon/start", {"character_id": c1, "mode": "story_solo"}, token=t1)

        st_no, _ = self.req("GET", "/admin/v1/instances")
        self.assertEqual(st_no, 403)

        st_ok, r_ok = self.req("GET", "/admin/v1/instances", admin_key=TEST_ADMIN_KEY)
        self.assertEqual(st_ok, 200)
        self.assertEqual(r_ok["data"]["party_count"], 1)
        self.assertEqual(len(r_ok["data"]["instances"]), 1)
        dump = str(r_ok)
        self.assertNotIn(TEST_SERVER_KEY, dump)
        self.assertNotIn(TEST_ADMIN_KEY, dump)
        self.assertNotIn(TEST_HMAC_SECRET, dump)
        self.assertNotIn(t1, dump)

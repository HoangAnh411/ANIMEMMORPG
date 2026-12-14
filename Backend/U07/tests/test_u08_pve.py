"""U08-A1 Backend automated test suite implementing Docs/U08/TEST-MATRIX.md T_U08_B01..T_U08_B05."""

from __future__ import annotations

import json
import pathlib
import unittest
from typing import Any

from Backend.U07.catalog import StaticCatalog
from Backend.U07.tests.test_u07_backend import TEST_SERVER_KEY, U07BackendTestBase


class TestU08BackendPvE(U07BackendTestBase):
    def _setup_hero(self, username: str, char_name: str, profession: int = 0) -> tuple[str, str, dict[str, Any]]:
        inv = self.create_invite(max_uses=1)
        tok = self.register_account(inv["invite_code"], username)["session_token"]
        cid = self.create_char(tok, char_name, profession=profession)["character_id"]
        lease, _ = self.claim_char(tok, cid)
        return tok, cid, lease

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

    def test_T_U08_B01_CatalogV2ParityAndSchemaV1(self) -> None:
        st, health = self.req("GET", "/api/v1/health")
        self.assertEqual(st, 200)
        self.assertEqual(health["data"]["schema_version"], 1)
        self.assertGreaterEqual(health["data"]["manifest_version"], 2)

        backend_dir = pathlib.Path(__file__).resolve().parent.parent
        v1 = StaticCatalog(backend_dir / "catalog_manifest_v1.json")
        v2 = StaticCatalog(backend_dir / "catalog_manifest_v2.json")
        self.assertEqual(v1.manifest_version, 1)
        self.assertEqual(v2.manifest_version, 2)
        self.assertEqual(v2.professions, v1.professions)
        self.assertEqual(v2.progression["xp_to_next_level"], v1.progression["xp_to_next_level"])

        # All v1 items, anchors, and quests remain strictly intact in v2.
        for item_id, item_def in v1.item_definitions.items():
            self.assertEqual(v2.item_definitions.get(item_id), item_def)
        for anchor_id, anchor_def in v1.respawn_anchors.items():
            self.assertEqual(v2.respawn_anchors.get(anchor_id), anchor_def)
        for quest_id in v1.quest_definitions:
            self.assertIn(quest_id, v2.quest_definitions)

        self.assertEqual(len(v2.item_definitions), 16)
        self.assertEqual(len(v2.quest_definitions), 7)
        self.assertEqual(len(v2.respawn_anchors), 4)
        self.assertEqual(len(v2.monster_archetypes), 4)
        self.assertEqual(len(v2.upgradeable_skill_pool(0)), 14)
        self.assertEqual(len(v2.upgradeable_skill_pool(1)), 14)
        self.assertNotIn(5000, v2.upgradeable_skill_pool(1))

    def test_T_U08_B02_SkillUpgradeAndFreeRespec(self) -> None:
        _, cid, lease = self._setup_hero("SkillUser", "SkillHero", profession=0)

        # Level 1 has 0 SP -> upgrading fails with 422 ERR_INSUFFICIENT_SKILL_POINTS.
        st0, r0 = self._commit(cid, lease, f"skill:up:no_sp:{cid}", "build_switch", [{"op": "upgrade_skill", "skill_code": 4001, "delta_rank": 1}])
        self.assertEqual(st0, 422)
        self.assertEqual(r0["error"]["code"], "ERR_INSUFFICIENT_SKILL_POINTS")

        # Grant 20,000 XP -> reaches cap Level 10 with exactly 9 SP (cap 10 enforced).
        st_xp, r_xp = self._commit(cid, lease, f"xp:cap10:{cid}", "xp_grant", [{"op": "grant_xp", "amount": 20000}])
        self.assertEqual(st_xp, 200, r_xp)
        self.assertEqual(r_xp["data"]["level"], 10)
        self.assertEqual(r_xp["data"]["skill_points_unspent"], 9)

        # Upgrade 4001 (1 -> 2 -> 3) and SpecA 4101 (1 -> 3).
        st_u1, r_u1 = self._commit(cid, lease, f"skill:up:4001:r2:{cid}", "build_switch", [{"op": "upgrade_skill", "skill_code": 4001, "delta_rank": 1}])
        self.assertEqual(st_u1, 200, r_u1)
        self.assertEqual(r_u1["data"]["skill_points_unspent"], 8)
        self.assertEqual(r_u1["data"]["skill_ranks"]["4001"], 2)

        st_u2, r_u2 = self._commit(cid, lease, f"skill:up:4001:r3:{cid}", "build_switch", [{"op": "upgrade_skill", "skill_code": 4001, "delta_rank": 1}])
        self.assertEqual(st_u2, 200, r_u2)
        self.assertEqual(r_u2["data"]["skill_points_unspent"], 7)
        self.assertEqual(r_u2["data"]["skill_ranks"]["4001"], 3)

        # Exceeding max rank 3 -> 422 ERR_SKILL_MAX_RANK.
        st_max, r_max = self._commit(cid, lease, f"skill:up:4001:r4:{cid}", "build_switch", [{"op": "upgrade_skill", "skill_code": 4001, "delta_rank": 1}])
        self.assertEqual(st_max, 422)
        self.assertEqual(r_max["error"]["code"], "ERR_SKILL_MAX_RANK")

        # Wrong profession skill or CoXa basic attack 5000 -> 400 ERR_VALIDATION.
        for bad_code in (5001, 5000, 9999):
            st_bad, r_bad = self._commit(cid, lease, f"skill:up:bad:{bad_code}:{cid}", "build_switch", [{"op": "upgrade_skill", "skill_code": bad_code, "delta_rank": 1}])
            self.assertEqual(st_bad, 400)
            self.assertEqual(r_bad["error"]["code"], "ERR_VALIDATION")

        # Upgrade SpecA replacement skill 4101 directly +2 ranks (1 -> 3).
        st_u3, r_u3 = self._commit(cid, lease, f"skill:up:4101:r3:{cid}", "build_switch", [{"op": "upgrade_skill", "skill_code": 4101, "delta_rank": 2}])
        self.assertEqual(st_u3, 200, r_u3)
        self.assertEqual(r_u3["data"]["skill_points_unspent"], 5)
        self.assertEqual(r_u3["data"]["skill_ranks"], {"4001": 3, "4101": 3})

        # Free respec restores all 9 SP and empties skill_ranks, 0 gold cost.
        st_res, r_res = self._commit(cid, lease, f"skill:respec:{cid}", "build_switch", [{"op": "respec_skills"}])
        self.assertEqual(st_res, 200, r_res)
        self.assertEqual(r_res["data"]["skill_points_unspent"], 9)
        self.assertEqual(r_res["data"]["skill_ranks"], {})
        self.assertEqual(r_res["data"]["wallets"]["gold"], 0)

    def test_T_U08_B03_EquipAtomicSwapAndProfessionGuard(self) -> None:
        _, cid_kv, lease_kv = self._setup_hero("EquipKV", "EquipHeroKV", profession=0)
        _, cid_cx, lease_cx = self._setup_hero("EquipCX", "EquipHeroCX", profession=1)

        # Grant KV weapon + 2 accessories to KiemVu.
        st_g, r_g = self._commit(cid_kv, lease_kv, f"item:grant_eq:{cid_kv}", "reward_grant", [
            {"op": "grant_item", "item_def_id": "WPN_KV_IRON_02", "quantity": 1, "allow_overflow": False},
            {"op": "grant_item", "item_def_id": "EQ_CHARM_01", "quantity": 1, "allow_overflow": False},
            {"op": "grant_item", "item_def_id": "EQ_ELITE_RING_01", "quantity": 1, "allow_overflow": False},
            {"op": "grant_item", "item_def_id": "WPN_CX_IRON_02", "quantity": 1, "allow_overflow": False},
        ])
        self.assertEqual(st_g, 200, r_g)
        wpn2_id = r_g["data"]["results"][0]["affected"][0]["item_instance_id"]
        charm_id = r_g["data"]["results"][1]["affected"][0]["item_instance_id"]
        ring_id = r_g["data"]["results"][2]["affected"][0]["item_instance_id"]
        rifle_id = r_g["data"]["results"][3]["affected"][0]["item_instance_id"]

        # Equip WPN_KV_IRON_02 -> atomically swaps WPN_KV_TRAIN_01 out of equipped[0] into bag[0].
        st_eq, r_eq = self._commit(cid_kv, lease_kv, f"item:equip_wpn2:{cid_kv}", "item_move", [{"op": "equip_item", "item_instance_id": wpn2_id}])
        self.assertEqual(st_eq, 200, r_eq)
        eq_res = r_eq["data"]["results"][0]
        self.assertEqual(eq_res["slot_index"], 0)
        self.assertTrue(eq_res["bound_to_character"])
        self.assertIsNotNone(eq_res["swapped_item_instance_id"])

        items_by_id = {it["item_instance_id"]: it for it in r_eq["data"]["items"]}
        self.assertEqual(items_by_id[wpn2_id]["container"], "equipped")
        self.assertEqual(items_by_id[wpn2_id]["slot_index"], 0)
        swapped_id = eq_res["swapped_item_instance_id"]
        self.assertEqual(items_by_id[swapped_id]["item_def_id"], "WPN_KV_TRAIN_01")
        self.assertEqual(items_by_id[swapped_id]["container"], "bag")
        self.assertEqual(items_by_id[swapped_id]["slot_index"], 0)

        # Equip both accessories without explicit target_slot -> auto-picks slot 6 then slot 7.
        st_a1, r_a1 = self._commit(cid_kv, lease_kv, f"item:equip_acc1:{cid_kv}", "item_move", [{"op": "equip_item", "item_instance_id": charm_id}])
        st_a2, r_a2 = self._commit(cid_kv, lease_kv, f"item:equip_acc2:{cid_kv}", "item_move", [{"op": "equip_item", "item_instance_id": ring_id}])
        self.assertEqual(st_a1, 200, r_a1)
        self.assertEqual(st_a2, 200, r_a2)
        self.assertEqual(r_a1["data"]["results"][0]["slot_index"], 6)
        self.assertEqual(r_a2["data"]["results"][0]["slot_index"], 7)

        # KiemVu equipping CoXa rifle -> 422 ERR_WRONG_PROFESSION.
        st_wp, r_wp = self._commit(cid_kv, lease_kv, f"item:equip_wrong:{cid_kv}", "item_move", [{"op": "equip_item", "item_instance_id": rifle_id}])
        self.assertEqual(st_wp, 422)
        self.assertEqual(r_wp["error"]["code"], "ERR_WRONG_PROFESSION")

        # CoXa equipping KiemVu sword -> 422 ERR_WRONG_PROFESSION.
        st_gx, r_gx = self._commit(cid_cx, lease_cx, f"item:grant_kv_to_cx:{cid_cx}", "item_grant", [{"op": "grant_item", "item_def_id": "WPN_KV_IRON_02", "quantity": 1}])
        self.assertEqual(st_gx, 200)
        kv_sword_id = r_gx["data"]["results"][0]["affected"][0]["item_instance_id"]
        st_w2, r_w2 = self._commit(cid_cx, lease_cx, f"item:cx_wrong:{cid_cx}", "item_move", [{"op": "equip_item", "item_instance_id": kv_sword_id}])
        self.assertEqual(st_w2, 422)
        self.assertEqual(r_w2["error"]["code"], "ERR_WRONG_PROFESSION")

    def test_T_U08_B04_OverflowClaimAndFullBagReject(self) -> None:
        _, cid, lease = self._setup_hero("OvfUser", "OvfHero", profession=0)

        # Fill all 80 bag slots: 40 + 40 unique armor items.
        st1, r1 = self._commit(cid, lease, f"item:fill_a:{cid}", "item_grant", [{"op": "grant_item", "item_def_id": "EQ_HEAD_01", "quantity": 40, "allow_overflow": False}])
        st2, r2 = self._commit(cid, lease, f"item:fill_b:{cid}", "item_grant", [{"op": "grant_item", "item_def_id": "EQ_HEAD_01", "quantity": 40, "allow_overflow": False}])
        self.assertEqual(st1, 200, r1)
        self.assertEqual(st2, 200, r2)
        first_bag_item_id = r1["data"]["results"][0]["affected"][0]["item_instance_id"]

        # Ground drop (allow_overflow=False) fails 422 ERR_INVENTORY_FULL.
        st_drop, r_drop = self._commit(cid, lease, f"drop:mob1:g1:char:{cid}", "item_grant", [{"op": "grant_item", "item_def_id": "EQ_BODY_01", "quantity": 1, "allow_overflow": False}])
        self.assertEqual(st_drop, 422)
        self.assertEqual(r_drop["error"]["code"], "ERR_INVENTORY_FULL")

        # Quest reward (allow_overflow=True) routes cleanly to reward_overflow.
        st_rew, r_rew = self._commit(cid, lease, f"reward:quest:ovf:{cid}", "reward_grant", [
            {"op": "grant_item", "item_def_id": "EQ_BODY_01", "quantity": 1, "allow_overflow": True},
        ])
        self.assertEqual(st_rew, 200, r_rew)
        ovf_item_id = r_rew["data"]["results"][0]["affected"][0]["item_instance_id"]
        self.assertEqual(r_rew["data"]["results"][0]["affected"][0]["container"], "reward_overflow")

        # Claiming from overflow while bag is still 80/80 full fails 422 and preserves the overflow item!
        st_cf, r_cf = self._commit(cid, lease, f"item:claim_fail:{cid}", "item_move", [{"op": "claim_overflow_item", "item_instance_id": ovf_item_id}])
        self.assertEqual(st_cf, 422)
        self.assertEqual(r_cf["error"]["code"], "ERR_INVENTORY_FULL")

        # Move 1 bag item to bank[0] to free bag[0], then claim_overflow_item succeeds!
        st_bk, r_bk = self._commit(cid, lease, f"item:to_bank:{cid}", "item_move", [
            {"op": "move_item", "item_instance_id": first_bag_item_id, "target_container": "bank", "target_slot_index": 0},
        ])
        self.assertEqual(st_bk, 200, r_bk)

        claim_key = f"item:claim_ok:{cid}"
        st_cok, r_cok = self._commit(cid, lease, claim_key, "item_move", [{"op": "claim_overflow_item", "item_instance_id": ovf_item_id}])
        self.assertEqual(st_cok, 200, r_cok)
        self.assertFalse(r_cok["data"]["idempotent_replay"])
        by_id = {it["item_instance_id"]: it for it in r_cok["data"]["items"]}
        self.assertEqual(by_id[ovf_item_id]["container"], "bag")
        self.assertEqual(by_id[ovf_item_id]["slot_index"], 0)

        # Idempotent replay of claim_overflow_item returns cached 200 without duplicating.
        st_rep, r_rep = self._commit(cid, lease, claim_key, "item_move", [{"op": "claim_overflow_item", "item_instance_id": ovf_item_id}])
        self.assertEqual(st_rep, 200, r_rep)
        self.assertTrue(r_rep["data"]["idempotent_replay"])

    def test_T_U08_B05_QuestChainPrereqAndFullReceiptSync(self) -> None:
        _, cid, lease = self._setup_hero("QuestUser", "QuestHero", profession=0)

        # Accepting Q_U08_02 before Q_U08_01 is rewarded -> 422 ERR_QUEST_PREREQ.
        st_skip, r_skip = self._commit(cid, lease, f"quest:skip2:{cid}", "quest_update", [
            {"op": "update_quest", "quest_def_id": "Q_U08_02", "status": "active", "progress": {}},
        ])
        self.assertEqual(st_skip, 422)
        self.assertEqual(r_skip["error"]["code"], "ERR_QUEST_PREREQ")

        # Complete & reward Q_U08_01 atomically with Hub checkpoint update, XP (level 2 + 1 SP), and gold.
        st_q1a, _ = self._commit(cid, lease, f"quest:acc1:{cid}", "quest_update", [
            {"op": "update_quest", "quest_def_id": "Q_U08_01", "status": "active", "progress": {"sprint_gate": 0}},
        ])
        self.assertEqual(st_q1a, 200)

        st_q1r, r_q1r = self._commit(cid, lease, f"reward:quest:Q_U08_01:char:{cid}", "composite", [
            {"op": "update_respawn", "respawn_anchor_id": "U08_HUB_GATE"},
            {"op": "update_quest", "quest_def_id": "Q_U08_01", "status": "rewarded", "progress": {"sprint_gate": 1, "jump_step": 1, "activate_hub_checkpoint": 1}},
            {"op": "grant_xp", "amount": 100},
            {"op": "grant_currency", "currency_code": "gold", "amount": 50},
        ])
        self.assertEqual(st_q1r, 200, r_q1r)
        self.assertEqual(r_q1r["data"]["level"], 2)
        self.assertEqual(r_q1r["data"]["skill_points_unspent"], 1)
        self.assertEqual(r_q1r["data"]["respawn_anchor_id"], "U08_HUB_GATE")
        self.assertEqual(r_q1r["data"]["respawn_map"], "/Game/AnimeMMORPG/Maps/L_U08_PvESlice")
        self.assertEqual(r_q1r["data"]["wallets"]["gold"], 50)
        self.assertEqual(len(r_q1r["data"]["quests"]), 1)
        self.assertEqual(r_q1r["data"]["quests"][0]["status"], "rewarded")

        # Cannot regress Q_U08_01 from rewarded back to active.
        st_rev, r_rev = self._commit(cid, lease, f"quest:rev1:{cid}", "quest_update", [
            {"op": "update_quest", "quest_def_id": "Q_U08_01", "status": "active", "progress": {}},
        ])
        self.assertEqual(st_rev, 400)
        self.assertEqual(r_rev["error"]["code"], "ERR_VALIDATION")

        # Now Q_U08_02 can be accepted cleanly!
        st_q2a, r_q2a = self._commit(cid, lease, f"quest:acc2:{cid}", "quest_update", [
            {"op": "update_quest", "quest_def_id": "Q_U08_02", "status": "active", "progress": {"kill_melee": 0, "collect_melee_core": 0}},
        ])
        self.assertEqual(st_q2a, 200, r_q2a)
        self.assertEqual(len(r_q2a["data"]["quests"]), 2)


if __name__ == "__main__":
    unittest.main(verbosity=2)

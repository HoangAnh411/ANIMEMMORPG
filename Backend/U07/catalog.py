"""Read-only static design catalog validator synced with Docs/U09/catalog_manifest_v3.json (100% v1/v2 compatible)."""

from __future__ import annotations

import json
import pathlib
import re
from typing import Any, Optional

from .errors import ApiError

USERNAME_RE = re.compile(r"^[A-Za-z0-9_.-]{3,24}$")
CHAR_NAME_INVALID_RE = re.compile(r"[\x00-\x1f\x7f<>\"'\\;`]")
QUEST_ID_RE = re.compile(r"^[A-Za-z0-9_.-]{3,64}$")


class StaticCatalog:
    """Immutable read-only design data catalog separated cleanly from owned persistent assets (U07.04)."""

    def __init__(self, manifest_path: Optional[pathlib.Path] = None) -> None:
        if manifest_path is None:
            base_dir = pathlib.Path(__file__).resolve().parent
            v3_path = base_dir / "catalog_manifest_v3.json"
            v2_path = base_dir / "catalog_manifest_v2.json"
            manifest_path = v3_path if v3_path.is_file() else (v2_path if v2_path.is_file() else (base_dir / "catalog_manifest_v1.json"))
        self.manifest_path = pathlib.Path(manifest_path)
        self.raw: dict[str, Any] = json.loads(self.manifest_path.read_text(encoding="utf-8"))
        self.manifest_version: int = int(self.raw["manifest_version"])
        self.account_limits: dict[str, int] = dict(self.raw["account_limits"])
        self.currencies: frozenset[str] = frozenset(self.raw["currencies"])
        self.containers: dict[str, dict[str, Any]] = dict(self.raw["containers"])
        self.appearance_bounds: dict[str, Any] = dict(self.raw["appearance_bounds"])
        self.progression: dict[str, Any] = dict(self.raw["progression"])
        self.skill_upgrade_rules: dict[str, Any] = dict(
            self.progression.get(
                "skill_upgrade_rules",
                {
                    "default_rank": 1,
                    "max_rank": 3,
                    "point_cost_per_rank": 1,
                    "allow_free_respec": True,
                    "pve_only_rank_scaling": True,
                },
            )
        )
        self.respawn_anchors: dict[str, dict[str, Any]] = dict(self.raw["respawn_anchors"])
        self.professions: dict[int, dict[str, Any]] = {
            int(k): v for k, v in self.raw["professions"].items()
        }
        self.item_definitions: dict[str, dict[str, Any]] = dict(self.raw["item_definitions"])
        self.quest_definitions: dict[str, dict[str, Any]] = dict(self.raw.get("quest_definitions", {}))
        self.monster_archetypes: dict[str, dict[str, Any]] = dict(self.raw.get("monster_archetypes", {}))
        self.dungeon_modes: dict[str, dict[str, Any]] = dict(self.raw.get("dungeon_modes", {}))
        self.pvp_1v1_rewards: dict[str, int] = {
            str(k): int(v) for k, v in dict(self.raw.get("pvp_1v1_rewards", {})).items()
        }

    def validate_username(self, username: Any) -> tuple[str, str]:
        if not isinstance(username, str):
            raise ApiError("ERR_USERNAME_INVALID")
        trimmed = username.strip()
        if not USERNAME_RE.match(trimmed):
            raise ApiError("ERR_USERNAME_INVALID")
        return trimmed, trimmed.lower()

    def validate_password(self, password: Any) -> str:
        min_len = self.account_limits["password_min_len"]
        max_len = self.account_limits["password_max_len"]
        if not isinstance(password, str) or len(password) < min_len or len(password) > max_len:
            raise ApiError("ERR_PASSWORD_WEAK")
        return password

    def validate_character_name(self, name: Any) -> tuple[str, str]:
        if not isinstance(name, str):
            raise ApiError("ERR_CHAR_NAME_INVALID")
        trimmed = name.strip()
        min_len = self.account_limits["character_name_min_len"]
        max_len = self.account_limits["character_name_max_len"]
        if len(trimmed) < min_len or len(trimmed) > max_len:
            raise ApiError("ERR_CHAR_NAME_INVALID")
        if CHAR_NAME_INVALID_RE.search(trimmed) or "  " in trimmed:
            raise ApiError("ERR_CHAR_NAME_INVALID")
        return trimmed, trimmed.casefold()

    def validate_profession(self, profession: Any) -> int:
        if isinstance(profession, bool) or not isinstance(profession, int):
            raise ApiError("ERR_PROFESSION_INVALID")
        prof = self.professions.get(profession)
        if not prof or not prof.get("playable", False):
            raise ApiError("ERR_PROFESSION_INVALID")
        return profession

    def validate_spec(self, profession: int, spec_tag: Any) -> int:
        if isinstance(spec_tag, bool) or not isinstance(spec_tag, int):
            raise ApiError("ERR_LOADOUT_INVALID", "Biến Thức không hợp lệ.")
        specs = self.professions[profession]["specs"]
        if str(spec_tag) not in specs:
            raise ApiError("ERR_LOADOUT_INVALID", "Biến Thức không thuộc nghề đang chọn.")
        return spec_tag

    def allowed_skill_pool(self, profession: int, spec_tag: int) -> set[int]:
        prof = self.professions[profession]
        pool = {int(s["code"]) for s in prof["base_skills"]}
        spec = prof["specs"][str(spec_tag)]
        for rep in spec["replacements"]:
            pool.discard(int(rep["replaces_code"]))
            pool.add(int(rep["code"]))
        return pool

    def upgradeable_skill_pool(self, profession: int) -> set[int]:
        prof = self.professions[profession]
        pool = {int(s["code"]) for s in prof["base_skills"]}
        for spec in prof["specs"].values():
            for rep in spec["replacements"]:
                pool.add(int(rep["code"]))
        basic = prof.get("basic_attack_excluded_from_slots")
        if isinstance(basic, dict) and "code" in basic:
            pool.discard(int(basic["code"]))
        return pool

    def default_slots(self, profession: int, spec_tag: int = 0) -> list[int]:
        return [int(c) for c in self.professions[profession]["specs"][str(spec_tag)]["default_slots"]]

    def starting_weapon_def_id(self, profession: int) -> str:
        return str(self.professions[profession]["starting_weapon_item_def_id"])

    def validate_loadout(self, profession: Any, spec_tag: Any, slot_codes: Any) -> tuple[int, int, list[int]]:
        prof_id = self.validate_profession(profession)
        spec_id = self.validate_spec(prof_id, spec_tag)
        if not isinstance(slot_codes, list) or len(slot_codes) != 8:
            raise ApiError("ERR_LOADOUT_INVALID", "Bộ kỹ năng phải có đúng 8 ô.")
        parsed: list[int] = []
        seen: set[int] = set()
        pool = self.allowed_skill_pool(prof_id, spec_id)
        for code in slot_codes:
            if isinstance(code, bool) or not isinstance(code, int):
                raise ApiError("ERR_LOADOUT_INVALID", "Mã kỹ năng phải là số nguyên.")
            if code in seen:
                raise ApiError("ERR_LOADOUT_INVALID", "Không được lắp trùng một kỹ năng vào hai ô.")
            if code not in pool:
                raise ApiError("ERR_LOADOUT_INVALID", f"Kỹ năng {code} không thuộc nghề hoặc Biến Thức đang chọn.")
            seen.add(code)
            parsed.append(code)
        return prof_id, spec_id, parsed

    def validate_appearance(self, appearance: Any) -> dict[str, int]:
        if appearance is None:
            appearance = {}
        if not isinstance(appearance, dict):
            raise ApiError("ERR_APPEARANCE_INVALID")
        fields = ("body_preset", "primary_tint_id", "accent_tint_id", "hair_preset")
        extra_keys = set(appearance.keys()) - set(fields)
        if extra_keys:
            raise ApiError("ERR_APPEARANCE_INVALID", "Chứa trường ngoại hình không được hỗ trợ.")
        out: dict[str, int] = {}
        for field in fields:
            val = appearance.get(field, 0)
            if isinstance(val, bool) or not isinstance(val, int):
                raise ApiError("ERR_APPEARANCE_INVALID")
            bounds = self.appearance_bounds[field]
            if val < int(bounds["min"]) or val > int(bounds["max"]):
                raise ApiError("ERR_APPEARANCE_INVALID")
            out[field] = val
        return out

    def validate_currency(self, currency_code: Any) -> str:
        if not isinstance(currency_code, str) or currency_code not in self.currencies:
            raise ApiError("ERR_VALIDATION", f"Loại tiền tệ không hợp lệ: {currency_code}")
        return currency_code

    def get_item_def(self, item_def_id: Any) -> dict[str, Any]:
        if not isinstance(item_def_id, str) or item_def_id not in self.item_definitions:
            raise ApiError("ERR_VALIDATION", f"Định nghĩa vật phẩm không tồn tại: {item_def_id}")
        return self.item_definitions[item_def_id]

    def validate_respawn_anchor(self, anchor_id: Any) -> dict[str, Any]:
        if not isinstance(anchor_id, str) or anchor_id not in self.respawn_anchors:
            raise ApiError("ERR_VALIDATION", f"Điểm hồi sinh không hợp lệ: {anchor_id}")
        return self.respawn_anchors[anchor_id]

    def validate_quest_id(self, quest_def_id: Any) -> str:
        if not isinstance(quest_def_id, str) or not QUEST_ID_RE.match(quest_def_id):
            raise ApiError("ERR_VALIDATION", "Mã nhiệm vụ không hợp lệ.")
        return quest_def_id

    def apply_xp_gain(self, level: int, xp: int, skill_points: int, gain: int) -> tuple[int, int, int]:
        """Closed-test level progression (cap 10, +1 skill point per level from 2+)."""
        cap = int(self.progression["closed_test_level_cap"])
        pts_per_lvl = int(self.progression["skill_points_per_level_from_2"])
        thresholds: dict[str, int] = self.progression["xp_to_next_level"]
        cur_lvl = level
        cur_xp = xp + gain
        cur_pts = skill_points
        while cur_lvl < cap:
            req = thresholds.get(str(cur_lvl))
            if req is None or cur_xp < int(req):
                break
            cur_xp -= int(req)
            cur_lvl += 1
            if cur_lvl >= 2:
                cur_pts += pts_per_lvl
        return cur_lvl, cur_xp, cur_pts

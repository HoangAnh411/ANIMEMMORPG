"""U09 Runtime Control Plane: Ephemeral Party (1-4), PvP 1v1 Queue & Instance Registry (U09-Q1)."""

from __future__ import annotations

import copy
import threading
import time
import uuid
from typing import Any, Callable, Optional

from .errors import ApiError
from .security import format_utc

MAX_PARTY_SIZE = 4
PARTY_INVITE_TTL_SECONDS = 60.0
PARTY_INVITE_RATE_WINDOW_SECONDS = 60.0
PARTY_INVITE_RATE_LIMIT = 5
SERVER_STALE_SECONDS = 60.0
DEFAULT_PVP_GRACE_SECONDS = 45.0

VALID_DUNGEON_MODES = frozenset({"group4", "story_solo"})
VALID_INSTANCE_STATES = frozenset({"Starting", "Active", "Completed", "Failed", "Closed"})
TERMINAL_INSTANCE_STATES = frozenset({"Completed", "Failed", "Closed"})
VALID_SERVER_ROLES = frozenset({"hub", "dungeon", "pvp"})
VALID_MEMBER_EVENTS = frozenset({"connected", "disconnected", "forfeited", "left"})


class U09CoordinationService:
    """Thread-safe in-memory coordinator for Party, PvP Queue, Servers, and Active Instances."""

    def __init__(
        self,
        *,
        clock: Callable[[], float] = time.time,
        default_server_address: str = "127.0.0.1:7777",
        default_server_id: str = "srv_local_01",
        require_registered_server: bool = False,
    ) -> None:
        self.clock = clock
        self.default_server_address = default_server_address
        self.default_server_id = default_server_id
        self.require_registered_server = require_registered_server

        self._lock = threading.RLock()
        self._parties: dict[str, dict[str, Any]] = {}
        self._char_to_party: dict[str, str] = {}
        self._invites: dict[str, dict[str, Any]] = {}
        self._invite_history: dict[str, list[float]] = {}
        self._pvp_queue: list[dict[str, Any]] = []
        self._servers: dict[str, dict[str, Any]] = {}
        self._instances: dict[str, dict[str, Any]] = {}
        self._char_to_instance: dict[str, str] = {}

    def _now(self) -> float:
        return float(self.clock())

    def _prune_locked(self, now: float) -> None:
        # 1. Expire party invites past TTL.
        expired_invites = [iid for iid, inv in self._invites.items() if float(inv["expires_at"]) <= now]
        for iid in expired_invites:
            self._invites.pop(iid, None)

        # 2. Prune stale invite rate-limit timestamps.
        cutoff = now - PARTY_INVITE_RATE_WINDOW_SECONDS
        for cid in list(self._invite_history.keys()):
            kept = [t for t in self._invite_history[cid] if t > cutoff]
            if kept:
                self._invite_history[cid] = kept
            else:
                self._invite_history.pop(cid, None)

        # 3. Expire PvP disconnect grace windows.
        for inst in self._instances.values():
            if inst["state"] in TERMINAL_INSTANCE_STATES or inst["mode"] != "pvp_1v1":
                continue
            for cid, mstatus in inst["members_status"].items():
                exp = mstatus.get("grace_expires_at")
                if exp is not None and now >= float(exp):
                    if self._char_to_instance.get(cid) == inst["instance_id"]:
                        self._char_to_instance.pop(cid, None)
                    mstatus["grace_expired"] = True
                    mstatus["grace_expires_at"] = None

    def _is_in_pvp_queue_locked(self, character_id: str) -> bool:
        return any(q["character_id"] == character_id for q in self._pvp_queue)

    def _active_instance_for_char_locked(self, character_id: str) -> Optional[dict[str, Any]]:
        inst_id = self._char_to_instance.get(character_id)
        if not inst_id:
            return None
        inst = self._instances.get(inst_id)
        if not inst or inst["state"] in TERMINAL_INSTANCE_STATES:
            self._char_to_instance.pop(character_id, None)
            return None
        return inst

    def _select_server_locked(self, role: str, now: float) -> tuple[str, str]:
        candidates: list[dict[str, Any]] = []
        for srv in self._servers.values():
            if srv["role"] != role:
                continue
            if now - float(srv["last_heartbeat"]) > SERVER_STALE_SECONDS:
                continue
            if len(srv["active_instance_ids"]) >= int(srv["capacity"]):
                continue
            candidates.append(srv)
        if candidates:
            candidates.sort(key=lambda s: (len(s["active_instance_ids"]), s["server_id"]))
            chosen = candidates[0]
            return str(chosen["server_id"]), str(chosen["address"])
        if self.require_registered_server:
            raise ApiError("ERR_NO_GAME_SERVER_AVAILABLE")
        return self.default_server_id, self.default_server_address

    def _format_party_locked(self, party: Optional[dict[str, Any]]) -> Optional[dict[str, Any]]:
        if not party:
            return None
        return {
            "party_id": party["party_id"],
            "leader_character_id": party["leader_character_id"],
            "max_size": MAX_PARTY_SIZE,
            "created_at_utc": party["created_at_utc"],
            "members": [dict(m) for m in party["members"]],
        }

    def _format_instance_locked(self, inst: Optional[dict[str, Any]]) -> Optional[dict[str, Any]]:
        if not inst:
            return None
        return {
            "instance_id": inst["instance_id"],
            "mode": inst["mode"],
            "party_id": inst["party_id"] or "",
            "server_id": inst["server_id"],
            "server_address": inst["server_address"],
            "state": inst["state"],
            "boss_combat": bool(inst["boss_combat"]),
            "member_character_ids": list(inst["member_character_ids"]),
            "members_status": copy.deepcopy(inst["members_status"]),
            "created_at_utc": inst["created_at_utc"],
            "updated_at_utc": inst["updated_at_utc"],
            "summary": dict(inst["summary"]),
        }

    # ------------------------------------------------------------------
    # Party Management (U09.01)
    # ------------------------------------------------------------------

    def create_party(self, char_info: dict[str, Any]) -> dict[str, Any]:
        cid = str(char_info["character_id"])
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            if cid in self._char_to_party:
                raise ApiError("ERR_ALREADY_IN_PARTY")
            if self._is_in_pvp_queue_locked(cid):
                raise ApiError("ERR_IN_PVP_QUEUE")
            active_inst = self._active_instance_for_char_locked(cid)
            if active_inst and active_inst["mode"] == "pvp_1v1":
                raise ApiError("ERR_INSTANCE_ALREADY_ACTIVE")

            party_id = f"pty_{uuid.uuid4().hex[:16]}"
            now_utc = format_utc(now)
            party = {
                "party_id": party_id,
                "leader_character_id": cid,
                "created_at_utc": now_utc,
                "members": [
                    {
                        "character_id": cid,
                        "account_id": str(char_info["account_id"]),
                        "name": str(char_info["name"]),
                        "profession": int(char_info["profession"]),
                        "joined_at_utc": now_utc,
                    }
                ],
            }
            self._parties[party_id] = party
            self._char_to_party[cid] = party_id
            return {"party": self._format_party_locked(party)}

    def invite_to_party(self, sender_info: dict[str, Any], target_info: dict[str, Any]) -> dict[str, Any]:
        sender_id = str(sender_info["character_id"])
        target_id = str(target_info["character_id"])
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            party_id = self._char_to_party.get(sender_id)
            if not party_id or party_id not in self._parties:
                raise ApiError("ERR_NOT_IN_PARTY")
            party = self._parties[party_id]
            if party["leader_character_id"] != sender_id:
                raise ApiError("ERR_NOT_PARTY_LEADER")
            if len(party["members"]) >= MAX_PARTY_SIZE:
                raise ApiError("ERR_PARTY_FULL")
            if sender_id == target_id or target_id in self._char_to_party:
                raise ApiError("ERR_ALREADY_IN_PARTY")
            if self._is_in_pvp_queue_locked(target_id):
                raise ApiError("ERR_IN_PVP_QUEUE")

            history = self._invite_history.setdefault(sender_id, [])
            if len(history) >= PARTY_INVITE_RATE_LIMIT:
                raise ApiError("ERR_RATE_LIMITED")

            for existing in self._invites.values():
                if existing["party_id"] == party_id and existing["to_character_id"] == target_id:
                    return {"invite": dict(existing)}

            history.append(now)
            invite_id = f"pinv_{uuid.uuid4().hex[:16]}"
            invite = {
                "invite_id": invite_id,
                "party_id": party_id,
                "from_character_id": sender_id,
                "from_name": str(sender_info["name"]),
                "to_character_id": target_id,
                "to_name": str(target_info["name"]),
                "created_at_utc": format_utc(now),
                "expires_at": now + PARTY_INVITE_TTL_SECONDS,
                "expires_at_utc": format_utc(now + PARTY_INVITE_TTL_SECONDS),
            }
            self._invites[invite_id] = invite
            return {"invite": dict(invite)}

    def respond_invite(self, char_info: dict[str, Any], invite_id: str, accept: bool) -> dict[str, Any]:
        cid = str(char_info["character_id"])
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            invite = self._invites.get(invite_id)
            if not invite or invite["to_character_id"] != cid:
                raise ApiError("ERR_PARTY_INVITE_NOT_FOUND")
            self._invites.pop(invite_id, None)

            if not accept:
                return {"accepted": False, "invite_id": invite_id, "party": None}

            party_id = invite["party_id"]
            party = self._parties.get(party_id)
            if not party:
                raise ApiError("ERR_PARTY_INVITE_NOT_FOUND")
            if cid in self._char_to_party:
                raise ApiError("ERR_ALREADY_IN_PARTY")
            if self._is_in_pvp_queue_locked(cid):
                raise ApiError("ERR_IN_PVP_QUEUE")
            if self._active_instance_for_char_locked(cid) is not None:
                raise ApiError("ERR_INSTANCE_ALREADY_ACTIVE")
            if len(party["members"]) >= MAX_PARTY_SIZE:
                raise ApiError("ERR_PARTY_FULL")

            party["members"].append(
                {
                    "character_id": cid,
                    "account_id": str(char_info["account_id"]),
                    "name": str(char_info["name"]),
                    "profession": int(char_info["profession"]),
                    "joined_at_utc": format_utc(now),
                }
            )
            self._char_to_party[cid] = party_id
            return {"accepted": True, "invite_id": invite_id, "party": self._format_party_locked(party)}

    def leave_party(self, character_id: str) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            party_id = self._char_to_party.get(character_id)
            if not party_id or party_id not in self._parties:
                raise ApiError("ERR_NOT_IN_PARTY")
            party = self._parties[party_id]
            self._char_to_party.pop(character_id, None)
            party["members"] = [m for m in party["members"] if m["character_id"] != character_id]

            if not party["members"]:
                self._disband_party_locked(party_id)
                return {"left": True, "disbanded": True, "party": None}

            if party["leader_character_id"] == character_id:
                party["leader_character_id"] = party["members"][0]["character_id"]
            return {"left": True, "disbanded": False, "party": self._format_party_locked(party)}

    def kick_member(self, leader_id: str, target_character_id: str) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            party_id = self._char_to_party.get(leader_id)
            if not party_id or party_id not in self._parties:
                raise ApiError("ERR_NOT_IN_PARTY")
            party = self._parties[party_id]
            if party["leader_character_id"] != leader_id:
                raise ApiError("ERR_NOT_PARTY_LEADER")
            if target_character_id == leader_id or self._char_to_party.get(target_character_id) != party_id:
                raise ApiError("ERR_NOT_IN_PARTY", "Mục tiêu không thuộc tổ đội.")

            target_inst = self._active_instance_for_char_locked(target_character_id)
            if target_inst and target_inst.get("boss_combat"):
                raise ApiError("ERR_INSTANCE_ALREADY_ACTIVE", "Không thể trục xuất thành viên khi đang giao tranh Boss.")

            self._char_to_party.pop(target_character_id, None)
            party["members"] = [m for m in party["members"] if m["character_id"] != target_character_id]
            return {"kicked": True, "target_character_id": target_character_id, "party": self._format_party_locked(party)}

    def disband_party(self, leader_id: str) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            party_id = self._char_to_party.get(leader_id)
            if not party_id or party_id not in self._parties:
                raise ApiError("ERR_NOT_IN_PARTY")
            party = self._parties[party_id]
            if party["leader_character_id"] != leader_id:
                raise ApiError("ERR_NOT_PARTY_LEADER")
            self._disband_party_locked(party_id)
            return {"disbanded": True, "party_id": party_id}

    def _disband_party_locked(self, party_id: str) -> None:
        party = self._parties.pop(party_id, None)
        if party:
            for m in party["members"]:
                if self._char_to_party.get(m["character_id"]) == party_id:
                    self._char_to_party.pop(m["character_id"], None)
        stale_invites = [iid for iid, inv in self._invites.items() if inv["party_id"] == party_id]
        for iid in stale_invites:
            self._invites.pop(iid, None)

    def get_party_snapshot(self, character_id: str) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            party_id = self._char_to_party.get(character_id)
            party = self._parties.get(party_id) if party_id else None
            pending = [
                {
                    "invite_id": inv["invite_id"],
                    "party_id": inv["party_id"],
                    "from_character_id": inv["from_character_id"],
                    "from_name": inv["from_name"],
                    "expires_at_utc": inv["expires_at_utc"],
                }
                for inv in self._invites.values()
                if inv["to_character_id"] == character_id
            ]
            active_inst = self._active_instance_for_char_locked(character_id)
            return {
                "party": self._format_party_locked(party),
                "pending_invites_received": pending,
                "active_instance": self._format_instance_locked(active_inst),
            }

    # ------------------------------------------------------------------
    # Dungeon Launch & PvP 1v1 Queue (U09.01, U09.04, U09.05)
    # ------------------------------------------------------------------

    def start_dungeon(self, char_info: dict[str, Any], mode: Any) -> dict[str, Any]:
        if mode not in VALID_DUNGEON_MODES:
            raise ApiError("ERR_VALIDATION", "mode phải là 'group4' hoặc 'story_solo'.")
        cid = str(char_info["character_id"])
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            party_id = self._char_to_party.get(cid)
            party = self._parties.get(party_id) if party_id else None

            if mode == "story_solo":
                if party and len(party["members"]) > 1:
                    raise ApiError("ERR_SOLO_REQUIRES_NO_PARTY")
                member_ids = [cid]
                assigned_party_id = ""
            else:
                if party:
                    if party["leader_character_id"] != cid:
                        raise ApiError("ERR_NOT_PARTY_LEADER")
                    member_ids = [str(m["character_id"]) for m in party["members"]]
                    assigned_party_id = party["party_id"]
                else:
                    member_ids = [cid]
                    assigned_party_id = ""

            for mid in member_ids:
                if self._is_in_pvp_queue_locked(mid):
                    raise ApiError("ERR_IN_PVP_QUEUE")
                if self._active_instance_for_char_locked(mid) is not None:
                    raise ApiError("ERR_INSTANCE_ALREADY_ACTIVE")

            server_id, server_addr = self._select_server_locked("dungeon", now)
            inst_id = f"inst_{uuid.uuid4().hex[:16]}"
            now_utc = format_utc(now)
            inst = {
                "instance_id": inst_id,
                "mode": mode,
                "party_id": assigned_party_id,
                "server_id": server_id,
                "server_address": server_addr,
                "state": "Starting",
                "boss_combat": False,
                "member_character_ids": list(member_ids),
                "members_status": {
                    mid: {"status": "assigned", "grace_expires_at": None, "grace_expired": False}
                    for mid in member_ids
                },
                "created_at_utc": now_utc,
                "updated_at_utc": now_utc,
                "summary": {},
            }
            self._instances[inst_id] = inst
            for mid in member_ids:
                self._char_to_instance[mid] = inst_id
            if server_id in self._servers:
                self._servers[server_id]["active_instance_ids"].append(inst_id)
            return {"instance": self._format_instance_locked(inst)}

    def join_pvp_queue(self, char_info: dict[str, Any]) -> dict[str, Any]:
        cid = str(char_info["character_id"])
        acc_id = str(char_info["account_id"])
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            party_id = self._char_to_party.get(cid)
            party = self._parties.get(party_id) if party_id else None
            if party and len(party["members"]) > 1:
                raise ApiError("ERR_ALREADY_IN_PARTY", "Hãy rời tổ đội trước khi xếp hàng PvP 1v1.")
            if self._active_instance_for_char_locked(cid) is not None:
                raise ApiError("ERR_INSTANCE_ALREADY_ACTIVE")
            if self._is_in_pvp_queue_locked(cid):
                raise ApiError("ERR_IN_PVP_QUEUE")

            # FIFO pairing with strictly distinct account_id.
            match_idx: Optional[int] = None
            for idx, opp in enumerate(self._pvp_queue):
                if opp["account_id"] != acc_id:
                    match_idx = idx
                    break

            if match_idx is None:
                self._pvp_queue.append(
                    {
                        "character_id": cid,
                        "account_id": acc_id,
                        "name": str(char_info["name"]),
                        "profession": int(char_info["profession"]),
                        "enqueued_at": now,
                    }
                )
                return {
                    "status": "queued",
                    "queue_position": len(self._pvp_queue),
                    "instance": None,
                }

            opp = self._pvp_queue.pop(match_idx)
            opp_cid = str(opp["character_id"])
            server_id, server_addr = self._select_server_locked("pvp", now)
            inst_id = f"inst_{uuid.uuid4().hex[:16]}"
            now_utc = format_utc(now)
            member_ids = [opp_cid, cid]
            inst = {
                "instance_id": inst_id,
                "mode": "pvp_1v1",
                "party_id": "",
                "server_id": server_id,
                "server_address": server_addr,
                "state": "Starting",
                "boss_combat": False,
                "member_character_ids": member_ids,
                "members_status": {
                    mid: {"status": "assigned", "grace_expires_at": None, "grace_expired": False}
                    for mid in member_ids
                },
                "created_at_utc": now_utc,
                "updated_at_utc": now_utc,
                "summary": {},
            }
            self._instances[inst_id] = inst
            for mid in member_ids:
                self._char_to_instance[mid] = inst_id
            if server_id in self._servers:
                self._servers[server_id]["active_instance_ids"].append(inst_id)
            return {
                "status": "matched",
                "queue_position": 0,
                "instance": self._format_instance_locked(inst),
            }

    def leave_pvp_queue(self, character_id: str) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            before = len(self._pvp_queue)
            self._pvp_queue = [q for q in self._pvp_queue if q["character_id"] != character_id]
            return {"left": len(self._pvp_queue) < before, "status": "idle"}

    def get_pvp_queue_status(self, character_id: str) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            inst = self._active_instance_for_char_locked(character_id)
            if inst and inst["mode"] == "pvp_1v1":
                return {
                    "status": "matched",
                    "queue_position": 0,
                    "instance_id": inst["instance_id"],
                    "server_address": inst["server_address"],
                    "target_server_id": inst["server_id"],
                    "instance": self._format_instance_locked(inst),
                }
            for idx, q in enumerate(self._pvp_queue):
                if q["character_id"] == character_id:
                    return {
                        "status": "queued",
                        "queue_position": idx + 1,
                        "instance_id": "",
                        "server_address": "",
                        "target_server_id": "",
                        "instance": None,
                    }
            return {
                "status": "idle",
                "queue_position": 0,
                "instance_id": "",
                "server_address": "",
                "target_server_id": "",
                "instance": None,
            }

    def get_active_assignment(self, character_id: str) -> Optional[dict[str, Any]]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            inst = self._active_instance_for_char_locked(character_id)
            return self._format_instance_locked(inst)

    # ------------------------------------------------------------------
    # Internal Dedicated Server & Admin APIs
    # ------------------------------------------------------------------

    def register_or_heartbeat_server(
        self,
        *,
        server_id: str,
        address: str,
        role: str,
        capacity: int = 16,
        active_instance_ids: Optional[list[str]] = None,
    ) -> dict[str, Any]:
        if role not in VALID_SERVER_ROLES:
            raise ApiError("ERR_VALIDATION", f"role máy chủ không hợp lệ: {role}")
        if not isinstance(address, str) or not address.strip():
            raise ApiError("ERR_VALIDATION", "server_address bắt buộc.")
        if isinstance(capacity, bool) or not isinstance(capacity, int) or capacity < 1 or capacity > 512:
            raise ApiError("ERR_VALIDATION", "capacity phải trong [1, 512].")

        now = self._now()
        with self._lock:
            self._prune_locked(now)
            existing = self._servers.get(server_id)
            inst_list = list(active_instance_ids) if active_instance_ids is not None else (
                list(existing["active_instance_ids"]) if existing else []
            )
            srv = {
                "server_id": server_id,
                "address": address.strip(),
                "role": role,
                "capacity": capacity,
                "active_instance_ids": inst_list,
                "last_heartbeat": now,
                "last_heartbeat_utc": format_utc(now),
            }
            self._servers[server_id] = srv
            return {
                "server_id": srv["server_id"],
                "address": srv["address"],
                "role": srv["role"],
                "capacity": srv["capacity"],
                "active_instance_count": len(srv["active_instance_ids"]),
                "last_heartbeat_utc": srv["last_heartbeat_utc"],
            }

    def get_instance(self, instance_id: str) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            inst = self._instances.get(instance_id)
            if not inst:
                raise ApiError("ERR_NOT_FOUND", "Không tìm thấy instance.")
            return {"instance": self._format_instance_locked(inst)}

    def update_instance_state(
        self,
        *,
        instance_id: str,
        state: str,
        summary: Optional[dict[str, Any]] = None,
        boss_combat: Optional[bool] = None,
    ) -> dict[str, Any]:
        if state not in VALID_INSTANCE_STATES:
            raise ApiError("ERR_VALIDATION", f"Trạng thái instance không hợp lệ: {state}")
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            inst = self._instances.get(instance_id)
            if not inst:
                raise ApiError("ERR_NOT_FOUND", "Không tìm thấy instance.")
            inst["state"] = state
            inst["updated_at_utc"] = format_utc(now)
            if isinstance(summary, dict):
                inst["summary"].update(summary)
            if boss_combat is not None:
                inst["boss_combat"] = bool(boss_combat)

            if state in TERMINAL_INSTANCE_STATES:
                inst["boss_combat"] = False
                for cid in inst["member_character_ids"]:
                    if self._char_to_instance.get(cid) == instance_id:
                        self._char_to_instance.pop(cid, None)
                srv = self._servers.get(inst["server_id"])
                if srv:
                    srv["active_instance_ids"] = [i for i in srv["active_instance_ids"] if i != instance_id]

            return {"instance": self._format_instance_locked(inst)}

    def record_member_event(
        self,
        *,
        instance_id: str,
        character_id: str,
        event: str,
        grace_seconds: float = DEFAULT_PVP_GRACE_SECONDS,
    ) -> dict[str, Any]:
        if event not in VALID_MEMBER_EVENTS:
            raise ApiError("ERR_VALIDATION", f"Sự kiện thành viên không hợp lệ: {event}")
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            inst = self._instances.get(instance_id)
            if not inst:
                raise ApiError("ERR_NOT_FOUND", "Không tìm thấy instance.")
            if character_id not in inst["members_status"]:
                raise ApiError("ERR_INSTANCE_MISMATCH", "Nhân vật không thuộc instance này.")

            mstatus = inst["members_status"][character_id]
            mstatus["status"] = event
            mstatus["updated_at_utc"] = format_utc(now)
            if event == "connected":
                mstatus["grace_expires_at"] = None
                mstatus["grace_expired"] = False
            elif event == "disconnected":
                if inst["mode"] == "pvp_1v1":
                    mstatus["grace_expires_at"] = now + max(1.0, float(grace_seconds))
            elif event in ("forfeited", "left"):
                mstatus["grace_expires_at"] = None
                if self._char_to_instance.get(character_id) == instance_id:
                    self._char_to_instance.pop(character_id, None)

            inst["updated_at_utc"] = format_utc(now)
            return {"instance": self._format_instance_locked(inst)}

    def admin_summary(self) -> dict[str, Any]:
        now = self._now()
        with self._lock:
            self._prune_locked(now)
            return {
                "party_count": len(self._parties),
                "parties": [self._format_party_locked(p) for p in self._parties.values()],
                "pvp_queue_count": len(self._pvp_queue),
                "servers": [
                    {
                        "server_id": s["server_id"],
                        "address": s["address"],
                        "role": s["role"],
                        "capacity": s["capacity"],
                        "active_instance_count": len(s["active_instance_ids"]),
                        "last_heartbeat_utc": s["last_heartbeat_utc"],
                    }
                    for s in self._servers.values()
                ],
                "instances": [self._format_instance_locked(i) for i in self._instances.values()],
            }

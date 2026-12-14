"""Unified error codes and HTTP status mappings per Docs/U07/CONTRACTS.md §2.4."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Optional


@dataclass(frozen=True)
class ErrorSpec:
    status: int
    retryable: bool
    default_message: str


ERROR_SPECS: dict[str, ErrorSpec] = {
    # 400 Bad Request
    "ERR_BAD_JSON": ErrorSpec(400, False, "Payload JSON không hợp lệ."),
    "ERR_VALIDATION": ErrorSpec(400, False, "Dữ liệu đầu vào không hợp lệ."),
    "ERR_USERNAME_INVALID": ErrorSpec(400, False, "Tên đăng nhập không hợp lệ (3–24 ký tự a-z, 0-9, _, ., -)."),
    "ERR_PASSWORD_WEAK": ErrorSpec(400, False, "Mật khẩu phải dài từ 8 đến 128 ký tự."),
    "ERR_CHAR_NAME_INVALID": ErrorSpec(400, False, "Tên nhân vật không hợp lệ (3–20 ký tự)."),
    "ERR_PROFESSION_INVALID": ErrorSpec(400, False, "Nghề không hợp lệ (chỉ cho phép Kiếm Vũ hoặc Cơ Xạ)."),
    "ERR_APPEARANCE_INVALID": ErrorSpec(400, False, "Thông số ngoại hình tạm nằm ngoài giới hạn cho phép."),
    "ERR_LOADOUT_INVALID": ErrorSpec(400, False, "Cấu hình 8 ô kỹ năng hoặc Biến Thức không hợp lệ."),
    # 401 Unauthorized
    "ERR_INVALID_CREDENTIALS": ErrorSpec(401, False, "Sai tên đăng nhập hoặc mật khẩu."),
    "ERR_SESSION_INVALID": ErrorSpec(401, False, "Phiên đăng nhập không hợp lệ."),
    "ERR_SESSION_EXPIRED": ErrorSpec(401, False, "Phiên đăng nhập đã hết hạn hoặc đã đăng xuất."),
    "ERR_TICKET_INVALID": ErrorSpec(401, False, "Join Ticket không hợp lệ hoặc sai chữ ký."),
    "ERR_TICKET_EXPIRED": ErrorSpec(401, False, "Join Ticket đã hết hạn."),
    # 403 Forbidden
    "ERR_FORBIDDEN": ErrorSpec(403, False, "Không đủ quyền truy cập endpoint này."),
    "ERR_NOT_PARTY_LEADER": ErrorSpec(403, False, "Chỉ trưởng nhóm mới có quyền thực hiện thao tác này."),
    "ERR_ACCOUNT_SUSPENDED": ErrorSpec(403, False, "Tài khoản đang bị tạm khóa."),
    "ERR_INVITE_INVALID": ErrorSpec(403, False, "Mã mời thử kín không hợp lệ hoặc đã bị thu hồi."),
    "ERR_INVITE_EXHAUSTED": ErrorSpec(403, False, "Mã mời thử kín đã hết lượt sử dụng."),
    "ERR_INVITE_EXPIRED": ErrorSpec(403, False, "Mã mời thử kín đã hết hạn."),
    # 404 Not Found
    "ERR_NOT_FOUND": ErrorSpec(404, False, "Đường dẫn không tồn tại."),
    "ERR_CHAR_NOT_FOUND": ErrorSpec(404, False, "Không tìm thấy nhân vật."),
    "ERR_ITEM_NOT_FOUND": ErrorSpec(404, False, "Không tìm thấy vật phẩm sở hữu."),
    "ERR_INVITE_NOT_FOUND": ErrorSpec(404, False, "Không tìm thấy mã mời."),
    "ERR_NOT_IN_PARTY": ErrorSpec(404, False, "Bạn hiện không thuộc tổ đội nào."),
    "ERR_PARTY_INVITE_NOT_FOUND": ErrorSpec(404, False, "Lời mời tổ đội không tồn tại hoặc đã hết hạn."),
    # 409 Conflict
    "ERR_USERNAME_TAKEN": ErrorSpec(409, False, "Tên đăng nhập đã được sử dụng."),
    "ERR_CHAR_NAME_TAKEN": ErrorSpec(409, False, "Tên nhân vật đã tồn tại."),
    "ERR_CHAR_LIMIT_REACHED": ErrorSpec(409, False, "Đã đạt giới hạn tối đa 4 nhân vật mỗi tài khoản."),
    "ERR_CHARACTER_ALREADY_ACTIVE": ErrorSpec(409, True, "Nhân vật đang hoạt động ở một phiên khác."),
    "ERR_TICKET_REPLAYED": ErrorSpec(409, False, "Join Ticket đã được sử dụng."),
    "ERR_LEASE_FENCED": ErrorSpec(409, False, "Phiên máy chủ đã lỗi thời (lease_epoch cũ)."),
    "ERR_LEASE_EXPIRED": ErrorSpec(409, False, "Lease phiên máy chủ đã hết hạn."),
    "ERR_IDEMPOTENCY_CONFLICT": ErrorSpec(409, False, "Mã chống lặp đã dùng cho nội dung giao dịch khác."),
    "ERR_ALREADY_IN_PARTY": ErrorSpec(409, False, "Nhân vật hiện đã thuộc một tổ đội khác."),
    "ERR_PARTY_FULL": ErrorSpec(409, False, "Tổ đội đã đủ tối đa 4 thành viên."),
    "ERR_SOLO_REQUIRES_NO_PARTY": ErrorSpec(409, False, "Bản cốt truyện một người yêu cầu rời tổ đội trước khi vào."),
    "ERR_IN_PVP_QUEUE": ErrorSpec(409, False, "Không thể thực hiện khi đang ở trong hàng chờ PvP 1v1."),
    "ERR_INSTANCE_ALREADY_ACTIVE": ErrorSpec(409, False, "Nhân vật đang có một phiên Dungeon hoặc PvP chưa kết thúc."),
    "ERR_INSTANCE_MISMATCH": ErrorSpec(409, False, "Join Ticket không khớp phiên Dungeon/PvP đang hoạt động."),
    # 413 Payload Too Large
    "ERR_PAYLOAD_TOO_LARGE": ErrorSpec(413, False, "Kích thước yêu cầu vượt giới hạn 64 KiB."),
    # 422 Unprocessable Entity
    "ERR_INSUFFICIENT_FUNDS": ErrorSpec(422, False, "Không đủ tiền hoặc số lượng vật phẩm."),
    "ERR_INVENTORY_FULL": ErrorSpec(422, False, "Kho đồ đã đầy."),
    "ERR_INSUFFICIENT_SKILL_POINTS": ErrorSpec(422, False, "Không đủ điểm kỹ năng chưa sử dụng."),
    "ERR_SKILL_MAX_RANK": ErrorSpec(422, False, "Kỹ năng đã đạt bậc tối đa."),
    "ERR_WRONG_PROFESSION": ErrorSpec(422, False, "Trang bị không tương thích với nghề hiện tại."),
    "ERR_QUEST_PREREQ": ErrorSpec(422, False, "Chưa hoàn thành nhiệm vụ tiên quyết."),
    "ERR_REVIVE_BOSS_LOCKED": ErrorSpec(422, False, "Không thể cứu đồng đội khi đang giao tranh Boss."),
    "ERR_REVIVE_INTERRUPTED": ErrorSpec(422, False, "Quá trình cứu đồng đội bị ngắt do sát thương hoặc di chuyển."),
    "ERR_FORBIDDEN_IN_PVP": ErrorSpec(422, False, "Không thể dùng trang bị ngoài trận, nâng bậc hay vật phẩm trong đấu trường PvP."),
    # 429 Too Many Requests
    "ERR_RATE_LIMITED": ErrorSpec(429, True, "Gửi lời mời quá nhanh — vui lòng chờ giây lát."),
    # 500 / 503
    "ERR_SCHEMA_MISMATCH": ErrorSpec(500, False, "Phiên bản cơ sở dữ liệu không tương thích với mã nguồn."),
    "ERR_INTERNAL": ErrorSpec(500, True, "Lỗi hệ thống nội bộ."),
    "ERR_NO_GAME_SERVER_AVAILABLE": ErrorSpec(503, True, "Hiện chưa có máy chủ Dungeon/PvP sẵn sàng."),
}


class ApiError(Exception):
    """Structured API error mapped directly to the U07 JSON error envelope."""

    def __init__(
        self,
        code: str,
        message: Optional[str] = None,
        *,
        status: Optional[int] = None,
        retryable: Optional[bool] = None,
        audit_severity: Optional[str] = None,
        audit_detail: Optional[dict[str, Any]] = None,
    ) -> None:
        spec = ERROR_SPECS.get(code, ERROR_SPECS["ERR_INTERNAL"])
        self.code = code if code in ERROR_SPECS else "ERR_INTERNAL"
        self.message = message or spec.default_message
        self.status = status if status is not None else spec.status
        self.retryable = retryable if retryable is not None else spec.retryable
        self.audit_severity = audit_severity
        self.audit_detail = audit_detail or {}
        super().__init__(f"{self.code}: {self.message}")

    def to_payload(self, request_id: str) -> dict[str, Any]:
        return {
            "ok": False,
            "request_id": request_id,
            "error": {
                "code": self.code,
                "message": self.message,
                "retryable": self.retryable,
            },
        }

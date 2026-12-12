# U07-A0 — Hợp Đồng Kiến Trúc, API, Lược Đồ & Giao Dịch (`U07.01`–`U07.07`)

- **Trạng thái:** `READY_FOR_REVIEW` (Đợt `U07-A0` — Hợp đồng, lược đồ & ma trận kiểm thử; **0 thay đổi C++/Content/Config/Binary**).
- **Nền nguồn:** `origin/main` = `08da7811bbf877b99d97a2452c7bf6e8e5079447` (U00–U06 khép 100%, `164/164` Automation PASS).
- **Nhánh cô lập:** `u07/a0-contracts` tại `Artifacts/U07/U07-A0/Source`.
- **Tệp đồng hành bắt buộc:** [DECISIONS.md](DECISIONS.md) · [schema_v1.sql](schema_v1.sql) · [catalog_manifest_v1.json](catalog_manifest_v1.json) · [TEST-MATRIX.md](TEST-MATRIX.md).
- **Nguồn luật ưu tiên:** [Description.md](../Description.md) → [ROADMAP.md](../ROADMAP.md) → [U05 DECISIONS.md](../U05/DECISIONS.md) → [U06 DECISIONS.md](../U06/DECISIONS.md).

---

## 1. Kiến trúc ranh giới tin cậy & Bảo mật bí mật (`U07.01`, `U07.04`, `U07.07`)

### 1.1. Bốn vùng tin cậy tách biệt tuyệt đối

| Vùng | Tiến trình / Thành phần | Kênh được phép gọi | Khóa / Chứng thực | Quyền hạn |
| :--- | :--- | :--- | :--- | :--- |
| **Client** *(Untrusted)* | `AnimeMMORPG.exe` / `-game` | `/api/v1/*` (HTTP/JSON) + UE Gameplay RPCs | `Authorization: Bearer <AccountSessionToken>` *(giữ trong RAM, không ghi vào `USaveGame`)* | Đăng ký bằng mã mời, đăng nhập/xuất, xem/tạo/xóa mềm nhân vật của chính mình, xin `JoinTicket`, gửi ý định gameplay. **Tuyệt đối không có quyền ghi tài sản/XP/tiền/đồ/build/nhiệm vụ.** |
| **Game Server** *(Trusted Gameplay Authority)* | `UnrealEditor.exe -server` *(U07–U09; `Packaged Server` trước U10 theo D5)* | `/internal/v1/*` (HTTP/JSON bất đồng bộ qua UE `HTTP` module) | `X-Server-Key` + `X-Server-Instance-Id` + `U07_TICKET_HMAC_SECRET` | Verify chữ ký `JoinTicket` ở `PreLogin`; `claim-character`, `heartbeat`, `release-character`; gửi `transactions/commit` với `IdempotencyKey` & `lease_epoch`; chạy toàn bộ luật combat/SafeZone. |
| **Backend Auth & Persistence** *(Durable Source of Truth)* | `Backend/U07/` (Python 3.13 stdlib + SQLite 3.50.4 WAL) | Nhận `/api/v1/*`, `/internal/v1/*`, `/admin/v1/*` | Sở hữu độc quyền DB, `scrypt` password hashes, token hashes, `HMAC_SECRET`, `SERVER_KEY`, `ADMIN_KEY` | Kiểm định dữ liệu theo `catalog_manifest_v1.json`, khóa cứng 1 phiên/nhân vật, thực thi giao dịch ACID nguyên tử, sổ cái kiểm toán và sao lưu/khôi phục. |
| **Internal Ops CLI** *(Localhost Only)* | `Backend/U07/admin_cli.py` | `/admin/v1/*` *(mặc định chỉ bind `127.0.0.1`)* | `X-Admin-Key` *(tách biệt với `X-Server-Key`)* | Tạo/thu hồi mã mời, tra lịch sử tài sản (`asset_ledger_entries`), tra `audit_errors`, xem/cưỡng bức nhả lease kẹt, kích hoạt sao lưu/khôi phục. |

### 1.2. Quản lý bí mật & Quy tắc ẩn thông tin (`U07.07`)
1. **Nguồn bí mật duy nhất ở phía server:** Đọc từ biến môi trường (`U07_SERVER_KEY`, `U07_ADMIN_KEY`, `U07_TICKET_HMAC_SECRET`) hoặc tệp JSON riêng ngoài `Content/` (bị `.gitignore` loại trừ và không thuộc `MapsToCook`/`DirectoriesToAlwaysCook`).
2. **Định dạng lưu trữ mật khẩu & token trong DB:**
   - Mật khẩu: `hashlib.scrypt(password_utf8, salt=16B_csprng, n=16384, r=8, p=1, dklen=32)` lưu dạng `scrypt$16384$8$1$<salt_hex>$<dk_hex>`, so sánh bằng `hmac.compare_digest`.
   - `AccountSessionToken` và `invite_code`: sinh bằng `secrets.token_urlsafe(32)`, DB chỉ lưu `SHA-256(raw_value)` dạng hex 64 ký tự; không bao giờ lưu bản rõ trong DB.
3. **Danh sách trường cấm rò rỉ (Redaction Denylist):** Mọi log client, log server, `audit_errors.summary`, `audit_errors.detail_json`, và mọi phản hồi JSON **không bao giờ** chứa `password`, `password_hash`, `token_hash`, `Authorization`, `X-Server-Key`, `X-Admin-Key`, `U07_TICKET_HMAC_SECRET`, hoặc chuỗi `JoinTicket` đầy đủ sau khi xác thực.

---

## 2. Hợp đồng API HTTP/JSON (`/api/v1/*`, `/internal/v1/*`, `/admin/v1/*`)

Mọi request có body dùng `Content-Type: application/json; charset=utf-8` (giới hạn kích thước `<= 64 KiB`). Mọi response đều có header `X-Request-Id` và bọc trong envelope thống nhất:
- **Thành công:** `{"ok": true, "request_id": "req_...", "data": { ... }}`
- **Lỗi:**
  ```json
  {
    "ok": false,
    "request_id": "req_...",
    "error": {
      "code": "ERR_CHARACTER_ALREADY_ACTIVE",
      "message": "Nhân vật đang hoạt động ở một phiên khác.",
      "retryable": true
    }
  }
  ```

### 2.1. Public Client API (`/api/v1/*`)

| Method & Path | Auth | Request Body chính | Success (`2xx`) & Quy tắc chính | Mã lỗi có thể trả |
| :--- | :---: | :--- | :--- | :--- |
| `GET /api/v1/health` | Không | — | `200` `{ "status": "ok", "schema_version": 1, "manifest_version": 1 }` | `ERR_INTERNAL` |
| `POST /api/v1/auth/register` | Không | `{ "invite_code", "username", "password", "client_version" }` | `201` `{ "account_id", "username", "session_id", "session_token", "expires_at_utc" }`. Kiểm tra & tăng `invites.used_count` + tạo `accounts` + tạo `account_sessions` **trong 1 transaction**. | `ERR_INVITE_INVALID`, `ERR_INVITE_EXHAUSTED`, `ERR_INVITE_EXPIRED`, `ERR_USERNAME_INVALID`, `ERR_USERNAME_TAKEN`, `ERR_PASSWORD_WEAK` |
| `POST /api/v1/auth/login` | Không | `{ "username", "password", "client_version" }` | `200` `{ "account_id", "username", "session_id", "session_token", "expires_at_utc" }` (TTL phiên tài khoản mặc định `24 h`). | `ERR_INVALID_CREDENTIALS`, `ERR_ACCOUNT_SUSPENDED` |
| `POST /api/v1/auth/logout` | Bearer | `{}` | `200` `{ "revoked": true }`. Đặt `revoked_at_utc` cho phiên hiện tại. | `ERR_SESSION_INVALID`, `ERR_SESSION_EXPIRED` |
| `GET /api/v1/auth/me` | Bearer | — | `200` `{ "account_id", "username", "status", "session_id", "expires_at_utc", "max_characters": 4 }`. | `ERR_SESSION_INVALID`, `ERR_SESSION_EXPIRED` |
| `GET /api/v1/characters` | Bearer | — | `200` `{ "characters": [ CharacterSummary... ] }` (chỉ các nhân vật chưa bị xóa thuộc `account_id`, kèm cờ `active_session: bool`). | `ERR_SESSION_INVALID`, `ERR_SESSION_EXPIRED` |
| `POST /api/v1/characters` | Bearer | `{ "name", "profession": 0|1, "appearance": { "body_preset", "primary_tint_id", "accent_tint_id", "hair_preset" } }` | `201` `{ "character": CharacterSnapshot }`. Nguyên tử tạo `characters` (mặc định `spec_tag=0`, 8 ô mặc định theo `catalog_manifest_v1.json`, `level=1`, `xp=0`, `respawn_anchor_id='SAFE_HUB_DEFAULT'`) + `character_wallets(gold=0)` + vũ khí tập luyện đúng nghề (`WPN_KV_TRAIN_01` hoặc `WPN_CX_TRAIN_01` ở `equipped` slot `0`) + bút toán `char_create` trong `asset_transactions` & `asset_ledger_entries`. | `ERR_CHAR_NAME_INVALID`, `ERR_CHAR_NAME_TAKEN`, `ERR_CHAR_LIMIT_REACHED`, `ERR_PROFESSION_INVALID`, `ERR_APPEARANCE_INVALID` |
| `DELETE /api/v1/characters/{character_id}` | Bearer | — | `200` `{ "deleted": true }`. Chỉ cho phép chủ tài khoản và khi nhân vật **không có lease đang hoạt động** (soft-delete đặt `deleted_at_utc`). | `ERR_CHAR_NOT_FOUND`, `ERR_FORBIDDEN`, `ERR_CHARACTER_ALREADY_ACTIVE` |
| `POST /api/v1/characters/{character_id}/join-ticket` | Bearer | `{ "target_server_id": "srv_local_01" }` | `200` `{ "ticket": "<b64url_payload>.<b64url_hmac>", "jti", "expires_at_utc", "server_address" }`. **Kiểm tra trước lease đang hoạt động (`U07-Q2`)**: nếu đã có lease sống → từ chối ngay `409 ERR_CHARACTER_ALREADY_ACTIVE`. | `ERR_CHAR_NOT_FOUND`, `ERR_FORBIDDEN`, `ERR_CHARACTER_ALREADY_ACTIVE` |

### 2.2. Internal Game Server API (`/internal/v1/*`)

Tất cả endpoint dưới đây bắt buộc gửi header `X-Server-Key` (khớp hằng thời gian) và `X-Server-Instance-Id`.

| Method & Path | Request Body chính | Success (`2xx`) & Quy tắc nguyên tử | Mã lỗi chính |
| :--- | :--- | :--- | :--- |
| `POST /internal/v1/sessions/claim-character` | `{ "jti", "character_id", "account_id", "session_id", "lease_ttl_seconds": 30 }` | `200` `{ "lease": { "lease_id", "lease_epoch", "expires_at_utc" }, "character": AuthoritativeCharacterSnapshot }`. Trong `BEGIN IMMEDIATE`: (1) xác nhận `join_tickets.jti` tồn tại, đúng `(account_id, session_id, character_id, target_server_id)`, chưa hết hạn và `consumed_at_utc IS NULL`; (2) xác nhận phiên tài khoản còn hiệu lực; (3) kiểm tra `character_leases`: nếu đã có bản ghi sống (`released_at_utc IS NULL AND expires_at_utc > now`) → `409 ERR_CHARACTER_ALREADY_ACTIVE`; (4) đánh dấu `consumed_at_utc = now`, cấp `lease_id` mới và tăng `lease_epoch = prev_epoch + 1` (khởi đầu `1`). | `ERR_FORBIDDEN`, `ERR_TICKET_INVALID`, `ERR_TICKET_REPLAYED`, `ERR_TICKET_EXPIRED`, `ERR_SESSION_EXPIRED`, `ERR_CHAR_NOT_FOUND`, `ERR_CHARACTER_ALREADY_ACTIVE` |
| `POST /internal/v1/sessions/heartbeat` | `{ "character_id", "lease_id", "lease_epoch", "lease_ttl_seconds": 30 }` | `200` `{ "lease_id", "lease_epoch", "expires_at_utc" }`. Chỉ gia hạn khi khớp đúng `(character_id, lease_id, lease_epoch, server_id)` và `released_at_utc IS NULL`. | `ERR_LEASE_FENCED`, `ERR_LEASE_EXPIRED` |
| `POST /internal/v1/sessions/release-character` | `{ "character_id", "lease_id", "lease_epoch", "reason", "respawn_update"?: { "respawn_map", "respawn_anchor_id", "last_safe_pos_cm" } }` | `200` `{ "released": true, "lease_epoch" }`. Đặt `released_at_utc = now`, `release_reason = reason` (và cập nhật checkpoint an toàn nếu kèm theo) trong cùng 1 transaction. | `ERR_LEASE_FENCED` |
| `POST /internal/v1/transactions/commit` | `{ "idempotency_key", "character_id", "lease_id", "lease_epoch", "tx_type", "reason", "operations": [ Operation... ] }` | `200` `{ "tx_id", "idempotency_key", "idempotent_replay": bool, "state_version", "build_revision", "snapshot_delta": { ... } }`. Xem chi tiết tại Mục 4. | `ERR_LEASE_FENCED`, `ERR_LEASE_EXPIRED`, `ERR_IDEMPOTENCY_CONFLICT`, `ERR_INSUFFICIENT_FUNDS`, `ERR_ITEM_NOT_FOUND`, `ERR_INVENTORY_FULL`, `ERR_LOADOUT_INVALID`, `ERR_VALIDATION` |

### 2.3. Internal Admin & Ops API (`/admin/v1/*` — Localhost Only)

Bắt buộc header `X-Admin-Key` (khác hoàn toàn `X-Server-Key`) và địa chỉ nguồn thuộc `127.0.0.1` / `::1`.

| Method & Path | Chức năng (`U07.01`, `U07.06`, `U07.07`) |
| :--- | :--- |
| `POST /admin/v1/invites` | Tạo mã mời thử kín (`max_uses`, `expires_in_hours`, `note`); trả về `invite_code` bản rõ **duy nhất một lần lúc tạo**, chỉ lưu `code_hash` & `code_hint` trong DB. |
| `GET /admin/v1/invites` · `POST /admin/v1/invites/{invite_id}/revoke` | Liệt kê trạng thái sử dụng mã mời / thu hồi mã mời ngay lập tức. |
| `GET /admin/v1/audit/characters/{character_id}/history?limit=100` | Trả về danh sách `asset_transactions` và `asset_ledger_entries` (gồm `tx_id`, `idempotency_key`, `lease_epoch`, `asset_kind`, `before_json`, `after_json`, `reason`, `created_at_utc`). |
| `GET /admin/v1/audit/errors?character_id=...&code=...&limit=100` | Truy vấn bảng `audit_errors` (đã ẩn toàn bộ bí mật). |
| `GET /admin/v1/sessions/active` · `POST /admin/v1/sessions/{character_id}/force-release` | Quan sát lease đang sống và nhả cưỡng bức khi cứu hộ sự cố (ghi nhận vào `audit_errors` mức `WARN`). |
| `POST /admin/v1/backup` | Gọi SQLite Online Backup API (`conn.backup`) tạo tệp snapshot nóng + `manifest.json` (`schema_version`, `row_counts`, `sha256`, `integrity_check`). |

### 2.4. Bảng mã lỗi chuẩn (Error Code Catalog)

| HTTP Status | `error.code` | `retryable` | Ý nghĩa chuẩn |
| :---: | :--- | :---: | :--- |
| `400` | `ERR_VALIDATION`, `ERR_USERNAME_INVALID`, `ERR_PASSWORD_WEAK`, `ERR_CHAR_NAME_INVALID`, `ERR_PROFESSION_INVALID`, `ERR_APPEARANCE_INVALID`, `ERR_LOADOUT_INVALID`, `ERR_BAD_JSON` | `false` | Dữ liệu đầu vào sai kiểu, vượt giới hạn, ngoài `catalog_manifest_v1.json` hoặc sai quy tắc 8 ô kỹ năng. |
| `401` | `ERR_INVALID_CREDENTIALS`, `ERR_SESSION_INVALID`, `ERR_SESSION_EXPIRED`, `ERR_TICKET_INVALID`, `ERR_TICKET_EXPIRED` | `false` | Sai tài khoản/mật khẩu, token hết hạn/đã thu hồi, hoặc Join Ticket hỏng chữ ký/quá hạn `30 s`. |
| `403` | `ERR_FORBIDDEN`, `ERR_ACCOUNT_SUSPENDED`, `ERR_INVITE_INVALID`, `ERR_INVITE_EXHAUSTED`, `ERR_INVITE_EXPIRED` | `false` | Không đủ quyền (ví dụ client gọi `/internal/v1/*`), sai khóa server/admin, hoặc mã mời không hợp lệ/hết lượt. |
| `404` | `ERR_CHAR_NOT_FOUND`, `ERR_ITEM_NOT_FOUND`, `ERR_INVITE_NOT_FOUND` | `false` | Đối tượng không tồn tại hoặc đã bị xóa mềm. |
| `409` | `ERR_USERNAME_TAKEN`, `ERR_CHAR_NAME_TAKEN`, `ERR_CHAR_LIMIT_REACHED` | `false` | Xung đột duy nhất tên đăng nhập/tên nhân vật hoặc đã đạt trần `4` nhân vật/tài khoản. |
| `409` | `ERR_CHARACTER_ALREADY_ACTIVE` | `true` | Nhân vật đang có phiên hoạt động sống (`U07-Q2` Strict Reject); thử lại sau khi phiên cũ thoát hoặc hết TTL. |
| `409` | `ERR_TICKET_REPLAYED`, `ERR_LEASE_FENCED`, `ERR_LEASE_EXPIRED`, `ERR_IDEMPOTENCY_CONFLICT` | `false` | Ticket đã bị dùng lại, server gửi ghi bằng `lease_epoch` cũ/hết hạn, hoặc tái sử dụng `idempotency_key` với payload khác `request_hash`. |
| `422` | `ERR_INSUFFICIENT_FUNDS`, `ERR_INVENTORY_FULL` | `false` | Không đủ tiền/số lượng tiêu hao, hoặc kho đầy đối với lệnh không cho phép tràn. |
| `500` / `503` | `ERR_SCHEMA_MISMATCH`, `ERR_INTERNAL` | `true` | Lỗi phiên bản DB hoặc lỗi nội bộ đã ẩn chi tiết; sự cố gốc được ghi đầy đủ vào `audit_errors`. |

---

## 3. Giao thức Join Ticket & Khóa 1 Phiên/Nhân vật (`U07.04`)

### 3.1. Cấu trúc Join Ticket (chống giả mạo & không chặn `PreLogin`)
- **Định dạng:** `<base64url(canonical_json_payload)>.<base64url(HMAC_SHA256(secret, payload_b64))>`
- **Payload tối thiểu:**
  ```json
  {
    "v": 1,
    "jti": "uuid-v4",
    "acc": "account-uuid",
    "sid": "session-uuid",
    "cid": "character-uuid",
    "srv": "srv_local_01",
    "iat": 1797070000,
    "exp": 1797070030
  }
  ```
- **Xác thực 2 pha trên UE Dedicated Server (0 ms blocking trên `PreLogin`):**
  1. **`PreLogin` (đồng bộ, `< 0,1 ms`):** Đọc tham số URL `?JoinTicket=...`, kiểm tra cấu trúc, `HMAC-SHA256` hằng thời gian với `U07_TICKET_HMAC_SECRET`, kiểm tra `srv == ServerInstanceId` và `now <= exp + 2 s` (sai số đồng hồ tối đa 2 s). Nếu sai → gán `ErrorMessage` từ chối ngay trước khi tạo `PlayerController`.
  2. **`PostLogin` (bất đồng bộ qua `FHttpModule`):** Giữ `PlayerController` ở trạng thái `PendingHydration` (chưa cho điều khiển combat/di chuyển) → gửi `POST /internal/v1/sessions/claim-character`.
     - Nếu `200 OK`: lưu `(lease_id, lease_epoch, character_snapshot)` trên server state của controller, hydrate `AU01Character` + `UU02CombatComponent` + `FU07RepCharacterIdentity`, khởi chạy timer `heartbeat` mỗi `10 s` (TTL `30 s`), sau đó mở quyền chơi.
     - Nếu lỗi (`ERR_CHARACTER_ALREADY_ACTIVE`, `ERR_TICKET_REPLAYED`, lỗi mạng/timeout): gọi `GameSession->KickPlayer(...)` với lý do rõ ràng, **không tạo pawn sống sót**.
  3. **`Logout`:** Gửi `POST /internal/v1/sessions/release-character` bất đồng bộ để nhả lease ngay lập tức (không phải chờ hết TTL `30 s`).

### 3.2. Fencing Token (`lease_epoch`)
- Mỗi lần `claim-character` thành công trên một `character_id`, `lease_epoch` tăng thêm `+1` (`1 → 2 → 3...`).
- Nếu Dedicated Server A bị đóng băng hoặc ngắt mạng quá `30 s`, lease hết hạn; Dedicated Server B (hoặc server sau khởi động lại) claim được `lease_epoch = 2`. Mọi request muộn từ Server A mang `lease_epoch = 1` đều bị Backend từ chối nguyên tử `409 ERR_LEASE_FENCED` (và Server A khi nhận `ERR_LEASE_FENCED` phải lập tức kick client cục bộ để tránh lệch trạng thái).

---

## 4. Hợp đồng Giao dịch Nguyên tử & Chống Thực Hiện Lặp (`U07.05`)

### 4.1. Quy ước đặt khóa `IdempotencyKey` xác định (Deterministic)
Mọi giao dịch ghi tài sản/tiến trình bắt buộc có `idempotency_key` dài `8..160` ký tự được sinh xác định từ **nguồn sự kiện**, không dùng UUID ngẫu nhiên mới ở mỗi lần retry:
- Tạo nhân vật: `char_create:<character_id>`
- Thưởng trận/encounter/nhiệm vụ: `reward:<source_type>:<source_id>:char:<character_id>` *(ví dụ `reward:encounter:<enc_uuid>:char:<char_uuid>` hoặc `reward:quest:Q_U08_01:char:<char_uuid>`)*
- Đổi build tại Safe Zone: `build:<character_id>:rev:<next_build_revision>`
- Cập nhật điểm hồi sinh: `respawn:<character_id>:seq:<monotonic_seq>`
- Tiêu thụ/di chuyển vật phẩm: `item:<action>:<server_event_id>:char:<character_id>`

### 4.2. Thuật toán thực thi `POST /internal/v1/transactions/commit` trong `BEGIN IMMEDIATE`
1. Xác thực `X-Server-Key` và `X-Server-Instance-Id` ở tầng middleware.
2. Tính `request_hash = SHA256(canonical_json({ character_id, tx_type, reason, operations }))` *(cố ý không đưa `lease_id`/`lease_epoch` vào `request_hash` để khi server khởi động lại, nhận lease mới rồi gửi lại đúng yêu cầu thưởng cũ vẫn khớp `request_hash`)*.
3. Mở transaction SQLite **`BEGIN IMMEDIATE`**.
4. **Kiểm tra Active Lease & Fencing trước:** Xác nhận `character_leases` của `character_id` đang sống (`released_at_utc IS NULL AND expires_at_utc > now`) và khớp tuyệt đối `(lease_id, lease_epoch, server_id)`. Nếu sai → `ROLLBACK`, trả `409 ERR_LEASE_FENCED` hoặc `409 ERR_LEASE_EXPIRED`. *(Bảo đảm server treo/server lạ chưa nắm lease hợp lệ không bao giờ được ghi hay đọc replay).*
5. **Kiểm tra Idempotency:**
   - Truy vấn `asset_transactions WHERE idempotency_key = ?`.
   - Nếu **đã tồn tại**:
     - Nếu `stored.request_hash != request_hash` hoặc `stored.character_id != character_id`: `ROLLBACK`, ghi `audit_errors(SECURITY, ERR_IDEMPOTENCY_CONFLICT)` ở giao dịch audit riêng và trả `409 ERR_IDEMPOTENCY_CONFLICT`.
     - Nếu **khớp hoàn toàn**: `ROLLBACK` (không ghi thêm gì) và trả ngay `200 OK` với `response_json` đã lưu kèm `"idempotent_replay": true` (**0 biến động tài sản, 0 ghi thêm ledger**).
6. **Thực thi toàn bộ danh sách `operations[]` theo thứ tự** (nếu bất kỳ thao tác nào vi phạm ràng buộc → `ROLLBACK` toàn bộ, **0 trạng thái nửa vời**):
   - `grant_currency { currency_code, amount > 0 }` → cộng `character_wallets.balance`.
   - `spend_currency { currency_code, amount > 0 }` → kiểm tra `balance >= amount` (thiếu → `422 ERR_INSUFFICIENT_FUNDS`), trừ số dư.
   - `grant_item { item_def_id, quantity > 0, allow_overflow: bool, bound?: bool, instance_meta?: {} }`:
     - Nếu là `quest_item` → đặt vào `quest_bag` (không chiếm ô túi thường, theo [Description.md §11](../Description.md)).
     - Nếu xếp chồng (`max_stack > 1`) → gom vào stack hiện có trong `bag` trước khi chiếm ô trống đầu tiên (`0..79`).
     - Nếu hết ô trống trong `bag`: khi `allow_overflow == true` (mặc định cho mọi thưởng `reward_grant` theo [Description.md §11](../Description.md)) → tự động chuyển vào `container = 'reward_overflow', slot_index = NULL` (không hết hạn, không tự xóa); ngược lại → `422 ERR_INVENTORY_FULL`.
   - `consume_item { item_instance_id, quantity > 0 }` → kiểm tra sở hữu & số lượng đủ; giảm `quantity` hoặc xóa bản thể nếu về `0`.
   - `move_item { item_instance_id, target_container, target_slot_index }` → kiểm tra hợp lệ container/slot/nghề nếu trang bị (`equipped`), gắn `bound_to_character = 1` khi trang bị lần đầu với món `bind_on_equip = true` ([Description.md §17](../Description.md)).
   - `grant_xp { amount > 0 }` → cộng `xp`, tính lên cấp theo bảng `progression` (kẹp trần `closed_test_level_cap = 10` trong bản thử kín), cộng `+1` `skill_points_unspent` cho mỗi cấp tăng từ cấp `2` trở đi ([Description.md §10](../Description.md)).
   - `update_build { profession, spec_tag, slot_codes[8], expected_build_revision }` → kiểm tra `profession ∈ {0,1}`, `spec_tag ∈ {0,1,2}`, đúng `8` ô không trùng thuộc `AllowedPool(profession, spec_tag)` từ `catalog_manifest_v1.json`, tăng `build_revision`.
   - `update_quest { quest_def_id, status, progress }` → upsert `character_quests` (chặn chuyển ngược từ `rewarded`).
   - `update_respawn { respawn_map, respawn_anchor_id, last_safe_pos_cm }` → kiểm tra `respawn_anchor_id` tồn tại trong `catalog_manifest_v1.json`.
7. Tăng `characters.state_version += 1`, `updated_at_utc = now`.
8. Ghi đúng 1 dòng `asset_transactions` (kèm `response_json` đầy đủ) và các dòng `asset_ledger_entries` (ghi rõ `before_json`, `delta_json`, `after_json`, `reason`) **trong cùng transaction**.
9. `COMMIT` (bền đĩa nhờ `PRAGMA synchronous = FULL`) → trả `200 OK` với `"idempotent_replay": false`.

> **Bất biến cổng U07 (tắt server giữa lúc thưởng):**
> - Nếu Game Server bị `taskkill /F` **trước bước 9 (`COMMIT`)**: SQLite WAL tự rollback, gửi lại `IdempotencyKey` sau khi đăng nhập lại (dưới lease mới) sẽ qua bước 4, chưa thấy key ở bước 5 và thực thi sạch 1 lần → **0 mất tài sản**.
> - Nếu Game Server bị `taskkill /F` **sau bước 9 (`COMMIT`)** trước khi nhận HTTP `200`: sau khi server bật lại và người chơi đăng nhập lại (claim `lease_epoch` mới), yêu cầu gửi lại đúng `IdempotencyKey` qua bước 4 (lease mới hợp lệ), khớp `request_hash` ở bước 5 → trả `200 OK (idempotent_replay: true)` với đúng kết quả gốc → **0 nhân đôi tài sản**.

---

## 5. Lược đồ Version, Migration, Sao lưu & Khôi phục (`U07.06`)

1. **Schema Versioning & Migration:**
   - Thư mục `Backend/U07/migrations/` chứa các script SQL có đánh số tăng dần: `0001_initial.sql` (khớp nguyên byte [schema_v1.sql](schema_v1.sql)), `0002_...` cho các phiên bản sau.
   - Khi khởi động, migration runner so sánh `MAX(schema_migrations.version)` với `APP_SCHEMA_VERSION`:
     - Nếu DB mới hơn code (`db_version > app_version`) → từ chối khởi động ngay (`ERR_SCHEMA_MISMATCH`), không làm hỏng DB.
     - Nếu checksum của một migration đã chạy không khớp tệp SQL hiện tại → từ chối khởi động ngay.
     - Nếu có migration mới (`db_version < app_version`) → thực thi từng bản trong transaction nguyên tử + ghi `schema_migrations`.
2. **Sao lưu nóng (Hot Online Backup):**
   - Dùng `sqlite3.Connection.backup(target_conn)` ngay khi dịch vụ đang phục vụ, tạo `<out_dir>/backup_<UTC>.sqlite` + `manifest.json` ghi: `schema_version`, `created_at_utc`, `sha256`, `bytes`, `integrity_check` (`PRAGMA integrity_check == "ok"`), `row_counts` từng bảng.
3. **Khôi phục an toàn (Verified Offline Restore):**
   - Bước 1: Kiểm chứng `sha256` khớp `manifest.json` và `PRAGMA integrity_check == "ok"` trên tệp backup.
   - Bước 2: Xác nhận dịch vụ Backend đã dừng (tránh tráo file đang mở).
   - Bước 3: Lưu bản dự phòng tệp DB hiện tại (nếu có), **xóa sạch các tệp `-wal` và `-shm` cũ** của DB đích, copy tệp backup sang DB đích, kiểm tra lại `sha256` & `integrity_check`.
   - Bước 4: Khởi động lại Backend (tự chạy migration tiến nếu khôi phục từ bản backup có `schema_version` cũ hơn) và xác nhận `GET /api/v1/health` + dữ liệu nhân vật khớp bản sao lưu.

---

## 6. Hợp đồng Tích hợp Unreal Engine (`U07-B` & `U07-C`)

1. **Tách bạch cấu hình cục bộ vs dữ liệu online:**
   - `UU01SettingsSubsystem` / `UU01ControlSave` ([U01Settings.h](../../Source/AnimeMMORPG/U01/U01Settings.h)) giữ nguyên 100% vai trò lưu phím/camera cục bộ.
   - Chế độ U07 là **opt-in tường minh**: chỉ kích hoạt khi có `-U07BackendUrl=http://127.0.0.1:<port>` (hoặc người dùng mở màn hình Đăng nhập U07 từ `L_Boot`). Toàn bộ `164/164` Automation U00–U06 và `3/3` Map Smoke không gọi mạng.
2. **Module mới duy nhất:** Thêm `"HTTP"` vào `PrivateDependencyModuleNames` trong `Source/AnimeMMORPG/AnimeMMORPG.Build.cs`; **`0` plugin mới** trong `AnimeMMORPG.uproject`.
3. **Cấu trúc mã nguồn `Source/AnimeMMORPG/U07/`:**
   - `U07PersistenceTypes.h/.cpp`: Struct thuần C++ (`FU07AppearanceSpec`, `FU07CharacterSnapshot`, `FU07WalletEntry`, `FU07ItemInstance`, `FU07QuestRecord`, `FU07JoinTicketPayload`, `FU07TransactionRequest`, `FU07ApiError`), canonical JSON encoder/decoder, và bộ kiểm tra chữ ký `HMAC-SHA256` thuần C++ (test được hoàn toàn trong Automation headless không cần mở server!).
   - `U07BackendSubsystem.h/.cpp` (`UGameInstanceSubsystem`): Gọi bất đồng bộ `/api/v1/*` ở phía Client và `/internal/v1/*` ở phía Dedicated Server (`HasAuthority()` + đọc bí mật chỉ từ biến môi trường server).
   - `U07AuthFlowWidgets.h/.cpp`: Bộ UI C++ UMG thuần cho Đăng nhập / Đăng ký mã mời / Chọn & Tạo nhân vật (tên + ngoại hình tạm blockout + chọn nghề Kiếm Vũ / Cơ Xạ + trạng thái lỗi rõ ràng từ `error.code`).
   - Móc tích hợp gọn vào `AU03EncounterGameMode`, `AU01Character`, và `UU02CombatComponent`:
     - `AU01Character` bổ sung `FU07RepCharacterIdentity` (`CharacterName`, `Level`, `Appearance` blockout tint/preset — `0` tác động chỉ số/capsule/hurtbox).
     - `UU02CombatComponent` bổ sung `HydrateLoadoutFromPersistence(...)` (chỉ gọi trên Server khi `claim-character` thành công, vẫn qua `FLoadoutState::ValidateSlots`) và sự kiện `OnBuildSwitchCommitted` sau khi `ApplyBuildSwitchClean` thành công tại Safe Zone để Server commit `update_build` lên Backend.
     - Móc `RewardProbe` / `EncounterReward` chỉ có trên Server để phát giao dịch thưởng nguyên tử (`gold` + `MAT_SCRAP_IRON_01` + `xp`) kèm `IdempotencyKey` xác định phục vụ cổng kiểm chứng `U07-C` (và tái dùng trực tiếp cho `U08` nhiệm vụ/drop).

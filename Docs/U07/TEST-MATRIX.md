# U07 — Ma Trận Kiểm Thử & Cổng Nghiệm Thu (`U07-A1` → `U07-C`)

Mọi đợt triển khai có chạm mã nguồn Unreal (`U07-B`, `U07-C`) đều bắt buộc chạy **full hồi quy `164/164` bài Automation U00–U06** (`0` fail) cộng thêm bộ kiểm thử mới của U07 trên clone cô lập từ `origin/main` (toolchain cố định `LocalSDK` MSVC `14.51.36231`, `-NoHotReloadFromIDE`), kèm raw logs, `hashes.json` và bảo toàn toàn bộ failed/invalid runs.

---

## 1. Đợt `U07-A1` — Dịch vụ Backend Độc lập & Admin CLI (`0` sửa C++ UE)

Chạy hoàn toàn độc lập bằng `python -m unittest` trên DB SQLite WAL cô lập trong thư mục tạm của đợt:

| Mã Test (`tests/test_u07_*.py`) | Hạng mục Roadmap | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `T_A1_01_InviteAndRegister` | `U07.01` | Đăng ký thành công với mã mời hợp lệ; `used_count` tăng nguyên tử; từ chối mã sai (`ERR_INVITE_INVALID`), hết lượt (`ERR_INVITE_EXHAUSTED`), hết hạn (`ERR_INVITE_EXPIRED`), đã thu hồi; từ chối trùng `username` bất kể hoa/thường (`ERR_USERNAME_TAKEN`); mật khẩu lưu dạng `scrypt`, không bản rõ trong DB. |
| `T_A1_02_AuthSessionAndRBAC` | `U07.01`, `U07.07` | Login trả bearer token (DB chỉ lưu SHA-256); `logout` thu hồi ngay; client không bao giờ gọi được `/internal/v1/*` (`403 ERR_FORBIDDEN`) hoặc `/admin/v1/*`; sai `X-Server-Key` hoặc dùng `X-Server-Key` gọi `/admin/v1/*` bị chặn. |
| `T_A1_03_CharacterCreateAndLimits` | `U07.02`, `U07.04` | Tạo nhân vật Kiếm Vũ (`0`) và Cơ Xạ (`1`) tự khởi tạo nguyên tử 8 ô mặc định (`catalog_manifest_v1.json`), ví `gold=0`, vũ khí tập luyện `WPN_KV_TRAIN_01`/`WPN_CX_TRAIN_01` ở slot `0`, ledger `char_create`; từ chối `profession=2` (`Monster`), từ chối tên trùng không phân biệt hoa/thường, chặn nhân vật thứ 5 (`ERR_CHAR_LIMIT_REACHED`), chặn `appearance` ngoài biên. |
| `T_A1_04_SingleSessionLeaseAndFencing` | `U07.04` | Cấp `JoinTicket` ký HMAC-SHA256; `claim-character` tiêu thụ `jti` đúng 1 lần (gửi lại cùng `jti` → `ERR_TICKET_REPLAYED`); yêu cầu `join-ticket` hoặc `claim-character` thứ 2 khi lease đang sống bị chặn cứng `409 ERR_CHARACTER_ALREADY_ACTIVE` (`U07-Q2`); heartbeat gia hạn lease; sau hết TTL hoặc `release-character` thì claim mới thành công với `lease_epoch = 2`; mọi lệnh ghi/heartbeat bằng `lease_epoch = 1` bị từ chối `409 ERR_LEASE_FENCED`. |
| `T_A1_05_AtomicTxAndIdempotency` | `U07.05` | Giao dịch tổ hợp (`grant_currency` + `grant_item` + `grant_xp` + `update_quest`) commit nguyên tử; lỗi ở thao tác giữa (ví dụ `spend_currency` thiếu tiền hoặc `item_def_id` sai) rollback **100%** thao tác trước đó (`0` thay đổi nửa vời); gửi lặp cùng `IdempotencyKey` + cùng payload (kể cả dưới `lease_epoch` mới sau khi restart!) trả `200 OK (idempotent_replay=true)` với **0 nhân tài sản**; gửi cùng `IdempotencyKey` nhưng khác payload trả `409 ERR_IDEMPOTENCY_CONFLICT` + ghi `audit_errors`. |
| `T_A1_06_InventoryOverflowAndBuildSync` | `U07.03`, `U07.04` | Xếp chồng vật liệu tối đa `999/ô`; lấp đầy `80` ô `bag` → thưởng (`allow_overflow=true`) tự định tuyến vào `reward_overflow` (không hết hạn, `slot_index=NULL`), lệnh `allow_overflow=false` trả `422 ERR_INVENTORY_FULL`; `quest_item` vào `quest_bag` không chiếm ô `bag`; `update_build` chấp nhận 8 ô hợp lệ của Kiếm Vũ/Cơ Xạ + Biến Thức `SpecA/SpecB`, từ chối trùng ô hoặc kỹ năng sai nghề/sai Biến Thức (`ERR_LOADOUT_INVALID`). |
| `T_A1_07_ConcurrencyRaces` | `U07.01`, `U07.04`, `U07.05` | Chạy song song đa luồng (16 luồng): (a) đổi 1 mã mời `max_uses=1` → đúng 1 thành công; (b) claim đồng thời 1 `character_id` → đúng 1 nắm lease; (c) gửi đồng thời 16 bản sao cùng `IdempotencyKey` → số dư & vật phẩm chỉ tăng đúng 1 lần; (d) 16 giao dịch tiêu tiền đồng thời không bao giờ tạo số dư âm. |
| `T_A1_08_MigrationsAndBackupRestore` | `U07.06` | Chạy migration `v1 → v2` thử nghiệm (giữ toàn vẹn dữ liệu `v1`); phát hiện sai checksum & DB mới hơn code (`ERR_SCHEMA_MISMATCH`); sao lưu nóng khi đang có truy cập → kiểm chứng `manifest.json` (`sha256` + `integrity_check=ok`) → thay đổi/phá hủy DB sống → khôi phục sạch (xóa `-wal`/`-shm` cũ) → đối chiếu khớp 100% tài sản & sổ cái; xác minh trigger cấm `UPDATE`/`DELETE` trên `asset_ledger_entries`. |
| `T_A1_09_AdminAuditAndSecretRedaction` | `U07.07` | Admin CLI tra cứu đủ lịch sử tài sản (`before`/`delta`/`after`) và `audit_errors`; quét toàn bộ response, log dịch vụ và bảng `audit_errors` khẳng định **0 xuất hiện** `password`, `password_hash`, `token_hash`, `X-Server-Key`, `X-Admin-Key`, `U07_TICKET_HMAC_SECRET`. |

---

## 2. Đợt `U07-B` — Tích hợp UE Dedicated Server, Client UI & Lưu bền Build U06 (`U07.01–U07.04`)

| Mã Test / Cổng | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `AnimeMMORPG.U07.B.TypesJsonAndTicketHmac` | `U07.01`, `U07.04` | Headless Automation C++: round-trip JSON `FU07CharacterSnapshot`, `FU07TransactionRequest`, `FU07ApiError`; kiểm tra verifier `HMAC-SHA256` trong C++ chấp nhận ticket hợp lệ và từ chối ticket sửa byte, sai `srv`, hết hạn `exp` (0 gọi mạng). |
| `AnimeMMORPG.U07.B.BuildHydrationAndCosmeticZeroImpact` | `U07.02`, `U07.03` | Headless Automation C++: nạp snapshot Cơ Xạ (`SpecB`) và Kiếm Vũ (`SpecA`) vào `UU02CombatComponent` không cần qua SafeZone lúc khởi tạo login, vẫn chặn loadout hỏng; đổi mọi tổ hợp `FU07AppearanceSpec` khẳng định `MaxHP`, `AttackFactor`, capsule half-height/radius và hurtbox **không đổi 0%**. |
| `AnimeMMORPG.U07.B.OptInZeroRegressionGuard` | Bảo toàn `U00–U06` | Khẳng định khi không có `-U07BackendUrl=`, toàn bộ **`164/164`** bài Automation U00–U06 PASS `0` lỗi và `UU01SettingsSubsystem` cục bộ không bị ảnh hưởng. |
| **Build + Package + 3/3 Smoke Gate** | U00–U06 Parity | Build sạch Editor DLL + Game Win64 (`LocalSDK`, `-NoHotReloadFromIDE`) + `BuildCookRun` Package Win64 (`0` plugin mới trong `.uproject`) + `3/3` Map Smoke PASS (`L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`). |
| **Live Dedicated + 2 Client Gate (`U07-B/NetAuth`)** | `U07.01–U07.04` | Chạy thật `Backend/U07` + `UnrealEditor.exe -server` + 2 client `-game`: (1) đăng ký bằng mã mời, tạo 2 nhân vật (Kiếm Vũ & Cơ Xạ) với ngoại hình tạm khác nhau; (2) vào server, đổi Biến Thức & 8 ô trong Safe Zone (`[K]`) → `Logout` → đăng nhập lại kiểm chứng **build & nghề & ngoại hình giữ nguyên 100%** từ DB; (3) Client B đăng nhập cùng nhân vật khi Client A đang online bị chặn cứng `ERR_CHARACTER_ALREADY_ACTIVE` và không tạo pawn thứ 2. |

---

## 3. Đợt `U07-C` — Cổng Thảm họa, Sao lưu/Khôi phục & Khép Hồ sơ U07 (`U07.05–U07.07`)

| Cổng kiểm chứng trực tiếp (Live `Backend + Dedicated Server + Client`) | Tiêu chí PASS bắt buộc |
| :--- | :--- |
| **Gate C1 — Sập Server TRƯỚC Commit giữa lúc thưởng (`U07.05`)** | Kích hoạt thưởng (`+250 gold`, `+5 MAT_SCRAP_IRON_01`, `+120 XP`) với `IdempotencyKey = K_BEFORE` cùng cờ test non-Shipping dừng trước commit → `taskkill /F` Dedicated Server → khởi động lại server → người chơi đăng nhập lại & gửi lại `K_BEFORE` → số dư tăng đúng `+250`, vật phẩm đúng `+5`, XP đúng `+120`, ledger đúng `1` giao dịch (**0 mất tài sản, 0 nửa vời**). |
| **Gate C2 — Sập Server NGAY SAU Commit giữa lúc thưởng (`U07.05`)** | Kích hoạt thưởng với `IdempotencyKey = K_AFTER` cùng cờ test non-Shipping kill ngay sau Backend `COMMIT` (trước khi Game Server áp/báo client) → `taskkill /F` Dedicated Server → khởi động lại server (cấp `lease_epoch` mới) → người chơi đăng nhập lại & gửi lại `K_AFTER` → Backend trả `idempotent_replay: true`, số dư/vật phẩm/XP chỉ tăng **đúng 1 lần** (**0 nhân đôi tài sản**); thử gửi lại `K_AFTER` với payload sửa số tiền bị chặn `409 ERR_IDEMPOTENCY_CONFLICT`. |
| **Gate C3 — Sao lưu nóng, Phá hủy dữ liệu & Khôi phục thử (`U07.06`)** | Khi Backend & Server đang chạy ở trạng thái `T1` (đã có tài khoản, nhân vật, build, tiền, đồ, nhiệm vụ), chạy sao lưu nóng `backup` → xác minh `manifest.json` (`sha256`, `integrity_check=ok`) → tiến tới trạng thái `T2` (thêm giao dịch mới rồi xóa/làm hỏng DB sống) → dừng Backend → chạy công cụ `restore` bản `T1` → khởi động lại Backend & Dedicated Server → đăng nhập lại xác minh 100% dữ liệu khớp `T1` và tiếp tục giao dịch bình thường. |
| **Gate C4 — Công cụ nội bộ & Quét rò rỉ bí mật (`U07.07`)** | Chạy `admin_cli.py` tra lịch sử tài sản nhân vật (khớp toàn bộ giao dịch C1/C2/C3) và tra `audit_errors` (hiển thị rõ `ERR_IDEMPOTENCY_CONFLICT`, `ERR_CHARACTER_ALREADY_ACTIVE`); quét tự động toàn bộ log client, log server, `Saved/` và cây thư mục Package Win64 khẳng định **`0` chuỗi bí mật** (`X-Server-Key`, `X-Admin-Key`, `HMAC_SECRET`, `password_hash`, raw bearer token) bị rò rỉ. |
| **Gate C5 — Hồi quy toàn cục & Niêm phong khép U07** | Full **`164+` Automation PASS** (`164/164` U00–U06 + toàn bộ U07), Package Win64 + `3/3` Map Smoke PASS, `hashes.json`, bảo toàn mọi failed/invalid runs, Editor gốc & checkout gốc nguyên vẹn, chốt `Docs/U07/CLOSURE.md`. |

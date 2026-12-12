# U07-A1 — Hồ Sơ Bàn Giao Dịch Vụ Backend Độc Lập & Admin CLI (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-12`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Dịch vụ Backend Auth/Session/Persistence/Transaction/Migration/Backup + Admin CLI `U07.07` + kiểm thử độc lập `10/10` PASS; **`0` thay đổi C++/Content/Config/Plugin UE**, chưa tích hợp UE `U07-B`, chưa merge `main`).*
- **Nền nhánh:** `u07/a0-contracts` (`1395875c448d8776908ec92ac4d6ccc0335ee67e`, trên `origin/main` `08da7811bbf877b99d97a2452c7bf6e8e5079447`).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U07\U07-A1\Source` · nhánh `u07/a1-backend` (`sparse-checkout` bỏ qua `Docs/U01–U04` & `Evidence`, gắn `alternates`, bỏ qua LFS smudge).
- **Runtime thực thi:** Python `3.13.9` thuần thư viện chuẩn (`0` gói `pip` ngoài) + SQLite `3.50.4` (`WAL`, `synchronous=FULL`, `foreign_keys=ON`, `BEGIN IMMEDIATE`).

---

## 1. Thành phần bàn giao trong `Backend/U07/`

| Tệp (`Backend/U07/...`) | Vai trò kiến trúc |
| :--- | :--- |
| `__init__.py` | Hằng `APP_SCHEMA_VERSION = 1`. |
| `errors.py` | Bảng chuẩn `ApiError` & toàn bộ mã lỗi `ERR_*` / HTTP status khớp [CONTRACTS.md](CONTRACTS.md) §2.4. |
| `security.py` | Băm mật khẩu `hashlib.scrypt` (`n=16384, r=8, p=1, dklen=32`), SHA-256 token/mã mời, ký & xác thực `JoinTicket` HMAC-SHA256 hằng thời gian, `canonical_json`, bộ ẩn bí mật `redact_text`/`redact_object`. |
| `catalog.py` + `catalog_manifest_v1.json` | Bộ kiểm định dữ liệu thiết kế tĩnh chỉ đọc đồng bộ nguyên byte với [catalog_manifest_v1.json](catalog_manifest_v1.json) (`14` Kiếm Vũ + `15` Cơ Xạ, `6` bộ `default_slots`, container `bag=80`/`bank=160`/`reward_overflow`, biên ngoại hình tạm, XP cấp `1–10`). |
| `db.py` + `migrations/0001_initial.sql` | Kết nối SQLite WAL (`synchronous=FULL`, `foreign_keys=ON`), `MigrationRunner` kiểm checksum + chặn `db_version > app_version` (`ERR_SCHEMA_MISMATCH`), `hot_backup` (`Connection.backup()` + `manifest.json` SHA-256 + `PRAGMA integrity_check`), `verify_backup`, `restore_backup` (tự xóa sạch `-wal`/`-shm` cũ + chạy migration tiến). |
| `repository.py` | Tầng dịch vụ & lưu trữ tách lớp `Repository` (sẵn sàng lên PostgreSQL ở U13): mã mời, đăng ký/đăng nhập/phiên, nhân vật (trần `4`/tài khoản, tự tạo vũ khí tập luyện + 8 ô mặc định + ledger `char_create`), khóa cứng **1 phiên hoạt động/nhân vật (`U07-Q2` Strict Reject)** + fencing token `lease_epoch`, động cơ giao dịch nguyên tử `BEGIN IMMEDIATE` (`Active Lease → Idempotency & request_hash → 9 Operations → asset_transactions + append-only asset_ledger_entries → COMMIT`), và kiểm toán `audit_errors` đã ẩn bí mật. |
| `server.py` | Máy chủ HTTP đa luồng `ThreadingHTTPServer` với phân tách quyền 3 vùng `/api/v1/*`, `/internal/v1/*` (`X-Server-Key` + `X-Server-Instance-Id`), `/admin/v1/*` (chỉ `127.0.0.1`/`::1` + `X-Admin-Key` tách biệt), giới hạn body `64 KiB`, `X-Request-Id`, và log đã ẩn bí mật. |
| `admin_cli.py` | Công cụ vận hành & kiểm toán nội bộ `U07.06`–`U07.07` (`invite create/list/revoke`, `history`, `errors`, `sessions active/force-release`, `backup`, `verify-backup`, `restore`), dùng `ProxyHandler({})` trực tiếp tránh lộ `X-Admin-Key` hoặc bị chặn bởi proxy hệ thống Windows. |
| `tests/test_u07_backend.py` | Bộ kiểm thử tự động `10` cụm (`T_A1_01`–`T_A1_10`) phủ trọn [TEST-MATRIX.md](TEST-MATRIX.md) §1. |

---

## 2. Kết quả kiểm thử & Minh bạch failed runs

Toàn bộ log thô được bảo toàn nguyên vẹn tại `Artifacts/U07/U07-A1/`:

| Lượt chạy | Log thô | Kết quả | Ghi chú minh bạch |
| :--- | :--- | :---: | :--- |
| Run 1 | `test-a1-1.log` | **FAIL (`0/9`: 8 errors, 1 fail)** | **Giữ nguyên làm bằng chứng chẩn đoán:** `urllib.request` mặc định đọc cấu hình HTTP proxy hệ thống Windows và định tuyến `http://127.0.0.1:<port>` qua proxy (`HTTP 400: Direct IP access is not allowed`). Phát hiện này giúp khóa trực tiếp `urllib.request.ProxyHandler({})` trong cả `admin_cli.py` (ngăn rò `X-Admin-Key` qua proxy máy dev) lẫn bộ test. |
| Run 2 | `test-a1-2.log` | **PASS (`9/9`, `9,416 s`)** | Toàn bộ `T_A1_01`–`T_A1_09` PASS sạch sau khi sửa `ProxyHandler({})`. |
| Run 3 | `test-a1-3.log` | **PASS (`10/10`, `10,312 s`)** | Bổ sung `T_A1_10` kiểm chứng chạy tiến trình CLI độc lập `python -m Backend.U07.server` + `admin_cli backup` + `admin_cli restore`; phát hiện 2 `ResourceWarning` chưa đóng pipe `stdout`/`stderr` trong test teardown. |
| Run 4 *(Final)* | `test-a1-4.log` | **PASS (`10/10`, `10,504 s`, `0` warning)** | Toàn bộ `T_A1_01`–`T_A1_10` PASS sạch, `0` fail, `0` warning: đăng ký mã mời, tách quyền 3 vùng, tạo nhân vật & trần 4 NV, khóa 1 phiên Strict Reject + fencing `lease_epoch`, crash trước & sau commit + idempotency replay/conflict, kho 80 ô + `reward_overflow` + `quest_bag` + đổi build U06, đua song song 16 luồng (4 kịch bản), migration `v1 → v2` + checksum tamper + hot backup/corrupt WAL/restore, Admin CLI & quét **`0` rò rỉ bí mật** trên DB/log/API. |

---

## 3. Xác nhận bảo toàn & Điểm dừng review trước `U07-B`

- **Checkout gốc `D:\Data\AnimeMMORPG`:** Nguyên vẹn tại `0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` với đúng 4 mục cục bộ (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
- **Editor gốc & bằng chứng niêm phong `Artifacts\U04`–`U06`, `U07-A0`:** Hoàn toàn không bị tác động.
- **Thay đổi trong `U07-A1`:** Chỉ thêm `Backend/U07/*` và `Docs/U07/REPORT-A1.md`; **`0` thay đổi C++/Content/Config/Plugin UE**, bảo toàn tuyệt đối nền `164/164` Automation U00–U06.

**Điểm dừng review:** Mời bạn duyệt đợt **`U07-A1`**. Sau khi được xác nhận, tôi sẽ triển khai tiếp đợt **`U07-B` (Tích hợp UE Dedicated Server + Client UI Đăng nhập/Mã mời/Tạo nhân vật + nạp/lưu bền Build U06 + khóa 1 phiên trên live Dedicated Server + 2 Client + Full Build/Package/Smoke/`164+` Automation)** trên clone cô lập đầy đủ LFS `u07/b-ue-integration`.

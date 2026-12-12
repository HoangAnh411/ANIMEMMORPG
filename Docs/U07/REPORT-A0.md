# U07-A0 — Hồ Sơ Bàn Giao Hợp Đồng Kiến Trúc, API & Lược Đồ (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-12`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Chỉ hợp đồng, lược đồ SQL v1, catalog manifest & ma trận kiểm thử; chưa triển khai code `U07-A1`, chưa chạm C++/Content/Config UE, chưa merge `main`).*
- **Nền `origin/main`:** `08da7811bbf877b99d97a2452c7bf6e8e5079447` (U00–U06 khép trọn `100%`, `164/164` Automation PASS).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U07\U07-A0\Source` trên nhánh `u07/a0-contracts` *(khởi tạo cô lập bằng `alternates` + `sparse-checkout` bỏ qua `Docs/U01–U04` và `Evidence` + bỏ qua LFS smudge vì `U07-A0` không build UE và `0` thay đổi C++/Content/Config/Binary)*.

---

## 1. Danh mục tệp bàn giao trong `U07-A0`

1. [DECISIONS.md](DECISIONS.md) — Ghi nhận chính thức 5 quyết định bước 0 đã được người dùng phê duyệt (`U07-Q1..Q5`: Python 3.13 stdlib + SQLite 3.50.4 WAL, khóa phiên Strict Reject 2A + `lease_epoch` fencing, trần `4` nhân vật/tài khoản & ngoại hình tạm blockout 0 chỉ số, chỉ thêm module lõi `"HTTP"` với `0` plugin mới, chia 4 đợt `U07-A0` → `U07-C`) cùng các bất biến kế thừa từ `U05` (`D1–D6`) và `U06` (`Q1–Q6`).
2. [CONTRACTS.md](CONTRACTS.md) — Đặc tả hoàn chỉnh ranh giới 4 vùng tin cậy (`Client`, `UE Dedicated Server`, `Backend Auth/Persistence`, `Internal Ops CLI`), toàn bộ endpoint `/api/v1/*`, `/internal/v1/*`, `/admin/v1/*`, bảng mã lỗi `ERR_*`, giao thức `JoinTicket` HMAC-SHA256 2 pha (`PreLogin` 0 ms blocking + `PostLogin` async `claim-character`), thuật toán giao dịch nguyên tử `BEGIN IMMEDIATE` + `IdempotencyKey` + `request_hash` vượt cổng sập server trước/sau commit, quy trình `schema_migrations` + sao lưu nóng/khôi phục sạch WAL, và ranh giới tích hợp UE opt-in bảo toàn `164/164` hồi quy.
3. [schema_v1.sql](schema_v1.sql) — Lược đồ SQLite 3.50.4 WAL đầy đủ (`13` bảng: `schema_migrations`, `invites`, `accounts`, `account_sessions`, `characters`, `join_tickets`, `character_leases`, `character_wallets`, `character_items`, `character_quests`, `asset_transactions`, `asset_ledger_entries`, `audit_errors` kèm các ràng buộc `CHECK`, `FOREIGN KEY`, partial unique index chống trùng tên/trùng ô đồ và trigger khóa bất biến append-only cho `asset_ledger_entries`). Đã kiểm chứng cú pháp thực thi trực tiếp trên SQLite `3.50.4` trong RAM (`:memory:`).
4. [catalog_manifest_v1.json](catalog_manifest_v1.json) — Danh mục dữ liệu thiết kế tĩnh chỉ đọc đồng bộ `100%` từng mã kỹ năng từ `U06KiemVuCatalog.cpp` (`4001..4202`) và `U06CoXaCatalog.cpp` (`5000..5202`), kèm 8 ô mặc định của từng Biến Thức, giới hạn container (`bag=80`, `bank=160`, `reward_overflow` không hết hạn), biên ngoại hình tạm và bảng vật phẩm nền thử nghiệm U07.
5. [TEST-MATRIX.md](TEST-MATRIX.md) — Ma trận kiểm thử chi tiết phủ trọn `U07-A1` (9 cụm test Backend độc lập gồm race condition & crash-rollback), `U07-B` (UE C++ Automation + `164/164` hồi quy + Package/Smoke + Live Dedicated 2 Client), và `U07-C` (5 cổng kiểm chứng cuối gồm kill cứng server trước/sau commit, sao lưu/khôi phục nóng, Admin CLI & quét `0` rò rỉ bí mật).

---

## 2. Xác nhận kiểm tra kỹ thuật & bảo toàn môi trường

- **Kiểm chứng cục bộ trên tệp `U07-A0`:**
  - `schema_v1.sql`: thực thi nạp sạch `100%` trên `sqlite3 3.50.4` (`:memory:`), xác minh đủ `13` bảng, các chỉ mục duy nhất, `PRAGMA foreign_key_check`, và kiểm chứng trigger chặn `UPDATE`/`DELETE` trên `asset_ledger_entries`.
  - `catalog_manifest_v1.json`: hợp lệ JSON, đối chiếu tự động khớp `100%` toàn bộ `29` mã kỹ năng (`14` Kiếm Vũ + `15` Cơ Xạ gồm `CX_BanThuong`) và `6` bộ `default_slots` với mã nguồn C++ tại `Source/AnimeMMORPG/U06/U06KiemVuCatalog.cpp` & `U06CoXaCatalog.cpp`.
  - Mã hóa UTF-8 hợp lệ `100%` (`0` tệp lỗi UTF-8).
- **Bảo toàn tuyệt đối môi trường gốc:**
  - Checkout gốc `D:\Data\AnimeMMORPG` giữ nguyên `HEAD = 0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` cùng đúng 4 mục cục bộ chưa commit (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
  - `UnrealEditor` gốc và toàn bộ bằng chứng niêm phong `Artifacts\U04`, `Artifacts\U05`, `Artifacts\U06` hoàn toàn không bị chạm tới.
  - Thay đổi trong `U07-A0`: chỉ thêm `6` tệp trong `Docs/U07/` trên nhánh cô lập `u07/a0-contracts`; **`0` thay đổi C++, Content, Config, Plugin hay binary**; không chạy build/test UE lại vô ích.

---

## 3. Điểm dừng review trước `U07-A1`

Mời người dùng duyệt trọn bộ hợp đồng `U07-A0`:
1. Kiểm tra chi tiết API, mã lỗi, cơ chế `JoinTicket` 2 pha và thứ tự kiểm tra `Active Lease → Idempotency → Operations → Commit` trong [CONTRACTS.md](CONTRACTS.md).
2. Kiểm tra lược đồ 13 bảng trong [schema_v1.sql](schema_v1.sql) và danh mục tĩnh trong [catalog_manifest_v1.json](catalog_manifest_v1.json).
3. Kiểm tra độ phủ các cổng nghiệm thu trong [TEST-MATRIX.md](TEST-MATRIX.md).

Sau khi bạn phê duyệt `U07-A0`, bước tiếp theo sẽ là triển khai đợt **`U07-A1` (Dịch vụ Backend Python 3.13 + SQLite 3.50.4 WAL, migration, sao lưu/khôi phục nóng, Admin CLI `U07.07` & bộ kiểm thử tự động độc lập)** trên nhánh cô lập `u07/a1-backend`.

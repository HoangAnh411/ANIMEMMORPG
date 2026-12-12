# Quyết Định Kiến Trúc & Phạm Vi U07 (`U07-Q1..Q5`, kế thừa `D1–D6` & `Q1–Q6`)

- **Ngày phê duyệt:** `2026-12-12` (`APPROVED_BY_USER` sau Báo cáo Review Kiến trúc Bước 0).
- **Nền nguồn:** `origin/main` = `08da7811bbf877b99d97a2452c7bf6e8e5079447` (U00–U06 khép trọn `100%`, `164/164` Automation PASS).
- **Vai trò tài liệu:** Chuẩn kiến trúc bất biến cho toàn bộ các đợt triển khai `U07-A0` → `U07-C` và nền tảng nối tiếp sang `U08`–`U10`.

---

## 1. Năm quyết định kiến trúc tiền `U07.01` (`U07-Q1..Q5`)

1. **`U07-Q1` — Stack Backend & Cơ sở dữ liệu cho bản thử kín (`U07–U10`):**
   - Chọn **dịch vụ cục bộ Python `3.13` thuần thư viện chuẩn (`http.server.ThreadingHTTPServer` + `sqlite3 3.50.4` WAL + `hashlib.scrypt` + `hmac` + `secrets`)**, đặt trong `Backend/U07/`.
   - Cấu hình SQLite bắt buộc ở mọi kết nối: `PRAGMA journal_mode=WAL;`, `PRAGMA synchronous=FULL;`, `PRAGMA foreign_keys=ON;`, `PRAGMA busy_timeout=5000;` và mọi giao dịch ghi chạy trong `BEGIN IMMEDIATE`.
   - **Không cài đặt dịch vụ/DB/gói ngoài** (`0` PostgreSQL service, `0` `pip` bắt buộc, `0` Go/.NET toolchain mới).
   - Thiết kế tách lớp `Repository` + SQL chuẩn ANSI để nâng cấp lưu trữ lên **PostgreSQL** ở giai đoạn `U13` (nhiều phân khu/nhiều máy chủ) mà không phải đổi hợp đồng API hay mã C++ Unreal.

2. **`U07-Q2` — Chính sách một phiên hoạt động duy nhất mỗi nhân vật (`U07.04`):**
   - Chọn **Phương án 2A — Từ chối nghiêm ngặt (`Strict Reject`)**: khi nhân vật đang có lease hoạt động trong `character_leases` (`released_at_utc IS NULL AND expires_at_utc > now_utc`), mọi yêu cầu tạo `JoinTicket` hoặc `claim-character` thứ hai đều bị từ chối bằng `409 ERR_CHARACTER_ALREADY_ACTIVE` cho tới khi phiên cũ `Logout` sạch hoặc hết TTL lease (`30 s`, heartbeat mỗi `10 s`).
   - Áp dụng **fencing token (`lease_epoch`)** tăng đơn điệu trên mọi lệnh ghi từ Game Server (`heartbeat`, `transactions/commit`, `release-character`); mọi yêu cầu mang `lease_epoch` cũ bị từ chối nguyên tử bằng `409 ERR_LEASE_FENCED` để triệt tiêu split-brain.
   - Quyền giải phóng cưỡng bức khẩn cấp (`force-release`) chỉ tồn tại trên cổng quản trị nội bộ `127.0.0.1` (`/admin/v1/*`), không bao giờ lộ ra Client.

3. **`U07-Q3` — Giới hạn nhân vật & Ngoại hình tạm (`U07.02`):**
   - Tối đa **`4` nhân vật hoạt động / tài khoản**.
   - Tên nhân vật duy nhất toàn cục không phân biệt hoa/thường (`3–20` ký tự hợp lệ, khóa bằng chỉ mục duy nhất trên `name_normalized` cho các nhân vật chưa xóa).
   - Ngoại hình tạm là dữ liệu thẩm mỹ blockout thuần túy (`body_preset: 0..2`, `primary_tint_id: 0..7`, `accent_tint_id: 0..7`, `hair_preset: 0..3`), **tuyệt đối `0` tác động lên HP, sát thương, tốc độ, capsule hay hurtbox** ([Description.md §3](../Description.md)). Art sản phẩm anime tiếp tục `DEFERRED` sang `U14`.

4. **`U07-Q4` — Phạm vi tích hợp UE & Bảo toàn `164/164` hồi quy U00–U06:**
   - Chỉ bổ sung duy nhất 1 module lõi dựng sẵn của Unreal Engine là **`"HTTP"`** vào `PrivateDependencyModuleNames` trong `Source/AnimeMMORPG/AnimeMMORPG.Build.cs` (**`0` plugin mới** trong `AnimeMMORPG.uproject`).
   - Màn hình Đăng nhập / Nhập mã mời / Danh sách & Tạo nhân vật được xây bằng **C++ UMG thuần** (cùng mô hình với `UU01Menu` và `UU06SkillScreenWidget`), kích hoạt tường minh (`opt-in`) qua nút trên `L_Boot` hoặc cờ dòng lệnh `-U07BackendUrl=`.
   - Khi không kích hoạt chế độ U07, toàn bộ `164/164` bài Automation U00–U06, `L_CharacterCombatLab`, `L_NetworkLab?U03Regression=1`, `L_NetworkLab?U06Sparring=1` và `3/3` Map Smoke chạy y hệt U06, **0 gọi mạng**.
   - `UU01ControlSave` / `UU01SettingsSubsystem` (`USaveGame` cục bộ) tiếp tục chỉ lưu thiết lập điều khiển/camera trên máy người chơi, **tuyệt đối không dùng** cho tài khoản, phiên đăng nhập hay tài sản nhân vật.

5. **`U07-Q5` — Lộ trình 4 đợt bàn giao cô lập (dừng review sau mỗi đợt):**
   - **`U07-A0`** (`u07/a0-contracts`): Hợp đồng API, lược đồ SQL v1, `catalog_manifest_v1.json`, ma trận kiểm thử *(0 build UE, 0 sửa C++/Content/Config)*.
   - **`U07-A1`** (`u07/a1-backend`): Dịch vụ Backend độc lập + migration + sao lưu/khôi phục nóng + Admin CLI `U07.07` + bộ test tự động độc lập *(0 sửa C++ UE)*.
   - **`U07-B`** (`u07/b-ue-integration`): Tích hợp UE Dedicated Server + Client UI + nạp/lưu bền Build U06 + khóa 1 phiên/nhân vật trên live Dedicated Server + 2 Client + Full build/Package/Smoke/`164+` Automation.
   - **`U07-C`** (`u07/c-resilience-closure`): Kiểm chứng live kill cứng (`taskkill /F`) Dedicated Server giữa lúc trao thưởng *(trước và sau commit)*, kiểm chứng sao lưu/khôi phục nóng + migration thử, kiểm chứng Admin CLI + quét `0` rò rỉ bí mật, Full `164+` Automation & hồ sơ khép U07.

---

## 2. Các bất biến kế thừa bắt buộc từ `U05` & `U06`

- **Từ U05 (`D1–D6`):** Giữ nguyên Server-Authoritative Bảo Thủ (**Zero Rewind**, `D1`), giữ `UU01CharacterMovement` + `FTimelineModel` (`D2`), không chặn GameThread của Dedicated Server bằng lời gọi đồng bộ (bảo toàn bản vá `AuthorityProgress-07`), giữ `UnrealEditor.exe -server` cho `U07–U09` (`Packaged Dedicated Server` tách thành deliverable riêng trước `U10`, `D5`), giữ nguyên `D6` cho playtest phím vật lý người thật.
- **Từ U06 (`Q1–Q6`):** Không dùng GAS (`Q1`), giữ `0` plugin mới (`Q2`), giữ ranh giới nghề cứng Cơ Xạ `bHasGuard = false, bHasParry = false` (`Q3`), đồng bộ chính xác mã kỹ năng từ `U06KiemVuCatalog` (`4001..4202`) & `U06CoXaCatalog` (`5000..5202`) (`Q4`), chỉ lưu bền đổi nghề/build sau khi server xác nhận hợp lệ trong Safe Zone (`bInSafeZone && OutOfCombat >= 10 s`) (`Q5`), tiếp tục trình bày blockout kỹ thuật (`Q6`).
- **Toolchain & Kỷ luật kho:** Luôn pin `$env:UE_SDKS_ROOT='D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK'` (MSVC `14.51.36231`), dùng `-NoHotReloadFromIDE` khi build trên clone cô lập có `sparse-checkout` + `alternates`; bảo toàn tuyệt đối Editor gốc, checkout gốc và mọi bằng chứng đã niêm phong trong `Artifacts\U04`–`U06`.

# Hồ sơ khép U07 (`CLOSED ON MAIN` · 2026-12-13)

**U07 (Tài khoản và lưu dữ liệu: `U07.01–U07.07`) đã hoàn tất toàn bộ 4 đợt bàn giao cô lập (`U07-A0`, `U07-A1`, `U07-B`, `U07-C`), vượt qua mọi cổng bắt buộc: `168/168` Automation PASS (`164/164` hồi quy `U00–U06` + `4/4` `U07`), `10/10` Backend Unit Tests PASS, Live E2E `17/17` PASS (`Backend + Dedicated Server + 2 Client`), chuỗi 4 cổng thảm họa trực tuyến `C1–C4` (`taskkill /F` Dedicated Server trước & sau commit giữa lúc thưởng, sao lưu nóng & khôi phục thử sau phá hủy DB/WAL, audit `U07.07` + quét `0` rò rỉ bí mật trên toàn bộ log/`Saved/`/`Package-1`), Package Win64 `48` tệp + `3/3` Map Smoke PASS.** [Roadmap](../ROADMAP.md) · [Quyết định U07-Q1..Q5](DECISIONS.md) · [Hợp đồng API/Schema](CONTRACTS.md)

**U08 chưa bắt đầu** (nhánh `u07/closure-final` đã được phê duyệt đồng bộ fast-forward lên `origin/main` với 0 thay đổi C++/Content/Config so với mốc binary kiểm chứng `bc5a34db`).

---

## 1. Danh tính nguồn & binary kiểm chứng cuối U07

- **Nền `origin/main` (U06 đã khép):** `08da7811bbf877b99d97a2452c7bf6e8e5079447` (`164/164` Automation PASS).
- **Toolchain cố định:** UE `5.8.4` (`CL 58902052`), `LocalSDK` MSVC `14.51.36231` (compiler `14.51.36260`), Windows SDK `10.0.26100.0`, Python `3.13.9` stdlib + SQLite `3.50.4` WAL (`0` gói bên thứ ba).
- **Source/Binary commit kiểm chứng cuối U07 (`u07/c-resilience-closure`):** **`bc5a34db7650fc52a5c1f0751188abdd6009227a`** (**`0` plugin mới trong `.uproject`**, **`0` thay đổi `Config/` hay `Content/`**, chỉ bổ sung module tích hợp sẵn `"HTTP"` trong `AnimeMMORPG.Build.cs`; `815/815` tài sản LFS xác minh SHA-256).
  - **Editor Win64 Development (`U07-C/build-editor-1.log`, `exit 0`):** `UnrealEditor-AnimeMMORPG.dll` SHA-256 **`5fe2ea8862c3f82f78167a8ad36abd74744490f447ae5d76ef094689c0f5bcf2`**.
  - **Game Win64 Development (`U07-C/build-game-1.log`, `exit 0`):** `AnimeMMORPG.exe` SHA-256 **`e6afb7814d92c9d68cea567de524a1f927964465a632228f984b6124df83debc`**.
  - **Package Win64 (`U07-C/package-1.log`, `BuildCookRun` 3 map, `exit 0`):** **`48` tệp (`1.044,13 MB`)**, `Package-1/Windows/AnimeMMORPG/Binaries/Win64/AnimeMMORPG.exe` khớp nguyên byte `e6afb781...`, launcher `Package-1/Windows/AnimeMMORPG.exe` SHA-256 `de088f5191b0cdba77e47f71fbae8321fe128c6edde75975a34037f432a5272e`, **`0` tệp Backend/DB và `0` bí mật** trong cây Package (`package-secret-scan.json`).
  - **Smoke 3 map đóng gói (`U07-C/Smoke-1`):** **`3 / 3 PASS`** (`L_Boot` `3,12 s`, `L_CharacterCombatLab` `3,04 s`, `L_NetworkLab` `3,05 s`; `exitCode = 0`, `worldLoaded = true`, `cleanExit = true`, `u07LogLines = 0`).
  - **Full Automation (`U07-C/Automation-1`):** **`168 / 168 PASS`** (`0` fail, `0` skipped: `164` U00–U06 + `3` U07.B + `1` U07.C).
  - **Backend Unit Tests (`U07-C/backend-test-1.log`):** **`10 / 10 PASS`** (`0` warnings).
  - **Live E2E Auth & Build Sync (`U07-B/NetAuth-2`):** **`17 / 17 PASS`** (`0` secret leaks).
  - **Live Disaster & Resilience (`U07-C/Resilience-2`):** **`4 / 4 GATES PASS`** (`C1`, `C2`, `C3`, `C4`; `0` secret leaks trên `54` tệp).
- **Commit khép tài liệu (`u07/closure-final` → `origin/main`):** Chỉ bổ sung/cập nhật tài liệu (`Docs/U07/REPORT-C.md`, `Docs/U07/CLOSURE.md`, `Docs/ROADMAP.md`), **`0` thay đổi C++/Content/Config**; danh tính binary kiểm chứng giữ nguyên `bc5a34db`.

---

## 2. Đối chiếu hạng mục `U07.01–U07.07` & Cổng thoát Roadmap

| Hạng mục / Cổng Roadmap | Phán định | Bằng chứng chính & phạm vi xác minh |
| :--- | :---: | :--- |
| **Review kiến trúc tiền `U07.01`** | **ĐẠT (`U07-Q1..Q5`)** | Chốt ranh giới `Client / Game Server / Backend Auth & Persistence / Internal Ops CLI`, Backend Python 3.13 + SQLite 3.50.4 WAL (sẵn lớp `Repository` cho U13 PostgreSQL), Strict Reject + `lease_epoch`, 4 nhân vật/tài khoản, opt-in `-U07BackendUrl=` & `0` plugin mới. [DECISIONS.md](DECISIONS.md) · [CONTRACTS.md](CONTRACTS.md) |
| **U07.01** Tài khoản thử kín theo lời mời, xác thực và quản lý phiên | **ĐẠT** | `U07-A1` (`T_A1_01`, `T_A1_02`, `T_A1_07` 16-thread invite race) + `U07-B/NetAuth-2` + `U07AuthFlowWidgets`: mã mời lưu SHA-256, mật khẩu `scrypt(16384,8,1)`, bearer token giữ RAM phía client và lưu SHA-256 trên DB, phân quyền 3 namespace `/api/v1/*`, `/internal/v1/*`, `/admin/v1/*`. |
| **U07.02** Tạo nhân vật, tên, ngoại hình tạm và nghề | **ĐẠT** | `U07-A1` (`T_A1_03`: tối đa 4 nhân vật, tên duy nhất không phân biệt hoa/thường, chặn nghề `Monster`, khởi tạo nguyên tử ví + vũ khí tập + 8 ô mặc định + ledger) + `U07-B` (`BuildHydrationAndCosmeticZeroImpact`: ngoại hình tạm `Body/Primary/Accent/Hair` tác động `0%` chỉ số/capsule/hurtbox) + `NetAuth-2`. |
| **U07.03** Lưu cấp/XP, điểm, build, đồ, tiền, nhiệm vụ và điểm hồi sinh | **ĐẠT** | `schema_v1.sql` (13 bảng SQLite WAL), `T_A1_05`, `T_A1_06` (80 ô `bag`, `reward_overflow` không hết hạn, `quest_bag`, `update_build` 8 ô + Biến Thức), `NetAuth-2` (đổi Biến Thức B + 8 ô trong Safe Zone → thoát → đăng nhập lại nạp nguyên vẹn), `Resilience-2` (vàng + vật liệu + cấp/XP/SP + build + nhiệm vụ `Q_U07_SMOKE_01`). |
| **U07.04** Tách dữ liệu thiết kế với tài sản sở hữu; một phiên hoạt động mỗi nhân vật | **ĐẠT** | Catalog tĩnh read-only `catalog_manifest_v1.json` (khớp 29/29 định nghĩa U06) tách bạch hoàn toàn với DB sở hữu; xác thực 2 pha `PreLogin` HMAC-SHA256 `< 0,1 ms` + `PostLogin` `claim-character` (`PendingHydration` không spawn pawn thừa) + Strict Reject `409 ERR_CHARACTER_ALREADY_ACTIVE` + fencing `lease_epoch` (`T_A1_04`, `T_A1_07`, `NetAuth-2`). |
| **U07.05** Giao dịch nguyên tử và mã chống thực hiện lặp cho tiền/đồ | **ĐẠT** | `BEGIN IMMEDIATE` + `PRAGMA synchronous=FULL` + `Active Lease → Idempotency → Operations → Commit` (`T_A1_05`, `T_A1_07`), kiểm chứng thực tế trên Dedicated Server thật qua **`Gate C1`** (`taskkill /F` trước commit → `0` mất tài sản) và **`Gate C2`** (`taskkill /F` sau commit → `idempotent_replay=true`, `0` nhân đôi; sửa payload → `409 ERR_IDEMPOTENCY_CONFLICT`). |
| **U07.06** Version dữ liệu, migration, sao lưu và khôi phục | **ĐẠT** | `migrations/0001_initial.sql`, kiểm tra checksum & `ERR_SCHEMA_MISMATCH`, `T_A1_08` (`v1 → v2` + hot backup + xóa `-wal`/`-shm` + restore + trigger khóa sửa/xóa `asset_ledger_entries`), kiểm chứng thực tế qua **`Gate C3`** (`Resilience-2`: hot backup `T1` → phá hủy DB/WAL `T2` → khôi phục sạch `T1` → đăng nhập lại khớp 100% và giao dịch tiếp bình thường). |
| **U07.07** Công cụ nội bộ tra lịch sử tài sản và lỗi; bí mật chỉ ở server | **ĐẠT** | `Backend/U07/admin_cli.py` (chỉ localhost + `X-Admin-Key` tách biệt `X-Server-Key`), `T_A1_09`, **`Gate C4`** (`admin_audit_history.json` `6` giao dịch / `16` bút toán, `admin_audit_errors.json`, **`0` rò rỉ bí mật** trên `54` tệp log/`Saved/` và `48` tệp `1.044,13 MB` `Package-1`). |
| **Cổng U07** Tắt server giữa lúc thưởng, đăng nhập lại gửi lại yêu cầu không mất/nhân tài sản; khôi phục thành công bản sao lưu thử | **ĐẠT** | Xác minh trực tiếp bằng `taskkill /F` trên `UnrealEditor.exe -server` + chờ hết hạn lease tự nhiên (`28,49 s` & `27,42 s`) + sao lưu nóng / phá hủy DB / khôi phục thử trong `U07-C/Resilience-2`. |

---

## 3. Minh bạch lịch sử failed/invalid runs (bảo toàn 100%)
1. **`U07-A1`:** `test-a1-1.log` (`0/9` FAIL do Windows OS HTTP proxy chặn `127.0.0.1`, đã sửa bằng `ProxyHandler({})`); `test-a1-3.log` (`10/10` PASS có 2 `ResourceWarning` đóng pipe, đã sạch ở `test-a1-4.log`).
2. **`U07-B`:** `build-editor-2..3.log` (2 lỗi UHT `BlueprintReadOnly TArray<uint32>` & 3 lỗi biên dịch ADL/lambda, sạch ở `build-editor-4.log`); `NetAuth-1` (gõ sai subcommand `invites` thay vì `invite`, sạch `17/17` ở `NetAuth-2`); `Smoke-1` (gọi `&` GUI trong sandbox trả về tức thời, sạch `3/3` bằng `Start-Process -Wait` ở `Smoke-2`).
3. **`U07-C`:** `Resilience-1` (mọi nghiệp vụ C1–C4 chạy đúng nhưng harness kiểm tra khóa `integrity_check` không nằm trong dict trả về của `restore_backup`, sạch `4/4` ở `Resilience-2`).
4. **Kế thừa U06 playtest polish:** `U07-B` đã đưa vào 3 bản vá `.cpp` playtest U06 mà người dùng đã kiểm chứng (`Safe Zone` thứ 2 sau lưng Station A, mesh súng blockout Cơ Xạ, thông báo nút `ÁP DỤNG` trên `[K]`) và xác nhận đạt `168/168` Automation.

---

## 4. Danh mục niêm phong SHA-256 các đợt `U07`

| Đợt (`Artifacts/U07/...`) | Nhánh & Commit | Số tệp niêm phong | `hashes.json` SHA-256 | Vai trò |
| :--- | :--- | :---: | :--- | :--- |
| `U07-A0` | `u07/a0-contracts` (`1395875c`) | 6 | `f4aa62df482b0a2a46ab213733d96cdf6729a6cf35a89000cdc91f7f2363000b` | Quyết định `U07-Q1..Q5`, `CONTRACTS.md`, `schema_v1.sql`, `catalog_manifest_v1.json`, `TEST-MATRIX.md` |
| `U07-A1` | `u07/a1-backend` (`6017e4e9`) | 17 | `c3a3a8631c8019ed5da861b3027adee7a6d11df01c663634b4be20b6e1ef3f42` | Dịch vụ Backend Python 3.13 + SQLite WAL, Migration, Backup/Restore, Admin CLI (`10/10` PASS) |
| `U07-B` | `u07/b-ue-integration` (`7a47ad0b`) | 48 | `08a494bc1f1b9b9c648eb7cfdca6257b300670da1f52248e97911cd5a9300cad` | Tích hợp UE Dedicated Server + Client UI + Build Persistence (`167/167` Auto, `17/17` Live E2E, Package, `3/3` Smoke) |
| `U07-C` | `u07/c-resilience-closure` (`bc5a34db` / `691c1484`) | 40 | `5cb7ad3b3220dbfdc639b6b581bf752f88f69ee809481eafb55c94ee0ed81806` | Cổng thảm họa `C1–C4` (`Resilience-2`), `168/168` Auto, `10/10` Backend, Package + `3/3` Smoke, `0` rò rỉ bí mật, Hồ sơ khép U07 |
| `U07-Push-01` | `u07/closure-final` → `origin/main` | *(chứng thực push)* | Xem `Artifacts/U07/U07-Push-01/REPORT.md` | Chứng thực push `--atomic` fast-forward lên `origin/main` + `origin/u07/closure-final` |

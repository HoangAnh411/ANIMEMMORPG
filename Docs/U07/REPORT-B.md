# Báo cáo Đợt `U07-B` — Tích hợp UE Dedicated Server, Client UI & Lưu bền Build U06 (`U07.01–U07.04`)

- **Trạng thái:** `READY_FOR_REVIEW` (Dừng báo cáo sau đợt `U07-B`; chưa chạy cổng thảm họa `U07-C` và chưa merge/push `origin/main`).
- **Nền kế thừa:** `origin/main` = `08da7811bbf877b99d97a2452c7bf6e8e5079447` → `U07-A0` = `1395875c448d8776908ec92ac4d6ccc0335ee67e` → `U07-A1` = `6017e4e9a409a65b19b005a853f0eb2c8ea83129`.
- **Nhánh & Clone cô lập:** `u07/b-ue-integration` tại `Artifacts/U07/U07-B/Source` (`sparse-checkout` bỏ qua `Docs/U01–U04` & `Evidence`, gắn `alternates`, đã giải nén kiểm chứng SHA-256 đủ `815/815` tài sản LFS `Content/`).
- **Toolchain cố định:** UE `5.8.4` + `LocalSDK` MSVC `14.51.36231` (`-NoHotReloadFromIDE`); **`0` plugin mới** trong `AnimeMMORPG.uproject`, **`0` thay đổi `Config/` hoặc `Content/`**, chỉ bổ sung module tích hợp sẵn `"HTTP"` trong `AnimeMMORPG.Build.cs`.

---

## 1. Kiến trúc & Mã nguồn đã triển khai (`U07.01–U07.04`)

### 1.1. Tệp mới trong `Source/AnimeMMORPG/U07/` & `Tests/`
1. **`Source/AnimeMMORPG/U07/U07PersistenceTypes.{h,cpp}`**
   - Khai báo đầy đủ cấu trúc C++ / `USTRUCT` khớp hợp đồng `CONTRACTS.md`: `FU07AppearanceSpec`, `FU07RepCharacterIdentity`, `FU07WalletEntry`, `FU07ItemInstance`, `FU07QuestRecord`, `FU07CharacterSnapshot`, `FU07AccountSession`, `FU07LeaseInfo`, `FU07JoinTicketPayload`, `FU07JoinTicketResponse`, `FU07ApiError`, `FU07TransactionOp`, `FU07TransactionRequest`, `FU07TransactionReceipt`.
   - Cài đặt thuần C++ chuẩn **SHA-256 (FIPS 180-4)**, **HMAC-SHA256 (RFC 4231)**, **Base64URL** và bộ kiểm tra `VerifyJoinTicket` hằng thời gian (khớp nguyên byte với `Backend/U07/security.py`), không cần mở rộng thư viện ngoài.
   - Bộ mã hóa/giải mã JSON đầy đủ + hàm `RedactSecretsForLog` ẩn bí mật trước khi ghi log.
2. **`Source/AnimeMMORPG/U07/U07BackendSubsystem.{h,cpp}`** (`UGameInstanceSubsystem` + `UU07WorldBridgeSubsystem`)
   - **Opt-in tuyệt đối (`U07-Q4`):** Khi không truyền `-U07BackendUrl=`, hệ thống ở trạng thái ngủ (`0` gọi mạng, bảo toàn toàn bộ `164/164` hồi quy `U00–U06` và `3/3` Map Smoke).
   - **Tách ranh giới bí mật nghiêm ngặt:** Chỉ tiến trình Dedicated Server (`IsRunningDedicatedServer()` hoặc cờ `-U07ServerAuth`) mới đọc `U07_SERVER_KEY` và `U07_TICKET_HMAC_SECRET` từ biến môi trường; tiến trình Client **tuyệt đối không** đọc khóa máy chủ, không gọi `/internal/v1/*`, và chỉ giữ `SessionToken` trong RAM (`ActiveSession.SessionToken`, xóa sạch khi `Logout`/`Deinitialize`, không lưu xuống `USaveGame`/`Config`).
   - **Luồng Public Client API (`/api/v1/*`):** `CheckHealth`, `RegisterWithInvite`, `Login`, `Logout`, `FetchCharacters`, `CreateCharacter`, `DeleteCharacter`, `RequestJoinTicket`, `TravelToServerWithTicket`.
   - **Luồng Internal Server API (`/internal/v1/*`):**
     - `HandleServerPreLogin` (đồng bộ `< 0,1 ms` kiểm tra chữ ký HMAC, `srv`, hạn `exp + 2s` trước khi tạo `PlayerController`).
     - `RegisterServerPendingLogin` + `IsControllerPendingHydration` (giữ `RestartPlayer` không spawn pawn cho tới khi `claim-character` thành công → `0` pawn thừa khi bị từ chối).
     - `BeginServerClaimForPlayer` (gọi bất đồng bộ `POST /internal/v1/sessions/claim-character`, bật nhịp `heartbeat` mỗi `10 s` với TTL `30 s`, tự kick ngay nếu bị `ERR_LEASE_FENCED`/`ERR_LEASE_EXPIRED`).
     - `HandleServerPawnBuildSwitch` (gửi giao dịch `update_build` kèm khóa xác định `build:<char_id>:rev:<N>` sau khi server chấp thuận đổi build tại Safe Zone).
     - `HandleServerLogout` (gửi ngay `release-character` khi người chơi thoát/đổi nhân vật).
     - `CommitServerTransaction` & `CommitServerRewardGrant` (móc thưởng nguyên tử chỉ có ở server, sẵn sàng cho cổng thảm họa `U07-C` và `U08`).
3. **`Source/AnimeMMORPG/U07/U07AuthFlowWidgets.{h,cpp}`**
   - Bộ giao diện UMG thuần C++ (không chạm `.uasset`) gắn opt-in trên `L_Boot` khi bật `-U07BackendUrl=`:
     - Trang 0: Đăng nhập / Đăng ký bằng mã mời thử kín (`Password` ẩn ký tự, hiển thị rõ `error.code` + `error.message`).
     - Trang 1: Danh sách tối đa `4` nhân vật (hiển thị Nghề, Biến Thức, Cấp, Vàng, Revision, Màu, nhãn `[ĐANG ONLINE]`, nút `VÀO GAME`/`Xóa`), khu vực Tạo nhân vật (chọn **Kiếm Vũ** / **Cơ Xạ** + tùy chọn ngoại hình tạm `BodyPreset 0..2`, `PrimaryTint 0..7`, `AccentTint 0..7`, `HairPreset 0..3`).
4. **`Source/AnimeMMORPG/Tests/U07PersistenceTests.cpp`**
   - `AnimeMMORPG.U07.B.TypesJsonAndTicketHmac`
   - `AnimeMMORPG.U07.B.BuildHydrationAndCosmeticZeroImpact`
   - `AnimeMMORPG.U07.B.OptInZeroRegressionGuard`

### 1.2. Móc tích hợp gọn vào UE hiện có (kèm 3 bản vá playtest U06 đã được người dùng xác nhận)
- `Source/AnimeMMORPG/AnimeMMORPG.Build.cs`: thêm duy nhất `"HTTP"` vào `PrivateDependencyModuleNames`.
- `Source/AnimeMMORPG/U03/U03ActionModel.{h,cpp}` & `U02/U02CombatComponent.{h,cpp}`: bổ sung `HydrateLoadoutFromPersistence(...)` (chỉ gọi từ Server authority, vẫn đi qua `FLoadoutState::ValidateSlots`, từ chối mọi loadout hỏng) và delegate `OnBuildSwitchCommitted`.
- `Source/AnimeMMORPG/U01/U01Character.{h,cpp}` & `U01NetworkMovement.cpp`: bổ sung `FU07RepCharacterIdentity` replicated + thành phần phụ kiện ngoại hình tạm (`U07CosmeticHairAccent`, `U07CosmeticBodyAccent` khóa cứng `NoCollision`, `0%` tác động chỉ số/capsule/hurtbox) + giữ bản vá mesh súng blockout Cơ Xạ (`/Engine/BasicShapes/Cube.Cube`).
- `Source/AnimeMMORPG/U03/U03Encounter.{h,cpp}`: tích hợp xác thực 2 pha `PreLogin` / `InitNewPlayer` / `PostLogin` / `RestartPlayer` / `Logout` vào `AU03EncounterGameMode`, kèm chế độ `?U07SafeHub=1` đặt Safe Zone tại `SAFE_HUB_DEFAULT` `(14000, -1200, 98.15)`.
- `Source/AnimeMMORPG/U06/U06SparringArena.cpp`, `U06CombatHUD.cpp`, `U06SkillScreenWidget.cpp`, `U01/U01PlayerController.cpp`: không ghi đè nghề của nhân vật đã hydrate từ DB trong Sparring; hiển thị badge tên/cấp/XP/vàng/revision U07 trên HUD khi online; giữ nguyên bản vá Safe Zone Station A `(13800, 0, 98.15)` và sửa thông báo nút `ÁP DỤNG` trên màn hình `[K]`.

---

## 2. Kết quả Build, Automation, Package, Map Smoke & Live E2E

| Hạng mục | Tệp bằng chứng | Kết quả | Ghi chú trung thực |
| :--- | :--- | :---: | :--- |
| **Build Editor DLL** | `build-editor-4.log` *(giữ `1..3`)* | **PASS** (`11,54 s`, `exit 0`) | `build-editor-1`: bị chặn sandbox; `build-editor-2`: 2 lỗi UHT `BlueprintReadOnly` trên `TArray<uint32>`; `build-editor-3`: trùng tên `EscapeJsonString` ADL & macro `AddDynamic` trong lambda; `build-editor-4`: **PASS sạch** (`UnrealEditor-AnimeMMORPG.dll` SHA-256 `AFB15CFA...`). |
| **Build Game Win64** | `build-game-1.log` | **PASS** (`97,64 s`, `exit 0`) | `AnimeMMORPG.exe` SHA-256 `3BD4329C...` (trùng nguyên byte với bản trong `Package-1`). |
| **Full Automation** | `Automation-1/Report/index.json` | **`167 / 167` PASS** (`15,08 s`) | `164/164` hồi quy `U00–U06` + `3/3` bài mới `AnimeMMORPG.U07.B.*` (`0` fail, `0` skipped). |
| **Backend Unit Tests** | `backend-test-1.log` | **`10 / 10` PASS** (`10,85 s`) | `0` warnings, bảo toàn toàn bộ kiểm thử `U07-A1`. |
| **Live E2E (`Backend + DS + 2 Client`)** | `NetAuth-2/netauth-summary.json` *(giữ `NetAuth-1`)* | **`17 / 17` PASS** (`49 s`) | `NetAuth-1`: sai tên subcommand CLI `invites` thay vì `invite` (đã giữ nguyên). `NetAuth-2`: **PASS `17/17`**: đăng ký mã mời, tạo Kiếm Vũ & Cơ Xạ khác ngoại hình, khóa 1 phiên ở cả `/join-ticket` lẫn `PostLogin claim-character` (`409 ERR_CHARACTER_ALREADY_ACTIVE`, `0` pawn thứ 2), chặn ticket giả tại `PreLogin` (`ERR_TICKET_INVALID`), đổi Biến Thức B + 8 ô trong Safe Zone → thoát → đăng nhập lại nạp nguyên vẹn (`lease_epoch=2`, `build_revision=2`), Admin CLI thấy đủ lịch sử & lỗi, **`0` rò rỉ bí mật** trên cả 5 tệp log. |
| **Package Win64 (`BuildCookRun`)** | `package-1.log`, `Package-1/` | **PASS** (`54,78 s`, `exit 0`) | Đóng gói sạch 3 map `L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`; lưu `generated-default-engine.diff` (token AndroidFileServer tự sinh của UE) và hoàn nguyên `Config/DefaultEngine.ini`. |
| **3/3 Map Smoke** | `Smoke-2/smoke-summary.json` *(giữ `Smoke-1`)* | **`3 / 3` PASS** (`9,18 s`) | `Smoke-1`: chạy bằng `&` trong sandbox trả về tức thời trước khi tiến trình GUI khởi chạy (đã giữ nguyên). `Smoke-2`: `Start-Process -Wait` trên cả 3 map đều `exit 0`, `worldLoaded=True`, `cleanExit=True`, **`u07LogLines=0`** (không gọi mạng ở chế độ offline). |

---

## 3. Rủi ro còn lại & Bước tiếp theo (`U07-C`)
- Đợt `U07-B` hoàn tất toàn bộ hạng mục `U07.01–U07.04` cùng hồi quy `167/167` và chứng thực thực tế `Backend + Dedicated Server + 2 Client`.
- Sau khi người dùng duyệt `U07-B`, đợt **`U07-C`** sẽ chạy trên nhánh cô lập từ `u07/b-ue-integration` để kiểm chứng trực tiếp các cổng bắt buộc cuối cùng của U07:
  1. **Gate C1:** `taskkill /F` Dedicated Server **trước commit** giữa lúc phát thưởng → bật lại server, đăng nhập lại và gửi lại `IdempotencyKey` → `0` mất tài sản.
  2. **Gate C2:** `taskkill /F` Dedicated Server **ngay sau commit** trước khi phản hồi → bật lại server (`lease_epoch` mới) và gửi lại `IdempotencyKey` → `idempotent_replay=true`, `0` nhân đôi tài sản; thử sửa payload cùng key → `409 ERR_IDEMPOTENCY_CONFLICT`.
  3. **Gate C3:** Sao lưu nóng `T1` → thay đổi & phá hủy DB sống `T2` → khôi phục sạch `T1` → khởi động lại xác minh khớp 100%.
  4. **Gate C4 & C5:** Audit `admin_cli.py` + quét rò rỉ bí mật toàn diện trên log/Saved/Package + chốt `Docs/U07/CLOSURE.md` và cập nhật `ROADMAP.md`.

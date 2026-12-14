# U09-A1 — Báo Cáo Hoàn Thành Backend Tổ Đội/Instance & Lõi C++ `U09` (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-14`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Đợt `U09-A1`: Backend `U09CoordinationService` + `catalog_manifest_v3.json` + Join Ticket `v1` mở rộng + lõi C++ `Source/AnimeMMORPG/U09/` + khóa PvP trên `UU08PvEWorldSubsystem` & thanh tẩy `UU02CombatComponent` + Build Editor Win64 + Backend Unit Tests `25/25` PASS & Full Automation `181/181` PASS; chưa triển khai map/Boss Dungeon `U09-B` và Arena/E2E PvP `U09-C`, chưa merge/push `origin/main`).*
- **Nền kế thừa:** `U09-A0` (`ea4f84e69c6992aa95d6658d4a793123aaa8e47c`, nhánh `u09/a0-contracts`, nền `origin/main = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8`).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U09\U09-A1\Source` trên nhánh `u09/a1-party-instance-core` *(dùng `alternates` + `sparse-checkout` bỏ qua `Docs/U01–U04` & `Evidence`, đã giải nén & xác minh SHA-256 đủ `816/816` tài sản LFS từ kho read-only cục bộ)*.
- **Toolchain cố định (`AGENTS.md §4.5`):** `UE_SDKS_ROOT = D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK` (MSVC `14.51.36231`), build với `-WaitMutex -NoHotReloadFromIDE`.
- **Dung lượng ổ `D:` còn trống sau đợt:** `300,66 GiB`.

---

## 1. Phạm vi thay đổi đã triển khai trong `U09-A1`

### 1.1. Mở rộng Backend Python stdlib + SQLite WAL (`Backend/U07/`) — Giữ nguyên `schema_version = 1`
- **`Backend/U07/catalog_manifest_v3.json`** *(mới, đồng nhất byte-for-byte với `Docs/U09/catalog_manifest_v3.json`)* & **`Backend/U07/catalog.py`**: mặc định nạp `catalog_manifest_v3.json` (tự fallback `v2`/`v1`), giữ nguyên `100%` toàn bộ định nghĩa `v1`/`v2` và bổ sung `21` vật phẩm, `8` respawn anchors, `6` monster archetypes, `dungeon_modes` (`group4`, `story_solo`) và `pvp_1v1_rewards`.
- **`Backend/U07/errors.py`**: bổ sung 14 mã lỗi `U09` (`ERR_NOT_PARTY_LEADER`, `ERR_NOT_IN_PARTY`, `ERR_PARTY_INVITE_NOT_FOUND`, `ERR_ALREADY_IN_PARTY`, `ERR_PARTY_FULL`, `ERR_SOLO_REQUIRES_NO_PARTY`, `ERR_IN_PVP_QUEUE`, `ERR_INSTANCE_ALREADY_ACTIVE`, `ERR_INSTANCE_MISMATCH`, `ERR_REVIVE_BOSS_LOCKED`, `ERR_REVIVE_INTERRUPTED`, `ERR_FORBIDDEN_IN_PVP`, `ERR_RATE_LIMITED`, `ERR_NO_GAME_SERVER_AVAILABLE`).
- **`Backend/U07/coordination.py`** *(mới)*: `U09CoordinationService` (bảo vệ bằng `threading.RLock`, dọn TTL mời `60 s` & cửa sổ grace disconnect PvP `45 s`):
  - Quản lý Party 1–4 người (`create`, `invite` chống spam `<= 5/60s`, `respond`, `leave` tự chuyển quyền Leader/tự giải tán, `kick` khóa khi đang giao tranh Boss, `disband`, `me`).
  - Khởi động Dungeon (`group4` / `story_solo` cấm party `> 1`), Hàng chờ PvP 1v1 FIFO cấm trùng `account_id`, Server Registry (`/internal/v1/servers/{register,heartbeat}`), Vòng đời Instance (`/internal/v1/instances/{id}`, `/state`, `/member-event`), và Active Assignment cho reconnect.
- **`Backend/U07/repository.py`** & **`Backend/U07/server.py`**: mở rộng `issue_join_ticket` hỗ trợ `inst`, `pty`, `mode` giữ `v: 1` tương thích ngược 100%, tự định tuyến reconnect về đúng `instance_id` & `server_address` đang dở, từ chối lệch `requested_instance_id` (`409 ERR_INSTANCE_MISMATCH`), và thêm `/admin/v1/instances` (`0` rò rỉ bí mật).
- **`Backend/U07/tests/test_u09_coordination.py`** *(mới)* & **`test_u08_pve.py`**: `10` cụm kiểm thử `T_U09_B01..T_U09_B10` phủ trọn Party, Dungeon Launch, PvP Queue FIFO, Reconnect Join Ticket, Idempotency `dungeon:<id>:clear:char:<cid>` & `pvp:<id>:result:char:<cid>`, và Admin audit `0` bí mật.

### 1.2. Hook C++ tối giản & Lõi `Source/AnimeMMORPG/U09/` (`0` plugin mới, `0` thay đổi `.uproject`/`Config/`/`Content/`)
- **`Source/AnimeMMORPG/U09/U09Types.h/.cpp`** *(mới)*: `FU09Catalog` (5 vật phẩm Dungeon `0%` tốc chạy/anim, 2 archetype Boss/Core `U09_BOSS_CORE_WARDEN`/`U09_BOSS_RESONANCE_CORE`, 4 anchor U09), `GetDungeonModeProfile` (`Group4` vs `StorySolo`), `GetPvPRewardXp` (`80/50/30/0`), `BuildDungeonClearIdempotencyKey`, `BuildPvPResultIdempotencyKey`, và các USTRUCT Party/Instance/Result.
- **`Source/AnimeMMORPG/U08/U08PvETypes.cpp`**: `FU08PvECatalog::FindItem` fallback sang `FindU09ItemDefinition` để chỉ số trang bị Dungeon hoạt động trong `ERuleSet::PvE` và bị xóa `100%` trong `ERuleSet::PvP`; `FormatUserErrorMessage` hỗ trợ đầy đủ 14 mã lỗi `U09` kèm tiền tố tiếng Việt phi-màu-sắc (`[TO DOI]`, `[KHONG THE CUU]`, `[CAM TRONG PVP]`, `[PHIEN INSTANCE]`, `[HANG CHO PVP]`).
- **`Source/AnimeMMORPG/U08/U08PvEWorldSubsystem.cpp`**: khóa cứng `HandleUpgradeSkill`, `HandleRespecSkills`, `HandleEquipItem`, `HandleMoveItem`, `HandleClaimOverflowItem` với `ERR_FORBIDDEN_IN_PVP` khi `RuleSet == ERuleSet::PvP` hoặc `bInActiveMatch == true`.
- **`Source/AnimeMMORPG/U02/U02CombatComponent.h/.cpp`**: thêm `ApplyTemporaryPvPPrepBuild` (đổi build tạm trong `Prep` không phát `OnBuildSwitchCommitted` ghi đè SQLite PvE theo `U09-Q4`) và `ScrubAllEffectsAndResetForPvP` (thanh tẩy 100% DoT/StatMod/Tag/Shield/Trap/Zone/QueuedIntents).
- **`Source/AnimeMMORPG/U07/U07PersistenceTypes.h/.cpp`** & **`U07BackendSubsystem.h/.cpp`**: mở rộng `FU07JoinTicketPayload` / `FU07JoinTicketResponse` & `SignJoinTicket`/`VerifyJoinTicket` cho `inst`/`pty`/`mode` (tương thích ngược `U07`), thêm các hàm bất đồng bộ Client/Internal cho Party, Dungeon, PvP Queue, Active Assignment & Instance lifecycle.
- **`Source/AnimeMMORPG/Tests/U09CoreTests.cpp`** *(mới)*: 4 bài Automation `AnimeMMORPG.U09.A1.*` kiểm chứng Join Ticket v3, Scaling/Catalog/ErrorFormat, PvP Isolation Guard (`ERR_FORBIDDEN_IN_PVP`), và Pre-Match Scrub + khôi phục nguyên vẹn trạng thái PvE hợp lệ.

---

## 2. Bằng chứng Build & Kiểm thử

### 2.1. Backend Unit Tests (Python `3.13.9` stdlib + SQLite `3.50.4` WAL, `-W error`)
- **Tệp log:** `Artifacts/U09/U09-A1/backend-test-1.log`
- **Lệnh:** `python -B -W error -m unittest discover -s Backend\U07\tests -t . -p "test_*.py" -v`
- **Kết quả:** **`Ran 25 tests in 16.188s — OK`** (**`25 / 25` PASS**, `0` fail, `0` warnings: `10/10` U07 + `5/5` U08 + `10/10` U09, `exit 0`).

### 2.2. Build `AnimeMMORPGEditor Win64 Development` (`LocalSDK` MSVC `14.51.36231`)
- **Tệp log:** `Artifacts/U09/U09-A1/build-editor-1.log`
- **Kết quả:** Build sạch ngay lượt đầu trong `123,81 s`, `exit 0`, `0` lỗi biên dịch.
- **SHA-256 `Binaries/Win64/UnrealEditor-AnimeMMORPG.dll`:** `3fd977bcaa8dbc57c2af4371f8ed76ad55691a1f4cb00537b2ddd07151a83aca`.

### 2.3. Full UE Automation Suite (`UnrealEditor-Cmd.exe -NullRHI`)
- **Tệp log & tổng hợp:** `Artifacts/U09/U09-A1/Automation-1/automation.log`, `Automation-1/automation-summary.json`
- **Kết quả (`Automation-1`):** **`181 / 181` PASS** (`88` Succeeded + `93` SucceededWithWarnings, `0` Failed, `0` NotRun, thời gian báo cáo `15,35 s`, `exit 0`):
  - Hồi quy `U00–U08`: **`177 / 177` PASS** (`0` fail).
  - Bài mới `U09.A1`: **`4 / 4` PASS** (`JoinTicketV3AndCodecParity` `0` warn/err, `DungeonScalingAndRewardCatalog` `0` warn/err, `PvPIsolationGuardBlocksGearAndRankUpgrades` `6` warn chuẩn NullRHI không mesh / `0` err, `PreMatchScrubAndValidPvEStateRestore` `6` warn chuẩn NullRHI không mesh / `0` err).
- **Vệ sinh hậu kiểm UE:** Lưu diff `SecurityToken=...` vào `Artifacts/U09/U09-A1/generated-default-engine.diff`, hoàn nguyên `Config/DefaultEngine.ini`, xóa sạch `__pycache__/`, đảm bảo **`0` thay đổi `.uproject`/`Config/`/`Content/`**.

---

## 3. Bảo toàn môi trường gốc & Điểm dừng review trước `U09-B`

- **Checkout gốc `D:\Data\AnimeMMORPG`:** Nguyên vẹn `HEAD = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8` cùng đúng `4` mục cục bộ ban đầu (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
- **Tiến trình `UnrealEditor` gốc & bằng chứng niêm phong `Artifacts\U04`–`U08`, `U09-A0`:** Hoàn toàn không bị chạm tới.
- **Bước kế tiếp sau khi người dùng duyệt `U09-A1`:** Triển khai đợt **`U09-B`** (`u09/b-dungeon-4p-solo`) — dựng bản đồ `L_U09_DungeonSlice.umap` qua Commandlet cô lập (`5/5` Smoke), triển khai `AU09DungeonGameMode`, `UU09DungeonWorldSubsystem`, Boss `AU09DungeonBoss` 3 cơ chế + Thanh Thế, Cứu đồng đội `5 s / 30% HP` & khóa giao tranh Boss, Wipe/Reset, `StorySolo`, thưởng cá nhân 1 lần + UI Dungeon/Party/Result, Full Automation & Package Win64.

# U09-C — Báo Cáo Hoàn Thành Đấu Trường PvP 1v1, Cô Lập PvE ↔ PvP & Live E2E Toàn Cục (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-14`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Đợt `U09-C`: Bản đồ `L_U09_PvPArena.umap` + Commandlet dựng map đối xứng, `AU09PvPGameMode`, `UU09PvPMatchSubsystem`, `AU09PvPStateActor`, Chết đồng thời `U09-Q3` trong `UU02CollisionWorld`, Cô lập PvE ↔ PvP 4 lớp, Bảo toàn Pawn mất kết nối (`AU01PlayerController::PawnLeavingGame`), `UU09PvPResultWidget` & `DrawU09PvPHUD`, Automation **`192/192` PASS**, Backend **`25/25` PASS**, Build Editor & Game Win64, Package Win64 **`48` tệp / `1.049,92 MB`**, **`6/6` Map Smoke PASS**, Live E2E **`4/4` cổng (`U09-C1` 4 client Dungeon, `U09-C2` 1 client StorySolo, `U09-C3` 2 client PvP 1v1 + trả PvE, `0` rò rỉ bí mật)**; chưa merge/push `origin/main`).*
- **Nền kế thừa:** `U09-B` (`24222c7c3c0e6730b7d1f8f9d0462fd17f4a4480`, nhánh `u09/b-dungeon-4p-solo`, nền `origin/main = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8`).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U09\U09-C\Source` trên nhánh `u09/c-pvp-1v1-and-e2e` *(dùng `alternates` + `sparse-checkout` bỏ qua `Docs/U01–U04` & `Evidence`, đã giải nén đủ `817/817` tài sản LFS nền + đóng gói `L_U09_PvPArena.umap` đúng LFS pointer + object cục bộ)*.
- **Toolchain cố định (`AGENTS.md §4.5`):** `UE_SDKS_ROOT = D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK` (MSVC `14.51.36231`), build với `-WaitMutex -NoHotReloadFromIDE`.
- **Dung lượng ổ `D:` còn trống sau đợt:** `281,24 GiB`.

---

## 1. Phạm vi thay đổi đã triển khai trong `U09-C`

### 1.1. Bản đồ `L_U09_PvPArena.umap` & Cấu hình Cook (`U09.05`)
- **`Source/AnimeMMORPG/U09/U09WorldAuthoringEditor.h/.cpp`**: bổ sung `UU09BuildPvPArenaCommandlet` (`-run=U09BuildPvPArena`, `#if WITH_EDITOR`) dựng bản đồ đối xứng `40 m × 30 m` gồm Khoang Xuất Phát A/B (`(-1600, 0)` & `(+1600, 0)`), `PVP_GATE_A`/`PVP_GATE_B` (`AU09DungeonGateActor`), `4` trụ che tầm nhìn `(±600, ±550)`, `AU09PvPStateActor`, ánh sáng, `RecastNavMesh` đã bake và `GameModeOverride = AU09PvPGameMode`.
- **`Content/AnimeMMORPG/Maps/L_U09_PvPArena.umap`** *(mới, Git LFS)*: `61.933` bytes (`sha256: 1be5f3ff8e56bbae35f9377346f435479f87fccbc3d527ecfb9c59a0bfff5b15`, pointer blob `a9f3beaa1daf86c1b1f687fcf59efc0b6b0feb29`).
- **`Config/DefaultGame.ini`**: bổ sung `+MapsToCook=(FilePath="/Game/AnimeMMORPG/Maps/L_U09_PvPArena")` (`0` plugin mới).

### 1.2. Đấu Trường 1v1, Máy Trạng Thái Đủ Nhánh & Cô Lập Tuyệt Đối PvE ↔ PvP (`U09.05`–`U09.07`)
- **`Source/AnimeMMORPG/U09/U09PvPActors.h/.cpp`** *(mới)*: `AU09PvPStateActor` replicate `InstanceId`, `MatchState`, `PhaseEndServerSeconds`, `FighterA/B`, `StatusBannerText` & `FighterResults`.
- **`Source/AnimeMMORPG/U09/U09PvPMatchSubsystem.h/.cpp`** *(mới)*:
  - Máy trạng thái `WaitingForPlayers (30s)` -> `PrepCountdown (20s)` -> `Active (300s)` -> `Finished (10s)` -> `Closing`.
  - Xử lý đầy đủ 100% nhánh kết thúc: `Win_KO`/`Loss_KO` (`80`/`30 XP`), `Win_TimeoutHP`/`Loss_TimeoutHP` (`80`/`30 XP`), `Draw_Timeout` (`50`/`50 XP`), `Draw_SimultaneousKO` (`50`/`50 XP` tại cùng barrier `U09-Q3`), `Win_Forfeit`/`Loss_Forfeit` (`80`/`0 XP`), `Win_DisconnectTimeout`/`Loss_DisconnectTimeout` (`80`/`0 XP` sau grace `45 s`), `Canceled_NoShow` (`0 XP`).
  - **4 lớp cô lập PvE ↔ PvP:** (1) Chuẩn hóa `1000 HP / 1.0x Attack / 0 Def / 5% Crit / SkillRank 1`, (2) `ScrubAllEffectsAndResetForPvP` cả khi vào `Prep` và trước khi mở cổng `Active`, (3) Chặn nâng bậc/đổi đồ/lấy kho bằng `ERR_FORBIDDEN_IN_PVP` (`U08PvEWorldSubsystem.cpp`) + cho phép đổi build tạm `Spec` trong `Prep` mà không đụng SQLite `build_revision` (`U09-Q4`), (4) `RestoreValidPvEStateAuthority` trả nguyên vẹn `ERuleSet::PvE`, `MaxHP`, trang bị, `SkillRanks` & build gốc khi rời trận.
- **`Source/AnimeMMORPG/U02/U02CollisionWorld.cpp`**: tích hợp `UU09PvPMatchSubsystem` vào `CanDamage`, `BeforeContacts`, `AfterBarrier`, `RecordConfirmedHitAuthority` và đánh giá **`Draw_SimultaneousKO` (`U09-Q3`)** chỉ khi hai đòn kết liễu nằm ở đúng cùng timestamp barrier `Stop` trong `L_U09_PvPArena`.
- **`Source/AnimeMMORPG/U01/U01PlayerController.*` & `U09PvPGameMode.*`**: ghi đè `AU01PlayerController::PawnLeavingGame()` để giữ nguyên Pawn đang `Active` trên sân (không bất tử, không hủy Pawn khi client ngắt kết nối); trong `AU09PvPGameMode::CompleteU07PlayerHydration` ưu tiên `TryReclaimDisconnectedPawn` **trước** `Super::CompleteU07PlayerHydration` để client reconnect lấy lại đúng Pawn cũ với nguyên HP & cooldown mà không tạo pawn thứ 2.
- **`Source/AnimeMMORPG/U09/U09PvPWidgets.h/.cpp` & `U03Encounter.cpp`**: `UU09PvPResultWidget` thuần C++ (kết quả, thống kê `Damage/Block/Parry/Interrupt`, `+XP` idempotent, nút `>> VE KHU AN TOAN <<` kích hoạt khôi phục PvE) + `DrawU09PvPHUD`.
- **`Source/AnimeMMORPG/U09/U09DungeonGameMode.*` & `U07/U07BackendSubsystem.cpp`**: đăng ký Server qua `-U09ServerAddress=` / `-U09ServerRole=` trong `BeginPlay` và bổ sung các lệnh E2E non-shipping (`u09_status`, `u09_pvp_prep_build`, `u09_pvp_forfeit`, `u09_return_hub`, `u09_srv_dungeon_*`, `u09_srv_pvp_*`).
- **`Source/AnimeMMORPG/Tests/U09PvPTests.cpp`** *(mới)*: `6` bài Automation `AnimeMMORPG.U09.C.*`.

---

## 2. Lịch Sử Build, Automation, Package, Smoke & Live E2E (`0` che giấu lỗi)

| Hạng mục / Lượt chạy | Kết quả | Chi tiết xác minh | Tệp bằng chứng |
| :--- | :--- | :--- | :--- |
| Authoring `L_U09_PvPArena.umap` | `PASS` (`exit 0`) | Commandlet dựng arena đối xứng + baked NavMesh (`61.933 B`) | `authoring-pvp-map-1.log` |
| Backend Unit Tests (`-W error`) | **`25 / 25` PASS** | Python `3.13.9` + SQLite `3.50.4`, `16,655 s`, `0` warning (`Backend/` `0` diff) | `backend-test-1.log` |
| Build Editor (`1`..`6`) | `1..3` Fail; `4..6` Pass | Lưu nguyên các lượt sửa header/test/E2E MobsCopy | `build-editor-1..6.log` |
| **Build Editor #7 (cuối)** | **`Succeeded` (`exit 0`)** | DLL SHA-256 `c50ef089e22484be7ea5329c99771d8cb4c895ed835af73d2567ac3fbcb9e752` | `build-editor-7.log` |
| Build Game (`1`..`2`) | `Succeeded` | Lưu nguyên các lượt trước khi fix `CompleteU07PlayerHydration` | `build-game-1..2.log` |
| **Build Game #3 (cuối)** | **`Succeeded` (`exit 0`)** | `.exe` SHA-256 `07cc56ba4595dcc09d26ce85b14d3cd6b768f3127213fb5b1d855662f0210182` | `build-game-3.log` |
| Automation #1..#3 | `191/192`, `192/192`, `192/192` | Lưu nguyên lượt fail `SpecA/SpecB` ở #1 và các lượt trước #4 | `Automation-1..3/` |
| **Automation #4 (sau sửa cuối)** | **`192 / 192` PASS** | **`90` Succeeded + `102` SucceededWithWarnings, `0` Failed, `0` NotRun (`16,38 s`)**: `177` `U00–U08` + `4` `U09.A1` + `5` `U09.B` + `6` `U09.C` | `Automation-4/` |
| Package Win64 #1..#2 & Smoke #1..#2 | `PASS` | Lưu nguyên các lượt trước khi fix `CompleteU07PlayerHydration` | `Package-1..2/`, `Smoke-1..2/` |
| **Package Win64 #3 (cuối)** | **`PASS` (`exit 0`)** | **`48` tệp / `1.049,92 MB`**, `.exe` khớp nguyên byte bản build (`07cc56ba...`), `0` tệp Backend/DB/bí mật | `package-3.log`, `package-audit.json` |
| **Map Smoke #3 (`Smoke-3`)** | **`6 / 6` PASS** | `AnimeMMORPG.exe` thật `-NullRHI`, `exit 0`, `worldLoaded=true`, `cleanExit=true`, `u07LogLines=0`, `errorOrFatalLines=0` trên cả 6 map (thêm `L_U09_PvPArena` nạp `U09PvPGameMode`) | `Smoke-3/smoke-summary.json` |
| Live E2E #1..#12 | `Invalid/Failed` | Lưu nguyên 12 lượt tinh chỉnh harness & phát hiện bug reconnect HP `E2E-10` | `E2E-1..12/`, `e2e-run-1..12.log` |
| **Live E2E #13 (`E2E-13`)** | **`4 / 4` GATES PASS (`exit 0`)** | `U09-C1` (4 client Dungeon `Group4` + `80/80` overflow + 5s revive + reconnect `inst_d1` + Boss lock + Wipe reset + clear), `U09-C2` (1 client `StorySolo` Boss `6300 HP`), `U09-C3` (2 client PvP 1v1 `1000 HP`, `ERR_FORBIDDEN_IN_PVP`, `SpecB` prep, disconnect `750 HP` -> reconnect nguyên Pawn, KO, trả PvE `1380 HP` & `build_revision` nguyên `[2, 2]`), `U09-C4` (`33` tệp, **`0` rò rỉ bí mật**); SQLite `18` tx / `144` bút toán, `5` key Dungeon + `2` key PvP duy nhất | `E2E-13/e2e-summary.json`, `E2E-13/sqlite-audit.json`, `E2E-13/secret-scan.json` |

---

## 3. Hậu Kiểm & Bảo Toàn Môi Trường Gốc

- **Hậu kiểm UE:** Lưu diff `SecurityToken=...` vào `Artifacts/U09/U09-C/generated-default-engine.diff`, hoàn nguyên `Config/DefaultEngine.ini`, xóa `Build/` & `3` thư mục `__pycache__/`, kiểm tra `0` lỗi UTF-8, `0` thay đổi `Backend/`.
- **Checkout gốc `D:\Data\AnimeMMORPG`:** Nguyên vẹn `HEAD = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8` cùng đúng `4` mục cục bộ ban đầu; `UnrealEditor` gốc & toàn bộ bằng chứng `Artifacts\U04..U08`, `U09-A0`, `U09-A1`, `U09-B` không bị chạm tới.

# U09-B — Báo Cáo Hoàn Thành Dungeon 4 Người, Boss 3 Cơ Chế & Bản Cốt Truyện 1 Người (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-14`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Đợt `U09-B`: Bản đồ `L_U09_DungeonSlice.umap` + Commandlet dựng map cô lập, `AU09DungeonGameMode`, `UU09DungeonWorldSubsystem`, Boss `AU09DungeonBoss` (`U09_BOSS_CORE_WARDEN`, 3 cơ chế + Thanh Thế), Cứu đồng đội `5,0 s / 30% HP` + Khóa Boss, Wipe/Reset, `StorySolo`, Thưởng cá nhân idempotent + UI Dungeon/Result, Automation **`186/186` PASS**, Build Editor & Game Win64, Package Win64 **`48` tệp / `1.049,34 MB`**, **`5/5` Map Smoke PASS**; chưa triển khai Arena & PvP 1v1 `U09-C`, chưa merge/push `origin/main`).*
- **Nền kế thừa:** `U09-A1` (`1b92e42ccbdc6d06049eebd58e899184ec8cff44`, nhánh `u09/a1-party-instance-core`, nền `origin/main = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8`).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U09\U09-B\Source` trên nhánh `u09/b-dungeon-4p-solo` *(dùng `alternates` + `sparse-checkout` bỏ qua `Docs/U01–U04` & `Evidence`, đã giải nén đủ `816/816` tài sản LFS nền + đóng gói `L_U09_DungeonSlice.umap` đúng LFS pointer + object cục bộ)*.
- **Toolchain cố định (`AGENTS.md §4.5`):** `UE_SDKS_ROOT = D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK` (MSVC `14.51.36231`), build với `-WaitMutex -NoHotReloadFromIDE`.
- **Dung lượng ổ `D:` còn trống sau đợt:** `291,91 GiB`.

---

## 1. Phạm vi thay đổi đã triển khai trong `U09-B`

### 1.1. Bản đồ `L_U09_DungeonSlice.umap` & Cấu hình Cook (`U09.02`, `U09.04`)
- **`Source/AnimeMMORPG/U09/U09WorldAuthoringEditor.h/.cpp`** *(mới, `#if WITH_EDITOR`)*: `UU09BuildDungeonSliceCommandlet` (`-run=U09BuildDungeonSlice`) dựng hoàn toàn bằng code bản đồ 3 phòng tuyến tính `L_U09_DungeonSlice.umap` gồm Vùng Tập Kết (`U09_SafeZone_Staging`), `GATE_1..GATE_3` (`AU09DungeonGateActor`), `U09_Checkpoint_Start` (`-3600`), `U09_Checkpoint_Mid` (`+1700` trước phòng Boss), `AU09DungeonStateActor`, `AU09DungeonBoss` (`+4200`), `UNavMeshBoundsVolume`, `GameModeOverride = AU09DungeonGameMode`.
- **`Content/AnimeMMORPG/Maps/L_U09_DungeonSlice.umap`** *(mới, Git LFS)*: `82.669` bytes (`sha256: 807ccac1cc7c5090dd32e86e82ec8fab2652309b65ef7690313ee7d8ad03e9ff`, pointer blob `7a6690b7e4d5f305aaeec7a14671996aeebffdf7`).
- **`Config/DefaultGame.ini`**: bổ sung `+MapsToCook=(FilePath="/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice")` (`0` plugin mới).

### 1.2. Gameplay Dungeon 4 Người, Boss 3 Cơ Chế, Cứu Đồng Đội, Wipe/Reset & `StorySolo` (`U09.02`–`U09.04`)
- **`Source/AnimeMMORPG/U09/U09DungeonActors.h/.cpp`** *(mới)*: `AU09DungeonGateActor` (mở/đóng collision + hiển thị trạng thái), `AU09DungeonCoreActor` (`Lõi Cộng Hưởng` 800 HP `Group4` / 300 HP `StorySolo` gắn `UU02VitalComponent` & `UU02HurtboxComponent`), `AU09DungeonStateActor` (replicate `Stage`, `bBossEncounterActive`, `ReviveState`, `WipeCount`, `SharedResult`, `MemberRewards`).
- **`Source/AnimeMMORPG/U09/U09DungeonBoss.h/.cpp`** *(mới)*: `AU09DungeonBoss` (`U09_BOSS_CORE_WARDEN`, `18.000` HP / `1.000` Thế `Group4` và `0,35x` HP / `0,65x` Damage / `400` Thế `StorySolo`, miễn nhiễm Grab/Launch) + `FU09BossSkillCatalog` (`8001` Quét Chém Trước Mặt, `8002` Trọng Kích Đập Đất 7m unblockable, `8003` Xung Kích Đường Thẳng `22m × 5m`, `8004` Phá Vỡ Trọng Lực vòng tròn, `8005` Kết Giới Cộng Hưởng + spawn Lõi Cộng Hưởng ở `65%`/`30%` HP, `8006` Sốc Điện Xung Quanh); phá hết Lõi gây Choáng `4,0 s` & mở cửa sổ Suy Yếu `+25%` sát thương; phá Thanh Thế `1.000` cắt đứt đòn đang tích; chơi được trọn vẹn bằng mọi tổ hợp Kiếm Vũ & Cơ Xạ không bắt buộc nghề chưa có.
- **`Source/AnimeMMORPG/U09/U09DungeonWorldSubsystem.h/.cpp`** *(mới)*:
  - Chu kỳ Phòng 1 (`Wave1` + `Wave2`) -> Phòng 2 (Tinh anh) -> Checkpoint `U09_DUNGEON_MID` -> Phòng 3 (`Boss`), mở cửa `GATE_1..3` đúng tiến độ.
  - **Cứu đồng đội (`Description.md §19`):** kênh `5,0 s` tại `[G]`, hồi sinh tại chỗ đúng **`30%` MaxHP**, bị ngắt ngay bởi sát thương dương / di chuyển `> 20 cm` / hành động khác (`ERR_REVIVE_INTERRUPTED`), **khóa tuyệt đối khi đang giao tranh Boss** (`ERR_REVIVE_BOSS_LOCKED`).
  - **Wipe / Reset sạch:** toàn bộ người chơi đang kết nối gục ngã trong `Group4` đếm `3,0 s` (hoặc `5,0 s` ở `StorySolo`) -> reset sạch Boss/Lõi/quái phòng hiện tại, xóa hiệu ứng còn sót và đưa cả đội về Checkpoint mở khóa gần nhất.
  - **Thưởng cá nhân đúng 1 lần:** khóa `IdempotencyKey = dungeon:<instance_id>:clear:char:<cid>` với `allow_overflow = true`, tách riêng bảng thưởng `Group4` vs `StorySolo`.
- **`Source/AnimeMMORPG/U09/U09DungeonGameMode.h/.cpp` & `U09DungeonWidgets.h/.cpp`** *(mới)*: GameMode Dungeon, HUD thuần C++ (`DrawU09DungeonHUD`) hiển thị tiến độ phòng, Boss HP/Thế, trạng thái cứu đồng đội & `UU09DungeonResultWidget` (bảng kết quả Dungeon rõ thời gian/số lần wipe/cứu và phần thưởng cá nhân).
- **Hook tối giản các module nền:** `U01/U01PlayerController.*`, `U02/U02CombatComponent.h`, `U02/U02CollisionWorld.cpp`, `U02/U02HurtboxComponent.cpp`, `U02/U02VitalComponent.*`, `U03/U03ActionModel.h`, `U03/U03Encounter.*`, `U08/U08PlayerProgressComponent.cpp`, `U08/U08PvEMonster.*`, `U08/U08PvEWorldSubsystem.cpp`.
- **`Source/AnimeMMORPG/Tests/U09DungeonTests.cpp`** *(mới)*: `5` bài Automation `AnimeMMORPG.U09.B.*`.

---

## 2. Lịch Sử Build, Kiểm Thử & Đóng Gói (`0` bỏ qua / giữ nguyên lượt hỏng)

| Hạng mục / Lượt chạy | Kết quả | Chi tiết xác minh | Tệp bằng chứng |
| :--- | :--- | :--- | :--- |
| Authoring `L_U09_DungeonSlice.umap` | `PASS` (`exit 0`) | Commandlet tạo map + baked NavMesh (`82.669 B`) | `authoring-map-1.log` |
| Backend Unit Tests (`-W error`) | **`25 / 25` PASS** | Python `3.13.9` + SQLite `3.50.4`, `18,090 s`, `0` warning (`Backend/` `0` diff) | `backend-test-1.log` |
| Build Editor (`1`..`6`) | `1,4` Fail; `2,3,5,6` Pass | Lưu nguyên bản các lượt sửa compile/test | `build-editor-1..6.log` |
| **Build Editor #7 (cuối)** | **`Succeeded` (`exit 0`)** | `8,57 s`, `UnrealEditor-AnimeMMORPG.dll` SHA-256 `b8c806071e710b5982a5dcba02fdc4bc06544112ed967eb99a22597358870f68` | `build-editor-7.log` |
| Build Game Win64 #1 | `Failed` (`exit 6`) | Thiếu `#if WITH_EDITOR` quanh `SetActorLabel` trong `U09DungeonWorldSubsystem.cpp:387` | `build-game-1.log` |
| **Build Game Win64 #2 (cuối)** | **`Succeeded` (`exit 0`)** | `25,78 s`, `AnimeMMORPG.exe` SHA-256 `f36daa0663d2752758146133e91b5047fb1cbdf4a193121fa2fd82aa8d4ce0b7` | `build-game-2.log` |
| Automation #1..#3 | `182/186`, `184/186`, `185/186` | Lưu nguyên các lượt fail trước khi fix `Revive5sInterruptAndBossLock` (tránh Room1 wave 2 spawn ngắt kênh 5s) | `Automation-1..3/` |
| Automation #4 | `186 / 186` PASS (`16,85 s`) | Trước khi thêm `#if WITH_EDITOR` guard | `Automation-4/` |
| **Automation #5 (sau sửa cuối)** | **`186 / 186` PASS** | **`88` Succeeded + `98` SucceededWithWarnings, `0` Fail, `0` NotRun (`17,10 s`, `exit 0`)**: `177` `U00–U08` + `4` `U09.A1` + `5` `U09.B` PASS | `Automation-5/` |
| **Package Win64 (`Package-1`)** | **`PASS` (`exit 0`)** | `48` tệp / **`1.049,34 MB`** (`51 s`), `AnimeMMORPG.exe` khớp nguyên byte bản build (`f36daa06...`), `0` tệp Backend/DB/bí mật | `package-1.log`, `package-audit.json` |
| **Map Smoke (`Smoke-1`)** | **`5 / 5` PASS** | Binary thật `Package-1\Windows\AnimeMMORPG\Binaries\Win64\AnimeMMORPG.exe`, `-NullRHI`, `exit 0`, `u07LogLines=0`, `errorOrFatalLines=0` trên cả 5 map (`L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`, `L_U08_PvESlice`, **`L_U09_DungeonSlice`** với `Game class is 'U09DungeonGameMode'`) | `Smoke-1/smoke-summary.json` |

---

## 3. Hậu Kiểm, Bảo Toàn Môi Trường Gốc & Điểm Dừng Trước `U09-C`

- **Hậu kiểm UE:** Lưu diff `SecurityToken=...` do UE tự chèn vào `Artifacts/U09/U09-B/generated-default-engine.diff`, hoàn nguyên `Config/DefaultEngine.ini`, xóa sạch `Build/` & `4` thư mục `__pycache__/`, kiểm tra `0` lỗi UTF-8, `0` thay đổi `Backend/`.
- **Checkout gốc `D:\Data\AnimeMMORPG`:** Nguyên vẹn `HEAD = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8` cùng đúng `4` mục cục bộ ban đầu; `UnrealEditor` gốc & toàn bộ bằng chứng `Artifacts\U04..U08`, `U09-A0`, `U09-A1` không bị chạm tới.
- **Bước kế tiếp sau khi người dùng duyệt `U09-B`:** Triển khai đợt **`U09-C`** (`u09/c-pvp-1v1-and-e2e`) — bản đồ `L_U09_PvPArena.umap`, `AU09PvPGameMode`, hàng chờ 1v1 không xếp hạng, chuẩn hóa 100% build & cô lập tuyệt đối PvE ↔ PvP, máy trạng thái thắng/thua/hòa/chết đồng thời/forfeit/reconnect grace `45 s`, UI kết quả 1v1, Live E2E **4 client thật hoàn thành Dungeon + 2 client thật đấu 1v1**, đóng gói & khép `U09`.

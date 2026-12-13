# U08-B — Báo Cáo Hoàn Thành Bản Đồ PvE `L_U08_PvESlice`, 4 Archetype Quái AI & Vòng Chơi Cốt Lõi (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-13`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Đợt `U08-B`: Bản đồ blockout `L_U08_PvESlice` bake sẵn `RecastNavMesh` + 4 archetype quái AI + vòng chơi PvE XP/Cấp/Nâng kỹ năng/Drop/Kho/Thưởng tràn Tinh anh/Checkpoint/Chết-Hồi sinh + Full Automation `175/175` + Backend `15/15` + Build Game Win64 + Package Win64 + `4/4` Map Smoke; phần Nhiệm vụ `U08.02` & chia sẻ mục tiêu nhiệm vụ được ghi nhận `DEFERRED` theo quyết định `U08-Q6` của người dùng; chưa triển khai UI `U08-C` và chưa merge/push `origin/main`).*
- **Nền kế thừa:** `U08-A1` (`d9cb1d72896df9914ab40a82233848944046bdf9`, nhánh `u08/a1-backend-core`, nền `origin/main = e480c87194fd7ff51cb92601c36736ebc0fed02f`).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U08\U08-B\Source` trên nhánh `u08/b-world-ai-loop` *(alternates + sparse-checkout + `815/815` tài sản LFS hiện hữu + `1` bản đồ mới `L_U08_PvESlice.umap` lưu chuẩn LFS pointer & object cục bộ)*.
- **Toolchain cố định (`AGENTS.md §4.5`):** `UE_SDKS_ROOT = D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK` (MSVC `14.51.36231`), `-NoHotReloadFromIDE`.
- **Dung lượng ổ `D:` còn trống sau đợt:** `123,69 GiB`.

---

## 1. Phạm vi thay đổi đã triển khai trong `U08-B`

### 1.1. Điều chỉnh phạm vi theo phê duyệt người dùng (`U08-Q6`)
- **`Docs/U08/DECISIONS.md`**: bổ sung mục `U08-Q6` ghi nhận minh bạch việc hoãn (`DEFERRED`) phần hệ thống Nhiệm vụ (`U08.02` và chia sẻ mục tiêu nhiệm vụ của `U08.06`) sang giai đoạn sau (`U10`/`U14.01`), giữ nguyên toàn bộ hạ tầng nền đã kiểm chứng ở `U07`/`U08-A1`; đồng thời kiểm chứng trọn vẹn cơ chế `reward_overflow` (`U08.05`) thông qua **thưởng hạ Tinh anh (`U08_ELITE`, `allow_overflow = true`)**.

### 1.2. 4 Archetype Quái AI & 7 Kỹ năng Authority (`U08.01`, `U08.04`)
- **`Source/AnimeMMORPG/U08/U08PvEMonster.h/.cpp`**:
  - Kế thừa `AU03Monster` mà không ảnh hưởng tới `AU03Encounter` của `U03–U05`.
  - Hỗ trợ đầy đủ 4 loại quái với đúng chỉ số & tốc độ chạy riêng biệt (qua `UU01CharacterMovement::SetMonsterBaseSpeedAuthority`):
    - **`U08_MELEE` (`Vệ Binh Cơ Khí`):** `600 HP`, `3,0 m/s`, aggro `10 m` / leash `15 m` / respawn `20 s`, chiêu **`7001 MOB_MeleeSlash`** (`MeleeBox`, `100 dmg`, đỡ/parry/ngắt được).
    - **`U08_RANGED` (`Xạ Thủ Cơ Khí`):** `450 HP`, `2,8 m/s`, aggro `14 m` / leash `18 m` / respawn `22 s`, giữ cự ly `6,5–12 m`, chiêu **`7002 MOB_RangedShot`** (`Projectile` `22 m/s`, tầm `16 m`, `80 dmg`, đỡ được, không parry, sinh thực thể đạn thật trong `FCombatEntityWorld`).
    - **`U08_MOBILE` (`Săn Mồi Cơ Giới`):** `520 HP`, `4,5 m/s`, aggro `12 m` / leash `16 m` / respawn `22 s`, chiêu **`7003 MOB_MobileDashStrike`** (`FMotionSpec` lao `5 m` + `MeleeBox` `90 dmg`, CD `4 s`) và **`7004 MOB_MobileQuickSlash`** (`70 dmg`).
    - **`U08_ELITE` (`Chỉ Huy Cơ Giới`):** `2.200 HP`, `3,5 m/s`, aggro `14 m` / leash `20 m` / respawn `35 s`, miễn nhiễm `Grab`/`Launch`, bộ 3 chiêu: **`7005 MOB_EliteConeCleave`** (`MeleeCone` `R=2,8 m`, `120°`, `120 dmg`), **`7006 MOB_EliteShockwave`** (`AoESphere` `R=3,5 m`, `160 dmg`, CD `8 s`, **`Block=KHÔNG`, `Parry=KHÔNG`**, telegraph vòng tròn đánh dấu X + `[XUYEN DO - NE!]`), và **`7007 MOB_EliteCharge`** (`FMotionSpec` lao `6 m` + `130 dmg` + `Slow 40% / 2,5 s`, CD `7 s`, ngắt được trong startup).
  - **Telegraph & Nhận diện phi-màu-đơn-thuần:** tỷ lệ hình khối khác nhau theo loại quái + bảng tên nổi (`[CAN CHIEN]` / `[TAM XA]` / `[CO DONG]` / `[TINH ANH]`) + nhãn chiêu + `UU03TelegraphComponent` có depth-test (`BoxSegments`, `LineWarningSegments`, `ConeSegments`, `CircleSegments`).
  - **Luật Leash & Reset sạch:** mục tiêu chết, bước vào Safe Zone, mất LOS liên tục `> 3 s`, hoặc quái rời `HomeLocation` vượt bán kính Leash → hủy chiêu (`ECutoff::Return`), xóa sạch danh sách đóng góp, miễn nhận/gây sát thương khi rút về, về tới `<= 50 cm` tự hồi `100% HP`, xóa sạch hiệu ứng và trở về `Idle`.

### 1.3. Vòng chơi PvE, Drop/Kho/Thưởng Tràn, Checkpoint & Hồi sinh (`U08.03`, `U08.05`, `U08.06`)
- **`Source/AnimeMMORPG/U08/U08WorldActors.h/.cpp`**: triển khai `AU08CheckpointActor` (`[CHECKPOINT | G]`), `AU08StorageActor` (`[RUONG KHO | G]`, `160` ô) và `AU08LootDropActor` (`[LOOT | G]`, personal loot gắn `IdempotencyKey` xác định `drop:<mob_spawn_id>:<death_gen>:char:<cid>`, TTL `120 s`).
- **`Source/AnimeMMORPG/U08/U08PvEWorldSubsystem.h/.cpp`**:
  - Cổng sát thương **`UU08PvEWorldSubsystem::CanDamage`** tích hợp vào `UU02CollisionWorld` (chỉ cho phép `Player ↔ AU08PvEMonster`, khóa cứng `0` PvP trên `L_U08_PvESlice`, chặn hoàn toàn sát thương vào/từ quái đang `Return` hoặc người chơi trong `SafeZone`).
  - Xử lý đầy đủ vòng hạ quái → cộng XP/lên cấp `1–10`/cộng SP → rớt Drop cá nhân → nhặt `[G]` (`allow_overflow=false`, từ chối `ERR_INVENTORY_FULL` và **bảo toàn nguyên drop trên đất khi túi `80/80` đầy**) → thưởng hạ Tinh anh (`allow_overflow=true`, tự chuyển sang **`reward_overflow`** khi túi đầy) → rút từ `reward_overflow` (`claim_overflow_item`) → cất/rút Rương Kho (`bank` `160` ô) → mặc/hoán đổi trang bị nguyên tử (`equip_item`, khóa nghề `ERR_WRONG_PROFESSION`) → nâng bậc kỹ năng (`upgrade_skill`) & phân lại điểm miễn phí trong Safe Zone OOC `>= 10 s` (`respec_skills`) → kích hoạt Checkpoint & Chết/Hồi sinh không cần lệnh quản trị (`HandlePlayerRespawn`).
  - Chạy đồng bộ sạch cả 2 chế độ: **Dedicated Server có `-U07BackendUrl`** (giao dịch HTTP async + `ApplyReceiptToServerSession`) và **Local Authority** (Standalone / Automation không cần Backend).
- **`Source/AnimeMMORPG/U08/U08PvEGameMode.h/.cpp`**: kế thừa `AU03EncounterGameMode`, bảo toàn xác thực 2 pha U07 (`PreLogin` HMAC / `PostLogin` claim / `Logout` release), bỏ giới hạn 4 station của C2, spawn người chơi tại `RespawnAnchorId` trong `ERuleSet::PvE`.
- **`Source/AnimeMMORPG/U08/U08PlayerProgressComponent.h/.cpp`** & **`U01PlayerController.cpp`**: bổ sung 7 RPC phía Server (`RequestInteract`, `RequestRespawn`, `RequestUpgradeSkill`, `RequestRespecSkills`, `RequestEquipItem`, `RequestMoveItem`, `RequestClaimOverflowItem`) và nối phím `[G]` (`InteractPressed`) ngoài lab fixture sang `RequestInteract()`.

### 1.4. Bản đồ Blockout `/Game/AnimeMMORPG/Maps/L_U08_PvESlice` (`U08.01`)
- **`Source/AnimeMMORPG/U08/U08WorldAuthoringEditor.h/.cpp`**: Commandlet cô lập **`UU08BuildPvESliceCommandlet`** (`-run=U08BuildPvESlice`) sinh sạch **`Content/AnimeMMORPG/Maps/L_U08_PvESlice.umap`** (`131.893` bytes, `sha256: cef848ce...738378b4`) gồm:
  - Sàn liên tục `126 m × 68 m` + tường biên + tường ngăn Hub có cổng rộng `8 m` + 6 cột/tường che tầm nhìn tại Bãi 1, Bãi 2 và Sân Tinh Anh.
  - 2 `AU06SafeZoneVolume` (Safe Hub + Tiền Đồn Checkpoint), 2 `AU08CheckpointActor` (`U08_HUB_GATE`, `U08_FIELD_OUTPOST`), 1 `AU08StorageActor`, `APlayerStart`, ánh sáng directional + skylight.
  - Đủ 8 quái `AU08PvEMonster` đặt đúng tọa độ (`3` Melee, `2` Ranged, `2` Mobile, `1` Elite).
  - Bake đồng bộ `RecastNavMesh` và tự xác minh thông đường hoàn chỉnh (`Hub → Outpost` và `Outpost → Elite Arena`) trước khi lưu.
- **`Config/DefaultGame.ini`**: bổ sung `+MapsToCook=(FilePath="/Game/AnimeMMORPG/Maps/L_U08_PvESlice")` (bản đồ thứ 4; bảo toàn nguyên vẹn 3 bản đồ U00–U07).

---

## 2. Bằng chứng Build, Kiểm thử, Đóng gói & Map Smoke (Bảo lưu nguyên mọi lượt lỗi)

### 2.1. Backend Unit Tests (`-W error`, Python 3.13.9 + SQLite 3.50.4 WAL)
- **`backend-test-1.log`:** **`15 / 15` PASS** (`10/10` U07 + `5/5` U08, `0` warnings, `12,94s`, `exit 0`).

### 2.2. Build Editor & Game Win64 (`LocalSDK` MSVC `14.51.36231`, `-NoHotReloadFromIDE`)
- **`build-editor-1.log` (bảo lưu lỗi lần đầu):** Thất bại biên dịch (`exit 6`) do sai tên 1 số trường struct giữa `U08PvEMonster.cpp` / `U08PvEWorldSubsystem.cpp` và `U06SkillTypes.h` / `U08PvETypes.h` (19/21 tệp đã pass ngay lần đầu).
- **`build-editor-2.log` (PASS):** Sửa xong biên dịch thành công (`12,76s`, `exit 0`).
- **`authoring-map-1.log` (PASS):** Chạy `-run=U08BuildPvESlice` sinh `/Game/AnimeMMORPG/Maps/L_U08_PvESlice.umap`, bake `RecastNavMesh` (`0,04s`) và xác minh thông đường (`0` lỗi, `exit 0`).
- **`build-editor-3.log` (PASS):** Build tăng dần sau bản vá test (`8,35s`, `exit 0`). SHA-256 `UnrealEditor-AnimeMMORPG.dll`: `4b1ebe82c1de41bce280eb25bf1d9d6989547e2851a7cd17d07f6069a303d028`.
- **`build-game-1.log` (PASS):** Build `AnimeMMORPG Win64 Development` (`85,40s`, `exit 0`, `0` lỗi). SHA-256 `AnimeMMORPG.exe`: `666746f36074cd98692acd62b664a1e31347cf75dd294d5899c90426f684d441`.

### 2.3. Full UE Automation Suite (`UnrealEditor-Cmd.exe -NullRHI`)
- **`Automation-1` (bảo lưu trung thực lượt lỗi):** **`174 / 175` PASS, `1` FAIL** (`FourMonsterArchetypesAndSkills` FAIL vì `SpawnHeadlessFloor` trong test chưa gọi `SetMobility(EComponentMobility::Movable)` trước `SetStaticMesh`, khiến quái rơi tự do và bị từ chối đánh do `Airborne`).
- **`Automation-2` (PASS toàn bộ):** **`175 / 175` PASS (`85` Succeeded + `90` SucceededWithWarnings, `0` Failed, `0` NotRun, `15,02s`, `exit 0`)**:
  - Hồi quy `U00–U07`: **`168 / 168` PASS** (`0` fail).
  - `U08.A1`: **`3 / 3` PASS** (`0` fail).
  - `U08.B` mới: **`4 / 4` PASS** (`FourMonsterArchetypesAndSkills`, `AILeashResetAndSafeZoneProtection`, `DropBagFullOverflowAndBankSwap`, `CheckpointDeathRespawnAndMapAsset`).

### 2.4. Package Win64 & `4 / 4` Map Smoke
- **`package-1.log` (`Package-1`):** `RunUAT BuildCookRun` thành công (`52,67s`, `607` packages cooked, **`51` tệp / `1.046,93 MB`**, `AnimeMMORPG.exe` khớp nguyên byte `666746f3...`, **`0` tệp Backend/SQLite/bí mật trong Package**).
- **`Smoke-1` (bảo lưu lượt lỗi):** Gọi nhầm outer bootstrapper `Package-1\Windows\AnimeMMORPG.exe` trong sandbox nên thoát sau `1,5s` không xuất `Game.log`.
- **`Smoke-2` (PASS `4 / 4`):** Chạy `Package-1\Windows\AnimeMMORPG\Binaries\Win64\AnimeMMORPG.exe` bằng `Start-Process -Wait -PassThru`:
  - `L_Boot`: `exit 0`, `3,28s`, `worldLoaded=true`, `cleanExit=true`, `u07LogLines=0`.
  - `L_CharacterCombatLab`: `exit 0`, `3,27s`, `worldLoaded=true`, `cleanExit=true`, `u07LogLines=0`.
  - `L_NetworkLab`: `exit 0`, `3,26s`, `worldLoaded=true`, `cleanExit=true`, `u07LogLines=0`.
  - **`L_U08_PvESlice`:** `exit 0`, `3,27s`, `Game class is 'U08PvEGameMode'`, `worldLoaded=true`, `cleanExit=true`, `u07LogLines=0`, `0` Error/Fatal.
- **`generated-default-engine.diff`:** Đã sao lưu diff token `AndroidFileServerRuntimeSettings` tự sinh của UE 5.8 và hoàn nguyên sạch `Config/DefaultEngine.ini` trước khi commit.

---

## 3. Bảo toàn môi trường gốc & Điểm dừng review trước `U08-C`

- **Checkout gốc `D:\Data\AnimeMMORPG`:** nguyên vẹn `HEAD = 08da7811bbf877b99d97a2452c7bf6e8e5079447` cùng đúng `7` mục cục bộ ban đầu; tiến trình `UnrealEditor` gốc và toàn bộ bằng chứng niêm phong `Artifacts\U04`–`U07`, `U08-A0`, `U08-A1` hoàn toàn không bị chạm tới.
- **Bước kế tiếp sau khi người dùng duyệt `U08-B`:** triển khai đợt **`U08-C`** (`u08/c-ui-e2e-closure`) — UI thuần C++ UMG (`[I]` Kho đồ / Trang bị / Rương Kho 160 ô / Kho Nhận Thưởng tràn, nâng cấp `[K]` Nâng bậc kỹ năng 1→3 & Respec miễn phí, overlay Chết/Hồi sinh & banner lỗi tiếng Việt rõ ràng `U08.07`), kiểm chứng **Live E2E** Dedicated Server + Client + Backend SQLite WAL trọn vòng PvE không cần lệnh quản trị (thoát/vào tiếp tục nguyên vẹn + đầy kho/tràn `reward_overflow`/mất mạng + quét `0` rò rỉ bí mật), và hồ sơ khép `U08`.

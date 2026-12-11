# Báo Cáo Nghiệm Thu Đợt `U06-B` — Nghề 1: Kiếm Vũ (`KiemVu`) + 2 Biến Thức (`U06.02–04`, `U06.08`)

- **Trạng thái:** `READY_FOR_REVIEW` (Dừng chờ người dùng phê duyệt trước khi bắt đầu `U06-C` Cơ Xạ).
- **Nhánh cô lập:** `u06/b-kiemvu` tại `Artifacts/U06/U06-B/Source` (`815/815` tệp LFS đã xác minh SHA-256).
- **Parent commit (`U06-A1`):** `f6757e588f6fdbef5ecc4b34bc3f17af5cbfbb1a`
- **Source commit kiểm chứng:** `5edeb3951dfff396a8e53fb61f32992e3c270d97` (`18` tệp C++, `+1330 / -21`, **0 thay đổi Content/Config/Plugin/uproject**).
- **Toolchain cố định:** UE `5.8.4` (`CL 58902052`), `LocalSDK` MSVC `14.51.36231` (compiler `14.51.36260`), Windows SDK `10.0.26100.0`.

---

## 1. Hạng mục mã nguồn đã triển khai

### 1.1. Mở rộng lõi `U06` tối thiểu & thuần dữ liệu
- [`Source/AnimeMMORPG/U06/U06SkillTypes.h`](../../Source/AnimeMMORPG/U06/U06SkillTypes.h):
  - Thêm `EEffectKind::EnergyRestore` (hồi Energy theo đòn trúng, không tự hoàn chi phí khi hủy/Feint).
  - Thêm `FDeliverySpec::bHorizontalProjectile` cho kiếm khí ngang (`KV_KiemKhi` phóng ở độ cao ngực `90 cm` theo `AimYaw` phẳng, không chúi xuống đất theo góc nhìn dọc).
  - Thêm cấu trúc tổng quát `FTagEnhancement` (`bEnabled`, `ConsumeTag`, `Duration`, `Windows`, `PvPOverride`) và hàm `ResolveForCast(RuleSet, bTagEnhancementActive)` — **không hardcode tên kỹ năng**, dùng chung cho `KV_PhanKiem` và `KV_NghichTram`.
- [`Source/AnimeMMORPG/U03/U03ActionModel.h`](../../Source/AnimeMMORPG/U03/U03ActionModel.h) / [`.cpp`](../../Source/AnimeMMORPG/U03/U03ActionModel.cpp):
  - `FTimelineModel::Admit(SkillSlot)` kiểm tra & tiêu thụ `TagEnhancement.ConsumeTag` chỉ sau khi toàn bộ điều kiện (Grounded, Busy, Energy, Cooldown) hợp lệ — không bao giờ làm mất tag nếu lệnh bị từ chối.
  - Bổ sung `RestoreEnergyAt(Amount, T)`.
- [`Source/AnimeMMORPG/U02/U02CollisionWorld.cpp`](../../Source/AnimeMMORPG/U02/U02CollisionWorld.cpp) & [`Source/AnimeMMORPG/U01/U01Character.cpp`](../../Source/AnimeMMORPG/U01/U01Character.cpp):
  - `ResolveHit` xử lý `EEffectKind::EnergyRestore` trên `OnHitSelfEffects`.
  - `SpawnDueEntities` hỗ trợ projectile ngang (`bHorizontalProjectile`) kèm kiểm tra tường sát mặt `MuzzleTest`.
  - Đồng bộ `SkillMotionEnd` trong `UU01CharacterMovement::PerformMovement` và `DrainAt` để mọi cú lướt/lùi kỹ năng (`PlanAuthorityMotion`) chạy cùng vòng lặp CCD với Né (`0` i-frame, tôn trọng tường/vực/capsule địch).

### 1.2. Danh mục đầy đủ 10 kỹ năng gốc + 2 Biến Thức của Kiếm Vũ (14 định nghĩa)
- [`Source/AnimeMMORPG/U06/U06KiemVuCatalog.h`](../../Source/AnimeMMORPG/U06/U06KiemVuCatalog.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06KiemVuCatalog.cpp):
  - **10 kỹ năng gốc (`4001–4010`):**
    1. `KV_HuTram` (`Q`, `4001`): `0,30 / [0,30; 0,40) / 0,80 s`, Raw `100`, En `20`, CD `4,0 s`, **Feint: Có** (tương thích 100% U03).
    2. `KV_PhaThe` (`E`, `4002`): `0,25 / [0,25; 0,35) / 0,75 s`, Raw `80`, En `25`, CD `6,0 s`, **Interrupt: Gây** (tương thích 100% U03).
    3. `KV_TruyPhong` (`R`, `4003`): Lướt tới `5,0 m` (`[0,08; 0,28)`), hộp `2,2×1,3×1,8 m`, Raw `90`, En `25`, CD `7,0 s`.
    4. `KV_PhanKiem` (`F`, `4004`): Gốc `65` (`0,26 s`, parry được) / Khi có `ParryCounterReady`: tiêu thụ tag → startup `0,18 s`, `135` PvE (`115` PvP), không thể parry, Slow `30% / 1,5 s` PvE (`25% / 1,2 s` PvP), En `20`, CD `5,0 s`.
    5. `KV_LienTram` (`1`, `4005`): 3 hit độc lập `40 + 45 + 65` (`150`, ép tụt `75` Posture khi đỡ), En `30`, CD `8,0 s`.
    6. `KV_HoanhTao` (`2`, `4006`): Quạt ngang `180°` bán kính `2,4 m`, Raw `110`, **Feint: Có**, En `25`, CD `7,5 s`.
    7. `KV_ThoatThan` (`3`, `4007`): Chém `55` (`[0,16; 0,24)`) + lùi `4,0 m` (`[0,20; 0,44)`), `0` i-frame, En `20`, CD `9,0 s`.
    8. `KV_PhaGiap` (`4`, `4008`): Hộp dài `2,6×0,9×1,8 m`, **Xuyên đỡ & Không thể parry**, Raw `115` PvE (`100` PvP), startup `0,46 s`, **Feint: Có**, En `30`, CD `10,0 s`.
    9. `KV_KiemKhi` (*Dự bị*, `4009`): Kiếm khí ngang `16 m/s`, tầm `10 m`, `R = 0,45 m`, Raw `75`, tường chặn, đỡ được, không thể parry, En `25`, CD `8,0 s`.
    10. `KV_ChanKiem` (*Dự bị*, `4010`): Raw `50` + **Stun `0,90 s` PvE (`0,70 s` PvP)** (đỡ thường chặn được, `X` giải được), En `30`, CD `12,0 s`.
  - **Biến Thức A — Phản Công (`SpecA`, `ParryCounterReady = 1,40 s`):**
    - `KV_NghichTram` (`4101`, thay `KV_PhanKiem`): Gốc `60` (`0,34 s`) / Có tag: 2 nhát không parry được `75 + 85` PvE (`65 + 75` PvP), **hit 1 trúng hồi `+15` Energy**.
    - `KV_DichBo` (`4102`, thay `KV_TruyPhong`): Lướt `3,0 m` + Raw `70` + **Khiên `120 / 2,0 s` PvE (`90 / 1,8 s` PvP)**.
  - **Biến Thức B — Truy Kích (`SpecB`):**
    - `KV_XungPhong` (`4201`, thay `KV_PhanKiem`): Lướt `4,0 m` + Raw `85` + Slow `35% / 1,5 s` PvE (`25% / 1,2 s` PvP).
    - `KV_DoanMach` (`4202`, thay `KV_ThoatThan`): Lao `2,0 m` + Raw `70` + **DoT Chảy Máu `15×4` PvE (`12×4` PvP)** mỗi `1,0 s` (chết dừng ngay) + **Feint: Có**.

### 1.3. Kết nối Input, Replication, Montage, Telegraph & Lab Fixture
- [`Source/AnimeMMORPG/U02/U02CombatComponent.h`](../../Source/AnimeMMORPG/U02/U02CombatComponent.h) / [`.cpp`](../../Source/AnimeMMORPG/U02/U02CombatComponent.cpp):
  - Tự nạp danh mục Kiếm Vũ & 8 ô mặc định ở `BeginPlay` (giữ nguyên toàn bộ luồng `ECommand::Q/E` cho hồi quy U03/U05).
  - Mở rộng `FU06RepResourceState` (`ActiveSkillCode`, `ActiveDeliveryKind`, `bActiveUnblockable`, `SkillMotionEnd`, `SlotReadyAt`) và thêm RPC `ServerRequestBuildSwitch`.
- [`Source/AnimeMMORPG/U01/U01PlayerController.h`](../../Source/AnimeMMORPG/U01/U01PlayerController.h) / [`.cpp`](../../Source/AnimeMMORPG/U01/U01PlayerController.cpp): Đấu nối phím `R, F, 1, 2, 3, 4` (`Slots 2..7`) qua `ObservePhysicalKey`, `ReleaseGate`, `QuarantineHeldKeys`, `ReconcilePhysicalReleases`; `Q/E` tự động chuyển sang `SkillSlot(0/1)` khi người chơi thay kỹ năng khỏi cặp gốc.
- [`Source/AnimeMMORPG/U01/U01AnimInstance.h`](../../Source/AnimeMMORPG/U01/U01AnimInstance.h) / [`.cpp`](../../Source/AnimeMMORPG/U01/U01AnimInstance.cpp): Ánh xạ 14 kỹ năng Kiếm Vũ sang montage blockout cố định gốc (`IgnoreRootMotion`).
- [`Source/AnimeMMORPG/U03/U03TelegraphComponent.h`](../../Source/AnimeMMORPG/U03/U03TelegraphComponent.h) / [`.cpp`](../../Source/AnimeMMORPG/U03/U03TelegraphComponent.cpp): Bổ sung `BoxSegments(..., bDoubleFrame)` (khung đôi + chéo X không chỉ dựa vào màu cho đòn xuyên đỡ) và `ConeSegments(...)` (`180°` depth-tested cho `KV_HoanhTao`).
- [`Source/AnimeMMORPG/U02/U02NetworkState.cpp`](../../Source/AnimeMMORPG/U02/U02NetworkState.cpp): Bổ sung lệnh fixture lab (`#if !UE_BUILD_SHIPPING`, chỉ chạy khi `-U02FProbe` và không có `AU03Encounter`) để kiểm chứng mạng 3 vai trò trên `L_NetworkLab?U03Regression=1`.
- [`Source/AnimeMMORPG/U03/U03LocalInformation.cpp`](../../Source/AnimeMMORPG/U03/U03LocalInformation.cpp): Bổ sung `#include "U02/U02CombatComponent.h"` (bộc lộ khi Adaptive Non-Unity Build tách `U01PlayerController.cpp`).

---

## 2. Kết quả biên dịch, kiểm thử tự động, đóng gói & đồng bộ mạng

### 2.1. Biên dịch (`LocalSDK` MSVC `14.51.36231`)
| Lượt | Mục tiêu | Kết quả | Ghi chú & Binary SHA-256 |
| :--- | :--- | :---: | :--- |
| `build-editor-1.log` | `AnimeMMORPGEditor Win64 Development` | **FAIL (`exit 6`)** *(bảo toàn)* | Thiếu 2 `#include` ẩn trong Adaptive Non-Unity Build (`U01PlayerController.cpp` thiếu `U02VitalComponent.h`, `U03LocalInformation.cpp` thiếu `U02CombatComponent.h`). |
| `build-editor-2.log` | `AnimeMMORPGEditor Win64 Development` | **PASS (`exit 0`)** | Sau khi bổ sung đủ 2 `#include`. |
| `build-editor-3.log` | `AnimeMMORPGEditor Win64 Development` | **PASS (`exit 0`)** | Sau khi sửa 1 dòng `Drain(0.01)` trong `U06KiemVuTests.cpp`. DLL SHA-256: `e1f3293a97244dfb3138ab1fcf72b9ccf3978b46d5279e2a561099862f680a4d` (`3.328.000` byte). |
| `build-game-1.log` | `AnimeMMORPG Win64 Development` | **PASS (`exit 0`)** | `AnimeMMORPG.exe` SHA-256: `2d88cc059cdd25fc6ac8e31f5c2c456389757713e1c59c356eaacdaf94e36209` (`334.350.336` byte). |

### 2.2. Full Automation (`UnrealEditor-Cmd.exe`, port `18062`, `-NullRHI -nosound`)
| Lượt | Kết quả | Chi tiết |
| :--- | :---: | :--- |
| `Automation-1` | `157 / 158` (`1` fail) *(bảo toàn)* | `146/146` U00–U05 PASS (`0` missing) + `9/9` U06.A1 PASS + `2/3` U06.B PASS; `SpecializationsTradeoffs` thiếu `Drain(0.01)` sau `GrantTag` trước khi đọc `RepResource`. |
| **`Automation-2`** | **`158 / 158 PASS`** (`0` fail, `0` missing) | `146/146` U00–U05 (khớp 100% `U05-Integration-01/expected-tests.json`) + `9/9` `AnimeMMORPG.U06.A1.*` + **`3/3` `AnimeMMORPG.U06.B.*`**:<br>- `AnimeMMORPG.U06.B.KiemVuTenSkillsAndSlots` (**PASS**)<br>- `AnimeMMORPG.U06.B.ParryCounterAndNoInfiniteLoop` (**PASS** ở cả `30 / 60 / 120 Hz`)<br>- `AnimeMMORPG.U06.B.SpecializationsTradeoffs` (**PASS**) |

### 2.3. Đóng gói Win64 (`BuildCookRun`) & Smoke `3/3` bản đồ
- **`package-1.log` (`BuildCookRun` Win64 Development):** **PASS (`exit 0`, `88 s`)**, đóng gói **`48` tệp**; `Package-1/Windows/AnimeMMORPG/Binaries/Win64/AnimeMMORPG.exe` khớp nguyên byte với `gameExe` (`2d88cc05...`); launcher `AnimeMMORPG.exe` SHA-256 `de088f5191b0cdba77e47f71fbae8321fe128c6edde75975a34037f432a5272e`.
- **`Smoke-1` (`-NullRHI -nosound -unattended`):** **`3 / 3 PASS`**, `editorsPreserved = true`:
  - `L_Boot`: `exit = 0`, `loaded = true`, `fatal = false`, `cleanExit = true` (`2,52 s`).
  - `L_CharacterCombatLab`: `exit = 0`, `loaded = true`, `fatal = false`, `cleanExit = true` (`4,07 s`).
  - `L_NetworkLab`: `exit = 0`, `loaded = true`, `fatal = false`, `cleanExit = true` (`4,08 s`).

### 2.4. Đồng bộ mạng Dedicated Editor Server + 2 Clients (`L_NetworkLab`, UDP port `17777`)
| Lượt | Kết quả | Chi tiết |
| :--- | :---: | :--- |
| `Network-1` | **FAIL (`invalid setup`)** *(bảo toàn)* | Khởi chạy `L_NetworkLab` không kèm `?U03Regression=1` nên `U03EncounterGameMode` mở station PvE và bỏ qua fixture lab. |
| **`Network-2`** | **`6 / 6 PASS` (Đồng thuận 3 vai trò)** | `Server` (`pid 11140`, `184` mẫu) + `ClientA` (`pid 19528`, `107` mẫu) + `ClientB` (`pid 13220`, `114` mẫu), `editorsPreserved = true`:<br>- **SpecB replication:** Pawn 0 `u06Spec = 2` (Truy Kích), Pawn 1 `u06Spec = 0` (Gốc) khớp cả 3 vai trò.<br>- **ParryCounter + `KV_PhanKiem`:** `u06ParryCounterReady = true` quan sát trên cả 3 vai trò; phản công gây `135` sát thương (`HP 1000 → 865` trên Pawn 0, `1000` trên Pawn 1) đồng thuận 3 vai trò.<br>- **Bleed DoT (`KV_DoanMach`):** Pawn 0 lao tới dừng đúng tiếp xúc capsule (`X = 65,64 cm`), gây `70` trực tiếp + `15×4` Bleed DoT (`HP 1000 → 870` trên Pawn 1) đồng thuận 3 vai trò.<br>- **Dash Motion (`KV_TruyPhong`):** Pawn 1 lướt đúng `5,00 m` (`X: 600,0 → 100,0 cm`) và gây `90` sát thương (`HP 1000 → 910` trên Pawn 0) đồng thuận 3 vai trò. |

---

## 3. Bảo toàn workspace gốc & niêm phong bằng chứng

- Checkout gốc `D:\Data\AnimeMMORPG` giữ nguyên `origin/main` (`0611aa1c9f371d97c5d2a0e3d5976bad3b287d52`) cùng đúng 4 mục cục bộ (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
- Tiến trình `UnrealEditor` gốc của người dùng không bị đóng, focus, lưu hay khởi động lại (`editorsPreserved = true` trên cả `Smoke-1` và `Network-2`).
- Tự động khôi phục `Config/DefaultEngine.ini` trong clone sau các lượt chạy `UnrealEditor-Cmd` (bản diff sinh tự động lưu trong `generated-default-engine*.diff`).
- Toàn bộ bằng chứng (bao gồm `build-editor-1.log`, `Automation-1`, `Network-1`) đã được niêm phong trong `Artifacts/U06/U06-B/manifest.json` và `Artifacts/U06/U06-B/hashes.json`.

---

## 4. Điểm dừng kiểm duyệt (`U06-B` → `U06-C`)

Đợt **`U06-B` (Kiếm Vũ + 2 Biến Thức)** đã vượt toàn bộ cổng kiểm thử và sẵn sàng để người dùng duyệt. Sau khi người dùng xác nhận tiếp tục, bước kế tiếp là **`U06-C` (Nghề 2: Cơ Xạ — 10 kỹ năng + 2 Biến Thức + đạn 3D / nạp đạn / bẫy / vùng + thực nghiệm mạng RTT `0 / 60 / 120 ms` cho D1)**.

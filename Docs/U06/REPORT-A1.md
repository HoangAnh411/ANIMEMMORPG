# U06-A1 — Hồ Sơ Bàn Giao Lõi Data-Driven `U06.01` (`READY_FOR_REVIEW`)

- **Ngày lập:** 2026-12-11
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Đã hoàn tất lõi `U06.01`, build Editor + Game Win64, và **155/155 Automation PASS**; chưa merge `main`, chưa triển khai `U06-B` Kiếm Vũ / `U06-C` Cơ Xạ / `U06-D` UI).*
- **Nền nguồn:** `origin/main` `0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` → `u06/a0-contracts` `fb4674e86eafb62ae87e2fc6c39c2fd97ac2a737` → **`u06/a1-core` source commit `8816676928e84961d78bcfcde927e26c88f188b8`**.
- **Clone cô lập:** `D:\Data\AnimeMMORPG\Artifacts\U06\U06-A1\Source` (`815/815` asset LFS đã xác minh khớp SHA-256).

---

## 1. Phạm vi triển khai (`U06.01` Core — 27 tệp C++, `+3694 / -85` dòng)

### 1.1. Các tệp mới trong `Source/AnimeMMORPG/U06/` (0 thêm plugin/module, 0 GAS)
- [U06SkillTypes.h](../../Source/AnimeMMORPG/U06/U06SkillTypes.h): Value types thuần C++ (`EProfession`, `ERuleSet`, `ESpecTag`, `EDeliveryKind`, `EEffectKind`, `EStatModKind`, `ESkillTag`, `FClassCapabilities` khóa cứng `CoXa: bHasGuard=false, bHasParry=false`, `FSkillDefinition`, `FSkillWindow`, `FDeliverySpec`, `FMotionSpec`, `FSkillPolicy`, `FPvPOverride`, `ResolveForRuleSet`).
- [U06SkillDataAsset.h](../../Source/AnimeMMORPG/U06/U06SkillDataAsset.h) · [U06SkillDataAsset.cpp](../../Source/AnimeMMORPG/U06/U06SkillDataAsset.cpp): `UU06SkillDataAsset`, `UU06ClassDataAsset` (chuyển mét → cm tại ranh giới bằng `MetersToCentimeters`) và `FSkillRegistry` (giữ parity tuyệt đối với 6 action U03 `Attack1..3/Q/E/Monster`).
- [U06EffectsModel.h](../../Source/AnimeMMORPG/U06/U06EffectsModel.h) · [U06EffectsModel.cpp](../../Source/AnimeMMORPG/U06/U06EffectsModel.cpp): `FAmmoState` (`8` viên, nạp `1,50s` nửa mở, hủy không hồi đạn), `FCooldownBook` (hỗ trợ multi-charge), `FEffectContainer` (DoT gắn `SourceLife`, StatMod có trần an toàn, `StateTag` như `ParryCounterReady` / `AimSteady`), `FLoadoutState` (`SafeZone`, `OutOfCombat >= 10s`, kiểm 8 ô không trùng).
- [U06CombatGeometry.h](../../Source/AnimeMMORPG/U06/U06CombatGeometry.h) · [U06CombatGeometry.cpp](../../Source/AnimeMMORPG/U06/U06CombatGeometry.cpp): Hình học tham số hóa (`SphereBoxContact`, `SphereConeContact`, `SphereCylinderContact`, `SweptSphereSphereContact`).
- [U06CombatEntity.h](../../Source/AnimeMMORPG/U06/U06CombatEntity.h) · [U06CombatEntity.cpp](../../Source/AnimeMMORPG/U06/U06CombatEntity.cpp): `AU06CombatEntityActor` (proxy trình bày `NoCollision`) và `FCombatEntityWorld` (Projectile 3D, Trap với `ArmDelay` + trần `MaxActive`, Zone tick định kỳ, 3-hook barrier vào `UU02CollisionWorld::DrainAt`, thu hồi đồng bộ khi `SourceLife` chết hoặc đổi nghề).
- [U06ExtendedBindings.h](../../Source/AnimeMMORPG/U06/U06ExtendedBindings.h) · [U06ExtendedBindings.cpp](../../Source/AnimeMMORPG/U06/U06ExtendedBindings.cpp): Lớp `Settings v3` mở 6 ô `R, F, 1, 2, 3, 4` + `Reload (C)` + `SkillScreen (K)` kiểm trùng chéo với `U01::FPreferences` và đọc sạch `v1/v2/v3` mà không phá các bài test `U01Settings`.

### 1.2. Mở rộng tương thích ngược vào `U01` / `U02` / `U03`
- `U02ActionModel.h/.cpp`: Mở rộng `FHitId` thêm `HitIndex` & `EntityId` (mặc định `0`), `FResolveLedger::CanResolveHit` hỗ trợ thực thể rời chủ thể (`EntityId > 0`) đồng thời chặn ngay khi `SourceLife` chết.
- `U02VitalModel.h/.cpp` & `U02VitalComponent.h/.cpp`: Thêm `ApplyHeal` (trần `MaxHP`), `AddSkillShield`, `ClearShieldsForBuildSwitch`, `ApplyResolvedModified` (StatMod Attack/Defense/Crit), `ApplyResolvedDoT` (bỏ qua block, vẫn đi qua Shield, chết một lần).
- `U03ActionModel.h/.cpp`: Mở rộng `ECommand` (`SkillSlot`, `Reload`, `AimPress`, `AimRelease`), `FCombatIntent` (`AimPitch`, `SkillSlot`), `FActionInstance` chụp bất biến `FSkillDefinition`, multi-window delivery trong `DeliverBefore`/`CompleteCurrent`, Feint data-driven, chống vòng hủy vô hạn, cấp `ParryCounterReady` khi Parry thành công, chặn Guard/Parry ở nghề không có quyền, và `SwitchBuildClean`.
- `U01Character.h/.cpp` & `U03DodgeMotor.cpp`: Tổng quát hóa `PlanDodge` → `PlanAuthorityMotion` + `CommitAuthorityMotion` và tốc độ di chuyển `ApplyU06MovementAuthority` (ngắm `2,5 m/s`, nạp đạn `3,0 m/s`, move-while-cast).
- `U02CombatComponent.h/.cpp` & `U02CollisionWorld.h/.cpp`: Replicate gọn `FU06RepLoadout` & `FU06RepResourceState`, RPC `ServerSkillCombat` (không nhận damage/HP), gắn `FCombatEntityWorld`, DoT ticks, OnHit effects và `RevokeAllForBuildSwitch` vào `DrainAt`.

---

## 2. Kết quả Build & Automation Test (Source `8816676928e84961d78bcfcde927e26c88f188b8`)

- **Toolchain:** UE `5.8.4` CL `58902052`, pinned `LocalSDK` MSVC `14.51.36231` (`UE_SDKS_ROOT = D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK`), Windows SDK `10.0.26100.0`.
- **Lịch sử build (giữ nguyên lượt fail):**
  - `build-editor-1.log`: **`FAIL` (`exitCode = 6`)** — 1 lỗi tên hàm `MetersToCm` thay vì `MetersToCentimeters` trong `U06SkillDataAsset.cpp` (giữ nguyên log fail).
  - `build-editor-2.log`: **`PASS` (`exitCode = 0`, `12,82 s`, `Result: Succeeded`)** → `UnrealEditor-AnimeMMORPG.dll` SHA-256 `0536daaa8a124c696f791d6ea2da2ce46182dc72f373783aece1a3e2587bf8aa`, `AnimeMMORPGEditor.target` SHA-256 `38076da371ab10e000a19e75fa4b27dcc94aa7418614af5bc9785ba336d4d791`.
  - `build-game-1.log`: **`PASS` (`exitCode = 0`, `86,18 s`, `Result: Succeeded`)** → `AnimeMMORPG.exe` SHA-256 `e25e1be65ac842e36b4a30a76c53dfc25d984327bcadd82a8b7a69851a3810bb`, `AnimeMMORPG.target` SHA-256 `5f298a2745cea5a530a1807e4529e390aefbdd47bd5a8b79f233b4aa31825f76`.
- **Full Automation (`Automation-1`, `UnrealEditor-Cmd.exe -NullRHI -nosound -unattended`, port cô lập `18061`):**
  - **Tổng kết:** **`155 / 155` PASS** (`0` fail, `0` notRun, `0` missing, `0` duplicate; `Automation Test Queue Empty 155 tests performed.`).
  - **Hồi quy U00–U05:** **`146 / 146` PASS** khớp đúng 100% danh sách `Artifacts/U05/U05-Integration-01/expected-tests.json` (**0 sửa đổi lên bất kỳ bài test U00–U05 nào**).
  - **9 bài mới `AnimeMMORPG.U06.A1.*` ([U06CoreTests.cpp](../../Source/AnimeMMORPG/Tests/U06CoreTests.cpp)) — `9 / 9` PASS:**
    1. `DataDrivenDefinitionAndCapture` (`Success`)
    2. `MultiHitWindowsAndDedup` (`Success`)
    3. `EffectsDoTHealShieldStatMod` (`Success`)
    4. `AmmoAndReloadLifecycle` (`Success`)
    5. `ParameterizedGeometryAndMotion` (`Success`)
    6. `CombatEntityProjectileTrapZone` (`Success`)
    7. `LoadoutCapabilitiesAndCleanSwitch` (`Success`)
    8. `ExplicitPvEPvPRuleSet` (`Success`)
    9. `SettingsV3Migration` (`Success`)

---

## 3. Hậu kiểm bảo toàn & Giới hạn

- `Source/Config/DefaultEngine.ini` trong clone cô lập có 1 dòng `AndroidFileServer` sinh khi chạy Editor automation: diff đã lưu tại `Artifacts/U06/U06-A1/generated-default-engine.diff` và file đã được khôi phục nguyên bản (`git status` sạch).
- Checkout gốc `D:\Data\AnimeMMORPG` giữ nguyên `main` tại `0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` và đúng 4 mục cục bộ chưa commit; `UnrealEditor` gốc và bằng chứng `Artifacts\U04` / `Artifacts\U05` nguyên vẹn 100%.
- **Giới hạn phạm vi `U06-A1`:** Đây mới là lõi kỹ thuật `U06.01` + 9 bài Automation; chưa nạp đủ 10 kỹ năng + 2 Biến Thức của Kiếm Vũ (`U06-B`), chưa nạp 10 kỹ năng + 2 Biến Thức Cơ Xạ + thực nghiệm bắn đạn mạng RTT 0/60/120 ms (`U06-C`), chưa làm màn hình UI Nghề/Tooltip/Sparring 1v1 & playtest phím vật lý (`U06-D`).

**Dừng tại đây để bạn review `U06-A1` trước khi tiếp tục sang đợt `U06-B` (Nghề Kiếm Vũ + 2 Biến Thức).**

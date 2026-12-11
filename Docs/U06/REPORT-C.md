# Báo Cáo Nghiệm Thu Đợt `U06-C` — Nghề 2: Cơ Xạ (`CoXa`) + Đạn 3D / Bẫy / Vùng + Ma Trận RTT `0 / 60 / 120 ms` (`U06.02–03`, `U06.05`, `U06.08`, `D1`)

- **Trạng thái:** `READY_FOR_REVIEW` (Dừng chờ người dùng phê duyệt trước khi bắt đầu `U06-D` UI/Đổi nghề sạch/Sparring 1v1/Playtest tay thật `D6`).
- **Nhánh cô lập:** `u06/c-coxa` tại `Artifacts/U06/U06-C/Source` (`815/815` tệp LFS đã xác minh SHA-256).
- **Parent commit (`U06-B`):** `42f13a791ae9d1972d0d60a404f4aa69c140e057`
- **Source commit kiểm chứng:** `d26fa69afff466beb5712cb8db5e50cf2d945d2f` (`21` tệp C++, `+1429 / -27`, **0 thay đổi Content/Config/Plugin/uproject**).
- **Toolchain cố định:** UE `5.8.4` (`CL 58902052`), `LocalSDK` MSVC `14.51.36231` (compiler `14.51.36260`), Windows SDK `10.0.26100.0`.

---

## 1. Hạng mục mã nguồn đã triển khai

### 1.1. Mở rộng lõi `U06` cho Cơ Xạ & Quyền nghề cứng
- [`Source/AnimeMMORPG/U06/U06SkillTypes.h`](../../Source/AnimeMMORPG/U06/U06SkillTypes.h), [`U06SkillDataAsset.h`](../../Source/AnimeMMORPG/U06/U06SkillDataAsset.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06SkillDataAsset.cpp):
  - Bổ sung `bBenefitsFromAimSteady`, `AimSteadyMaxRangeCm` (`28 m → 32 m` và `+10%` sát thương có kiểm soát dữ liệu cho `CX_BanThuong` và `CX_XuyenGiap`), `DeployLocalOffsetCm` (đặt cụm nhiều bẫy/mìn), `bCanCancelReload`, `StartupOverrideSeconds` và `FSkillRegistry::FindBasicAttack(Profession)`.
- [`Source/AnimeMMORPG/U03/U03ActionModel.h`](../../Source/AnimeMMORPG/U03/U03ActionModel.h) / [`.cpp`](../../Source/AnimeMMORPG/U03/U03ActionModel.cpp):
  - `ECommand::Attack` trên nghề `bUsesAmmo` tự động nạp đạn khi băng `= 0`, hoặc gọi `CX_BanThuong` (tiêu `1` đạn, giữ `AimPitch` 3D, hỗ trợ buffer `0,15 s`, đi chậm `65%`).
  - Hỗ trợ cửa sổ `SelfUtility` kích hoạt tại `Action->Start + ActiveStart` chỉ khi chưa bị cắt (`Now < Cutoff`) — đảm bảo `CX_NapNhanh` (`0,55 s`) và `CX_NhayBat` (`0,49 s`) **bị ngắt giữa chừng không hoàn đạn hay buff**.
  - Khẳng định cứng `U06.08`: `ECommand::Guard` trên Cơ Xạ luôn bị từ chối `EAdmission::Unsupported` ở authority.
- [`Source/AnimeMMORPG/U06/U06CombatEntity.h`](../../Source/AnimeMMORPG/U06/U06CombatEntity.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06CombatEntity.cpp) & [`Source/AnimeMMORPG/U02/U02CollisionWorld.cpp`](../../Source/AnimeMMORPG/U02/U02CollisionWorld.cpp):
  - Hỗ trợ **lựu đạn parabol nổ AoE** (`bExplodeOnImpact`, `GravityCmPerSec2 = 980`, `ExplodeRadiusCm = 250 cm`, góc ném nâng nhẹ `+6°` đạt đúng tầm `~14 m`, tôn trọng `Unobstructed` và gây `Interrupt` khi trúng trực tiếp không bị đỡ).
  - Bổ sung cơ chế **chống nổ chồng bẫy theo nhóm** (`TrapRehitLocks`: `0,40 s` cho `CX_BayKep`, `0,50 s` cho `CX_VungMin`), kiểm soát cả lúc thu thập candidate lẫn lúc `ResolveHit`, tự xóa sạch khi chết hoặc đổi build.
  - Kiểm tra tường sát mặt `MuzzleTest` (`35 cm`) chống bắn xuyên tường; xoay `DeployLocalOffsetCm` theo `AimYaw` kèm clamp tường cho mọi bẫy/mìn cụm.

### 1.2. Danh mục đầy đủ 15 định nghĩa kỹ năng Cơ Xạ
- [`Source/AnimeMMORPG/U06/U06CoXaCatalog.h`](../../Source/AnimeMMORPG/U06/U06CoXaCatalog.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06CoXaCatalog.cpp) *(tất cả `bParryable = false`)*:
  - **Đánh thường (`LMB`):** `CX_BanThuong` (`5000`): đạn 3D `36 m/s`, tầm `28 m` (`32 m` khi `AimSteady`), `R = 0,10 m`, Raw `55` (`+10%` khi `AimSteady` → `61`), `1` đạn, đi chậm `65%`.
  - **10 kỹ năng gốc (`5001–5010`, chọn 8 ô `Q, E, R, F, 1, 2, 3, 4` + 2 dự bị):**
    1. `CX_XuyenGiap` (`Q`): `48 m/s`, `30 m`, **Xuyên đỡ & Không parry**, Raw `125` PvE (`105` PvP), `AimSteady +10%`, **Feint: Có**, `25` En + `2` đạn, CD `6,0 s`.
    2. `CX_LienXa` (`E`): 3 viên `45×3` PvE (`40×3` PvP), đi `50%`, `20` En + `3` đạn, CD `6,5 s`.
    3. `CX_TruotLui` (`R`): trượt `4,5 m` (`0` i-frame) + đạn `50` Raw + Slow `25% / 1,2 s`, `25` En + `1` đạn, CD `8,0 s`.
    4. `CX_BayGiamToc` (`F`): bẫy dây `Arm 0,60 s`, `15 s`, tối đa `2`, `R = 1,6 m`, Raw `75` + Slow `50% / 2,5 s` PvE (`40% / 2,0 s` PvP), xuyên đỡ.
    5. `CX_DanNo` (`1`): lựu đạn parabol `18 m/s`, `14 m`, nổ AoE `R = 2,5 m`, Raw `85`, **Interrupt: Gây**.
    6. `CX_NapNhanh` (`2`): `0,55 s` nạp đầy `8/8` + `+20%` tốc chạy `1,5 s` (bị ngắt mất En `30` & CD `14 s`, `0` đạn hồi).
    7. `CX_VungCam` (`3`): vùng `R = 3,0 m`, `Arm 0,50 s`, `4` tick (`35×4` PvE / `28×4` PvP) + Slow `20%`, dừng ngay khi chết.
    8. `CX_BayChoang` (`4`): mìn xung điện `Arm 0,80 s`, tối đa `1`, Raw `60` + **Stun `1,0 s` PvE (`0,75 s` PvP)** (`X` giải được).
    9. `CX_BanChum` (*Dự bị*): quạt `50°` tầm `6,5 m`, Raw `95` + Slow `35% / 1,5 s`, `2` đạn.
    10. `CX_DanChay` (*Dự bị*): đạn nhiệt `60` trực tiếp + **DoT Cháy `18×4` PvE (`14×4` PvP)** (chết dừng ngay).
  - **Biến Thức A — Cơ Động (`SpecA`):** `CX_NhayBat` (thay `CX_BayChoang`: bật lùi `5,5 m`, hủy nạp đạn, tự nạp `+2` đạn khi hoàn tất) & `CX_TapKichChay` (thay `CX_VungCam`: `4` phát `35×4` PvE / `30×4` PvP, vừa bắn vừa di chuyển `85%`).
  - **Biến Thức B — Bẫy (`SpecB`):** `CX_BayKep` (thay `CX_TruotLui`: `2` bẫy dây song song `±1,5 m`, `Arm 0,45 s`, trần `3`, **chống nổ chồng `0,40 s`**, Slow `55%` PvE / `45%` PvP) & `CX_VungMin` (thay `CX_LienXa`: `3` mìn tam giác `R = 2,2 m`, `Arm 0,70 s`, **chống nổ chồng `0,50 s`**).

### 1.3. Điều khiển Ngắm `RMB` / Nạp đạn `C`, Vũ khí Blockout & Telegraph
- [`U01PlayerController.cpp`](../../Source/AnimeMMORPG/U01/U01PlayerController.cpp): `LMB` gửi `SubmitAttackWithPitchIntent` mang `AimPitch` 3D cho Cơ Xạ; `RMB` bật/tắt `SubmitAimIntent` (`2,5 m/s`, `AimSteady` sau `0,25 s`, `0` Guard/Parry); phím `C` gửi `SubmitReloadIntent`.
- [`U01Character.h`](../../Source/AnimeMMORPG/U01/U01Character.h) / [`.cpp`](../../Source/AnimeMMORPG/U01/U01Character.cpp): Thu gọn `FOV 90° → 72°` khi ngắm; thêm hình khối súng cơ khí (`RifleRoot / RifleBody / RifleBarrel`) tự đổi theo nghề (`SwordRoot ↔ RifleRoot`).
- [`U03TelegraphComponent.h`](../../Source/AnimeMMORPG/U03/U03TelegraphComponent.h) / [`.cpp`](../../Source/AnimeMMORPG/U03/U03TelegraphComponent.cpp): Thêm `LineWarningSegments` (tia cảnh báo `CX_XuyenGiap`) và `CircleSegments` (vòng nét đứt + dấu X khi bẫy đang gài, vòng nét liền + X khi đã kích hoạt, và vành vùng `CX_VungCam`).

---

## 2. Kết quả biên dịch & kiểm thử tự động (`LocalSDK` MSVC `14.51.36231`)

- **Biên dịch Editor:**
  - `build-editor-1.log` (`exit 0`, sạch ngay lần đầu!) → `build-editor-2.log` (`exit 0`) → `build-editor-3.log` (**PASS `exit 0`**, DLL SHA-256 `c0afb913220bb8a24d1403dddb548298528987f0de69080e01dda2c186189b2d`, `3.418.112` byte).
- **Biên dịch Game Win64:**
  - `build-game-1.log` (`exit 0`) → `build-game-2.log` (**PASS `exit 0`**, `AnimeMMORPG.exe` SHA-256 `5ea694be4ae2100abc3f779680eecc81e692351bcb4703c138198a51af3e56a3`, `334.426.624` byte).
- **Full Automation (`UnrealEditor-Cmd.exe`, port `18062`, `-NullRHI -nosound`):**
  - `Automation-1`: **`161 / 161 PASS`** ngay lần đầu (`0` fail).
  - **`Automation-2`** *(trên DLL cuối khớp `d26fa69`)*: **`161 / 161 PASS`** (`0` fail, `0` missing so với `146` bài U00–U05 + `9` U06.A1 + `3` U06.B + **`3` U06.C**):
    - `AnimeMMORPG.U06.C.CoXaNoGuardNoParryAuthority` (**PASS**)
    - `AnimeMMORPG.U06.C.ProjectilesAmmoAndInterrupt` (**PASS**)
    - `AnimeMMORPG.U06.C.TrapsZonesAndSpecializations` (**PASS**)

---

## 3. Ma trận thực nghiệm mạng Cơ Xạ RTT `0 / 60 / 120 ms` (Căn cứ Đánh Giá Quyết Định **D1**)

### 3.1. Lịch sử các lượt chẩn đoán được bảo toàn nguyên vẹn
1. **`RTTMatrix-1` (`FAIL`, bảo toàn):** Tọa độ lab `(1200, -6000)` vượt mép sàn của `L_NetworkLab` nên mục tiêu rơi xuống hố (`Z = -3932`).
2. **`RTTMatrix-2` (`FAIL`, bảo toàn):** Chuyển lên `(15000, 0)` → `Stationary HIT` và `ReactiveDodge ZeroRewind` PASS 3/3 mức RTT; phát hiện `ProcessClientProbe` chưa gọi `PC->SetControlRotation(AimRot)` khiến `ServerAim(0°)` kéo ngược tâm súng trong startup `0,12 s`.
3. **`RTTMatrix-3` (`FAIL`, bảo toàn):** Sau khi đồng bộ `SetControlRotation`, `RTT0` đạt `PASS 4/4`; phát hiện hình học chính xác của bức tường che chắn Station 0 (`U03EncounterEditor.cpp:40` tại `X=[15870..15930], Y=[+100..+700]`) chắn đúng tia đạn đón đầu ở `RTT60` (`Y = +265 cm`) và `RTT120` (`Y = +104,7 cm`).

### 3.2. Kết quả thực nghiệm sạch **`RTTMatrix-4`** (Sàn trống `(14000, -1200)`, tầm bắn `12 m`, RPC thật từ ClientA qua UDP trễ)

| Mức RTT | Cờ mạng ClientA | Ping trung bình đo được | Đồng thuận 3 vai trò (`Srv/A/B`) | Đích đứng yên (`12 m`) | Đích chạy ngang `5 m/s` (Nhắm thẳng `0` đón đầu) | Đích chạy ngang `5 m/s` (Đón đầu đạn + RTT) | Đích Né `Shift` trước `CX_XuyenGiap` (Zero Rewind) | Kết quả |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **`RTT0`** | *(mặc định)* | **`42,97 ms`** | **`4/4` (100%)** | **HIT (`945 HP`, đạn `7`)** | **MISS (`1000 HP`)** | **HIT (`945 HP`, lead `0,49 s`)** | **0 Hit (`1000 HP`, đạn `6`)** | **PASS** |
| **`RTT60`** | `-PktLag=15`, In `15–15` | **`71,32 ms`** | **`4/4` (100%)** | **HIT (`945 HP`, đạn `7`)** | **MISS (`1000 HP`)** | **HIT (`945 HP`, lead `0,53 s`)** | **0 Hit (`1000 HP`, đạn `6`)** | **PASS** |
| **`RTT120`** | `-PktLag=40`, In `40–40` | **`116,62 ms`** | **`4/4` (100%)** | **HIT (`945 HP`, đạn `7`)** | **MISS (`1000 HP`)** | **HIT (`945 HP`, lead `0,58 s`)** | **0 Hit (`1000 HP`, đạn `6`)** | **PASS** |

- `editorsPreserved = true` trên toàn bộ 3 cụm server/client (`9` tiến trình tạo & dọn sạch hoàn toàn).

### 3.3. Nhận định kỹ thuật trung thực cho Quyết định **D1 (Zero Rewind)**
- Ở cự ly thực chiến `12 m` trên mục tiêu chạy ngang `5,0 m/s`, **bản thân cơ chế vật lý đạn (`0,12 s` startup + `0,33 s` bay ở `36 m/s` = `0,45 s`, tương đương `2,25 m` dịch chuyển ngang)** đã lớn gấp **~4 lần** độ trễ mạng ở `RTT 120 ms` (`~0,60 m`). Do đó ngay cả ở `RTT0`, bắn thẳng không đón đầu vào mục tiêu chạy ngang `5 m/s` vốn đã trượt do thời gian bay đạn.
- Khi người chơi ngắm đón đầu theo quỹ đạo đạn thực tế, biên dung sai hurtbox + bán kính đạn (`35 + 10 = ±45 cm`, tức `±90 ms` ở `5 m/s`) giúp đạn trúng ổn định ở cả **RTT `43 / 71 / 117 ms`**, đồng thời **Zero Rewind bảo vệ tuyệt đối 0 phát trúng hồi tố** khi Kiếm Vũ né `Shift` đúng nhịp cảnh báo `CX_XuyenGiap`!
- **Khuyến nghị sơ bộ cho D1:** **Tiếp tục giữ Server-Authoritative Bảo Thủ (Zero Rewind)**, không cần thêm lag-compensation rewind ở giai đoạn hiện tại; kết luận cuối sẽ được khóa sau phiên playtest tay người thật (`LLKHF_INJECTED = 0`) ở RTT `~120 ms` trong đợt **`U06-D` (`D6`)**.

---

## 4. Điểm dừng kiểm duyệt (`U06-C` → `U06-D`)

Đợt **`U06-C` (Nghề 2: Cơ Xạ + Đạn 3D / Bẫy / Vùng + Ma trận RTT `0 / 60 / 120 ms`)** đã vượt toàn bộ cổng kiểm thử, bảo toàn nguyên vẹn workspace gốc (`0611aa1...` + 4 mục cục bộ) và Editor gốc, đồng thời đã niêm phong `manifest.json` & `hashes.json`. Sau khi người dùng xác nhận, đợt cuối cùng của U06 là **`U06-D` (Màn hình nghề & kỹ năng `K`, Tooltip sinh tự động từ `FSkillDefinition` kèm mục PvE/PvP, Đổi nghề sạch trong Safe Zone, chế độ Luyện đấu 1v1 `Sparring` trên `L_NetworkLab`, và hướng dẫn/kiểm chứng playtest phím vật lý tay người thật `D6`)**.

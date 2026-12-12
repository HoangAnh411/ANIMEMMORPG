# Hồ sơ khép U06 (`CLOSED ON MAIN` · 2026-12-12)

**U06 (Kỹ năng và hai nghề bản thử: Kiếm Vũ & Cơ Xạ) đã hoàn tất toàn bộ hạng mục kỹ thuật `U06.01–U06.07` (và quy tắc nghề cứng `U06.08`) trên chuỗi 4 đợt bàn giao cô lập (`U06-A0`, `U06-A1`, `U06-B`, `U06-C`, `U06-D`), đạt `164/164` Automation PASS (`0` hồi quy U00–U05), Package Win64 `48` tệp + `3/3` Map Smoke PASS, Ma trận bắn đạn RTT `0/60/120 ms` `3/3` PASS và Luyện đấu 1v1 trực tuyến 3 vai trò `6/6` PASS.** [Roadmap](../ROADMAP.md) · [Quyết định Q1–Q6, D1, D6](DECISIONS.md)

**U07 chưa bắt đầu** (bước tiếp theo là chốt ranh giới game server, xác thực và lưu dữ liệu trước `U07.01`).

---

## 1. Danh tính nguồn & binary kiểm chứng cuối U06

- **Nền `origin/main` (U05 đã khép):** `0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` (`146/146` Automation PASS).
- **Toolchain cố định:** UE `5.8.4` (`CL 58902052`), `LocalSDK` MSVC `14.51.36231` (compiler `14.51.36260`), Windows SDK `10.0.26100.0`.
- **Source commit kiểm chứng cuối U06 (`u06/d-ui-sparring`):** **`fe69ca519e53768c2eb20e4cb709fafccc249ecc`** (**0 thay đổi Content / Config / Plugin / `.uproject`** trong toàn bộ U06; `815/815` LFS asset xác minh SHA-256).
  - **Editor Win64 Development (`U06-D/build-editor-4.log`, `exit 0`):** `UnrealEditor-AnimeMMORPG.dll` SHA-256 **`3bd8a40810c6c7c4e69cc47e0817ad8cd8442368bf191d290764e590f76ed3e6`** (`3.632.128` byte).
  - **Game Win64 Development (`U06-D/build-game-1.log`, `exit 0`):** `AnimeMMORPG.exe` SHA-256 **`11beed7e9a90425c3dcf3e00a39a076243b7b7808d480b89f002ce09de6e2a33`** (`334.577.664` byte).
  - **Package Win64 (`U06-D/package-1.log`, `BuildCookRun` 3 map, `exit 0`):** **`48` tệp**, `Package-1/Windows/AnimeMMORPG/Binaries/Win64/AnimeMMORPG.exe` khớp nguyên byte `11beed7e...`, launcher `Package-1/Windows/AnimeMMORPG.exe` SHA-256 `de088f5191b0cdba77e47f71fbae8321fe128c6edde75975a34037f432a5272e`.
  - **Smoke 3 map đóng gói (`U06-D/Smoke-2`):** **`3 / 3 PASS`** (`L_Boot` `2,20 s`, `L_CharacterCombatLab` `4,16 s`, `L_NetworkLab` `4,22 s`; `exitCode = 0`, `fatal = false`, `cleanLogExit = true`, `editorsPreserved = true`).
  - **Full Automation (`U06-D/Automation-2`):** **`164 / 164 PASS`** (`0` fail, `0` thiếu: `146` U00–U05 + `9` U06.A1 + `3` U06.B + `3` U06.C + `3` U06.D).
  - **Live Dedicated Server + 2 Client (`U06-D/SparringNet-3`):** **`6 / 6 PASS`** đồng thuận 100% 3 vai trò (`Server / ClientA / ClientB`, `editorsPreserved = true`).
- **Commit khép tài liệu (`u06/closure-final` → `origin/main`):** Chỉ bổ sung/cập nhật tài liệu (`Docs/U06/DECISIONS.md`, `Docs/U06/CLOSURE.md`, `Docs/ROADMAP.md`), **0 thay đổi C++/Content/Config**; danh tính binary kiểm chứng giữ nguyên `fe69ca51`.

---

## 2. Đối chiếu hạng mục `U06.01–U06.07` & Cổng thoát Roadmap

| Hạng mục / Cổng Roadmap | Phán định | Bằng chứng chính & phạm vi xác minh |
| :--- | :---: | :--- |
| **Review kiến trúc tiền `U06.01`** | **ĐẠT (`Q1–Q6`)** | Review GAS vs Data-Driven Authority trên nền `U02`/`U03`; chốt **Q1–Q6** (giữ nền authority, `0` plugin mới, giữ `146/146` hồi quy). [CONTRACTS.md](CONTRACTS.md) · [DECISIONS.md](DECISIONS.md) |
| **U06.01** Dữ liệu kỹ năng, tài nguyên, hiệu ứng, vùng đánh & quyền hủy | **ĐẠT** | `U06-A1` (`8816676`, `155/155` Automation PASS): `FSkillDefinition` / `UU06SkillDataAsset`, `FEffectContainer` (DoT/Heal/Shield/HardCC/Slow/StatMod/StateTag/Ammo/EnergyRestore), `FAmmoState`, `FSkillCooldownBook`, `U06CombatGeometry` (Box/Cone/Sphere), `FCombatEntityWorld` (Projectile/Trap/Zone), `PlanAuthorityMotion`, `Settings v3` tương thích ngược `v1/v2`. [REPORT-A1.md](REPORT-A1.md) |
| **U06.02** Thiết kế 10 kỹ năng mỗi nghề, chọn 8 ô | **ĐẠT** | 10 kỹ năng gốc Kiếm Vũ + 10 kỹ năng gốc Cơ Xạ (+ `CX_BanThuong`), chọn 8 ô không trùng (`Q, E, R, F, 1, 2, 3, 4`), kiểm chứng ở `U06-B`, `U06-C`, `U06-D`. [SKILLS_SPEC.md](SKILLS_SPEC.md) |
| **U06.03** Hai Biến Thức mỗi nghề; mỗi hướng thay `>= 2` kỹ năng với đánh đổi rõ | **ĐẠT** | Kiếm Vũ: **Phản Công** (`KV_NghichTram` thay `KV_PhanKiem`, `KV_DichBo` thay `KV_TruyPhong`) & **Truy Kích** (`KV_XungPhong` thay `KV_PhanKiem`, `KV_DoanMach` thay `KV_ThoatThan`). Cơ Xạ: **Cơ Động** (`CX_NhayBat` thay `CX_BayChoang`, `CX_TapKichChay` thay `CX_VungCam`) & **Bẫy** (`CX_BayKep` thay `CX_TruotLui`, `CX_VungMin` thay `CX_LienXa`). Kiểm chứng ở `SpecializationsTradeoffs`, `TrapsZonesAndSpecializations`, `TooltipMatchesAuthorityData`. |
| **U06.04** Kiếm Vũ: áp sát, áp lực, phản công & thoát vị trí bất lợi | **ĐẠT** | `U06-B` (`5edeb39`, `158/158` Automation PASS, Package + `3/3` Smoke PASS, `Network-2` `6/6` đồng thuận 3 vai trò): `ParryCounterReady` (`1,20 s / 1,40 s`), không vòng hủy vô hạn ở `30/60/120 Hz`, Feint/Interrupt/Xuyên đỡ/Bleed DoT. [REPORT-B.md](REPORT-B.md) |
| **U06.05** Cơ Xạ: bắn 3D, đạn/nạp đạn, cơ động, bẫy & kiểm soát đường đi | **ĐẠT (`D1`)** | `U06-C` (`d26fa69`, `161/161` Automation PASS, `RTTMatrix-4` `3/3` PASS ở RTT `43/71/117 ms` đồng thuận 100% 3 vai trò): đạn 3D + `AimSteady`, lựu đạn parabol AoE `Interrupt`, bẫy chống nổ chồng, vùng tác dụng, **khóa cứng `0` Guard / `0` Parry**. [REPORT-C.md](REPORT-C.md) |
| **U06.06** Bộ kỹ năng, tooltip, màn hình nghề & đổi nghề tại Safe Zone | **ĐẠT** | `U06-D` (`fe69ca5`, `164/164` PASS, `SparringNet-3` `6/6` PASS): `U06TooltipFormatter` đọc 100% từ `FSkillDefinition`, màn hình `[K]` `UU06SkillScreenWidget`, HUD theo nghề `U06CombatHUD`, `AU06SafeZoneVolume` (`bInSafeZone && OutOfCombat >= 10 s`), `ClassSwitchZeroLeak` chứng minh `0` rò rỉ Shield/Tag/StatMod/DoT/Trap/Zone/Projectile. [REPORT-D.md](REPORT-D.md) |
| **U06.07** Ghi rõ điều chỉnh PvE/PvP nếu khác; không sửa ngầm theo chế độ | **ĐẠT** | Mọi khác biệt khai báo tường minh trong `FPvPOverride`, hiển thị rõ trên Tooltip (`Điều chỉnh PvP` vs `PvE = PvP`) và kiểm chứng trực tuyến qua `SparringNet-3` (`KV_PhaGiap` `115` PvE vs `100` PvP; `CX_XuyenGiap` `125` PvE vs `105` PvP; `CX_BayChoang` `1,00 s` vs `0,75 s`). |
| **Cổng U06** Hai nghề đối phó nhau; đổi build `0` sót; công cụ có đánh đổi | **ĐẠT** | Chứng minh đối kháng thắng/thua 2 chiều (`Kiếm Vũ` ↔ `Cơ Xạ`) cả trong `SparringPvEPvPAndMatchup` và live UDP `SparringNet-3`; `ClassSwitchZeroLeak` = `0` rò rỉ; mọi Biến Thức & lựa chọn `8/10` ô đều có đánh đổi rõ. |

---

## 3. Minh bạch lịch sử failed/diagnostic runs & giới hạn phạm vi

Toàn bộ các lượt chẩn đoán/thất bại được bảo toàn nguyên vẹn trong `Artifacts/U06/` (không xóa, không ghi đè):
1. **`U06-B`:** `build-editor-1.log` (2 thiếu `#include` lộ ra bởi Adaptive Non-Unity Build), `Automation-1` (`157/158`, thiếu `Drain(0.01)` công bố `bParryCounterReady`), `Network-1` (quên `?U03Regression=1` trên `L_NetworkLab`).
2. **`U06-C`:** `RTTMatrix-1` (vượt mép sàn lab cũ `Y=-6000`), `RTTMatrix-2` (thiếu `SetControlRotation` trong `ProcessClientProbe`), `RTTMatrix-3` (tường che Station 0 `X=[15870..15930], Y=[+100..+700]` chắn tia đón đầu ở RTT `60/120`).
3. **`U06-D`:** `build-editor-1.log` (cờ `-FromMsBuild` đụng Live Coding Editor gốc), `build-editor-2.log` (3 lỗi biên dịch nhỏ), `Automation-1` (`162/164`, thời lượng chờ trong test ngắn hơn hồi đòn/gài bẫy), `Smoke-1` (`L_Boot` thiếu `-ExecCmds=Quit`), `SparringNet-1..2` (ký tự `?` URL của UE & lỗi 1 dòng Python script).
4. **Giới hạn `D6` (Playtest tay người thật):** `0` phiên bấm phím vật lý (`LLKHF_INJECTED = 0`) chạy trong lúc khép U06; bộ công cụ chạy 1 lệnh `Artifacts/U06/U06-D/PlaytestKit/Play-U06-Sparring-RTT120.ps1` đã sẵn sàng cho người dùng chạy trực tiếp và tổng hợp ở bản thử kín U10.
5. **Dọn dẹp đĩa cục bộ (`Cleanup-20261212`):** Đã thu hồi `+87,70 GiB` cache biên dịch/cook, `.pdb` chưa niêm phong và bản sao trùng lặp `Docs/U01–U04`/`Evidence` trong 12 clone cũ (`0 / 3.439` tệp niêm phong bị thay đổi `size`/`mtime`, ổ `D:` còn trống `152,54 GiB` sau khi hoàn tất build/package `U06-D`).

---

## 4. Danh mục niêm phong SHA-256 các đợt `U06`

| Đợt (`Artifacts/U06/...`) | Commit nguồn / tài liệu | Số tệp niêm phong | `hashes.json` SHA-256 | Vai trò |
| :--- | :--- | :---: | :--- | :--- |
| `U06-A0` | `fb4674e` | 4 | `a92237f7b91bb182769f7a9d6e74584da592d6e99010f6d50e884e0b48602786` | Hợp đồng kiến trúc, 20 kỹ năng & 4 Biến Thức, ma trận kiểm thử |
| `U06-A1` | `8816676` / `f6757e5` | 11 | `6d4c3da7c6cc505eb5c6f50cfb668d3e7f654ff2af72fd3420bcd6fe5d5a9441` | Lõi `U06.01` Data-Driven Ability/Effect/Ammo/Entity/Loadout (`155/155`) |
| `U06-B` | `5edeb39` / `42f13a7` | 44 | `5c8d05ed1d76135cb881f604bdcb87cf9e9d70b63965fdffe9b75cc10bb84138` | Nghề 1: Kiếm Vũ + 2 Biến Thức (`158/158`, Package, Smoke `3/3`, `Network-2 6/6`) |
| `U06-C` | `d26fa69` / `79e7838` | 107 | `0d844d51294ddb012599e3fd0c1f670e8afbf848be7ea0bd6aec7562e4521c55` | Nghề 2: Cơ Xạ + Đạn 3D/Bẫy/Vùng + Ma trận RTT `0/60/120 ms` (`161/161`, `RTTMatrix-4 3/3`) |
| `U06-D` | `fe69ca5` / `daca8ba` | 111 | `fa87612dd37d7370e83f6a89e849ad3d36d86e6d7ea3f87fe48208584f651c2e` | Tooltip Authority, màn hình `[K]`, HUD, Safe Zone, Sparring 1v1 (`164/164`, Package, Smoke `3/3`, `SparringNet-3 6/6`) + `PlaytestKit` |
| `U06-Push-01` | *(chứng thực push)* | *(niêm phong riêng)* | Xem `Artifacts/U06/U06-Push-01/REPORT.md` | Chứng thực push `--atomic` lên `origin/main` + `origin/u06/closure-final` |

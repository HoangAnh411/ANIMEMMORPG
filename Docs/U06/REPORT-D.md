# Báo Cáo Nghiệm Thu Đợt `U06-D` — HUD, Màn Hình Nghề & Kỹ Năng (`K`), Tooltip Authority, Safe Zone, Luyện Đấu 1v1 (`Sparring`) & Bộ Kit Playtest Tay Người Thật (`U06.06–07`, `D1`, `D6`)

- **Trạng thái:** `READY_FOR_REVIEW_AND_D6_PLAYTEST` (Hoàn tất 100% mã nguồn, build, đóng gói Win64, `164/164` Automation PASS, `3/3` Map Smoke PASS, `6/6` Live Sparring 3-role PASS; dừng chờ người dùng duyệt & chạy phiên playtest phím vật lý tay người thật `D6` ở RTT `~120 ms` để chốt cuối `D1` & `D6` trước khi merge/khép U06 lên `main`).
- **Nhánh cô lập:** `u06/d-ui-sparring` tại `Artifacts/U06/U06-D/Source` (`sparse-checkout` bỏ qua bản sao `Docs/U01–U04` & `Evidence`, xác minh `815/815` LFS asset SHA-256).
- **Parent commit (`U06-C`):** `79e7838b1e052f712ec30395778b1a3ee395ab6e`
- **Source commit kiểm chứng:** `fe69ca519e53768c2eb20e4cb709fafccc249ecc` (`19` tệp C++, `+2537 / -4`, **0 thay đổi Content/Config/Plugin/uproject**).
- **Toolchain cố định:** UE `5.8.4` (`CL 58902052`), `LocalSDK` MSVC `14.51.36231` (compiler `14.51.36260`), Windows SDK `10.0.26100.0`.

---

## 1. Hạng mục mã nguồn đã triển khai (`U06.06–07`)

### 1.1. Bộ sinh Tooltip Authority 100% từ dữ liệu (`U06TooltipFormatter`)
- [`Source/AnimeMMORPG/U06/U06TooltipFormatter.h`](../../Source/AnimeMMORPG/U06/U06TooltipFormatter.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06TooltipFormatter.cpp):
  - Thuần C++ (`0` phụ thuộc UObject/World), trích xuất **100%** số liệu trực tiếp từ `FSkillDefinition` + `ResolveForRuleSet(PvE / PvP)` + `ResolveForCast(TagEnhancement)`: Tên hiển thị, Stable ID, Nghề/Biến Thức/Kỹ năng bị thay, Sát thương thô (tổng & theo từng hit), Startup/Active/Recovery/Tổng thời lượng, Energy/Đạn, Hồi chiêu, Tầm/Dạng vùng đánh, mọi quy tắc đặc biệt (`Feint`, `Interrupt`, `Xuyên đỡ`, `Không thể parry`, `Ngắm ổn định +10%`, `ParryCounterReady`, `DoT/Shield/Slow/Stun/Motion/Chống nổ chồng bẫy`).
  - **Tách PvE/PvP tường minh (`U06.07`):** Hiển thị rõ mục **`Điều chỉnh PvP`** (so sánh `PvE -> PvP` từng thông số có `PvPOverride`) hoặc ghi tường minh **`Điều chỉnh PvP: PvE = PvP (không thay đổi)`** — **không có số cứng tách rời trên UI và không có hệ số ngầm theo chế độ**.
  - Cung cấp `SpecTradeoffSummary` liệt kê rõ 2 kỹ năng bị thay và đánh đổi của từng Biến Thức (`Kiếm Vũ SpecA/SpecB`, `Cơ Xạ SpecA/SpecB`).

### 1.2. Màn hình Nghề & Bộ kỹ năng (`[K]`) và HUD kỹ thuật (`U06.06`)
- [`Source/AnimeMMORPG/U06/U06SkillScreenWidget.h`](../../Source/AnimeMMORPG/U06/U06SkillScreenWidget.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06SkillScreenWidget.cpp):
  - UMG thuần C++ (`RebuildWidget`, **0 sửa đổi `.uasset`**), bật/tắt bằng phím **`K`** (`ExtendedPrefs.Keys[SkillScreen]`) nối qua `AU01PlayerController::ToggleSkillScreen()` / `CloseSkillScreen()`.
  - Chọn Nghề (**Kiếm Vũ** / **Cơ Xạ**), Biến Thức (**Gốc** / **Biến Thức A** / **Biến Thức B**), xếp/hoán đổi **8 ô từ 10 kỹ năng khả dụng** (cấm trùng), xem **Tooltip Authority trực tiếp**, gửi RPC `RequestBuildSwitch` lên máy chủ kèm hiển thị nguyên văn trạng thái Safe Zone, đếm ngược `10 s` ngoài chiến đấu và lý do từ chối (`RepLoadout.LastNotice`).
  - Trong chế độ `Sparring`, bổ sung nút đổi Ruleset **`PvE <-> PvP`**, **`Bắt đầu hiệp 1v1`** và **`Về Khu An Toàn (Staging)`** qua RPC `ServerSparringAction`.
- [`Source/AnimeMMORPG/U06/U06CombatHUD.h`](../../Source/AnimeMMORPG/U06/U06CombatHUD.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06CombatHUD.cpp):
  - Vẽ trên `AU03EncounterHUD::DrawHUD()` (tự ẩn khi chạy `U03R1VisibilityProbe`, không đè chữ U03 góc trái trên):
    - Góc phải trên: Nghề, Biến Thức, Ruleset `[PvE]`/`[PvP]`, trạng thái Safe Zone / đếm ngược `10 s` / thông báo máy chủ, và bảng tỷ số hiệp `Sparring`.
    - Dưới giữa: HP + Khiên, Energy, Né `0–2`, Giải CC `X`, thẻ CC/Slow/DoT/Buff, tài nguyên riêng nghề (**Posture + Guard/Parry + `[!! PHAN CONG PARRY !!]`** cho Kiếm Vũ vs **Băng đạn `X/8` + thanh nạp đạn + tâm ngắm thu nhỏ/khung vuông `AimSteady`** cho Cơ Xạ — tín hiệu hình dạng không chỉ dựa vào màu), cùng **8 ô kỹ năng** gắn đúng tên phím đang bind (`Q, E, R, F, 1, 2, 3, 4`) kèm khung nét đôi `!PHAN CONG!`.

### 1.3. Safe Zone & Chế độ Luyện đấu 1v1 (`Sparring`) cô lập
- [`Source/AnimeMMORPG/U06/U06SparringArena.h`](../../Source/AnimeMMORPG/U06/U06SparringArena.h) / [`.cpp`](../../Source/AnimeMMORPG/U06/U06SparringArena.cpp):
  - **`AU06SafeZoneVolume`:** Khung viền mặt đất depth-tested (`UU03TelegraphComponent`, `NoCollision`), tự đồng bộ `SetSafeZoneAuthority` trên server cho `L_CharacterCombatLab` và `L_NetworkLab?U06Sparring=1`.
  - **`AU06SparringArena`:** Chỉ khởi tạo khi mở `L_NetworkLab?U06Sparring=1` (tùy chọn `?Ruleset=PvP|PvE`, tách biệt 100% khỏi 4 station PvE của `AU03Encounter` và mọi hồi quy U00–U05). FighterA mặc định **Kiếm Vũ**, FighterB mặc định **Cơ Xạ** trên sàn phẳng `(14000, -1200)` sạch vật cản; cổng `AU06SparringArena::CanDamage` chặn sát thương trong `Staging`, khóa đổi nghề khi `Active`, và thu hồi sạch mọi Projectile/Trap/Zone/DoT khi phân định thắng thua (`ConfirmDefeat`) hoặc quay về `Staging`.

---

## 2. Kết quả Build, Package Win64 & Kiểm thử toàn diện (`LocalSDK` MSVC `14.51.36231`)

### 2.1. Biên dịch & Đóng gói Win64
- **Editor Win64 Development:**
  - `build-editor-1.log` (`exit 1`, chặn Live Coding do flag `-FromMsBuild`, bảo toàn) → `build-editor-2.log` (`exit 6`, 3 lỗi cú pháp/include nhỏ, bảo toàn) → `build-editor-3.log` (`exit 0`) → **`build-editor-4.log` (PASS `exit 0`, `7,74 s`)**, `UnrealEditor-AnimeMMORPG.dll` SHA-256 `3bd8a40810c6c7c4e69cc47e0817ad8cd8442368bf191d290764e590f76ed3e6` (`3.632.128` byte).
- **Game Win64 Development (`build-game-1.log`):** **PASS `exit 0` (`90,03 s`)**, `AnimeMMORPG.exe` SHA-256 **`11beed7e9a90425c3dcf3e00a39a076243b7b7808d480b89f002ce09de6e2a33`** (`334.577.664` byte).
- **Package Win64 (`package-1.log`, `BuildCookRun` 3 map):** **PASS `exit 0` (`52,89 s`)**, **`48` tệp**, `Package-1/Windows/AnimeMMORPG/Binaries/Win64/AnimeMMORPG.exe` khớp nguyên byte **`11beed7e...`**, launcher SHA-256 `de088f5191b0cdba77e47f71fbae8321fe128c6edde75975a34037f432a5272e`.

### 2.2. Full Automation (`164 / 164 PASS`)
- `Automation-1` (`162 / 164`, bảo toàn): 2 assertion chờ trong kịch bản test ngắn hơn thời lượng hồi đòn/gài bẫy thực (`0,55/0,65/0,70/0,90 s` vs `0,62/0,75/0,88/1,10 s`).
- **`Automation-2` (`Automation-2/automation-summary.json`):** **`164 / 164 PASS`** (`0` fail, `0` thiếu; `editorsPreserved = true` PID `2700` nguyên vẹn):
  - `146 / 146` hồi quy **U00–U05** (**PASS**)
  - `9 / 9` **U06.A1** · `3 / 3` **U06.B** · `3 / 3` **U06.C** (**PASS**)
  - `3 / 3` **U06.D** ([`U06IntegrationTests.cpp`](../../Source/AnimeMMORPG/Tests/U06IntegrationTests.cpp)):
    - `AnimeMMORPG.U06.D.TooltipMatchesAuthorityData` (**PASS** — đối soát 29/29 định nghĩa & 4 Biến Thức)
    - `AnimeMMORPG.U06.D.ClassSwitchZeroLeak` (**PASS** — `Kiếm Vũ → Cơ Xạ → Kiếm Vũ`, `0` rò rỉ Shield/ParryTag/StatMod/DoT/Trap/Zone/Projectile, khóa ngoài Safe Zone & trong `10 s` chiến đấu)
    - `AnimeMMORPG.U06.D.SparringPvEPvPAndMatchup` (**PASS** — `KV_PhaGiap` `115` PvE vs `100` PvP; `CX_XuyenGiap` `125` PvE vs `105` PvP; `CX_BayChoang` Stun `0,75 s` PvP; thắng/thua 2 chiều Kiếm Vũ ↔ Cơ Xạ & `0` rò rỉ)

### 2.3. Smoke 3 Map Đóng Gói Win64 (`Smoke-2`)
- `Smoke-1` (bảo toàn): timeout `L_Boot` do thiếu `-ExecCmds=Quit` cho `BP_BootController`.
- **`Smoke-2` (`Smoke-2/smoke-results.json`):** **`3 / 3 PASS`** (`L_Boot` `2,20 s`, `L_CharacterCombatLab` `4,16 s`, `L_NetworkLab` `4,22 s`; `exitCode = 0`, `fatal = false`, `cleanLogExit = true`, `editorsPreserved = true`).

### 2.4. Kiểm chứng Trực tuyến Dedicated Server + 2 Client Luyện đấu 1v1 (`SparringNet-3`)
- Bảo toàn `SparringNet-1` (URL dùng `&` thay vì `?` của UE) và `SparringNet-2` (lỗi 1 dòng Python script trích chuỗi UUID `fighterA`).
- **`SparringNet-3` (`SparringNet-3/sparring-net-summary.json`):** **`6 / 6 PASS` đồng thuận 100% 3 vai trò (`Server / ClientA / ClientB`), `editorsPreserved = true`:**
  1. `initialStaging3Role`: FighterA = Kiếm Vũ, FighterB = Cơ Xạ, `Staging` Safe Zone, `Ruleset = PvE`.
  2. `safeZoneClientRpcSwitch3Role`: ClientA gửi RPC đổi Biến Thức `Base → SpecA → Base` thành công đồng bộ 3 vai trò.
  3. `pveExplicitDamage3Role`: `KV_PhaGiap` = `115` (`1000 → 885 HP`), `CX_XuyenGiap` = `125` (`1000 → 875 HP`).
  4. `pvpExplicitDamage3Role`: Sau chuyển `Ruleset = PvP`, `KV_PhaGiap` = `100` (`1000 → 900 HP`), `CX_XuyenGiap` = `105` (`1000 → 895 HP`).
  5. `matchupKiemVuWins3Role`: Kiếm Vũ hạ Cơ Xạ (`0 HP`, `dead = true`, `winnerPawn == FighterA`, 3 vai trò đồng thuận).
  6. `matchupCoXaWins3Role`: Cơ Xạ hạ Kiếm Vũ (`0 HP`, `dead = true`, `winnerPawn == FighterB`, 3 vai trò đồng thuận).

---

## 3. Bộ Kit Playtest Tay Người Thật (`D6`, `LLKHF_INJECTED = 0`, RTT `~120 ms`)

Vì đầu vào phím vật lý tay người thật (`LLKHF_INJECTED = 0`) không thể và không được phép giả lập bằng phần mềm, đợt `U06-D` bàn giao sẵn bộ công cụ chạy 1 lệnh tại `Artifacts/U06/U06-D/PlaytestKit/`:
- `Play-U06-Sparring-RTT120.ps1`: Mở Dedicated Server (`L_NetworkLab?U06Sparring=1?Ruleset=PvP`) + 2 cửa sổ Client A (Kiếm Vũ) & Client B (Cơ Xạ) với trễ 2 chiều giả lập `RTT ~120 ms` (`-PktLag=40`, Incoming `40–40 ms`), không đụng Editor gốc.
- `Record-PhysicalInput-D6.py`: Hook chỉ đọc (`WH_KEYBOARD_LL` / `WH_MOUSE_LL`) ghi nhận sự kiện phần cứng thật (`LLKHF_INJECTED == 0`) và xuất `physical-input-summary.json`.
- `PLAYTEST-CHECKLIST-D6.md`: Danh sách kiểm tra 5 phút cho người chơi thật xác nhận cuối **D1 (Zero Rewind)** và **D6**.

---

## 4. Đối chiếu Tổng Thể Cổng `U06.01–U06.08` (Chờ Playtest `D6` & Phê duyệt Khép U06)

| Hạng mục Roadmap | Trạng thái kỹ thuật | Đợt chứng minh |
| :--- | :---: | :--- |
| `U06.01` Dữ liệu kỹ năng, tài nguyên, hiệu ứng, vùng đánh, quyền hủy | **ĐẠT** | `U06-A0`, `U06-A1` (`155/155`) |
| `U06.02` 10 kỹ năng mỗi nghề, chọn 8 ô | **ĐẠT** | `U06-B`, `U06-C`, `U06-D` |
| `U06.03` 2 Biến Thức mỗi nghề, thay >= 2 kỹ năng với đánh đổi rõ | **ĐẠT** | `U06-B`, `U06-C`, `U06-D` |
| `U06.04` Kiếm Vũ (áp sát, áp lực, phản công parry, thoát, Feint/Interrupt) | **ĐẠT** | `U06-B` (`158/158`, `Network-2 6/6`) |
| `U06.05` Cơ Xạ (bắn 3D, đạn/nạp đạn, cơ động, bẫy, kiểm soát đường, 0 Guard/Parry) | **ĐẠT** | `U06-C` (`161/161`, `RTTMatrix-4 3/3`) |
| `U06.06` Bộ kỹ năng, tooltip authority, màn hình nghề (`K`), đổi nghề sạch | **ĐẠT** | `U06-D` (`164/164`, `SparringNet-3 6/6`) |
| `U06.07` Tách điều chỉnh PvE/PvP tường minh, không sửa ngầm | **ĐẠT** | `U06-D` (`TooltipMatchesAuthorityData`, `SparringNet-3`) |
| `D1` & `D6` Playtest phím vật lý tay người thật (`LLKHF_INJECTED = 0`, RTT `~120 ms`) | **CHỜ NGƯỜI DÙNG CHẠY `PlaytestKit`** | `PlaytestKit/Play-U06-Sparring-RTT120.ps1` |

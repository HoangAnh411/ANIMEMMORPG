# Hồ sơ khép U05 (`CLOSED ON MAIN` · 2026-12-10)

**U05 đã hoàn tất toàn bộ hạng mục kỹ thuật `U05.01–U05.09` và các cổng thoát theo 6 quyết định kỹ thuật/phạm vi (`D1–D6`) đã được người dùng phê duyệt, đồng thời đã được fast-forward/push lên `origin/main`.** Bàn giao kỹ thuật tại `6a779f624984a507311cff687fccbd209b766728` (source kiểm chứng `0ce839b24ef825412c123f7fdf128b231aa350f6`, bản vá runtime `f6833ad`) đã được xác minh trên remote (`U05-Push-01`). **U06 chưa bắt đầu** (bước tiếp theo là review kiến trúc trước `U06.01`). [Roadmap](../ROADMAP.md) · [Hồ sơ quyết định D1–D6](DECISIONS.md)

---

## 1. Danh tính nguồn & binary kiểm chứng

- **Nền `origin/main` (U04 đã khép):** `3301759a7dcfafbbffb4ea9fe79d00096961e607` (`Build-03`, Editor DLL `9209035a9c5abd6609767edec71e5d63fb3cf3fdc999b7bc9c6efccdc5fc6045`, UE `5.8.4` CL `58902052`, Engine SHA-256 `a423ab94410aa4f4cc34d99a2af75240c5d0e376a33d903a3e819fecf1177143`).
- **Bản vá nguồn U05 trên đường tích hợp (`D3 = 3A`):**
  - `f6833ada0605285e9f712757ab71dff391253b3d` (`AuthorityProgress-07`, 6 tệp C++ sửa lỗi treo `DrainAt` 24,65 s khi replay cờ khóa `Control` trên dedicated server; DLL kiểm chứng runtime `b7ae5422033a884caddf8aa025001780e37a826c9f75b5fe37ac03258075e7fb`).
  - `0ce839b24ef825412c123f7fdf128b231aa350f6` (`U05-Integration-01`, thêm `LowerSequence-02` +76 dòng trong `Source/AnimeMMORPG/Tests/U02NetworkTests.cpp` và `Docs/U05/DECISIONS.md`; `815/815` asset LFS khớp `AuthorityProgress-07/base-checkout.json`; **0 thay đổi C++ sau `0ce839b`**).
- **Xác minh build & kiểm thử toàn diện trên `0ce839b` (pinned `LocalSDK` MSVC `14.51.36231`):**
  - **Full Automation (`U05-Integration-01`):** **`146 / 146` PASS** (`0` fail, `0` thiếu/thừa/trùng; gồm 144 bài U00–U04 + `AnimeMMORPG.U05.AuthorityProgress.LockReplay` 11/11 stage + `AnimeMMORPG.U05.U07.AuthorityLowerSequence` 15/15 stage), Editor DLL `16c3905033e39818512e6814f927aaed999351cb183c61418744c6ba73d2ba33`.
  - **Build cuối Editor + Game Win64 + Package Win64 (`U05-Closure-01`):**
    - `AnimeMMORPGEditor Win64 Development`: `exitCode = 0` (`98,40 s`), `AnimeMMORPGEditor.target` SHA-256 `38076da371ab10e000a19e75fa4b27dcc94aa7418614af5bc9785ba336d4d791` (khớp nguyên byte `U05-Integration-01`), Editor DLL SHA-256 `6a43dbddd929b596f9874d018eb30b64146dfe1f910a92c9ee1714077552a415`.
    - `AnimeMMORPG Win64 Development`: `exitCode = 0` (`69,61 s`), `AnimeMMORPG.target` SHA-256 `5f298a2745cea5a530a1807e4529e390aefbdd47bd5a8b79f233b4aa31825f76`, `AnimeMMORPG.exe` SHA-256 **`54df37696b4920e07f146cf148c2bdfa5feac9907cbcb4fa2c7673adec8654be`** (`334.085.632` byte).
    - `BuildCookRun` Win64 (`L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`): `exitCode = 0` (`54,34 s`), **`48` tệp đóng gói**, `Archive/Windows/AnimeMMORPG/Binaries/Win64/AnimeMMORPG.exe` khớp nguyên byte `54df3769...`, `Archive/Windows/AnimeMMORPG.exe` launcher SHA-256 `de088f5191b0cdba77e47f71fbae8321fe128c6edde75975a34037f432a5272e`.
    - **Smoke 3 map đóng gói Win64 (`-NullRHI -nosound -unattended`):** **`3 / 3` PASS** (`L_Boot` `2,34 s`, `L_CharacterCombatLab` `4,08 s`, `L_NetworkLab` `4,14 s`; `exitCode = 0`, `loaded = true`, `fatal = false`, `cleanLogExit = true`).
- **Commit khép tài liệu (`u05/closure-final` → `origin/main`):** Chỉ sửa tài liệu (`Docs/U05/DECISIONS.md`, `Docs/U05/CLOSURE.md`, `Docs/ROADMAP.md`), **0 thay đổi C++/Content/Config** và không chạy lại build/test; danh tính binary kiểm chứng giữ nguyên `0ce839b` (và `f6833ad` cho các lượt mạng live).

---

## 2. Đối chiếu hạng mục `U05.01–U05.09` và cổng thoát Roadmap

| Hạng mục / Cổng | Phán định | Bằng chứng chính & phạm vi xác minh |
| :--- | :--- | :--- |
| **U05.01** Đo hạn chế replication/prediction & chốt hướng | **ĐẠT (`D2`)** | Pilot E toàn ma trận RTT/Loss/Jitter (`U05.01`, `E-RTT60-200-01`, `PacketLossE-02`, `IncomingJitterE-01`), `OwnerDodgeResponse-02`, `RemoteDodgeMotion-02`, bản vá treo server `AuthorityProgress-07` (`f6833ad`); chốt giữ CMC + Authority Timeline (**D2**). |
| **U05.02** Dedicated server riêng + 2 client, không host-authority | **ĐẠT (`D5`)** | Topology `UnrealEditor.exe -server` (`netMode=1`, `0` local player) + 2 client `-game` (`netMode=3`, `1` local player) trên `L_NetworkLab` xác minh xuyên suốt U05; `Packaged Server` tách thành deliverable riêng trước U10 (**D5**). |
| **U05.03** Đồng bộ di chuyển, ngắm, đòn, HP, né, CC, chết | **ĐẠT (`D4=4A`)** | U01.F / U03.B2–C2 + U05 Build-03 & `f6833ad`: E, né (`DodgeControl-02`, `VisualReactiveDodge-01/02`), chết (`DeathConsensus-01`, `100 → 0 HP`, `deathCount 0 → 1` 3 vai trò), parry/block/hit (`ParryNetwork-09`, `ParryMatrix-01` 9/9). Hai owner gần đồng thời khép theo **D4 = 4A**. |
| **U05.04** Prediction, sửa sai & làm mượt nhân vật từ xa | **ĐẠT (`D2`, `D6`)** | `U01.F.SavedMoveReplay` & probe tốc độ (`MaxWalkSpeed=2000` bị ghìm `500/700 cm/s`, corrections `3 → 13`), `RemoteDodgeMotion-02/B120-01` (hội tụ cuối sai số `0,005 cm`), `OwnerDodgeResponse-02`. Giữ giới hạn video Client B (`RemoteMeshGap-01` / `RemoteMeshVideo-01`). |
| **U05.05** Tách animation khỏi sát thương & súng thử projectile | **ĐẠT (`D3=3A`)** | Authority quyết định damage độc lập montage (`L_NetworkLab` / `U02CollisionWorld`); `ProjectileFixture-03` đạt `PASS_PROJECTILE_LOCALHOST` (flight `0,543 s`, receipt 14 khớp 3 vai trò `HP 600 → 520` + 1 regression PASS), giữ cô lập theo **D3 = 3A** để thiết kế hệ thống đạn Cơ Xạ sạch ở U06. |
| **U05.06** Chính sách bù trễ sau đo (Zero Rewind) | **ĐẠT (`D1`)** | Chốt **Server-Authoritative Bảo Thủ (Zero Rewind)** tại [DECISIONS.md](DECISIONS.md) (Quyết định 1 + Phụ lục 1.3): đồng hồ `SimulationTime` tại `DrainAt`, không rollback hit/chết đã chốt, không nới cửa sổ `0,12 s`, đã chứng minh live `RTT200-LateHit` (`HP 900 → 800`, 0 rewind). |
| **U05.07** Ngắt/kết nối lại, sai thứ tự & gửi lặp | **ĐẠT (`D3=3A`)** | 4 pha reconnect (`Startup-01`, `Active-01`, `DodgeClose-01`, `DeadReconnect-02`) đều lifecycle PASS; duplicate (`Stale 3`) & wrong-life (`Invalid 4`) ở `DodgeRequestAdmission-02`; lower-sequence `1 → 3 → 2 → 4` tích hợp vào `U02NetworkTests.cpp` (`AuthorityLowerSequence` 15/15 stage PASS trong 146/146 Automation). |
| **U05.08** Chặn client tự khai tốc độ, damage, CD, quyền skill | **ĐẠT** | Chốt đủ 4 chiều qua mã nguồn authority (`UU01CharacterMovement::GetMaxSpeed`, `ServerCombat` không nhận damage/HP, `FResourceModel::CanSpend` dùng giờ server, kiểm GUID/life/watermark/Playing/lock), 146/146 Automation PASS và đối chiếu runtime U01.F/U03/U05 ([ClosureAudit-01/REPORT.md](/D:/Data/AnimeMMORPG/Artifacts/U05/ClosureAudit-01/REPORT.md#L59-L68)). |
| **U05.09** Parry mạng xấu, chống gửi lặp & từ chối dự đoán | **ĐẠT** | **`10 / 10` PASS** trên `f6833ad`: `ParryNetwork-09` (L0 `PASS_PARRY_LOCALHOST`) + `ParryMatrix-01` (`9/9` PASS: RTT `70,9 / 133,4 / 202,6 ms`, Loss `1% / 3%`, Jitter `5–55 ms`, `RTT200-LateHit`, `RTT120-EarlyBlock`, `L0-CooldownRepeat`). Cửa sổ `0,12 s` & cooldown `0,60 s` cố định tuyệt đối, 3 vai trò đồng thuận 100%, 0 rò `LMB`. |
| **Cổng 2-owner `<= 100 ms`** | **ĐẠT THEO PHẠM VI (`D4=4A`)** | Tầng 1: Authority World Tests (`WorldLateInputAndStableSimultaneousHits`, `WorldSameTimestampLethalUsesResolverOrder`) chứng minh exact same-timestamp & thứ tự resolve; Tầng 2: Dedicated 2-client isolation. Ghi rõ giới hạn 1-desktop Windows (`BLOCKED_INPUT_ENDPOINT`). |
| **Cổng RTT ~120 ms đọc & điều khiển được** | **ĐẠT THEO PHẠM VI (`D6`)** | `TelegraphReadability-01` (`5/5` pixel WINDUP) + `VisualReactiveDodge-01` (`Build-03`, RTT `128,87 ms`, `motionLead +291,19 ms`) + `VisualReactiveDodge-02/A35x2-Immediate` (`f6833ad`, nhãn `AUTOMATED_IMAGE_REACTION`, RTT `134,75 ms`, tổng trễ `224,15 ms`, `motionLead +129,14 ms`, `0` hit, `HP 700 → 700` 3 vai trò). |

---

## 3. Tổng hợp 6 quyết định đã phê duyệt (`D1–D6`)

- **D1 (`U05.06`):** Server-Authoritative Bảo Thủ (**Zero Rewind**); chỉ mở lại đánh giá lag-compensation giới hạn nếu thực nghiệm bắn đạn Cơ Xạ ở U06 chứng minh cần thiết.
- **D2 (`U05.01`/`04`):** Giữ nguyên **Unreal CMC + Authority Combat Timeline** cho U05–U10.
- **D3 (`3A`):** Tích hợp `AuthorityProgress-07` (`f6833ad`) + `LowerSequence-02` (`U02NetworkTests.cpp`) lên `main`; giữ `ProjectileFixture-03` làm bằng chứng cô lập U05.05.
- **D4 (`4A`):** Tách 2 tầng chứng cứ cho cổng đồng thời `<= 100 ms` kèm giới hạn phần cứng 1-desktop Windows.
- **D5:** `Packaged Dedicated Server` là deliverable riêng bắt buộc chốt trước **U10**.
- **D6:** Khép cổng *"RTT 120 ms vẫn đọc và điều khiển được"* bằng chuỗi `AUTOMATED_IMAGE_REACTION` (`TelegraphReadability-01` + `VisualReactiveDodge-01` + `VisualReactiveDodge-02/A35x2-Immediate`), ghi minh bạch `0` lượt phím vật lý (`LLKHF_INJECTED = 0`) và bảo lưu kiểm chứng cảm giác tay người thật sang playtest **U06**.

---

## 4. Giới hạn minh bạch & lịch sử lượt fail/inconclusive được bảo toàn

Toàn bộ lịch sử fail/invalid/inconclusive được giữ nguyên niêm phong (không xóa, không ghi đè, không ẩn):
1. **`ParryNetwork-04..08`:** Lịch sử cô lập lỗi tooling (`Tail` handle flush, `ClientA` readiness `14,27 s → 0,51 s`, `ClipCursor` trên `LMB`, `LogTail` handle bền vững và chuyển kích hoạt sang `MMB` trung tính) trước khi `ParryNetwork-09` đạt `PASS_PARRY_LOCALHOST`.
2. **`ReactiveDodge-01/02/03` (`INVALID`) & `VisualReactiveDodge-02/A35x2-HumanBudget180ms` (`FAIL_TRIAL`):** Không có lượt bấm phím vật lý hợp lệ (`LLKHF_INJECTED = 0`) trong U05; ca `HumanBudget180ms` chịu trễ chụp `PIL.ImageGrab` (`247,82 ms`) chồng `+277,08 ms` ngủ phần mềm (`524,90 ms` tổng trễ > quỹ `~359 ms`) dẫn tới `motionLead = -162,42 ms` và `Hit` (`HP 700 → 600`, Zero Rewind đúng luật).
3. **Giới hạn hạ tầng & phạm vi khác:**
   - 1-desktop Windows `BLOCKED_INPUT_ENDPOINT` cho 2 foreground vật lý `<= 100 ms` (**D4 = 4A**).
   - `Packaged Server` chưa build do Installed UE 5.8.4 chỉ hỗ trợ `Game` / `Editor` (**D5**).
   - `RemoteMeshGap-01` (`ORDER_UNRESOLVED`) và `RemoteMeshVideo-01` (`VISUAL_INCONCLUSIVE`) là giới hạn quan sát video Client B.
   - `OldPawnInFlight-01` ghi `NO_QUALIFYING_CASE` cho gói tin cũ còn bay xuyên qua sự kiện `Close`.
   - Ma trận RTT/Loss/Jitter đo theo từng trục độc lập (không chạy tích Descartes mọi tổ hợp).

---

## 5. Danh mục niêm phong SHA-256 các gói bằng chứng U05

*(Các đường dẫn tuyệt đối `/D:/Data/AnimeMMORPG/Artifacts/U05/...` nằm trong kho `Artifacts` cục bộ ngoài Git; toàn bộ `18` gói lịch sử bên dưới đã được đối soát nguyên vẹn tại bước khép `U05-Closure-01`.)*

| Gói bằng chứng (`Artifacts/U05/...`) | Số tệp niêm phong | `hashes.json` SHA-256 | Vai trò |
| :--- | :---: | :--- | :--- |
| `ClosureAudit-01` | 5 | `bda45d61868863d153588616db51892b3bf10fcf9c1d5b9f8d585a59abfbe903` | Audit hiện trạng U05 trước tích hợp |
| `Decisions-01` | 1 | `a81dac82bb78b7483f14142868606cdcaea3ba1dc9dae421401cf1f56bc6663a` | Bản phê duyệt gốc D1–D5 (2026-12-09) |
| `AuthorityProgress-07` | 59 | `579d2a74bb952af8452eaf80c75feb373f34e0ad7500ef375c5f04a0c1ae3148` | Bản vá treo server `f6833ad` (`PASS_INTEGRATION_LOCAL`) |
| `U05-Integration-01` | 31 | `f13a90ac28f84df93864421433f335bf177f35b39dc03c7281be2fb7716c2d58` | Tích hợp `0ce839b`, Editor build & `146/146` Automation PASS |
| `ProjectileFixture-03` | 68 | `09f9b167a8699a43db26e26c05780bb842bc348e09731351b36673d184bc558a` | Bằng chứng cô lập súng thử U05.05 (`PASS_PROJECTILE_LOCALHOST`) |
| `LowerSequence-02` | 23 | `ecda34506a12bef9df6a0cc99a316e511c277dc6b07a3a5dbe9da177ab4e3adb` | Hồi quy lower-sequence `1 → 3 → 2 → 4` (U05.07) |
| `ParryNetwork-04..08` | 250 | `e1a80e80…`, `ca06d995…`, `1eefa31e…`, `80c13ceb…`, `55b52520…` | Lịch sử chẩn đoán & sửa tooling parry (bảo toàn) |
| `ParryNetwork-09` | 54 | `4ba3a448715bdbcc2b9dfc4be862943345b22d4fd0070976d8a93eb77391e012` | Cổng L0 parry (`PASS_PARRY_LOCALHOST`) |
| `ParryMatrix-01` | 264 | `f30979ddb669c9068d7f215eb64ba86a2607dbf11c8a1e64404a7c5a2991f1a2` | Ma trận mạng xấu U05.09 (`9/9` PASS) |
| `VisualReactiveDodge-01` | 69 | `29d6acce3c876678f3ba6cba32101d77424911218de0d671d1694a8d99b53520` | Đối chứng thị giác trên Build-03 (`+291,19 ms`) |
| `VisualReactiveDodge-02` | 112 | `d5a0f2601ee599d7134048b341055fc5a7a3ddaa0242a8502418075a936aa8f2` | Thị giác trên `f6833ad` (`A35x2-Immediate` PASS, `HumanBudget180ms` FAIL_TRIAL) |
| `ReactiveDodge-01..03` | 195 | `452f1c4a…`, `3f26c6d2…`, `1fee9fd0…` | Lịch sử pilot người thật `INVALID` (bảo toàn) |
| `U05-Closure-01` | *(niêm phong riêng)* | Xem [U05-Closure-01/REPORT.md](/D:/Data/AnimeMMORPG/Artifacts/U05/U05-Closure-01/REPORT.md) | Build Editor + Game Win64 + Package Win64 (`48` tệp) + `3/3` smoke PASS |

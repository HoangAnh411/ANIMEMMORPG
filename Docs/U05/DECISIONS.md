# U05 — Hồ Sơ Quyết Định Kỹ Thuật (`APPROVED_BY_USER` · 2026-12-09 · Cập nhật khép U05 2026-12-10)

> **Trạng thái phê duyệt:**
> - **2026-12-09 (D1–D5):** Người dùng đã phê duyệt **D1** (Server-Authoritative Bảo Thủ / Zero Rewind), **D2** (giữ CMC + Authority Combat Timeline), **D3 = 3A** (tích hợp `AuthorityProgress-07` `f6833ad` + `LowerSequence-02`, giữ `ProjectileFixture-03` làm bằng chứng cô lập U05.05), **D4 = 4A** (tách 2 tầng chứng cứ cho cổng đồng thời `<= 100 ms` kèm giới hạn 1-desktop), và **D5** (Packaged Server là deliverable riêng trước U10).
> - **2026-12-10 (Phụ lục 1.3 & D6):** Đã hoàn tất thực nghiệm parry mạng (`ParryNetwork-09` L0 `PASS_PARRY_LOCALHOST` + `ParryMatrix-01` `9/9 PASS`) để đóng phụ lục timing của **U05.06 / U05.09**, và người dùng đã phê duyệt **D6** (chấp nhận chuỗi `TelegraphReadability-01` + `VisualReactiveDodge-01` + `VisualReactiveDodge-02/A35x2-Immediate` nhãn `AUTOMATED_IMAGE_REACTION`, ghi minh bạch giới hạn 0 lượt phím vật lý `LLKHF_INJECTED = 0` và ca `HumanBudget180ms` `FAIL_TRIAL`, chuyển đánh giá cảm giác tay người thật sang playtest U06).
>
> Tài liệu này tổng hợp các quyết định kiến trúc, chính sách và phạm vi được chỉ ra trong [ClosureAudit-01/REPORT.md](/D:/Data/AnimeMMORPG/Artifacts/U05/ClosureAudit-01/REPORT.md), làm căn cứ khép **U05.01–U05.09** trong [CLOSURE.md](CLOSURE.md) và [ROADMAP.md](../ROADMAP.md).

---

## Quyết định 1 — Chính sách bù trễ sau đo (`U05.06`)

### 1.1. Căn cứ mã nguồn và số đo thực tế
- **Mã nguồn hiện hành trên `origin/main` (= Build-03 `13b4f34` và nhánh `f6833ad`):**
  - `UU02CombatComponent::ReceiveIntent` ([U02CombatComponent.cpp:98–105](../../Source/AnimeMMORPG/U02/U02CombatComponent.cpp#L98-L105)) ghi `Entry.LocalSeconds` chỉ cho mục đích trace và ghi mốc nhận theo server `GetWorld()->GetTimeSeconds()`.
  - `UU02CombatComponent::ProcessQueuedIntents` ([U02CombatComponent.cpp:156–187](../../Source/AnimeMMORPG/U02/U02CombatComponent.cpp#L156-L187)) gán `I.Receive = Now` (thời gian authority tại barrier) trước khi gọi `Model->SubmitBatch(...)`; thời gian từ phía client không tham gia tính cooldown, parry hay thứ tự hợp lệ.
  - `UU02CollisionWorld::ResolveHit` ([U02CollisionWorld.cpp:343–375](../../Source/AnimeMMORPG/U02/U02CollisionWorld.cpp#L343-L375)) bắt buộc `TargetCombat->Model->Time() == C.TimestampSeconds`, kiểm tra `IsAlive`, `AU03Encounter::CanDamage`, chống trùng qua `Ledger.ResolveHit(C)`, rồi mới gọi `DefendAtBarrier(...)` và áp sát thương/chết một lần duy nhất.
- **Số liệu đã đo trên dedicated Editor + 2 client (`L_NetworkLab`):**
  - **E qua ma trận mạng xấu:** RTT ~32 ms (`L0-R1`), ~67 ms (`Fixed30-01`), ~106 ms (`RTT120-R2/A30x2-01`), ~198 ms (`A75x2-02`); Loss 0/1/3% (`Loss1-01`, `Loss3-02`); Jitter (`Variable5-55-01`, median jitter A `4,52 → 17,59 ms`) — tất cả đều giữ đúng 1 hit/action, HP 3 vai trò đồng thuận.
  - **Chết đồng thuận (`DeathConsensus-01`):** Cả L0 và `A30x2` (RTT ~110 ms) đạt 1 hit chí tử duy nhất, 3 vai trò thống nhất `100 → 0 HP`, `deathCount = 1`.
  - **Độ trễ phản hồi né phía chủ sở hữu (`OwnerDodgeResponse-02/summary.csv`):**
    - `L0-01` (RTT A `24,63 ms`): từ Shift tới vị trí A dịch 30 cm là `[70,016; 104,820] ms`; từ `AuthorityAdmission=Accepted` tới A30 là `[59,185; 93,683] ms`.
    - `AIncoming120-01` (RTT A `158,24 ms`): từ Shift tới A30 là `[123,303; 156,945] ms`; từ `Accepted` tới A30 dài hơn L0 từ `+0,384` đến `+68,055 ms`.
  - **Phản ứng tự động theo WINDUP (`VisualReactiveDodge-01`):** ở `A35x2-01` (RTT A `128,87 ms`), motion authority bắt đầu sớm hơn `activeStart` `291,19 ms` — chứng minh cửa sổ startup `0,60 s` của quái vẫn đủ biên độ để né mà không cần rewind server.

### 1.2. Chính sách đề xuất chốt cho bản thử kín (U05 → U10)
**Chọn: Chính sách Server-Authoritative Bảo Thủ (Zero Rewind).**

1. **Nguồn thời gian tin cậy duy nhất:** Đồng hồ mô phỏng `SimulationTime` của server tại mốc `DrainAt` (`I.Receive = Now`). Mốc `LocalSeconds` của client không có quyền quyết định gameplay.
2. **Không đảo ngược kết quả đã xác nhận:** Mọi hit, damage, hiệu ứng CC và trạng thái chết đã đi qua `Ledger.ResolveHit` là cuối cùng; không rollback sát thương đã áp dụng để chiều theo packet đến muộn.
3. **Không nới cửa sổ phòng thủ theo ping:** Cửa sổ parry `[0; 0,12) s`, cooldown parry `0,60 s`, buffer `0,15 s` và cửa sổ né `0,25 s` giữ cố định theo [Description.md](../Description.md#L84-L105).
4. **Quy tắc xử lý intent đến muộn và đối chiếu (reconciliation):**
   - Lệnh mở đỡ/parry đến server sau `contact` được xử lý đúng tại thời điểm đến: không xóa hit đã xảy ra trước đó; nếu nhân vật còn sống thì vào trạng thái đỡ thường cho các hit kế tiếp, nếu đã chết thì trả `Locked` và không phát sinh hành động.
   - Dự đoán trực quan phía client (nếu có) chỉ mang tính tạm thời và phải khớp lại ngay theo `U02F_STATE` / `U02F_RESULT` từ authority.
5. **Điều kiện mở lại xem xét lag-compensation (rewind có giới hạn):** Chỉ mở lại nếu ở **U06 Cơ Xạ** (khi kiểm chứng bắn đạn thực ở RTT `120 ms` với mục tiêu di chuyển/né), số liệu thực nghiệm chứng minh cơ chế không rewind không thể chơi được; mọi đề xuất rewind sau này bắt buộc ghi rõ trần tối đa (ví dụ `<= 100–120 ms`), không áp dụng ngược lên trạng thái chết đã chốt và có hồi quy không phá luật parry/đỡ.
6. **Phụ lục thực nghiệm parry mạng (đã hoàn tất 2026-12-10):** Đã đo đầy đủ trên dedicated Editor + 2 client trên binary tích hợp `f6833ad` (DLL `b7ae5422...`) tại Phụ lục 1.3 bên dưới, đủ căn cứ đánh dấu `[x] U05.06` và `[x] U05.09` trong [ROADMAP.md](../ROADMAP.md).

### 1.3. Phụ lục timing thực nghiệm Parry mạng (`ParryNetwork-09` & `ParryMatrix-01` — 10/10 PASS)

Toàn bộ `10/10` lượt trực tiếp (`1` L0 tại [ParryNetwork-09/REPORT.md](/D:/Data/AnimeMMORPG/Artifacts/U05/ParryNetwork-09/REPORT.md) + `9` ma trận mạng xấu tại [ParryMatrix-01/REPORT.md](/D:/Data/AnimeMMORPG/Artifacts/U05/ParryMatrix-01/REPORT.md), 0 build, 0 lượt thay thế ngầm, 0 rò `LeftMouseButton`) xác minh:
- **Cửa sổ parry cố định tuyệt đối `0,120000 s` và cooldown cố định `0,600000 s`** ở mọi mức RTT (`35–203 ms`), mọi mức Loss (`0/1/3%`) và Jitter (`5–55 ms`) — **không nới theo ping**.
- **Đồng thuận 3 vai trò (`Server / ClientA / ClientB`) 10/10** trên `U02F_RESULT`, `U02F_STATE`, `guardSequence`, `parryStart/End/Ready`, `defenseResult`, `posture` và `HP`.
- **Zero Rewind & phản hồi từ chối dự đoán:** `RTT200-LateHit` (nhấn sau `contact` `-95,99 ms`) giữ nguyên `Hit (100 dmg, HP 900 → 800)` không rollback HP rồi mới áp `guardSeq 0 → 1`; `RTT120-EarlyBlock` (cửa sổ `0,12 s` đã hết `+86,49 ms` trước `contact`) rơi về đỡ thường `Block (30 dmg, HP 800 → 770, posture 100 → 75)`.
- **Chống gửi lặp trong cooldown `0,60 s`:** `L0-CooldownRepeat` nhấn `RMB` lần 2 sau `232,8 ms < 600 ms` (cách `contact` `76,9 ms < 120 ms`) tăng `guardSeq 0 → 1 → 2` nhưng **không mở lại `parryStart/End/Ready`**, rơi đúng `Block (30 dmg, posture 100 → 75)`.

| Ca thử (`f6833ad`) | Điều kiện mạng | RTT `A / B` (ms) | `guard → contact` | Kết quả & HP (3 vai trò) | Verdict |
| :--- | :--- | :---: | :---: | :--- | :--- |
| `ParryNetwork-09/L0-01` | Localhost L0 | baseline | `+26,12 ms` (`-93,88 ms` trước `end`) | Parry (`2`), `0 dmg`, `1000 → 1000` | `PASS_PARRY_LOCALHOST` |
| `RTT60-Parry` | `A15x2` | `70,92 / 35,67` | `+40,66 ms` | Parry (`2`), `0 dmg`, `800 → 800` | `PASS_PARRY` |
| `RTT120-Parry` | `A40x2` | `133,35 / 34,80` | `+59,46 ms` | Parry (`2`), `0 dmg`, `900 → 900` | `PASS_PARRY` |
| `RTT200-Parry` | `A75x2` | `202,57 / 35,01` | `+57,15 ms` | Parry (`2`), `0 dmg`, `900 → 900` | `PASS_PARRY` |
| `Loss1-Parry` | `-PktLoss=1` (`5` cạnh cửa sổ / `10` toàn phiên) | `34,63 / 34,62` | `+67,74 ms` | Parry (`2`), `0 dmg`, `900 → 900` | `PASS_PARRY` |
| `Loss3-Parry` | `-PktLoss=3` (`15` cạnh cửa sổ / `18` toàn phiên) | `35,66 / 35,03` | `+38,03 ms` | Parry (`2`), `0 dmg`, `900 → 900` | `PASS_PARRY` |
| `Jitter-Var5-55-Parry` | Incoming `5–55 ms` (`374` mẫu, `P90-P10 = 39,35 ms`) | `64,58 / 34,81` | `+56,24 ms` | Parry (`2`), `0 dmg`, `900 → 900` | `PASS_PARRY` |
| `RTT200-LateHit` | `A75x2`, `lead=55 ms` (nhấn muộn) | `200,59 / 34,89` | `-95,99 ms` (`LATE`) | Hit (`0`), `100 dmg`, `900 → 800` (Zero Rewind) | `PASS_LATE_HIT` |
| `RTT120-EarlyBlock` | `A40x2`, `lead=300 ms` (hết cửa sổ `0,12 s`) | `134,91 / 34,94` | `+206,49 ms` (`+86,49 ms` sau `end`) | Block (`1`), `30 dmg`, `800 → 770`, posture `75` | `PASS_EARLY_BLOCK` |
| `L0-CooldownRepeat` | L0, `2× RMB` (`T2-T1 = 232,8 ms < 600 ms`) | `34,53 / 35,04` | `T2 → contact = +76,9 ms` | Block (`1`), `30 dmg`, `800 → 770`, posture `75` | `PASS_COOLDOWN_BLOCK` |

---

## Quyết định 2 — Hướng Replication, Prediction và Làm mượt (`U05.01` & `U05.04`)

### 2.1. Căn cứ số liệu
- **Di chuyển & sửa sai (`U01.F` + Build-03):** `UU01CharacterMovement` (Unreal CMC saved moves/prediction + server speed cap) đã chứng minh sửa sai chuẩn (probe `MaxWalkSpeed=2000` vẫn bị giới hạn `500/700 cm/s`, corrections `3 → 13`, regression `U01.F.SavedMoveReplay` PASS).
- **Chuyển động từ xa (`RemoteDodgeMotion-02/summary.csv`):** ở `B120-01` (RTT B `155,53 ms`, RTT A `38,27 ms`), actor B qua mốc 30 cm sau server `[94,247; 196,553] ms` và hội tụ về vị trí cuối với sai số **`0,005 cm`** trong `[309,029; 416,612] ms`.
- **Giới hạn đã ghi nhận (không ẩn giấu):** `RemoteMeshGap-01` (`[0; 67,022] ms`) cho verdict `ORDER_UNRESOLVED` và `RemoteMeshVideo-01` cho `VISUAL_INCONCLUSIVE` vì nút `Resume` che khung hình trước khi gửi Shift. Đây là giới hạn của bằng chứng video Client B, không cho thấy lỗi sai lệch vị trí authority.
- **Vấn đề hiệu năng/tiến độ thực sự vừa phát hiện và sửa xong:** Lỗi treo server `24,65 s` đến từ việc `UpdateFromCompressedFlags` kích hoạt `DiscardPendingInputs()` rỗng trên pawn đang khóa `Control`, đã được vá gọn bằng 6 file source trong [AuthorityProgress-07/REPORT.md](/D:/Data/AnimeMMORPG/Artifacts/U05/AuthorityProgress-07/REPORT.md) (giảm max perf gap xuống `484,5 ms`), không đòi hỏi thay thế nền tảng mạng.

### 2.2. Đề xuất chốt
**Chọn: Giữ nguyên kiến trúc replication/prediction hiện có (Unreal CMC + Authority Combat Timeline).**
- Không đầu tư thư viện mạng ngoài (như Network Prediction Plugin / Iris custom rewrite) ở giai đoạn U05–U10 khi chưa có chứng cứ nghẽn không thể sửa trên kiến trúc hiện tại.
- Giữ nguyên giới hạn quan sát video Client B trong hồ sơ U05; cổng đọc và điều khiển ở RTT ~120 ms được khép theo Quyết định phạm vi **D6** bên dưới (`VisualReactiveDodge-02`, nhãn `AUTOMATED_IMAGE_REACTION`), và cảm giác tay người thật được bảo lưu sang playtest U06.

---

## Quyết định 3 — Phạm vi tích hợp code U05 lên `origin/main` (nền `3301759`)

Hiện có **3 phần thay đổi C++ đã vượt qua kiểm chứng trên clone cô lập** nhưng chưa được merge vào `origin/main`:

| Nhánh / Hồ sơ cô lập | Phạm vi diff | Bằng chứng hiện có | Khuyến nghị tích hợp vào `main` |
| :--- | :--- | :--- | :--- |
| **`AuthorityProgress-07`** (`f6833ad`) | 6 file source (`U01Character.{h,cpp}`, `U01NetworkMovement.cpp`, `U02CombatComponent.{h,cpp}`, `U03EncounterWorldTests.cpp`) | `PASS_INTEGRATION_LOCAL`, regression `LockReplay` PASS, sửa treo server `24,65 s → 484,5 ms`, 10/10 receipt khớp 3 vai trò; chạy sạch live trên `ParryNetwork-06`. | **TÍCH HỢP BẮT BUỘC** — là bản vá lỗi chặn trực tiếp trên dedicated server. |
| **`LowerSequence-02`** | 1 file test (`U02NetworkTests.cpp`, +76 dòng) | `PASS_AUTHORITY_LOWER_SEQUENCE` (`AnimeMMORPG.U05.U07.AuthorityLowerSequence`, chuỗi `1 → 3 → 2 → 4`). | **TÍCH HỢP BẮT BUỘC** — tăng độ phủ hồi quy U05.07, 0 rủi ro runtime. |
| **`ProjectileFixture-03`** | 13 file (+509/−9 dòng, gồm `U05ProbeProjectile*` và `U05ProjectileProbeTests.cpp`) | `PASS_PROJECTILE_LOCALHOST` (1 regression PASS + flight `0,543 s`, receipt 14 khớp 3 vai trò HP `600 → 520`). | **Cần người dùng chọn 3A hoặc 3B bên dưới.** |

- **Phương án 3A (Khuyến nghị):** Tích hợp `AuthorityProgress-07` + `LowerSequence-02` lên `main`; giữ `ProjectileFixture-03` làm bằng chứng kỹ thuật độc lập đã niêm phong cho **U05.05**, không đưa code probe `U05ProbeProjectile` vào nhánh sản phẩm để thiết kế hệ thống đạn/nạp đạn sạch ngay ở **U06 Cơ Xạ**.
- **Phương án 3B:** Tích hợp cả 3 (`AuthorityProgress-07` + `LowerSequence-02` + `ProjectileFixture-03`) lên `main` và chạy lại full automation + 1 lượt smoke dedicated trên binary tích hợp chung trước khi khép U05.

---

## Quyết định 4 — Hướng xử lý cổng "Hai người đánh hoặc CC gần đồng thời (`<= 100 ms`)"

- **Thực trạng (`ConcurrentActions-01/02`):**
  - Mức **Authority World Test** đã chứng minh đầy đủ luật đồng thời cùng mục tiêu và cùng timestamp: `WorldLateInputAndStableSimultaneousHits` (hai attacker cùng drain, đảo thứ tự collection vẫn 1 parry + 1 block, HP 982) và `WorldSameTimestampLethalUsesResolverOrder` (exact same timestamp, lethal cắt ngang đòn sau của chủ thể đã chết).
  - Mức **Dedicated Runtime** trên 1 máy Windows duy nhất đang ở trạng thái **`BLOCKED_INPUT_ENDPOINT`**: vì Windows chỉ có 1 foreground trên 1 desktop, 0/131 cặp capture lịch sử đạt `<= 100 ms` (gần nhất `4.154 ms`).
- **Hai phương án để người dùng chốt:**
  - **Phương án 4A (Phạm vi điều chỉnh — khuyến nghị cho cấu hình 1 máy dev):** Chấp nhận tách 2 tầng chứng cứ cho cổng này: (1) Authority World Tests chứng minh exact same-timestamp & thứ tự resolve khi cùng mục tiêu; (2) Dedicated 2-client runtime chứng minh độc lập 2 owner + đồng thuận 3 vai trò; ghi rõ giới hạn phần cứng 1-desktop Windows vào `Docs/U05/CLOSURE.md`.
  - **Phương án 4B (Mở rộng hạ tầng thử):** Sử dụng máy Windows thứ 2 / VM có desktop foreground độc lập (hoặc 2 người chơi thật cùng kết nối vào dedicated server) để đo 1 cặp lệnh thực `<= 100 ms` trước khi khép U05.

---

## Quyết định 5 — Ranh giới `Packaged Server` target (Deliverable riêng)

- Installed UE 5.8.4 hiện chỉ build được `AnimeMMORPG` (`Game`) và `AnimeMMORPGEditor` (`Editor`); chưa có `AnimeMMORPGServer.Target.cs` và chưa build source engine.
- **Đề xuất chốt:** Tiếp tục giữ topology `UnrealEditor.exe -server` + 2 client `-game` đủ điều kiện kỹ thuật cho **U05.02** và **U06–U09**; ghi rõ `Packaged Dedicated Server` (cần source engine hoặc phương án server riêng) là cổng tách biệt bắt buộc quyết định trước **U10 (Bản thử kín với người chơi ngoài)**.

---

## Quyết định 6 — Phạm vi bằng chứng cổng "RTT ~120 ms vẫn đọc và điều khiển được" (`APPROVED_BY_USER` · 2026-12-10)

- **Bối cảnh:** Các lượt bấm phím vật lý lịch sử (`ReactiveDodge-01/02/03`) bị `INVALID` do hạ tầng focus cũ; theo yêu cầu người dùng ngày 2026-12-10, kiểm chứng trên binary tích hợp `f6833ad` được thực hiện bằng phản ứng thuần thị giác từ pixel màn hình `ClientA` (`VisualReactiveDodge-02`, nhãn trung thực **`AUTOMATED_IMAGE_REACTION`**, 0 lượt phím vật lý `LLKHF_INJECTED = 0`).
- **Kết quả đo trên `f6833ad` ([VisualReactiveDodge-02/REPORT.md](/D:/Data/AnimeMMORPG/Artifacts/U05/VisualReactiveDodge-02/REPORT.md)):**
  - **`A35x2-Immediate` — `PASS_VISUAL_DODGE`:** `ClientA` RTT **`134,75 ms`** (`9/9` bin, `0` loss trong `[-1, +8 s]`), ảnh `absent-frame.png` (`... RECOVER`) → `trigger-frame.png` (`WINDUP >>>`, `score = 0,978`) đã xác minh trực quan. Do trễ chụp `PIL.ImageGrab` + `matchTemplate` (`163,92 ms`) cộng `60,24 ms` gửi phím, tổng trễ thực tế từ lúc `ClientA` nhận `WINDUP` tới `Shift-down` là **`224,15 ms`** (nằm đúng dải phản xạ thị giác người thật `200–250 ms`), nhưng authority vẫn khởi chạy né sớm **`motionLeadMs = +129,14 ms`** trước `activeStart`, né sạch **`0` hit**, **`HP 700 → 700`** đồng thuận 3 vai trò (`dodge 0 → 1`, `charges 2 → 1`).
  - **`A35x2-HumanBudget180ms` — `FAIL_TRIAL` (giữ nguyên trung thực):** `ClientA` RTT `136,94 ms`, nhưng `PIL.ImageGrab` chậm xuống `~5,4 FPS` (`247,82 ms` trễ chụp/match) chồng lên `+277,08 ms` ngủ phần mềm thành **`524,90 ms`** (> gấp đôi phản xạ người và vượt quỹ vật lý `~359 ms` của windup `600 ms`) → `motionLeadMs = -162,42 ms`, authority áp đúng **Zero Rewind** (`Hit`, `100 dmg`, `HP 700 → 600` đồng thuận 3 vai trò).
- **Quyết định chốt (D6 — Phương án A đã phê duyệt 2026-12-10):**
  - Chấp nhận khép cổng kỹ thuật *"RTT 120 ms vẫn đọc và điều khiển được"* cho **U05** bằng chuỗi bằng chứng kết hợp: `TelegraphReadability-01` (5/5 hit có `WINDUP` trên pixel) + `VisualReactiveDodge-01` (`Build-03`, RTT `128,87 ms`, `motionLead +291,19 ms`) + `VisualReactiveDodge-02/A35x2-Immediate` (`f6833ad`, RTT `134,75 ms`, tổng trễ `224,15 ms`, `motionLead +129,14 ms`, `0` hit, 3 vai trò đồng thuận).
  - **Giới hạn bắt buộc ghi minh bạch:** `0` lượt bấm phím vật lý từ người chơi (`LLKHF_INJECTED = 0`) trong U05; đánh giá cảm giác điều khiển tay người thật ở RTT ~120 ms được bảo lưu sang giai đoạn playtest **U06**.

---

## Bảng tổng hợp các quyết định đã phê duyệt (2026-12-09 & 2026-12-10)

| Mã | Hạng mục | Quyết định đã chốt | Trạng thái / Ghi chú phạm vi |
| :--- | :--- | :--- | :--- |
| **D1** | Chính sách bù trễ (`U05.06`) | **Server-Authoritative Bảo Thủ (Zero Rewind)** | Đã hoàn tất Phụ lục 1.3 (`ParryNetwork-09` + `ParryMatrix-01` 9/9 PASS); đủ khép `U05.06` & `U05.09`. |
| **D2** | Replication & Prediction (`U05.01`/`04`) | **Giữ CMC + Authority Timeline hiện có** | Giữ giới hạn quan sát video Client B; cổng đọc/điều khiển RTT ~120 ms khép theo **D6**. |
| **D3** | Tích hợp code lên `main` | **3A:** Merge `f6833ad` + `LowerSequence-02`; giữ `ProjectileFixture-03` làm bằng chứng cô lập | Đã tích hợp sạch tại `0ce839b`, 146/146 Automation PASS, Win64 Game + Package + 3/3 smoke PASS; thiết kế projectile sạch ở U06. |
| **D4** | Cổng 2-owner `<= 100 ms` | **4A:** Chấp nhận 2 tầng chứng cứ + ghi rõ giới hạn 1-desktop | Authority world tests cho exact same-timestamp + dedicated 2-client isolation. |
| **D5** | `Packaged Server` target | **Deliverable riêng trước U10** | Giữ `UnrealEditor.exe -server` cho U05–U09; chốt source engine / Server target trước bản thử kín ngoài máy dev. |
| **D6** | Đọc & điều khiển ở RTT ~120 ms | **Chấp nhận chuỗi `AUTOMATED_IMAGE_REACTION` (`VisualReactiveDodge-01/02`) + ghi rõ giới hạn 0 phím vật lý** | `A35x2-Immediate` PASS (`224,15 ms` tổng trễ, `motionLead +129,14 ms`, `0` hit); giữ nguyên `HumanBudget180ms` `FAIL_TRIAL` (`524,90 ms`); cảm giác tay người thật bảo lưu sang playtest U06. |

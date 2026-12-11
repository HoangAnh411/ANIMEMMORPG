# U06-A0 — Bảng Thiết Kế 2 Nghề, 20 Kỹ Năng, 4 Biến Thức & Tách PvE/PvP (`U06.02–05`, `U06.07–08`)

> **Lưu ý thiết kế:** Đây là **thông số nền thử nghiệm** phục vụ triển khai và kiểm chứng đối kháng U06 (bám mốc chuẩn `Description.md §4.7`: Người chơi `1.000 HP`, Quái thường `600 HP`, Attack `1.0`, Defense `0`, Crit `5% × 1,5`, Energy `100` hồi `10/s` sau `1s`, Posture `100` mất `25/hit`, Né `3 m / 0,25 s`). Mọi thông số được nạp **Data-Driven** (`FSkillDefinition`) và có thể cân chỉnh bằng số liệu sau playtest `U06-D` mà không đổi luật lõi.

---

## 1. Nghề 1 — Kiếm Vũ (`KiemVu`)

- **Bản sắc (`Description.md §5`):** Kiếm đơn; phản công, đổi góc, nối đòn chính xác.
- **Điểm yếu:** Tầm ngắn, hụt đòn dễ bị phản công.
- **Quyền nghề:** `bHasGuard = true`, `bHasParry = true`, `bHasAimMode = false`, `bUsesAmmo = false`.
- **Đánh thường (`LMB` — giữ nguyên luật U03):**
  - Chuỗi 3 đòn `Attack1 / Attack2 / Attack3`: Raw `60 / 70 / 90` (tổng `220`), thời lượng `0,40 / 0,45 / 0,60 s` (tổng `1,45 s`), Active `[0,16; 0,22)`, `[0,18; 0,25)`, `[0,26; 0,36)`. Hộp `2,0 × 1,2 × 1,8 m`. Buffer `0,15 s`, Grace `0,15 s`, đỡ & parry được, startup bị Interrupt.
- **Khai thác Parry (`U06.08`):**
  - Parry hợp lệ (`[0; 0,12)`, spacing `0,60 s`, 1 hit/cửa sổ) chặn 100% sát thương & hiệu ứng của đúng hit đó và gắn tag **`ParryCounterReady`** (`1,20 s` ở bộ gốc / `1,40 s` ở Biến Thức Phản Công).
  - Parry **không tự đánh trả, không bất tử, không tự stun/interrupt đối thủ**. Kỹ năng khai thác Parry vẫn phải bấm chủ động, chịu startup, Energy, CD và có thể bị đối thủ né/đỡ thường.

### 1.1. Danh sách 10 kỹ năng gốc của Kiếm Vũ (chọn 8 ô vào `Q, E, R, F, 1, 2, 3, 4`)

| # | `SkillId` | Tên kỹ năng | Ô mặc định | Vai trò (`U06.04`) | Raw PvE | Timing (Startup / Active / Tổng) | En / CD | Vùng đánh & Dịch chuyển | Đỡ / Parry | Feint | Interrupt | Hiệu ứng & Quy tắc đặc biệt |
| :-: | :--- | :--- | :-: | :--- | :-: | :--- | :-: | :--- | :-: | :-: | :--- | :--- |
| 1 | `KV_HuTram` | **Hư Trảm** *(giữ U03)* | `Q` | Áp lực / Đòn giả | `100` | `0,30` / `[0,30; 0,40)` / `0,80 s` | `20` / `4,0 s` | Hộp `2,0×1,2×1,8 m` | Có / Có | **Có** | Không (bị ngắt: Startup) | Hủy recovery đánh thường. Nhấn lại `Q` trong startup để Feint (khóa `0,20s`, spacing `1,0s`). |
| 2 | `KV_PhaThe` | **Phá Thế** *(giữ U03)* | `E` | Ngắt chiêu / Áp lực | `80` | `0,25` / `[0,25; 0,35)` / `0,75 s` | `25` / `6,0 s` | Hộp `2,0×1,2×1,8 m` | Có / Có | Không | **Gây** (bị ngắt: Startup) | Hit trực tiếp (không bị block/parry) ngắt startup địch; không tự stun. Hủy recovery đánh thường. |
| 3 | `KV_TruyPhong` | **Truy Phong** | `R` | **Áp sát** | `90` | `0,20` / `[0,20; 0,32)` / `0,70 s` | `25` / `7,0 s` | Lướt tới `5,0 m` (`[0,08; 0,28)`) + Hộp `2,2×1,3×1,8 m` | Có / Có | Không | Không (bị ngắt: Startup) | Áp sát nhanh cắt góc bắn; dừng tại vật cản/vực/pawn địch. Hủy recovery đánh thường. |
| 4 | `KV_PhanKiem` | **Phản Kiếm** | `F` | **Phản công (Parry)** | `65` *(135 khi có Parry)* | `0,26` / `[0,26; 0,34)` / `0,75 s` *(Startup `0,18s` khi có Parry)* | `20` / `5,0 s` | Hộp `2,2×1,5×1,8 m` | Có / *Không khi có Parry* | Không | Không (bị ngắt: Startup) | Tiêu thụ `ParryCounterReady` → Raw `135`, startup nhanh `0,18s`, không parry được, gây **Slow `30%` / `1,5s`**. Dùng không có tag thì yếu (`65`, recovery lộ sơ hở `0,41s`). |
| 5 | `KV_LienTram` | **Liên Trảm** | `1` | **Áp lực (Multi-hit)** | `40+45+65` (`150`) | `0,22` / 3 hit `[0,22;0,28)`, `[0,36;0,42)`, `[0,52;0,60)` / `0,95 s` | `30` / `8,0 s` | Hộp `2,0×1,4×1,8 m` | Có / Có | Không | Không (bị ngắt: Startup) | 3 hit độc lập (`HitIndex 0,1,2`), ép tụt tới `75` Posture nếu địch ôm đỡ. Hủy recovery đánh thường. |
| 6 | `KV_HoanhTao` | **Hoành Tảo** | `2` | Áp lực góc rộng | `110` | `0,35` / `[0,35; 0,47)` / `0,90 s` | `25` / `7,5 s` | Cung ngang `R=2,4 m`, góc `180°`, cao `1,8 m` | Có / Có | **Có** | Không (bị ngắt: Startup) | Phạt địch vòng hông/bám sát nhiều mục tiêu; Feint được trong startup để mồi né/parry. Hủy recovery đánh thường. |
| 7 | `KV_ThoatThan` | **Thoát Thân Trảm** | `3` | **Thoát vị trí bất lợi** | `55` | `0,16` / `[0,16; 0,24)` / `0,62 s` | `20` / `9,0 s` | Hộp `1,6×1,4×1,8 m` + Lùi `4,0 m` (`[0,20; 0,44)`) | Có / Có | Không | Không (bị ngắt: Startup) | Chém chặn ngắn rồi nhảy lùi thoát bẫy/vùng/góc hẹp (`PlanAuthorityMotion`, 0 i-frame). |
| 8 | `KV_PhaGiap` | **Phá Giáp Kiếm** | `4` | Phá đỡ / Xuyên đỡ | `115` | `0,46` / `[0,46; 0,56)` / `1,02 s` | `30` / `10,0 s` | Hộp dài `2,6×0,9×1,8 m` | **Không / Không** | **Có** | Không (bị ngắt: Startup) | **Xuyên đỡ & không thể parry**, tín hiệu đôi rõ ràng; startup chậm `0,46s` để đọc né; Feint được để câu né! |
| 9 | `KV_KiemKhi` | **Kiếm Khí Xung** | *Dự bị* | Cấu rỉa tầm trung | `75` | `0,32` / Spawn `0,32` / `0,78 s` | `25` / `8,0 s` | Projectile ngang `16 m/s`, tầm `10 m`, `R=0,45 m` | Có / **Không** | Không | Không (bị ngắt: Startup) | Ép Cơ Xạ rời góc bắn; tường chặn; không parry được (đạn). |
| 10 | `KV_ChanKiem` | **Chấn Kiếm** | *Dự bị* | Khống chế ngắn | `50` | `0,30` / `[0,30; 0,38)` / `0,80 s` | `30` / `12,0 s` | Hộp ngắn `1,7×1,1×1,8 m` | Có / Có | Không | Không (bị ngắt: Startup) | Hit trực tiếp gây **Stun `0,90 s`** (luật anti-lock 2s, X giải được). Đỡ thường chặn luôn Stun. |

### 1.2. Hai Biến Thức của Kiếm Vũ (`U06.03` — mỗi hướng thay đúng 2 kỹ năng với đánh đổi rõ)

| Biến Thức | Kỹ năng bị thay → Kỹ năng mới | Chi tiết kỹ năng Biến Thức | Đánh đổi chiến thuật rõ ràng |
| :--- | :--- | :--- | :--- |
| **Biến Thức A: Phản Công (*Tĩnh Kiếm*)** | 1) `KV_PhanKiem` → **`KV_NghichTram`** *(Nghịch Trảm)*<br>2) `KV_TruyPhong` → **`KV_DichBo`** *(Dịch Bộ Phản Thế)*<br>*(Kèm mở rộng `ParryCounterReady` từ `1,20 s` → `1,40 s`)* | - **`KV_NghichTram`:** Tiêu thụ `ParryCounterReady` → chém 2 nhát không parry được (`75+85 = 160`, Startup `0,18s`, Active `[0,18;0,25)` & `[0,32;0,40)`, Tổng `0,78s`, Energy `20`, CD `6,5s`), hit 1 trúng hồi `15` Energy. Nếu dùng **không** có tag: 1 nhát chậm (`60`, Startup `0,34s`, Tổng `0,85s`).<br>- **`KV_DichBo`:** Lướt ngắn `3,0 m` (`[0,06;0,24)`) + chém hộp `2,0×1,3×1,8 m` (Raw `70`, Startup `0,16s`, Active `[0,16;0,26)`, Tổng `0,64s`, Energy `25`, CD `7,5s`) + tạo **Khiên `120` trong `2,0 s`**. | **Được:** Đòn phản công sau Parry sát thương cao nhất & tự duy trì Energy + có Khiên hấp thụ đòn cấu rỉa tầm ngắn.<br>**Mất:** Mất cú lướt xa `5,0 m` của Truy Phong (khó truy đuổi Cơ Xạ chạy xa) và Phản Công bấm hụt cửa sổ bị phạt nặng hơn (`CD 6,5s`, startup `0,34s`). |
| **Biến Thức B: Truy Kích (*Liệt Phong*)** | 1) `KV_PhanKiem` → **`KV_XungPhong`** *(Xung Phong Trảm)*<br>2) `KV_ThoatThan` → **`KV_DoanMach`** *(Đoạn Mạch Kích)* | - **`KV_XungPhong`:** Lướt đuổi `4,0 m` (`[0,08;0,26)`) + chém hộp `2,2×1,3×1,8 m` (Raw `85`, Startup `0,24s`, Active `[0,24;0,34)`, Tổng `0,72s`, Energy `25`, CD `6,5s`, đỡ & parry được), gây **Slow `35%` / `1,5s`**. Hủy recovery đánh thường.<br>- **`KV_DoanMach`:** Đâm lao tới `2,0 m` (`[0,08;0,22)`), hộp `2,3×1,0×1,8 m`, Raw `70` + **DoT Chảy Máu `15 × 4 tick` mỗi `1,0 s`** (`60` thêm, chết là dừng), Startup `0,26s`, Active `[0,26;0,35)`, Tổng `0,76s`, Energy `25`, CD `8,5s`, **Feint: Có**, đỡ & parry được. | **Được:** Có tới 2 kỹ năng lướt áp sát + làm chậm + DoT bám dính, khắc chế Cơ Xạ chạy góc cực mạnh.<br>**Mất:** Mất hoàn toàn kỹ năng khai thác Parry mạnh và **mất Thoát Thân Trảm** (thoát bẫy/vùng chỉ còn dựa vào Né `Shift`). |

---

## 2. Nghề 2 — Cơ Xạ (`CoXa`)

- **Bản sắc (`Description.md §5`):** Súng cơ khí; ngắm, quản lý đạn, đặt bẫy.
- **Điểm yếu:** Dễ bị ép khi nạp đạn, cần đường bắn.
- **Quyền nghề:** `bHasGuard = false`, **`bHasParry = false`**, `bHasAimMode = true`, `bUsesAmmo = true`.
- **Đạn & Nạp đạn:** Băng **`8` viên**. Nạp đạn (`C` chủ động hoặc tự nạp khi bấm `LMB` lúc đạn `= 0`): **`1,50 s`**, đi chậm `3,0 m/s` (không sprint/nhảy), hủy được bằng Né (mất tiến độ), bị **Interrupt / HardCC / LostGround / Death** ngắt hoàn toàn.
- **Bắn thường (`LMB`):**
  - Projectile 3D từ tâm camera (`36 m/s`, tầm `28 m`, `R = 0,10 m`, tường chặn, đỡ thường được, **không parry được**). Raw `55`, tiêu `1` đạn / `0` Energy, Startup `0,12s`, Spawn `0,12s`, Tổng `0,42s`, buffer `0,15s`, cho đi chậm `65%` (`3,25 m/s`), hủy startup bằng Né, startup bị Interrupt.
- **Ngắm (`RMB` giữ):**
  - Thu gọn góc nhìn (`FOV 72°`), đi bộ chậm `2,5 m/s` (không sprint/nhảy), **0 Guard / 0 Parry**. Sau `0,25 s` giữ ngắm liên tục nhận tag `AimSteady`: tăng tầm bắn thường lên `32 m` và `+10%` sát thương đạn thường & `CX_XuyenGiap` (không tăng tốc độ animation).

### 2.1. Danh sách 10 kỹ năng gốc của Cơ Xạ (chọn 8 ô vào `Q, E, R, F, 1, 2, 3, 4`)

| # | `SkillId` | Tên kỹ năng | Ô mặc định | Vai trò (`U06.05`) | Raw PvE | Timing (Startup / Active-Spawn / Tổng) | En + Đạn / CD | Vùng đánh & Dịch chuyển | Đỡ / Parry | Feint | Interrupt | Hiệu ứng & Quy tắc đặc biệt |
| :-: | :--- | :--- | :-: | :--- | :-: | :--- | :-: | :--- | :-: | :-: | :--- | :--- |
| 1 | `CX_XuyenGiap` | **Đạn Xuyên Giáp** | `Q` | Bắn tỉa / Xuyên đỡ | `125` | `0,42` / Spawn `0,42` / `0,88 s` | `25` + `2` đạn / `6,0 s` | Projectile `48 m/s`, tầm `30 m`, `R=0,12 m`, tường chặn | **Không / Không** | **Có** | Không (bị ngắt: Startup) | **Xuyên đỡ & không parry được**, có tia cảnh báo depth-tested trong startup; Feint được để câu né Kiếm Vũ! Hưởng `+10%` từ `AimSteady`. |
| 2 | `CX_LienXa` | **Loạt Bắn Liên Thanh** | `E` | Áp lực đa hit | `45×3` (`135`) | `0,18` / 3 phát `0,18`, `0,30`, `0,42` / `0,78 s` | `20` + `3` đạn / `6,5 s` | 3 Projectile `38 m/s`, tầm `24 m`, `R=0,10 m`; đi chậm `50%` | Có / **Không** | Không | Không (bị ngắt: Startup) | 3 hit độc lập (`HitIndex 0,1,2`), ép mạnh thanh Posture nếu Kiếm Vũ giơ kiếm đỡ. |
| 3 | `CX_TruotLui` | **Trượt Lùi Chiến Thuật** | `R` | **Cơ động tạo cự ly** | `50` | `0,10` / Spawn `0,10` / `0,52 s` | `25` + `1` đạn / `8,0 s` | Lùi/hướng WASD `4,5 m` (`[0,10; 0,36)`) + đạn `34 m/s`, tầm `16 m` | Có / **Không** | Không | Không (bị ngắt: Startup) | Thoát áp sát bằng `PlanAuthorityMotion` (0 i-frame) + phát đạn gây **Slow `25%` / `1,2s`**. |
| 4 | `CX_BayGiamToc` | **Bẫy Dây Cơ Khí** | `F` | **Bẫy cản đường** | `75` | `0,25` / Deploy `0,25` / `0,55 s` | `20` + `0` đạn / `8,0 s` | Bẫy tầm đặt `8 m`, `Arm 0,60s`, tồn tại `15s`, `R_trig=1,6 m`, tối đa `2` bẫy | **Không / Không** | Không | Không (bị ngắt: Startup) | Khi địch đạp vào: Raw `75` + **Slow `50%` / `2,5s`**, hủy bẫy sau kích hoạt. Dừng/thu hồi ngay khi Cơ Xạ chết. |
| 5 | `CX_DanNo` | **Lựu Đạn Chấn Động** | `1` | Khống chế góc / **Ngắt chiêu** | `85` | `0,28` / Spawn `0,28` / `0,72 s` | `25` + `0` đạn / `9,0 s` | Parabol `18 m/s`, tầm `14 m`, nổ AoE `R=2,5 m` | Có / **Không** | Không | **Gây** (bị ngắt: Startup) | Hit trực tiếp không bị đỡ sẽ **Interrupt** startup địch; ép đối thủ khỏi góc nấp. |
| 6 | `CX_NapNhanh` | **Thay Băng Khẩn Cấp** | `2` | **Quản lý đạn / Nạp nhanh** | `0` | `0,55` / Apply `0,55` / `0,65 s` | `30` + `0` đạn / `14,0 s` | Self utility; đi chậm `60%` (`3,0 m/s`) | N/A | Không | Không (bị ngắt: Startup) | Nạp đầy `8/8` viên trong `0,55 s` + buff **`+20%` tốc độ đi trong `1,5s`**. Nếu bị ngắt giữa `0,55s` → mất Energy & CD `14s`, không nạp đạn! |
| 7 | `CX_VungCam` | **Vùng Hỏa Lực Phủ** | `3` | **Kiểm soát đường đi (Zone)** | `35×4` (`140`) | `0,32` / Deploy `0,32` / `0,75 s` | `30` + `1` đạn / `12,0 s` | Vùng tầm đặt `18 m`, `R=3,0 m`, báo `0,50s`, tồn tại `4,0s`, tick mỗi `1,0s` | **Không / Không** | Không | Không (bị ngắt: Startup) | 4 tick (`HitIndex 0..3`) + **Slow `20%`** khi đứng trong vùng; ranh giới depth-tested rõ; ngừng ngay khi Cơ Xạ chết. |
| 8 | `CX_BayChoang` | **Mìn Xung Điện** | `4` | **Bẫy khống chế cứng** | `60` | `0,30` / Deploy `0,30` / `0,62 s` | `30` + `0` đạn / `14,0 s` | Bẫy tầm đặt `5 m`, `Arm 0,80s`, tồn tại `12s`, `R_trig=1,5 m`, tối đa `1` mìn | **Không / Không** | Không | Không (bị ngắt: Startup) | Đạp trúng chịu **Stun `1,0 s`** (luật anti-lock 2s, X giải được). Ký hiệu điện rõ trên đất. |
| 9 | `CX_BanChum` | **Đạn Tán Xạ** | *Dự bị* | Chống áp sát tầm gần | `95` | `0,22` / `[0,22; 0,30)` / `0,68 s` | `20` + `2` đạn / `7,0 s` | Quạt `R=6,5 m`, góc `50°`, tường chặn | Có / **Không** | Không | Không (bị ngắt: Startup) | Bắn chùm cự ly ngắn gây **Slow `35%` / `1,5s`** khi trúng trực tiếp; khắc chế áp sát. |
| 10 | `CX_DanChay` | **Đạn Nhiệt Tích** | *Dự bị* | Cấu rỉa DoT | `60` + `18×4` (`132`) | `0,24` / Spawn `0,24` / `0,66 s` | `25` + `1` đạn / `9,0 s` | Projectile `38 m/s`, tầm `26 m`, `R=0,11 m` | Có / **Không** | Không | Không (bị ngắt: Startup) | Trúng trực tiếp gắn **DoT Cháy `18 × 4 tick` mỗi `1,0s`** (chết là dừng ngay; đã gắn thì block không chặn tick). |

### 2.2. Hai Biến Thức của Cơ Xạ (`U06.03` — mỗi hướng thay đúng 2 kỹ năng với đánh đổi rõ)

| Biến Thức | Kỹ năng bị thay → Kỹ năng mới | Chi tiết kỹ năng Biến Thức | Đánh đổi chiến thuật rõ ràng |
| :--- | :--- | :--- | :--- |
| **Biến Thức A: Cơ Động (*Du Kích*)** | 1) `CX_BayChoang` → **`CX_NhayBat`** *(Nhảy Bật Phản Lực)*<br>2) `CX_VungCam` → **`CX_TapKichChay`** *(Bắn Di Chuyển)* | - **`CX_NhayBat`:** Bật lùi `5,5 m` (`[0,08; 0,36)`) bằng `PlanAuthorityMotion` (0 i-frame, tôn trọng tường/vực), Startup `0,08s`, Tổng `0,50s`, Energy `25`, CD `10,0s`, **tự nạp ngay `2` viên đạn** khi hoàn tất (`0,50s`).<br>- **`CX_TapKichChay`:** Bắn 4 phát đạn nhẹ (`35 × 4 = 140`, tại `0,16 / 0,32 / 0,48 / 0,64 s`, tầm `22 m`, đỡ được, không parry được), Tổng `0,84s`, Cost: Energy `25` + `4` đạn, CD `7,5s`, **di chuyển tự do `85%` tốc độ (`4,25 m/s`)** suốt thời gian bắn. | **Được:** Khả năng giữ cự ly & vừa chạy vừa xả đạn vượt trội + hồi nhẹ đạn lúc thoát áp sát.<br>**Mất:** Mất hoàn toàn **Mìn Xung Điện (Hard CC)** và **Vùng Hỏa Lực phủ đường**; tiêu đạn rất nhanh (`4` viên/lần). |
| **Biến Thức B: Bẫy (*Cơ Giới Sư*)** | 1) `CX_TruotLui` → **`CX_BayKep`** *(Bẫy Liên Hoàn)*<br>2) `CX_LienXa` → **`CX_VungMin`** *(Trận Địa Mìn Rải)* | - **`CX_BayKep`:** Đặt cùng lúc 2 bẫy dây song song cách tâm `±1,5 m` (tầm `8 m`, `Arm` nhanh hơn `0,45 s`, tổng giới hạn bẫy dây tăng lên `3`), mỗi bẫy Raw `70` + **Slow `55%` / `2,8s`** (trúng cùng lúc 2 bẫy không cộng dồn slow, 1 mục tiêu có cửa sổ chống nổ chồng `0,4s`). Startup `0,24s`, Tổng `0,56s`, Energy `25`, CD `9,0s`.<br>- **`CX_VungMin`:** Rải 3 cụm mìn nhỏ hình tam giác bán kính `2,2 m` (tầm đặt `10 m`, `Arm 0,70s`, tồn tại `12s`, `R_trig = 1,3 m`), mỗi cụm Raw `55` + **Slow `30%` / `1,5s`** (chống nổ chồng `0,5s`/mục tiêu). Startup `0,32s`, Tổng `0,74s`, Energy `30`, CD `11,0s`. | **Được:** Khóa kín hành lang/đường áp sát bằng mạng lưới bẫy nhanh & dày đặc.<br>**Mất:** **Mất Trượt Lùi Chiến Thuật (`4,5 m`)** (chỉ còn Né `Shift` khi bị áp sát) và mất Loạt Bắn Liên Thanh phá Posture tầm trung. |

---

## 3. Bảng tổng hợp Feint, Pha bị Ngắt & Khai thác Parry (`U06.08`)

| Cơ chế | Kiếm Vũ | Cơ Xạ |
| :--- | :--- | :--- |
| **Kỹ năng cho phép Feint** | `KV_HuTram` (`Q`), `KV_HoanhTao` (`2`), `KV_PhaGiap` (`4`), `KV_DoanMach` *(Biến Thức Truy Kích)* | `CX_XuyenGiap` (`Q`) *(duy nhất — cú gồng bắn tỉa xuyên đỡ)* |
| **Kỹ năng gây Interrupt** | `KV_PhaThe` (`E`) *(hit trực tiếp không bị đỡ/parry)* | `CX_DanNo` (`1`) *(hit trực tiếp không bị đỡ)* |
| **Pha bị Interrupt** | Startup của đánh thường `Attack1..3` và Startup của toàn bộ kỹ năng Kiếm Vũ | Startup của bắn thường, Startup của toàn bộ kỹ năng Cơ Xạ, và **toàn bộ quá trình Nạp đạn `1,50 s` (`C`)** |
| **Parry & Khai thác Parry** | Có Parry `[0; 0,12)` + cấp `ParryCounterReady` (`1,20 s` / `1,40 s`) mở hiệu năng phản công cho `KV_PhanKiem` / `KV_NghichTram` | **KHÔNG có Guard, KHÔNG có Parry** (server từ chối mọi intent Guard/Parry ở tầng `FClassCapabilities`) |

---

## 4. Bảng điều chỉnh PvE / PvP tường minh (`U06.07` — 0 sửa ngầm)

Mọi kỹ năng **không** có trong bảng dưới đây có thông số **PvE = PvP 100%**. Mọi khác biệt đều được lưu trực tiếp trong `FSkillDefinition::PvPOverride` và hiển thị song song trên Tooltip UI:

| `SkillId` | Trường thay đổi | Thông số PvE | Thông số PvP | Lý do thiết kế minh bạch |
| :--- | :--- | :---: | :---: | :--- |
| `KV_PhanKiem` *(có Parry)* | Raw / Slow | `135` / `30% (1,5s)` | `115` / `25% (1,2s)` | Tránh phản công 1 chạm mất quá lớn % HP ở 1v1, vẫn thưởng xứng đáng cho parry. |
| `KV_NghichTram` *(có Parry)* | Raw (2 hit) | `75 + 85` (`160`) | `65 + 75` (`140`) | Cân bằng trần bộc phát sau parry trong đấu trường 1000 HP. |
| `KV_DichBo` | Shield Capacity / Duration | `120` / `2,0 s` | `90` / `1,8 s` | Tránh kéo dài giao tranh phòng thủ quá mức ở PvP 1v1. |
| `KV_PhaGiap` | Raw | `115` | `100` | Giữ uy lực xuyên đỡ nhưng tránh phạt quá nặng ở 1000 HP. |
| `KV_ChanKiem` | Stun Duration | `0,90 s` | `0,70 s` | Giảm cửa sổ combo khóa đơn ở PvP (vẫn nằm dưới trần anti-lock 2s). |
| `KV_XungPhong` | Slow | `35% (1,5s)` | `25% (1,2s)` | Cho Cơ Xạ không gian phản ứng khi bị bám sát. |
| `KV_DoanMach` | DoT Tick | `15 × 4` (`60`) | `12 × 4` (`48`) | Giảm sát thương cấu rỉa thụ động trong 1v1. |
| `CX_XuyenGiap` | Raw | `125` | `105` | Giữ sức đe dọa xuyên đỡ nhưng không ép 2-shot cùng đạn thường. |
| `CX_LienXa` | Raw (3 hit) | `45 × 3` (`135`) | `40 × 3` (`120`) | Cân bằng DPS tầm xa trên mục tiêu người chơi di chuyển. |
| `CX_BayGiamToc` | Slow | `50% (2,5s)` | `40% (2,0s)` | Tránh khóa chân cận chiến quá lâu khi đạp 1 bẫy dây. |
| `CX_VungCam` | Tick Raw | `35 × 4` (`140`) | `28 × 4` (`112`) | Giữ vai trò đẩy vị trí thay vì rút HP quá nhanh. |
| `CX_BayChoang` | Stun Duration | `1,00 s` | `0,75 s` | Đồng bộ trần Stun đơn PvP với Kiếm Vũ (`KV_ChanKiem`). |
| `CX_DanChay` | DoT Tick | `18 × 4` (`72`) | `14 × 4` (`56`) | Cân bằng tổng sát thương cấu rỉa DoT ở 1v1. |
| `CX_TapKichChay` | Raw (4 hit) | `35 × 4` (`140`) | `30 × 4` (`120`) | Đánh đổi hợp lý cho khả năng di chuyển `85%` khi bắn. |
| `CX_BayKep` | Slow | `55% (2,8s)` | `45% (2,2s)` | Khống chế mạnh hơn bẫy đơn nhưng không đóng băng mục tiêu. |

---

## 5. Kiểm tra đối chiếu cân bằng đối kháng Kiếm Vũ vs Cơ Xạ (Cổng U06)

- **Kiếm Vũ khắc chế Cơ Xạ bằng:**
  - Nấp tường/vật cản cắt đường bắn, dùng `TruyPhong` (`5m`) / `XungPhong` (`4m`) + Né `Shift` phá cự ly.
  - Canh nhịp nạp đạn `1,50 s` (hoặc `NapNhanh 0,55 s`) để áp sát và dùng `PhaThe (E)` ngắt nạp đạn; khi ở gần, Cơ Xạ **không có Guard/Parry**.
  - Dùng `ThoatThan` hoặc `Shift` thoát bẫy dây / vùng hỏa lực; dùng `X` giải `Mìn Xung Điện`.
- **Cơ Xạ khắc chế Kiếm Vũ bằng:**
  - Bắn ép từ xa (đạn **không thể parry**, buộc Kiếm Vũ né hoặc mất Posture khi giơ kiếm đỡ; `XuyenGiap` xuyên thẳng Guard và Feint được để câu né!).
  - Gài `BayGiamToc` / `BayChoang` / `VungCam` ngay trên đường lao thẳng của `TruyPhong`, dùng `TruotLui` / `NhayBat` tách lại cự ly và `DanNo` ngắt startup các đòn nặng (`PhaGiap`, `HoanhTao`).
- **Mọi công cụ đều có chi phí ô kỹ năng hoặc đánh đổi rõ:** 10 kỹ năng chỉ được lắp 8 (ví dụ Kiếm Vũ lấy `KiemKhi` + `ChanKiem` phải bỏ 2 công cụ khác; Cơ Xạ lấy `NapNhanh` phải tốn 1 ô + 30 Energy + 14s CD; chọn Biến Thức A luôn mất sức mạnh đặc trưng của Biến Thức B).

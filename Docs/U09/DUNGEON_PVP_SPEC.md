# U09-A0 — Đặc Tả Không Gian, Encounter Dungeon 4 Người/Solo & Đấu Trường PvP 1v1

> **Lưu ý trạng thái cân bằng:** Mọi thông số HP, sát thương, thanh thế và phần thưởng dưới đây là **`PROVISIONAL_U09_WORKING_BASELINE`** phục vụ kiểm chứng cơ chế `U09` (theo [Description.md §22](../Description.md)); `0%` chỉ số trang bị làm tăng tốc chạy hoặc rút ngắn hoạt ảnh ([Description.md §3](../Description.md)).

---

## 1. Bản đồ blockout `/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice` (`U09.02`, `U09.03`, `U09.04`)

- **Hệ trục & Xây dựng:** `1 m = 100 cm`, mặt sàn chính `Z = 0` (`PlayerStart` / tâm capsule `Z = 98,15 cm`), xây dựng hoàn toàn bằng Commandlet cô lập `UU09BuildDungeonSliceCommandlet` (`BlockAll` trên tường/trụ để chặn `ECC_Pawn`, `ECC_GameTraceChannel2` và bake `RecastNavMesh`).
- **Tổng kích thước:** Hành lang phân tầng liên hoàn dài `106 m × rộng 36 m` (`X ∈ [-4400, 6200]`, `Y ∈ [-1800, 1800]`), có tường chắn bao quanh và 3 cổng năng lượng (`AU09DungeonGateActor`) đóng/mở theo trạng thái phòng trên Server.

| Chặng / Phòng | Tọa độ thế giới (`cm`) | Thành phần & Luật kích hoạt |
| :--- | :--- | :--- |
| **0. Sảnh Chuẩn Bị (`U09_DUNGEON_START`)** | `X ∈ [-4200, -2800]`, `Y ∈ [-900, 900]` | Phủ `AU06SafeZoneVolume` (`HalfExtents = 700×900×260`). Chứa Checkpoint khởi đầu `U09_DUNGEON_START` tại `(-3600, 0, 98.15)`. Cho phép đổi nghề/build/trang bị ngoài chiến đấu. Khi bất kỳ thành viên nào bước qua vạch kích hoạt `X >= -2700` (hoặc trưởng nhóm bấm Bắt đầu), **Cổng 1 mở, Safe Zone tắt**, bắt đầu tính thời gian Dungeon. |
| **1. Phòng 1 — Nhóm Quái (`Room1_Trash`)** | `X ∈ [-2800, -400]`, `Y ∈ [-1100, 1100]` | Có 2 cột chắn LOS đối xứng ở `(-1600, ±450)`. **Đợt 1:** `2× U08_MELEE` + `1× U08_RANGED`. Khi Đợt 1 gục hết → **Đợt 2:** `1× U08_MELEE` + `1× U08_RANGED` + `1× U08_MOBILE`. Dọn sạch cả 2 đợt → **Cổng 2 mở**. |
| **2. Phòng 2 — Tinh Anh & Checkpoint Giữa** | `X ∈ [-400, 2000]`, `Y ∈ [-1200, 1200]` | `1× U08_ELITE` (tại `(800, 0)`) + `2× U08_RANGED` hộ vệ (tại `(1100, ±550)`). Khi dọn sạch → tự động mở khóa **Checkpoint `U09_DUNGEON_MID`** tại `(1700, 0, 98.15)` (thông báo toàn đội) và **mở Cổng Boss**. |
| **3. Phòng 3 — Sân Boss (`Room3_Boss`)** | `X ∈ [2000, 5800]`, `Y ∈ [-1600, 1600]` | Sân `38 m × 32 m`, 4 trụ che đạn tại `(2900, ±700)` và `(4500, ±700)`. Boss **`U09_BOSS_CORE_WARDEN`** đứng tại `(4200, 0, 98.15)`. Khi thành viên đầu tiên vào `X >= 2200` → **Cổng Boss đóng cứng** (`bBossEncounterActive = true`), **khóa cứu đồng đội** và ngăn kéo Boss ra ngoài. |

---

## 2. Đặc tả Boss 3 Cơ Chế `U09_BOSS_CORE_WARDEN` (`U09.02`)

Boss kế thừa `AU08PvEMonster` thông qua **`AU09DungeonBoss`**, giữ nguyên Zero Rewind (`UU02CollisionWorld`), có **Thanh Thế (`Stagger`)** riêng hiển thị trực tiếp trên HUD cùng ký hiệu chữ phi-màu-sắc, và **100% cơ chế giải được bằng mọi tổ hợp Kiếm Vũ / Cơ Xạ** (không đòi hỏi nghề chưa có).

| Thuộc tính nền (`Group4` `1,00×`) | Giá trị |
| :--- | :--- |
| **MaxHP / Tốc độ / Aggro** | `18.000 HP` / `3,6 m/s` / `40 m` (phủ trọn Phòng Boss) |
| **Thanh Thế (`StaggerMax`)** | `1.000` (tích lũy trong pha gồng `8004` & khi phá Lõi; miễn nhiễm `Grab`, `Launch`, `Stun`, `Knockdown` thường) |
| **Đòn cơ bản (`8001` & `8002`)** | `8001 BOSS_HeavyCleave` (`MeleeCone R=3,2 m, 120°`, `130 dmg`, Block/Parry được, `[QUAT CAN CHIEN]`); `8002 BOSS_ArcaneBolt` (`Projectile 24 m/s`, `100 dmg`, Block được, `[BAN NANG LUONG]`). |

### Ba cơ chế đặc trưng (xoay vòng theo chu kỳ & ngưỡng HP `75%` / `45%`)

1. **Cơ chế 1 — Sóng Xung Kích Khép Vòng (`8003 BOSS_DualRingShockwave`):**
   - *Điều kiện / Chu kỳ:* Mỗi `16 s` (hoặc đầu pha).
   - *Hành vi:* Boss đứng tâm khuấy động `2,2 s`, phát 2 vùng AoE đồng tâm (`R_trong = 0..4,5 m` hoặc `R_ngoai = 8,0..18,0 m`, xen kẽ giữ **Vòng An Toàn** rộng `3,5 m` rõ rệt bằng `UU03TelegraphComponent` + nhãn `[XUYEN DO - VAO VONG AN TOAN]`).
   - *Xử lý:* `240 dmg` thô, `bBlockable = false, bParryable = false`. Cả Kiếm Vũ lẫn Cơ Xạ đều giải quyết bằng di chuyển hoặc né `Shift` vào đúng vòng an toàn.

2. **Cơ chế 2 — Quá Tải Lõi & Cửa Sổ Ngắt Thanh Thế (`8004 BOSS_CoreOverload`):**
   - *Điều kiện / Chu kỳ:* Khi HP Boss lần đầu xuống `<= 75%`, `<= 40%`, và lặp mỗi `24 s`.
   - *Hành vi:* Boss bật **Thanh Thế (`1.000`)** và gồng chiêu `3,5 s` với nhãn `[PHA THE / NGAT CHIEU!]` (`bInterruptibleStartup = true` trong pha thanh thế).
   - *Xử lý:*
     - Đòn có thuộc tính **`bInterrupt = true`** (`KV_PhaThe`, `CX_BayChoang`, ...) trúng trực tiếp gây **`350` sát thương Thanh Thế**; mọi đòn đánh thường & kỹ năng khác của cả Kiếm Vũ lẫn Cơ Xạ gây sát thương Thanh Thế bằng **`1,0×` sát thương thực**.
     - **Phá vỡ kịp (`Stagger == 0`):** Ngắt ngay chiêu Boss, Boss vào trạng thái **Suy Yếu `5,0 s`** (nhận **`+25%` sát thương**).
     - **Không phá kịp:** Boss nổ AoE toàn phòng `220 dmg` thô (`bBlockable = true`, không kết liễu người còn đầy máu hoặc biết né/khiên).

3. **Cơ chế 3 — Khóa Mục Tiêu & Hai Lõi Cộng Hưởng (`8005 BOSS_TargetLockBurst` + `8006`):**
   - *Điều kiện / Chu kỳ:* Khi HP Boss xuống `<= 55%` và lặp mỗi `28 s`.
   - *Hành vi:* Boss khóa tia cảnh báo lên 1 thành viên ngẫu nhiên còn sống (`[BI KHOA MUC TIEU - PHA LOI!]`) đồng thời triệu hồi **`2` actor `AU09DungeonCoreActor` (`U09_BOSS_RESONANCE_CORE`)** ở 2 góc `(3300, ±950, 98.15)`, mỗi lõi `800 HP`, đếm ngược **`10,0 s`**.
   - *Xử lý:*
     - Phá sạch `2` Lõi trước `10,0 s`: Triệt tiêu hoàn toàn đòn nổ, trừ ngay `250` Thanh Thế của Boss và stun Boss `2,0 s`.
     - Hết `10,0 s` còn Lõi: Lõi nổ gây `180 dmg` thô quanh mục tiêu bị khóa (`R = 5 m`, tránh lan cả đội bằng giữ khoảng cách hoặc né kịp).

---

## 3. Cứu đồng đội, Wipe/Reset, Reconnect & Chế độ `StorySolo` (`U09.03`, `U09.04`)

### 3.1. Cứu đồng đội (`Description.md §19`) & Wipe/Reset
- **Gục ngã (`Downed`):** HP về `0` → dừng đòn mới, hủy đạn/vùng/DoT (`MarkDead`), khóa di chuyển/tấn công (`EU01MotorLock::Defeated`), mở tùy chọn chờ cứu.
- **Tương tác cứu `[G]` (`ServerRequestReviveTeammate`):**
  - Hợp lệ khi: người cứu còn sống, đứng cách người gục `<= 2,5 m` (`250 cm`), **`!bBossEncounterActive`**, và không bị khóa hành động.
  - Tiến trình kéo dài **`5,0 s`** (hiển thị thanh tiến trình `[DANG CUU DONG DOI: 2.4 / 5.0s]`): bất kỳ sát thương dương (kể cả khiên hấp thụ) hoặc di chuyển/đánh/né/dùng kỹ năng đều **hủy ngay (`ERR_REVIVE_INTERRUPTED`)**.
  - Hoàn tất `5,0 s`: Người gục hồi sinh tại chỗ với **`30% MaxHP`**, xóa toàn bộ CC/DoT, tăng `LifeGeneration` và có thể chiến đấu lại ngay.
- **Khóa trong giao tranh Boss:** Khi `bBossEncounterActive == true`, mọi lệnh cứu trả về **`ERR_REVIVE_BOSS_LOCKED`** (`[KHONG THE CUU] Không thể cứu đồng đội khi đang giao tranh Boss.`).
- **Wipe & Reset sạch:**
  - Nếu toàn bộ thành viên đang kết nối đều gục ngã → chờ `3,0 s` hiện thông báo `[TOAN DOI GUC NGA - QUAY VE CHECKPOINT]` → dịch chuyển cả đội về Checkpoint cao nhất đã mở (`U09_DUNGEON_START` hoặc `U09_DUNGEON_MID`), hồi `100% HP / Energy / Ammo / Cooldown`, xóa sạch Trap/Zone/DoT, mở lại Cổng Boss, và **reset nguyên vẹn quái phòng hiện tại + Boss** (`100% HP`, `Idle`).
- **Thưởng hoàn thành 1 lần (Idempotent):** Khi `U09_BOSS_CORE_WARDEN` bị hạ → `bBossEncounterActive = false`, mở giao diện Kết quả Dungeon (`UU09DungeonResultWidget`), và gửi giao dịch nguyên tử cho từng thành viên hợp lệ với khóa `dungeon:<instance_id>:clear:char:<character_id>` (`allow_overflow = true`).

### 3.2. Bảng đối chiếu `Group4` vs `StorySolo` (`U09.04`)
| Tham số | `Group4` (Tổ đội 1–4 người) | `StorySolo` (Bản cốt truyện 1 người) |
| :--- | :---: | :---: |
| Số thành viên tối đa | `4` | `1` *(cấm vào nếu Party > 1)* |
| Hệ số HP quái thường / Tinh Anh / Boss | `1,00×` *(Boss `18.000 HP`)* | `0,35×` *(Boss `6.300 HP`)* |
| Hệ số Sát thương quái & Boss | `1,00×` | `0,65×` |
| Ngưỡng Thanh Thế Boss (`8004`) | `1.000` | `400` |
| Quái Phòng 1 (Đợt 1 / Đợt 2) | `3` / `3` | `1` Melee + `1` Ranged / `1` Mobile |
| Quái Phòng 2 | `1` Elite + `2` Ranged | `1` Elite *(scaled `0,35×`)* |
| Lõi Cộng Hưởng Boss (`8006`) | `2` Lõi (`800 HP`/lõi) | `1` Lõi (`300 HP`) |
| Cơ chế khi gục ngã | Đồng đội cứu `5 s` (ngoài Boss) / Wipe | Đếm ngược `5 s` → hồi sinh Checkpoint & reset phòng |
| Thưởng hoàn thành (`1×` idempotent) | `600 XP`, `250 Gold`, `MAT_DUNGEON_CORE_01 ×2` + **`1` món Trang bị Dungeon Hiếm** *(tùy nghề: `WPN_KV_U09_DUNGEON_03` / `WPN_CX_U09_DUNGEON_03` hoặc `EQ_U09_DUNGEON_BODY_01` / `EQ_U09_DUNGEON_CHARM_01`)* | `300 XP`, `120 Gold`, `MAT_DUNGEON_CORE_01 ×1` *(thấp hơn theo `Description.md §13`, không rớt trang bị độc quyền `Group4`)* |

---

## 4. Đấu trường PvP 1v1 Không Xếp Hạng `/Game/AnimeMMORPG/Maps/L_U09_PvPArena` (`U09.05`, `U09.06`, `U09.07`)

### 4.1. Không gian đối xứng (`UU09BuildPvPArenaCommandlet`)
- **Sàn đấu chính:** `40 m × 30 m` (`X ∈ [-2000, 2000]`, `Y ∈ [-1500, 1500]`, `Z = 0`), bao quanh bởi tường cao chống rơi/văng khỏi đấu trường.
- **Hai Khoang Xuất Phát (Prep Bays):**
  - Khoang A (`U09_PVP_SPAWN_A`): `(-1600, 0, 98.15)`, `Yaw = 0°`, chắn bởi Cổng A tại `X = -1250`.
  - Khoang B (`U09_PVP_SPAWN_B`): `(+1600, 0, 98.15)`, `Yaw = 180°`, chắn bởi Cổng B tại `X = +1250`.
- **Vật cản đối xứng:** 4 trụ vuông `1,6 m × 1,6 m × 3,0 m` đặt tại `(±600, ±550)` (`BlockAll` + `ECC_GameTraceChannel2`) tạo góc cắt tầm nhìn cho Cơ Xạ và đổi hướng tiếp cận cho Kiếm Vũ.

### 4.2. Chuẩn hóa PvP & Vòng đời trận đấu
- **Chuẩn hóa bắt buộc (`ERuleSet::PvP`):** `MaxHP = 1000`, `AttackFactor = 1.0`, `Defense = 0.0`, `CritChance = 5%`, `SkillRank = 1.00×`, áp dụng `FPvPOverride` đầy đủ. **0% chỉ số cấp/trang bị/bậc kỹ năng/buff/vật phẩm PvE** được phép tồn tại trong đấu trường.
- **Máy trạng thái:**
  1. `WaitingForPlayers` (tối đa `30 s`): Đợi đủ 2 đấu thủ thuộc `instance_id` kết nối. Nếu hết `30 s` chỉ có 1 người → hủy/đóng (`Canceled_NoShow`, `0 XP`, trả về Hub).
  2. `PrepCountdown` (`20 s`): Cổng đóng, `bInSafeZone = true` (cho phép chọn tạm Biến Thức & 8 ô kỹ năng nghề trên `[K]` theo `U09-Q4`; khóa trang bị/nâng bậc/kho đồ).
  3. `Active` (`300 s` = `5` phút): Thực thi **Thanh tẩy toàn diện (Pre-Match Scrub)** → mở cổng, khóa đổi build.
     - **KO đơn:** 1 đấu thủ gục → `Win_KO` (`80 XP`) vs `Loss_KO` (`30 XP`).
     - **Chết đồng thời (`U09-Q3`):** Cả 2 nhận hit kết liễu cùng timestamp barrier hoặc cùng gục trong 1 barrier → `Draw_SimultaneousKO` (`50 XP` mỗi bên).
     - **Hết giờ `300 s`:** So tỷ lệ `HP_con_lai / 1000`; cao hơn thắng (`Win_TimeoutHP` `80 XP` vs `Loss_TimeoutHP` `30 XP`), bằng nhau → `Draw_Timeout` (`50 XP` mỗi bên).
     - **Bỏ trận (`Forfeit`):** `Win_Forfeit` (`80 XP`) cho người ở lại, `0 XP` cho người bỏ.
     - **Mất kết nối & Reconnect:** Pawn giữ nguyên trên sân **KHÔNG bất tử** và chạy cửa sổ `DisconnectGrace = 45 s`. Reconnect kịp trước khi chết & trước khi hết grace → `Possess` lại nguyên vẹn pawn cũ (`0` hồi máu, `0` tạo pawn thứ 2). Hết `45 s` chưa vào lại → `Win_DisconnectTimeout` (`80 XP` cho đối thủ, `0 XP` cho người rớt).
  4. `Finished` (`10 s` hoặc bấm `Về Khu An Toàn`): Hiện `UU09PvPResultWidget`, gửi `grant_xp` idempotent (`pvp:<instance_id>:result:char:<cid>`), khôi phục toàn bộ trạng thái PvE hợp lệ (`ERuleSet::PvE` + `HydrateFromSnapshot` gốc) và đưa nhân vật về Hub.

---

## 5. Bảng trang bị Dungeon mới (chỉ áp dụng trong `ERuleSet::PvE`, `0%` vào PvP)

| Mã vật phẩm (`item_def_id`) | Tên hiển thị | Ô (`equip_slot`) | Nghề hợp lệ | Phẩm chất | Chỉ số cộng thêm *(CHỈ PvE, 0% tốc chạy/anim)* |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `WPN_KV_U09_DUNGEON_03` | Kiếm Lõi Cơ Giới | `0` (Vũ khí) | Kiếm Vũ (`0`) | Hiếm | `+0,18 Công`, `+80 MaxHP`, `+4% Chí mạng` |
| `WPN_CX_U09_DUNGEON_03` | Súng Lõi Cơ Giới | `0` (Vũ khí) | Cơ Xạ (`1`) | Hiếm | `+0,18 Công`, `+80 MaxHP`, `+4% Chí mạng` |
| `EQ_U09_DUNGEON_BODY_01` | Giáp Lõi Hộ Vệ | `2` (Thân) | Cả hai (`0, 1`) | Hiếm | `+180 MaxHP`, `+16 Thủ` |
| `EQ_U09_DUNGEON_CHARM_01` | Bùa Cộng Hưởng Hầm Ngục | `6/7` (Phụ kiện) | Cả hai (`0, 1`) | Hiếm | `+100 MaxHP`, `+0,10 Công`, `+6% Chí mạng` |
| `MAT_DUNGEON_CORE_01` | Mảnh Lõi Hầm Ngục | `—` (Nguyên liệu) | Cả hai (`0, 1`) | Hiếm | Nguyên liệu chế tạo / tiến trình (`max_stack = 999`) |

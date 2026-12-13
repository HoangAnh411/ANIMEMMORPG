# U08-A0 — Đặc Tả Nội Dung PvE Đầu Tiên (`L_U08_PvESlice`, 4 Quái, 6 Nhiệm Vụ, Đồ & Cấp 1–10)

> **Lưu ý trạng thái cân bằng:** Mọi thông số HP, sát thương, XP, vàng và trang bị dưới đây là **`PROVISIONAL_U08_WORKING_BASELINE`** (dữ liệu làm việc tạm thời thuần data-driven phục vụ vòng chơi thử kín `U08–U10`, chưa phải kết quả cân bằng cuối theo [Description.md §22](../Description.md)).

---

## 1. Bản đồ blockout `/Game/AnimeMMORPG/Maps/L_U08_PvESlice` (`U08.01`)

- **Hệ trục & Đơn vị:** Unreal Engine `1 m = 100 cm`, mặt sàn chính `Z = 0` (chân nhân vật `Z = 0`, tâm capsule `Z = 98,15 cm`), ánh sáng directional + skylight rõ bóng, toàn bộ khối vật cản dùng profile `BlockAll` (chặn `ECC_Pawn` và `ECC_GameTraceChannel2`) và `CanEverAffectNavigation = true` để `RecastNavMesh` bake kín toàn bộ mặt sàn.
- **Kích thước tổng thể:** Sàn liên tục `126 m × 68 m` (`X ∈ [-3200, 9400]`, `Y ∈ [-3400, 3400]`), có tường biên bao quanh chống rơi khỏi bản đồ.

| Khu vực | Tọa độ thế giới (`cm`) | Thành phần blockout & Chức năng |
| :--- | :--- | :--- |
| **Trung Tâm An Toàn (Safe Hub)** | `X ∈ [-3000, 0]`, `Y ∈ [-1400, 1400]` | Phủ kín bởi `AU06SafeZoneVolume` (`HalfExtents = 1500×1400×260`). Bảo đảm `bInSafeZone = true`, cấm quái xâm nhập. |
| **Checkpoint Hub (`U08_HUB_GATE`)** | `(-1800, 0, 98.15)` | `AU08CheckpointActor` mặc định + `PlayerStart` dự phòng. |
| **NPC Huấn Luyện (`AU08QuestNpcActor`)** | `(-1200, -400, 98.15)` | Giao/trả chuỗi 6 nhiệm vụ (`Q_U08_01..Q_U08_06`), mở bảng Nhiệm vụ & Tổ đội tạm bằng `[G]`. |
| **Rương Kho (`AU08StorageActor`)** | `(-1200, 400, 98.15)` | Mở Rương Kho Thành Phố (`bank` 160 ô) & Kho Nhận Thưởng (`reward_overflow`) bằng `[G]`. |
| **Mốc Sân Tập Di Chuyển (`Q_U08_01`)** | `(-600, 0, 0)` (bậc nhảy `40 cm`) & `(-300, 0, 0)` (cổng kiểm tra nước rút) | Khối tập chạy nước rút (`Ctrl`) + nhảy (`Space`, cao `1,2 m`) trước khi ra cổng vùng Hoang Dã. |
| **Cổng Phân Ranh Hub / Hoang Dã** | `X = 0` (tường chắn hai bên `Y < -400` và `Y > 400`, lối mở rộng `8 m`) | Ngăn đạn/tầm nhìn trực tiếp từ Bãi 1 vào giữa Hub; phân tách không gian rõ ràng. |
| **Bãi 1 — Quái Cận Chiến (`Melee`)** | Tâm `(2200, -900, 0)`, bán kính cụm `12 m` | 3 **Vệ Binh Cơ Khí** (`MOB_MELEE_01..03`) tại `(1900,-800)`, `(2400,-1200)`, `(2600,-400)` + 2 cột chắn LOS `1,2×1,2×2,8 m`. |
| **Bãi 2 — Quái Tầm Xa (`Ranged`)** | Tâm `(3800, 1200, 0)`, bán kính cụm `14 m` | 2 **Xạ Thủ Cơ Khí** (`MOB_RANGED_01..02`) tại `(3600,1100)`, `(4300,1400)` + 2 bức tường che đạn `0,6×4,0×2,4 m`. |
| **Bãi 3 — Quái Cơ Động (`Mobile`)** | Tâm `(5400, -1100, 0)`, bán kính cụm `14 m` | 2 **Săn Mồi Cơ Giới** (`MOB_MOBILE_01..02`) tại `(5100,-900)`, `(5800,-1300)` trên khoảng trống thoáng. |
| **Tiền Đồn Checkpoint (`U08_FIELD_OUTPOST`)** | `(4500, 0, 98.15)` | `AU08CheckpointActor` thứ 2 + `AU06SafeZoneVolume` nhỏ (`HalfExtents = 400×400×240`) nằm cách mọi bãi quái `> 16 m` (ngoài tầm aggro). Cho phép lưu điểm hồi sinh mới & chỉnh build giữa vùng. |
| **Sân Tinh Anh (`Elite Arena`)** | Tâm `(7900, 0, 0)`, sân `16 m × 16 m` | 1 **Chỉ Huy Cơ Giới (`MOB_ELITE_01`)** tại `(8100, 0, 98.15)` + 2 trụ cản tầm nhìn ở rìa `(7400, ±550)`. |

---

## 2. Đặc tả 4 loại quái & Luật AI (`U08.01`, `U08.04`)

Tất cả kế thừa `AU03Monster` thông qua `AU08PvEMonster`, giữ nguyên Zero Rewind (`UU02CollisionWorld`), đọc tầm nhìn bằng `EnvironmentLineClear` ở cao độ `+90 cm` từ chân, xoay theo mục tiêu trong `Startup` và **khóa hướng ngay khi vào `Active`**.

| Mã loại (`ArchetypeId`) | Tên hiển thị | HP / Tốc chạy | Aggro / Leash / Respawn | Kỹ năng (`Code`, Timing, Sát thương, Phòng thủ & Telegraph) | Phần thưởng hạ (mỗi người đủ điều kiện) |
| :--- | :--- | :---: | :---: | :--- | :--- |
| **`U08_MELEE`** | Vệ Binh Cơ Khí *(Cận chiến)* | `600 HP` / `3,0 m/s` | `10 m` / `15 m` / `20 s` | **`7001 MOB_MeleeSlash`**: `MeleeBox` `2×1,2×1,8 m`, `100 dmg`, startup `0,60 s`, active `[0,60;0,75)`, tổng `1,50 s`. `Block=Có`, `Parry=Có`, `Interrupt=Có`. Telegraph hộp kiếm + chữ `[CHEM]`. | `60 XP`, Drop: `12 Gold` + `MAT_SCRAP_IRON_01 x1` (+ `QITEM_MELEE_CORE_01 x1` nếu đang làm `Q_U08_02`) |
| **`U08_RANGED`** | Xạ Thủ Cơ Khí *(Tầm xa)* | `450 HP` / `2,8 m/s` | `14 m` / `18 m` / `22 s` | **`7002 MOB_RangedShot`**: `Projectile` `22 m/s`, tầm `16 m`, `80 dmg`, startup `0,70 s`, active `[0,70;0,80)`, tổng `1,80 s`. `Block=Có`, `Parry=KHÔNG`, `Interrupt=Có`. Giữ cự ly `8–12 m`. Telegraph tia ngắm `LineWarningSegments` + chữ `[BAN DAN]`. | `75 XP`, Drop: `15 Gold` + `MAT_SCRAP_IRON_01 x2` (tỉ lệ rơi thêm `EQ_HEAD_01` / `EQ_BOOTS_01`) |
| **`U08_MOBILE`** | Săn Mồi Cơ Giới *(Cơ động)* | `520 HP` / `4,5 m/s` | `12 m` / `16 m` / `22 s` | **`7003 MOB_MobileDashStrike`** (CD `4 s`, tầm `3–7 m`): `FMotionSpec` lao `5 m` trong `[0,45;0,70)` + `MeleeBox`, `90 dmg`, active `[0,55;0,75)`, tổng `1,50 s`, `Block=Có`, `Parry=Có`, `Interrupt=Có`, telegraph mũi tên dài `[LAO TOI]`. **`7004 MOB_MobileQuickSlash`** (tầm `<= 2,2 m`): `MeleeBox`, `70 dmg`, startup `0,40 s`, active `[0,40;0,52)`, tổng `1,15 s`. | `85 XP`, Drop: `18 Gold` + `MAT_MECH_CORE_01 x1` (tỉ lệ rơi thêm `EQ_HANDS_01`) |
| **`U08_ELITE`** | Chỉ Huy Cơ Giới *(Tinh Anh)* | `2.200 HP` / `3,5 m/s` | `14 m` / `20 m` / `35 s` | **`7005 MOB_EliteConeCleave`**: `MeleeCone` `R=2,8 m`, `120°`, `120 dmg`, startup `0,65 s`, active `[0,65;0,80)`, tổng `1,65 s` (`Block+Parry+Interrupt`). **`7006 MOB_EliteShockwave`** (CD `8 s`): `AoESphere` `R=3,5 m`, `160 dmg`, startup `1,10 s`, active `[1,10;1,30)`, tổng `2,30 s`, **`Block=KHÔNG`, `Parry=KHÔNG` (Xuyên đỡ)**, khung tròn đôi `CircleSegments` + `[XUYEN DO - NE]`. **`7007 MOB_EliteCharge`** (CD `7 s`): `FMotionSpec` `6 m` + `MeleeBox`, `130 dmg` + `Slow 40% / 2,5 s`, startup `0,85 s`, `Interrupt=Có`, `[DOT KICH - CO THE NGAT]`. Miễn nhiễm `Grab`/`Launch`. | `300 XP`, Drop cá nhân: `60 Gold` + `MAT_ELITE_CORE_01 x1` + `EQ_ELITE_RING_01` (nếu chưa có trong túi/trang bị) |

### Quy tắc Leash & Reset sạch (`U08.04`)
1. Mục tiêu rời khỏi bán kính aggro, chết, bước vào `Safe Zone`, hoặc mất đường nhìn LOS liên tục `> 3,0 s`; **hoặc** quái đi quá bán kính `Leash` tính từ `SpawnLocation` → chuyển ngay sang **`EMonsterState::Return`**.
2. Khi vào `Return`: gọi `ApplyLifecycle(ECutoff::Return)` hủy chiêu đang gồng, **xóa sạch bảng aggro và danh sách đóng góp thưởng**, miễn nhận sát thương & không tái truy đuổi trên đường về.
3. Về tới khoảng cách `<= 0,5 m` (`50 cm`) quanh `SpawnLocation` → hồi `100% HP`, xóa toàn bộ DoT/CC/Debuff/Shield, quay về **`EMonsterState::Idle`**.

---

## 3. Đặc tả chuỗi 6 Nhiệm Vụ (`Q_U08_01..Q_U08_06`) (`U08.02`, `U08.06`)

Chuỗi nối tiếp tuần tự (`prereq_quest_id`), mỗi nhiệm vụ nhận và trả tại **NPC Huấn Luyện** (`[G]`), hoàn thành hợp lệ chỉ nhận thưởng đúng `1` lần (`repeatable: false`, `IdempotencyKey = reward:quest:<id>:char:<cid>`):

1. **`Q_U08_01` — Nhập Môn Tiền Đồn *(Di chuyển & Tương tác)***
   - *Điều kiện nhận:* Không (`prereq: null`).
   - *Mục tiêu:* `sprint_gate: 1/1` (chạy nước rút qua cổng tập), `jump_step: 1/1` (nhảy qua bậc 40 cm), `activate_hub_checkpoint: 1/1` (tương tác `[G]` tại `U08_HUB_GATE`).
   - *Thưởng:* `100 XP` (lên **Cấp 2**, `+1 SP`), `50 Gold`.
2. **`Q_U08_02` — Rèn Lưỡi & Nhắm Bắn *(Đánh thường & Nhặt đồ)***
   - *Điều kiện nhận:* `Q_U08_01` đã `rewarded`.
   - *Mục tiêu:* `kill_melee: 3/3` (hạ 3 Vệ Binh Cơ Khí tại Bãi 1), `collect_melee_core: 2/2` (nhặt 2 `QITEM_MELEE_CORE_01` vào `quest_bag`).
   - *Thưởng:* `250 XP` (lên **Cấp 3**, `+1 SP`), `80 Gold`, `MAT_SCRAP_IRON_01 x5`.
3. **`Q_U08_03` — Đọc Đòn & Phòng Thủ *(Phòng thủ tương thích 2 nghề)***
   - *Điều kiện nhận:* `Q_U08_02` đã `rewarded`.
   - *Mục tiêu:* `defend_attack: 2/2` (Server ghi nhận khi người chơi **Đỡ/Parry** thành công một đòn quái *[Kiếm Vũ]* **HOẶC Né `Shift`** rời khỏi vùng đánh trong lúc quái trong bán kính `6 m` đang ở pha `Startup`/`Active` mà không trúng đòn *[cả Kiếm Vũ & Cơ Xạ]*), `kill_melee: 2/2`.
   - *Thưởng:* `450 XP` (lên **Cấp 4**, `+1 SP`), `100 Gold`, `EQ_BODY_01` *(Giáp Thân Cơ Khí)*.
4. **`Q_U08_04` — Kỹ Năng, Nâng Bậc & Biến Thức *(Chỉnh Build)***
   - *Điều kiện nhận:* `Q_U08_03` đã `rewarded`.
   - *Mục tiêu:* `upgrade_any_skill: 1/1` (nâng ít nhất 1 bậc kỹ năng trên `[K]`), `apply_build_change: 1/1` (áp dụng đổi Biến Thức hoặc đổi ít nhất 1 ô kỹ năng trong Safe Zone), `kill_ranged: 2/2` (hạ 2 Xạ Thủ Tầm Xa), `kill_mobile: 2/2` (hạ 2 Săn Mồi Cơ Giới).
   - *Thưởng:* `700 XP` (lên **Cấp 5**, `+1 SP`), `150 Gold`, Vũ khí bậc 2 đúng nghề hiện tại (`WPN_KV_IRON_02` cho Kiếm Vũ hoặc `WPN_CX_IRON_02` cho Cơ Xạ).
5. **`Q_U08_05` — Hành Trang & Điểm Hồi Sinh *(Trang bị & Checkpoint)***
   - *Điều kiện nhận:* `Q_U08_04` đã `rewarded`.
   - *Mục tiêu:* `equip_new_gear: 1/1` (mặc ít nhất 1 món trang bị ngoài vũ khí tập luyện ban đầu qua `[I]`), `activate_outpost_checkpoint: 1/1` (kích hoạt Checkpoint Tiền Đồn `U08_FIELD_OUTPOST`).
   - *Thưởng:* `1.000 XP` (lên **Cấp 6**, `+1 SP`), `200 Gold`, `EQ_CHARM_01` *(Bùa Chí Mạng)*, `MAT_MECH_CORE_01 x3`.
6. **`Q_U08_06` — Thử Thách Chỉ Huy Cơ Giới *(Tinh Anh & Chia sẻ tổ đội)***
   - *Điều kiện nhận:* `Q_U08_05` đã `rewarded`.
   - *Mục tiêu:* `kill_elite: 1/1` (hạ Chỉ Huy Cơ Giới tại Sân Tinh Anh — chơi đơn hoàn thành được; khi lập Nhóm tạm ≤ 4 người, mọi thành viên cùng nhận `Q_U08_06`, cùng instance, còn sống và đứng **`<= 30 m`** tại thời điểm Tinh Anh chết đều được chia sẻ tiến độ `1/1`).
   - *Thưởng:* `1.400 XP` (lên **Cấp 7**, `+1 SP`), `350 Gold`, `EQ_ELITE_RING_01` *(Nhẫn Chỉ Huy — Hiếm)*, `MAT_ELITE_CORE_01 x3`.

---

## 4. Bảng Vật Phẩm, Chỉ Số Trang Bị PvE & Đường Cong Cấp 1–10 (`U08.03`, `U08.05`)

### 4.1. Bảng trang bị PvE (chỉ số sống tại UE C++ `U08ItemCatalog`, `0%` vào PvP, `0%` tốc chạy/tốc đánh)
| Mã vật phẩm (`item_def_id`) | Tên hiển thị | Ô (`equip_slot`) | Nghề hợp lệ | Phẩm chất | Chỉ số cộng thêm *(CHỈ PvE)* |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `WPN_KV_TRAIN_01` *(U07)* | Kiếm Tập Luyện | `0` (Vũ khí) | Kiếm Vũ (`0`) | Thường | `+0` *(giữ nguyên nền cấp 1)* |
| `WPN_CX_TRAIN_01` *(U07)* | Súng Tập Luyện | `0` (Vũ khí) | Cơ Xạ (`1`) | Thường | `+0` *(giữ nguyên nền cấp 1)* |
| `WPN_KV_IRON_02` *(mới)* | Kiếm Thép Tiền Đồn | `0` (Vũ khí) | Kiếm Vũ (`0`) | Tốt | `+0,10 Công`, `+40 MaxHP` |
| `WPN_CX_IRON_02` *(mới)* | Súng Cơ Khí Tiền Đồn | `0` (Vũ khí) | Cơ Xạ (`1`) | Tốt | `+0,10 Công`, `+40 MaxHP` |
| `EQ_HEAD_01` *(mới)* | Mũ Giáp Trinh Sát | `1` (Đầu) | Cả hai (`0,1`) | Thường | `+60 MaxHP`, `+5 Thủ` |
| `EQ_BODY_01` *(mới)* | Giáp Thân Cơ Khí | `2` (Thân) | Cả hai (`0,1`) | Tốt | `+100 MaxHP`, `+10 Thủ` |
| `EQ_HANDS_01` *(mới)* | Găng Tay Hộ Vệ | `3` (Tay) | Cả hai (`0,1`) | Thường | `+0,04 Công`, `+3 Thủ` |
| `EQ_BOOTS_01` *(mới)* | Giày Thép Dã Chiến | `5` (Giày) | Cả hai (`0,1`) | Thường | `+50 MaxHP`, `+4 Thủ` *(0% tốc chạy)* |
| `EQ_CHARM_01` *(mới)* | Bùa Cơ Năng | `6/7` (Phụ kiện) | Cả hai (`0,1`) | Tốt | `+50 MaxHP`, `+5% Chí mạng` |
| `EQ_ELITE_RING_01` *(mới)* | Nhẫn Chỉ Huy Cơ Giới | `6/7` (Phụ kiện) | Cả hai (`0,1`) | Hiếm | `+120 MaxHP`, `+0,08 Công`, `+5% Chí mạng` |

### 4.2. Đường cong tiến trình tạm Cấp 1–10 (`ERuleSet::PvE`)
| Cấp | XP lên cấp kế | SP cộng dồn | MaxHP nền *(chưa đồ)* | Hệ số Công nền | Thủ nền |
| :---: | :---: | :---: | :---: | :---: | :---: |
| `1` | `100` | `0` | `1.000` | `1,00` | `0` |
| `2` | `250` | `1` | `1.050` | `1,04` | `2` |
| `3` | `450` | `2` | `1.100` | `1,08` | `4` |
| `4` | `700` | `3` | `1.150` | `1,12` | `6` |
| `5` | `1.000` | `4` | `1.200` | `1,16` | `8` |
| `6` | `1.400` | `5` | `1.250` | `1,20` | `10` |
| `7` | `1.900` | `6` | `1.300` | `1,24` | `12` |
| `8` | `2.500` | `7` | `1.350` | `1,28` | `14` |
| `9` | `3.200` | `8` | `1.400` | `1,32` | `16` |
| `10` *(Cap)* | `—` | `9` | `1.450` | `1,36` | `18` |

# U06-A0 — Hợp Đồng Kiến Trúc & Dữ Liệu (`U06.01`, `U06.06`, `U06.07`, `U06.08`)

- **Trạng thái:** `DRAFT_FOR_USER_REVIEW` (Đợt `U06-A0` — Hợp đồng & Thiết kế dữ liệu; **0 thay đổi C++/Content/Config/Binary**).
- **Nền nguồn:** `origin/main` = `0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` (U00–U05 khép 100%, `146/146` Automation PASS).
- **Nhánh cô lập:** `u06/a0-contracts` tại `Artifacts/U06/U06-A0/Source`.
- **Nguồn luật ưu tiên:** [Description.md](../Description.md) → [ROADMAP.md](../ROADMAP.md) → [U05 DECISIONS.md](../U05/DECISIONS.md) → [U03 CONTRACTS.md](../U03/CONTRACTS.md).

---

## 1. Quyết định kiến trúc đã chốt (Q1–Q6)

1. **Q1 — Kiến trúc combat (Không chuyển GAS):** Mở rộng Data-Driven Authority Ability / Effect / Delivery / Loadout trực tiếp trên nền `U02`/`U03` hiện hành (`FTimelineModel`, `FDefenseState`, `FVitalModel`, `FResolveLedger`, `UU02CollisionWorld`, `UU01CharacterMovement`). Bảo toàn 100% bất biến đã nghiệm thu ở U00–U05:
   - Chính sách **Server-Authoritative Bảo Thủ / Zero Rewind (D1)** trên đồng hồ `SimulationTime` tại `DrainAt`.
   - **Unreal CMC + Authority Combat Timeline (D2)**, `IgnoreRootMotion`, montage chỉ trình bày và không xác nhận hit/damage.
   - Toàn bộ **146/146 bài Automation hồi quy U00–U05** phải tiếp tục PASS ở mọi đợt triển khai code U06.
2. **Q2 — Định danh dữ liệu & Tag:** Thuần C++ (`FName` ổn định + `enum class` / bitmask + `UDataAsset`), **0 thêm plugin/module** vào `AnimeMMORPG.uproject` hoặc `AnimeMMORPG.Build.cs`.
3. **Q3 — Nạp đạn & Ngắm cho Cơ Xạ:** Băng đạn tự động nạp khi bấm bắn lúc đạn `= 0`; cho phép nạp đạn chủ động bằng phím mặc định **`C`** (rebind được trong `Settings v3`, không đụng 8 ô kỹ năng `Q, E, R, F, 1, 2, 3, 4` hay phím menu/hệ thống). Giữ **`RMB`** ở Cơ Xạ là tư thế **Ngắm**; **tuyệt đối không có Guard hay Parry**.
4. **Q4 — Nguồn thông số 20 kỹ năng & 4 Biến Thức:** Đề xuất toàn bộ trong [SKILLS_SPEC.md](SKILLS_SPEC.md) để người dùng phê duyệt trước khi sang `U06-A1` (giữ `Q` Hư Trảm và `E` Phá Thế làm 2/10 kỹ năng gốc của Kiếm Vũ).
5. **Q5 — Không gian Đổi nghề & Luyện đấu 1v1:** Đặt **Khu An Toàn (Safe Zone)** rõ ràng trong `L_CharacterCombatLab` và `L_NetworkLab` cho phép đổi nghề/đổi build khi ngoài chiến đấu `>= 10 s`; bổ sung chế độ **Luyện đấu 1v1 (Sparring)** tách riêng khỏi 4 station PvE của `AU03Encounter` trên `L_NetworkLab` để kiểm chứng đối kháng **Kiếm Vũ vs Cơ Xạ**, đối chiếu **PvE vs PvP**, đo bắn đạn Cơ Xạ ở RTT `0/60/120 ms` (**D1**) và playtest tay người thật (**D6**).
6. **Q6 — Phạm vi trình bày:** Tiếp tục **blockout kỹ thuật** (kiếm vs súng hình khối, bẫy/vùng/đạn hình khối, telegraph depth-tested rõ không chỉ dựa vào màu, montage blockout `IgnoreRootMotion`). Art sản phẩm anime tiếp tục `DEFERRED` sang `U14`.

---

## 2. Hợp đồng Dữ liệu Kỹ năng (`U06.01`)

### 2.1. Định danh ổn định & Bất biến Runtime
- Mỗi kỹ năng có `FSkillId` là cặp `(FName StableName, uint32 NumericId)` cố định trong dữ liệu — **không dùng tên hiển thị làm ID** (`ROADMAP.md §3`).
- `FSkillDefinition` là struct thuần C++ (không phụ thuộc `UObject`/World/Tick) được nạp từ `UU06SkillDataAsset` (hoặc bảng tĩnh nội bộ cho 6 action nền U03 để giữ tương thích 100% với model tests thuần).
- Khi một hành động được authority chấp nhận (`FTimelineModel::Start`), `FActionInstance` **chụp bản sao bất biến theo giá trị** (`const FSkillDefinition Rules`) đã áp đúng `ERuleSet` (`PvE` hoặc `PvP`) tại thời điểm cast. Đổi build, đổi ruleset hoặc chỉnh bảng dữ liệu về sau không bao giờ làm biến dạng action đã khởi chạy.

### 2.2. Lược đồ `FSkillDefinition`
Mỗi định nghĩa kỹ năng phải khai báo đủ các nhóm trường sau:

| Nhóm | Trường chính | Quy tắc bắt buộc |
| :--- | :--- | :--- |
| **Định danh** | `SkillId`, `Version`, `Profession` (`KiemVu` / `CoXa` / `Monster`), `SpecTag` (`Base` / `SpecA` / `SpecB`), `ReplacesSkillId`, `bIsNormalAttack` | `ReplacesSkillId` chỉ có giá trị với kỹ năng Biến Thức; không cho 2 kỹ năng trùng `SkillId`. |
| **Thời lượng & Cửa sổ Active** | `DurationSeconds`, `TArray<FSkillWindow> Windows` | Mỗi `FSkillWindow` có `HitIndex` (bắt đầu `0`), `ActiveStart`, `ActiveEnd` (`0 <= ActiveStart < ActiveEnd <= Duration`), `Delivery`, `RawDamage`, `bBlockable`, `bParryable`, `bInterrupt`, `OnHitEffects[]`. Dùng khoảng nửa mở `[ActiveStart, ActiveEnd)`. Action cũ `Attack1..3/Q/E/Monster` là trường hợp 1 window (`HitIndex = 0`). |
| **Tài nguyên & Hồi chiêu** | `EnergyCost`, `AmmoCost`, `CooldownSeconds`, `MaxCharges` (mặc định `1`), `ChargeRegenSeconds`, `CooldownGroupId` | Mọi chi phí & hồi chiêu trừ/bắt đầu **đúng lúc lệnh được chấp nhận**; lệnh bị từ chối không tiêu gì; bị hủy/ngắt/Feint **không hoàn lại** (`Description.md §4.6`). |
| **Quyền hủy & Điều kiện (`FSkillPolicy`)** | `bCanFeint`, `InterruptiblePhases` (bitmask `Startup/Active/Recovery`), `bCanCancelNormalRecovery`, `bCanCancelByDodgeInStartup`, `bCanCancelByGuardInStartup`, `bSupportsBuffer`, `bAllowAirborne`, `CastMoveSpeedMultiplier` (`0` = đứng yên khóa di chuyển như U03; `> 0` chỉ cho nghề/kỹ năng ghi rõ), `RequiredTag`, `ConsumeTag`, `bCountsAsHostile` | Xem mục 2.5 về bất biến chống vòng hủy vô hạn. |
| **Vùng đánh / Phát đòn (`FDeliverySpec`)** | `Kind` (`MeleeBox`, `MeleeCone`, `AoESphere`, `Projectile`, `Trap`, `Zone`, `SelfUtility`), kích thước theo **mét** ở asset và đổi sang **cm** tại ranh giới (`1 m = 100 cm`) | Đạn, vùng sát thương, bẫy, DoT, đòn bắt và xuyên đỡ có **`bParryable = false` mặc định** (`Description.md §4.5`). |
| **Dịch chuyển (`FMotionSpec`)** | `bHasMotion`, `MotionStart`, `MotionEnd`, `DistanceMeters`, `DirectionMode` (`AimForward`, `AimBackward`, `MoveInputOrBackward`), `bStopOnTargetContact` | Chạy qua `UU01CharacterMovement::PlanAuthorityMotion` (swept capsule CCD), **0 i-frame**, tôn trọng tường/vực/dốc 45°. |
| **Hiệu ứng** | `OnCastSelfEffects[]`, `OnHitTargetEffects[]`, `OnHitSelfEffects[]`, `OnParryTargetCondition` | Chỉ áp `OnHit*` sau khi vượt qua Defense & Target còn sống (trừ khi ghi rõ áp cả khi lethal — mặc định không). |
| **Tách PvE / PvP (`U06.07`)** | `TOptional<FPvPOverride> PvPOverride` (`RawDamage`, `CooldownSeconds`, `CCDurationSeconds`, `EffectMagnitude`, `ShieldCapacity`, `SummaryNote`) | Mọi khác biệt PvE/PvP phải khai báo ở đây; **cấm sửa ngầm bằng hệ số hardcode theo chế độ**. |
| **Trình bày & Tooltip** | `DisplayName`, `ShortSummary`, `MontageKey`, `TelegraphKind`, `IconKey` | Tooltip UI đọc 100% số liệu trực tiếp từ `FSkillDefinition` (+ `PvPOverride`). |

### 2.3. Mở rộng `FHitId` & `FResolveLedger` cho Multi-Hit và Thực thể rời chủ thể
- `FHitId` mở rộng thành:
  ```cpp
  struct FHitId
  {
      FActionId Action;   // { SourceLife, ActionSequence }
      FLifeId Target;     // { TargetPawn, TargetGeneration }
      uint16 HitIndex = 0;
      uint32 EntityId = 0; // 0 cho melee/direct; >0 cho Projectile/Trap/Zone instance
  };
  ```
- Với mọi đòn U02–U03 hiện hành: `HitIndex = 0`, `EntityId = 0` → `HitLess` và `CandidateLess` giữ nguyên thứ tự xác định 100% cho toàn bộ `146` bài hồi quy!
- Với kỹ năng nhiều hit (`KV_LienTram`, `CX_LienXa`, `CX_TapKichChay`): mỗi cửa sổ/viên đạn mang `HitIndex` riêng (`0, 1, 2...`), nên mỗi hit trúng mỗi mục tiêu tối đa **1 lần**, đúng `Description.md §4.3`.
- Với Zone tick định kỳ (`CX_VungCam`): mỗi tick mang `HitIndex = TickNumber` và `EntityId = ZoneInstanceId`.

### 2.4. Tài nguyên (`FResourceModel` + `FAmmoState`)
1. **Energy:** Tối đa `100`, hồi `10/s` sau `1,0 s` không tiêu Energy (`Description.md §4.6`). Áp dụng cho cả Kiếm Vũ và Cơ Xạ.
2. **Posture (Thế đỡ):** Tối đa `100`, mất `25/hit` đỡ thường, về `0` → GuardBreak `0,8 s` rồi hồi đầy; hồi `25/s` sau `2,0 s` ngoài đỡ và không nhận đòn (`Description.md §4.5`). **Chỉ kích hoạt khi `FClassCapabilities::bHasGuard == true` (Kiếm Vũ).**
3. **Cooldown & Charges:** Thay `double Ready[6]` bằng bộ quản lý cooldown theo `SkillId` (mảng cố định tối đa `16` entry active trong model thuần, 0 heap churn). Kỹ năng có `MaxCharges > 1` hồi tuần tự giống `FDodgeState`.
4. **Ammo & Reload (`FAmmoState` — chỉ kích hoạt khi `FClassCapabilities::bUsesAmmo == true`, Cơ Xạ):**
   - Băng đạn tiêu chuẩn: `MaxAmmo = 8`, khởi đầu đầy `8/8`.
   - `ReloadDuration = 1,50 s` (nửa mở `[ReloadStart, ReloadStart + 1,50)`). Tại đúng mốc kết thúc `ReloadStart + 1,50`, đạn hồi đầy `8/8` và thoát trạng thái `bReloading`.
   - **Kích hoạt nạp đạn:**
     - Chủ động bấm phím `Reload` (`C`) khi `!bReloading && CurrentAmmo < MaxAmmo` và không bị khóa hành động/HardCC/Airborne.
     - Tự động khởi chạy nạp đạn khi người chơi nhấn `LMB` (bắn thường) lúc `CurrentAmmo == 0` và đủ điều kiện nạp.
   - **Quy tắc trong khi nạp đạn (`bReloading == true`):**
     - Di chuyển ngang bị giới hạn tối đa **`3,0 m/s`** (`300 cm/s`), không Sprint, không Jump, không bắn/dùng kỹ năng bắn.
     - Có thể chủ động hủy nạp đạn bằng **Né (`Shift`)** hoặc kỹ năng cơ động không tốn đạn nếu được phép — **hủy nạp trước hạn không hồi bất kỳ viên đạn nào**.
     - Bị hủy lập tức (mất toàn bộ tiến độ nạp) bởi: **Interrupt** (hit trực tiếp có `bInterrupt`), **HardCC**, **LostGround**, **Death**, **Reset/SwitchBuild**.
   - **Kỹ năng tiêu đạn không đủ đạn:** Server trả `EAdmission::Resource` (kèm sub-reason `InsufficientAmmo`), không tự tiêu Energy hay kích hoạt CD.

### 2.5. Quyền hủy, Ưu tiên lệnh & Chống vòng hủy vô hạn
- **Chuỗi ưu tiên cùng timestamp nhận tại server (`SubmitBatch`):**
  `GuardRelease / AimRelease` → `Escape (X)` → `Dodge (Shift)` → `Guard / Aim (RMB)` → `Feint` → `SkillSlot (0..7)` → `Reload (C)` → `Attack (LMB)` → `Jump (Space)`.
- **Phân loại Feint tổng quát (bỏ hardcode `ECommand::Q`):**
  - Một lệnh `SkillSlot(S)` được phân loại thành **Feint** khi và chỉ khi nhân vật đang ở pha **Startup** của chính kỹ năng đang nằm tại ô `S` **VÀ** kỹ năng đó có `Policy.bCanFeint == true`.
  - Luật Feint giữ nguyên `Description.md §4.5–4.6`: không hoàn Energy/Ammo/CD, khóa tấn công/đỡ/parry/né/kỹ năng/nạp đạn/nhảy **`0,20 s`** (cho đi thường `5 m/s`, không sprint), tối thiểu **`1,0 s`** giữa 2 lần Feint thành công.
- **Bất biến chống vòng hủy vô hạn (No Infinite Cancel Loop):**
  1. Không có kỹ năng nào được phép hủy startup/active/recovery của một kỹ năng khác.
  2. Chỉ kỹ năng có `bCanCancelNormalRecovery == true` mới hủy được pha **Recovery** của đánh thường (và luôn xóa combo/pending).
  3. Startup kỹ năng chỉ bị hủy tự nguyện bởi **Né (`Shift`)** (nếu `bCanCancelByDodgeInStartup`), **Đỡ (`RMB`)** (nếu nghề có Đỡ và `bCanCancelByGuardInStartup`), hoặc **Feint** (nếu `bCanFeint`, có cooldown `1,0 s` & lock `0,20 s`).
  4. Pha **Active** và **Recovery** của kỹ năng không bao giờ được hủy tự nguyện.

---

## 3. Hợp đồng Hệ thống Hiệu ứng (`FEffectContainer`)

`FEffectContainer` nằm trong tầng model thuần C++ (đồng bộ cùng `FTimelineModel` ở mọi mốc `NextBoundaryThrough` và `DeliverBefore`):

| Loại hiệu ứng (`EEffectKind`) | Cơ chế & Luật bắt buộc |
| :--- | :--- |
| **`Damage` (Tức thời)** | Đi qua `FVitalModel::Apply` (công thức `Raw * Attack * 100/(100+Def) * Crit * Block`, làm tròn nửa lên, Shield hấp thụ trước HP). |
| **`DoT` (Sát thương định kỳ)** | Gồm `SourceLife`, `TickRawDamage`, `IntervalSeconds`, `RemainingTicks`, `NextTickAt`. Mỗi tick chạy tại barrier `NextTickAt`, **không bị đỡ thường chặn** sau khi đã gắn (`Description.md §4.5`), vẫn bị Shield hấp thụ. **Ngừng ngay lập tức** khi `SourceLife` chết (`MarkDead`) hoặc chủ thể nguồn đổi nghề/reset (`Description.md §19`). Cùng `(SourcePawn, SkillId)` gắn lại sẽ làm mới thời hạn/số tick (không cộng dồn vô hạn). |
| **`Heal` (Hồi máu)** | Hồi `Amount > 0` lên mục tiêu còn sống, kẹp trần `MaxHP` (`Description.md §6`). |
| **`Shield` (Khiên)** | Gọi trực tiếp `FVitalModel::AddShield(SourceKey, Capacity, Deadline, Now)`. Cùng nguồn thay dung lượng + thời hạn; khác nguồn cộng dung lượng, tiêu thụ nguồn hết hạn sớm trước; **không miễn CC hay hiệu ứng** (`Description.md §4.7, §6`). |
| **`HardCC`** | Gọi `FDefenseState::ApplyHard(Kind, Duration, Now)`: giữ nguyên quy tắc thay thế nếu dài hơn, tích lũy tối đa `2,0 s` → miễn `2,0 s`, reset tích lũy sau `0,50 s` tự do, `X` giải ngay (`Description.md §4.6`). |
| **`Slow`** | Gọi `FDefenseState::Slows`: giữ mức mạnh nhất, không cộng dồn, chỉ giảm tốc di chuyển chủ động (không đổi tốc độ hay quãng đường né `Shift`, `Description.md §21`). |
| **`StatMod` (Buff/Debuff chỉ số)** | Tác động có giới hạn lên `AttackFactor`, `Defense` (kẹp `>= 0`), `CritChance` (kẹp `[0, 1]`), `MoveSpeedMultiplier` (kẹp `[0.2, 1.4]`). **Cấm sửa tốc độ hoạt ảnh hay bỏ qua startup/recovery** (`Description.md §3`). |
| **`StateTag` (Cờ trạng thái có hạn)** | Ví dụ: `ParryCounterReady` (`1,20 s` — hoặc `1,40 s` với Biến Thức Phản Công), `AimSteady` (khi giữ `RMB` Cơ Xạ `>= 0,25 s`). Hết hạn chính xác tại `Deadline` (khoảng nửa mở `[Start, Deadline)`). |
| **`AmmoAction`** | `RefillFull`, `RefillDelta(N)` — chỉ hợp lệ với nghề `bUsesAmmo == true`. |

### Thứ tự Resolve bất biến khi có Hit (`UU02CollisionWorld::ResolveHit`)
1. Xác nhận hình học & vật cản (`Unobstructed` / `LineTrace` tường).
2. Xác nhận `SourceLife` & `TargetLife` còn sống, `CanDamage(Source, Target)`, và `FResolveLedger::ResolveHit(Candidate)`.
3. Xét phòng thủ tại đúng timestamp hit (`DefendAtBarrier`):
   - **`Parry`:** `0` sát thương, `0` mất Posture, chặn **toàn bộ** `OnHitTargetEffects`, đóng cửa sổ parry ngay, gắn tag `ParryCounterReady` cho defender nếu `bHasParry == true`. Không tự phản đòn hay ngắt đối thủ.
   - **`Block`:** Giảm `70%` sát thương trực tiếp, `-25` Posture (nếu về `0` kích hoạt GuardBreak `0,8 s`), chặn `OnHitTargetEffects` & `Interrupt` của đòn thường/kỹ năng không xuyên đỡ.
   - **`Hit`:** Áp 100% sát thương & hiệu ứng.
4. Tính Damage / Crit (1 roll server) / Shield hấp thụ / trừ HP (`FVitalModel::Apply`).
5. Nếu `HP == 0` → `MarkDead(TargetLife)` đồng bộ ngay, kích hoạt `ECutoff::Death`, và **thu hồi ngay mọi Projectile/Trap/Zone/DoT thuộc `TargetLife`**.
6. Nếu Target còn sống và `Defense == EDefense::Hit`: áp `Interrupt` (nếu có) và toàn bộ `OnHitTargetEffects` (kể cả khi toàn bộ sát thương bị Shield hấp thụ — `Description.md §4.7`).
7. Áp `OnHitSelfEffects` (nếu có và Source còn sống) → Publish snapshot & confirmation.

---

## 4. Hợp đồng Hình học, Thực thể chiến đấu & Dịch chuyển

### 4.1. Tham số hóa `U02CollisionGeometry`
- `MeleeBox`: nhận `HalfExtentsCm` và `CenterFromFeetCm` từ `FDeliverySpec` (giữ overload mặc định `(100,60,90)` và `(100,0,90)` cho hồi quy U02–U03).
- `MeleeCone` (quạt ngang từ chân): `(OriginFeet, LockedYaw, RadiusCm, HalfAngleDeg, HeightCm)` + kiểm tra vật cản từ `OriginFeet + (0,0,90)` đến điểm gần nhất hurtbox.
- `AoESphere` / `Cylinder`: `(CenterWorld, RadiusCm, HalfHeightCm)` + kiểm tra vật cản từ tâm vùng đến hurtbox.

### 4.2. `FCombatEntityWorld` trong `UU02CollisionWorld::DrainAt`
Kế thừa trực tiếp kiến trúc 3-hook đã chứng minh tại `ProjectileFixture-03` ([build-1.patch](file:///D:/Data/AnimeMMORPG/Artifacts/U05/ProjectileFixture-03/build-1.patch#L673-L767)), thiết kế sạch cho sản phẩm:
1. **`NextEntityBoundary(SimulationTime, Through)`:** tìm mốc sớm nhất trong mọi thực thể đang sống: chạm tường (`WallAt`), hết hạn (`ExpireAt`), kích hoạt bẫy (`ArmedAt`), tick kế tiếp của Zone (`NextTickAt`), hoặc chạm đất của lựu đạn parabol (`ImpactAt`).
2. **`CollectEntityContacts(Through, OutCandidates)`:**
   - **Projectile:** Quét đoạn bay `A → B` với mọi hurtbox hợp lệ (`CanDamage`, khác owner, có tính `DodgePositionAt` / `PlanAuthorityMotion` của mục tiêu!) qua `FirstSphereContact` (hoặc `Capsule/Sphere` bán kính `HurtboxRadius + ProjectileRadius`). Hỗ trợ `MaxPierce` (`1` = dừng ở mục tiêu đầu tiên; `>1` = xuyên có giới hạn). Wall block dùng `ECC_GameTraceChannel2` + `Triangles`.
   - **Trap:** Chỉ xét sau `Now >= ArmedAt`. Khi hurtbox địch vào trong `TriggerRadiusCm` (kể cả đi xuyên qua giữa frame), phát sự kiện nổ tại đúng timestamp tiếp xúc sớm nhất → thu thập toàn bộ mục tiêu hợp lệ trong `EffectRadiusCm` (không bị tường che từ tâm bẫy), gắn `bBlockable = false, bParryable = false`, sau đó hủy bẫy.
   - **Zone:** Tại mỗi mốc `TickAt = ArmedAt + k * TickInterval` (`< ExpireAt`), thu thập mọi mục tiêu hợp lệ nằm trong `RadiusCm` (không bị tường che từ tâm vùng), mỗi tick mang `HitIndex = k`, `bParryable = false`.
3. **`AdvanceEntities(Stop)`:** cập nhật transform actor trình bày (chỉ để client hiển thị, không quyết định hit), hủy đồng bộ mọi thực thể đã hết hạn / chạm tường / hết pierce / **`SourceLife` không còn sống** / chủ thể vừa đổi nghề hoặc reset encounter.

### 4.3. Ngắm 3D (`AimPitch`) & `FCombatIntent`
- Mở rộng `FCombatIntent` và RPC `ServerCombat` thêm:
  - `double AimPitch = 0` (độ, kẹp hữu hạn `[-85, +85]` trên server; melee vẫn dùng `AimYaw` ngang, không làm nhân vật bay theo `Description.md §4.2`).
  - `uint8 SkillSlot = 0xFF` (`0..7` cho 8 ô kỹ năng).
- Điểm xuất phát đạn Cơ Xạ trên server: `MuzzleOrigin = Feet + (0,0,135) + AimForward * 45 cm` (chỉ sinh từ hình học authority của capsule, **không lấy từ bone/mesh súng** — nhất quán quy tắc U02/U05). Kiểm tra đoạn `Feet+(0,0,135) → MuzzleOrigin` không xuyên tường trước khi spawn đạn; nếu tường sát mặt thì đạn chạm tường ngay tại điểm cản (không bắn xuyên tường!).

### 4.4. Tổng quát hóa `PlanDodge` → `PlanAuthorityMotion`
- Giữ nguyên hàm `PlanDodge` cho Né (`Shift`, `3,0 m / 0,25 s`, `1200 cm/s`) không đổi một dòng luật.
- Mở rộng sang `PlanAuthorityMotion(Begin, End, Direction, SpeedCmPerSec, Life, Sequence, BatchPawns, bStopOnPawnContact)` để dùng chung cho kỹ năng lướt áp sát (`KV_TruyPhong`, `KV_XungPhong`, `KV_DoanMach`), thoát vị trí (`KV_ThoatThan`), và cơ động Cơ Xạ (`CX_TruotLui`, `CX_NhayBat`).
- Mọi dịch chuyển kỹ năng chạy cùng vòng lặp `CapsuleContact` đồng thời trong `DrainAt`, không xuyên người/tường/vực, mất nền ngoài ý muốn sẽ dừng dịch chuyển và rơi theo trọng lực.

---

## 5. Hợp đồng Nghề, Biến Thức, Đổi nghề sạch & UI (`U06.06–08`)

### 5.1. Ma trận quyền nghề (`FClassCapabilities`)
| Thuộc tính | Kiếm Vũ (`KiemVu`) | Cơ Xạ (`CoXa`) |
| :--- | :---: | :---: |
| `bHasGuard` | `true` | **`false`** |
| `bHasParry` | `true` | **`false`** |
| `bHasAimMode` | `false` | **`true`** |
| `bUsesAmmo` | `false` | **`true`** (`8` viên, nạp `1,50 s`) |
| `BaseMoveSpeed` | `5,0 m/s` (sprint `7,0 m/s`) | `5,0 m/s` (sprint `7,0 m/s`) |
| `RMB` chức năng | Guard + Parry | Ngắm (`FOV 72°`, đi `2,5 m/s`, `AimSteady` sau `0,25 s`) |
| Vũ khí blockout | Kiếm đơn (`SwordRoot`) | Súng cơ khí (`RifleRoot`) |

- **Khẳng định chống gian lận (`U05.08` + `U06.08`):** Nếu client Cơ Xạ gửi trực tiếp RPC `ECommand::Guard` hoặc cố mở cửa sổ parry, server kiểm tra `Capabilities.bHasGuard` → trả `EAdmission::Unsupported` ngay lập tức, không thay đổi trạng thái.

### 5.2. Hợp đồng Đổi nghề / Đổi Biến Thức / Đổi 8 ô kỹ năng sạch
- **Điều kiện server bắt buộc kiểm tra:**
  1. Nhân vật còn sống (`!bDead`), không bị HardCC/Đang tương tác.
  2. Đang đứng trong **Safe Zone** (`bInSafeZone == true`) và không nằm trong trận Sparring/PvP đang diễn ra.
  3. **Ngoài chiến đấu (`OutOfCombat`):** `ServerNow >= LastHostileSeconds + 10.0` (không gây/nhận sát thương hoặc dùng kỹ năng thù địch trong `10 s` gần nhất theo `Description.md §14`).
  4. Cấu hình gửi lên hợp lệ: đúng `Profession`, đúng `SpecIndex` (`0 = Base` hoặc `1 = SpecA` hoặc `2 = SpecB`), đúng `8` ô kỹ năng thuộc danh sách `10` kỹ năng hợp lệ của `(Profession, SpecIndex)` và **không có 2 ô nào trùng `SkillId`**.
- **Hiệu lực khi server chấp nhận (`ApplyBuildSwitchClean`):**
  1. `DrainAt(Now)` hoàn tất toàn bộ sự kiện trước mốc đổi.
  2. Hủy action hiện tại, xóa `Pending`/`PendingDodge`, ngắt Guard/Aim/Reload, xóa `ParryCounterReady` và toàn bộ `FEffectContainer` (buff, debuff, DoT, StatMod, StateTag).
  3. Xóa toàn bộ `Shields` trên `FVitalModel` (không mang khiên của nghề cũ sang nghề mới).
  4. Thu hồi & hủy tức thì toàn bộ `Projectile`, `Trap`, `Zone` trong `FCombatEntityWorld` có `SourcePawn == PawnId` và mọi `DoT` trên các mục tiêu khác có nguồn từ `PawnId`.
  5. Reset `Posture = 100` (nếu sang Kiếm Vũ) hoặc `Ammo = MaxAmmo` (nếu sang Cơ Xạ), reset Energy về `100`, xóa cooldown kỹ năng cũ (trong Safe Zone ngoài chiến đấu; không cho lợi dụng reset CD giữa giao tranh vì bị chặn bởi cổng `10 s` + Safe Zone!).
  6. Tăng `LoadoutRevision` + `LifeGeneration` (nếu đổi nghề) để mọi packet cũ đang bay bị từ chối sạch (`EAdmission::Invalid/Stale`).
  7. Replicate `FU06RepLoadout` → client đổi vũ khí blockout (`SwordRoot` ↔ `RifleRoot`), cập nhật HUD (Posture ↔ Ammo/Reticle) và 8 ô kỹ năng ngay lập tức.

### 5.3. Phím điều khiển & `U01Settings` Schema v3
- Giữ toàn bộ 15 phím của `v2` (`W, S, A, D, Space, LCtrl, V, G, LMB, RMB, LShift, X, Q, E, Tab`) và mở thêm 8 phím mới (tổng `23` binding):
  - 6 ô kỹ năng còn lại: `SkillR (R)`, `SkillF (F)`, `Skill1 (1)`, `Skill2 (2)`, `Skill3 (3)`, `Skill4 (4)`.
  - Nạp đạn chủ động: `Reload (C)`.
  - Màn hình Nghề & Kỹ năng: `SkillScreen (K)`.
- Các phím vẫn giữ cố định/cấm chiếm dụng: `Escape`, `I`, `M`, `Alt`, `Command`, `Tilde`, chuột cuộn, tổ hợp phím.
- **Tương thích ngược bắt buộc:** `DecodePreferences` đọc sạch file `v1` và `v2` (tự điền mặc định cho 8 phím mới mà không ghi đè file gốc khi load), giữ 100% pass cho `U01SettingsTests.cpp`, `U03RuntimeTests.cpp`, `U03PresentationTests.cpp`.

### 5.4. Hợp đồng UI, Tooltip & Telegraph (`U06.06–07`)
- **HUD kỹ thuật:**
  - 8 ô kỹ năng (`Q, E, R, F, 1, 2, 3, 4`) hiển thị: phím thực tế đang bind, tên ngắn, trạng thái sẵn sàng / cooldown đếm ngược / thiếu Energy hoặc Ammo / bị khóa (ví dụ `ParryCounterReady` sáng rõ trên ô Phản Kiếm / Nghịch Trảm).
  - Thanh HP + Shield, Energy (`0–100`), Né (`0–2` + hồi lượt), `X` (`30s`), CC/Buff/Debuff đang có kèm thời gian còn lại.
  - Theo nghề: Kiếm Vũ hiện thanh **Posture (`0–100`)** + trạng thái Guard/Parry; Cơ Xạ hiện **Băng đạn (`X/8`) + thanh tiến độ Nạp đạn + tâm ngắm (thu nhỏ khi giữ `RMB`)**.
- **Màn hình Nghề & Bộ kỹ năng (`K`):**
  - Chuyển đổi Nghề (`Kiếm Vũ` / `Cơ Xạ`), chọn Biến Thức (`Gốc` / `Biến Thức A` / `Biến Thức B` — ghi rõ 2 kỹ năng bị thay và đánh đổi), kéo/chọn 8 từ 10 kỹ năng vào 8 ô, nút `Áp dụng` gửi RPC lên server (nếu vi phạm Safe Zone / 10s giao tranh, hiện rõ lý do từ chối từ server).
  - **Tooltip sinh tự động từ `FSkillDefinition`:** hiển thị đầy đủ Tên, Vai trò, Sát thương thô, Startup/Active/Recovery, Chi phí Energy/Đạn, Hồi chiêu, Tầm/Vùng đánh, Quy tắc đặc biệt (`Feint`, `Interrupt`, `Xuyên đỡ`, `Không thể parry`, `Cần Parry`, `Bẫy/Vùng/DoT`), và mục **`Điều chỉnh PvP`** in rõ ràng nếu `PvPOverride` tồn tại (hoặc ghi `PvE = PvP`).
- **Tín hiệu không chỉ dựa vào màu (`Description.md §15`):**
  - Đòn xuyên đỡ / không parry được có khung nét đôi + ký hiệu `[! XUYÊN ĐỠ !]`.
  - Bẫy cơ khí có vòng tròn mặt đất + dấu chéo/biểu tượng `[BẪY]` phân biệt trạng thái *Đang gài* (nét đứt) vs *Đã kích hoạt* (nét liền).
  - Vùng tác dụng có viền đa giác depth-tested + ký hiệu `[VÙNG]`.
  - Đòn bắn tỉa `CX_XuyenGiap` có đường cảnh báo depth-tested trong startup trước khi nổ súng.

### 5.5. Chế độ Luyện đấu 1v1 (`Sparring`) trên `L_NetworkLab`
- Bổ sung 1 khu vực `Sparring Arena` độc lập (kèm Safe Zone ở rìa đấu trường trước khi sẵn sàng) trên `L_NetworkLab`, kích hoạt qua option riêng (`?U06Sparring=1&Ruleset=PvP` hoặc `Ruleset=PvE`) để **không đụng chạm** 4 station PvE của `AU03Encounter`.
- Cho phép 2 client (`ClientA` Kiếm Vũ vs `ClientB` Cơ Xạ, hoặc cùng nghề) chọn nghề/build ở Safe Zone, vào đấu 1v1, xác nhận `HP / Damage / CC / Projectile / Trap / Parry / Death` đồng thuận 3 vai trò (`Server / ClientA / ClientB`) và reset sạch giữa các ván.

---

## 6. Giới hạn & Ranh giới phạm vi U06
- **Không làm trong U06:** 4 nghề còn lại (`Phá Trận`, `Hộ Ước`, `Ấn Sư`, `Ảnh Quyền` — thuộc `U11`), tài khoản/lưu DB (`U07`), thành phố/vùng PvE/nhiệm vụ (`U08`), ghép trận xếp hạng 1v1/dungeon (`U09`), `Packaged Dedicated Server` (**D5**, trước `U10`), art sản phẩm anime (`U14`).
- **Bảo lưu đo mạng trong U06:**
  - Thực nghiệm bắn đạn Cơ Xạ ở RTT `0/60/120 ms` trong `U06-C` để đánh giá xem **Zero Rewind (D1)** có cần xem xét lại lag-compensation có trần hay không.
  - Playtest bấm phím vật lý tay người thật (`LLKHF_INJECTED = 0`) ở RTT ~`120 ms` trong `U06-D` theo **D6**.

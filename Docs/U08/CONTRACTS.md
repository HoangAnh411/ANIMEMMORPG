# U08-A0 — Hợp Đồng Kiến Trúc, Giao Dịch, AI, Nhiệm Vụ & UI Lỗi (`U08.01`–`U08.07`)

- **Trạng thái:** `READY_FOR_REVIEW` (Đợt `U08-A0` — Hợp đồng, đặc tả nội dung PvE, `catalog_manifest_v2.json` & ma trận kiểm thử; **0 thay đổi C++/Content/Config/Binary**).
- **Nền nguồn:** `origin/main` = `e480c87194fd7ff51cb92601c36736ebc0fed02f` (`U00–U07` khép `100%`, `168/168` Automation PASS, `10/10` Backend Unit Tests PASS).
- **Nhánh cô lập:** `u08/a0-contracts` tại `Artifacts/U08/U08-A0/Source`.
- **Tệp đồng hành:** [DECISIONS.md](DECISIONS.md) · [PVE_CONTENT_SPEC.md](PVE_CONTENT_SPEC.md) · [catalog_manifest_v2.json](catalog_manifest_v2.json) · [TEST-MATRIX.md](TEST-MATRIX.md).

---

## 1. Kiến trúc tổng thể & Bảo toàn ranh giới `U00–U07`

### 1.1. Tách lớp sạch (`Source/AnimeMMORPG/U08/` & `Backend/U07/`)
- **Không thêm plugin mới** trong `AnimeMMORPG.uproject` (`0` plugin mới), giữ nguyên module built-in `"HTTP"` từ U07.
- **Bản đồ `L_U08_PvESlice` cô lập:** Toàn bộ vòng PvE `U08` chạy trên `/Game/AnimeMMORPG/Maps/L_U08_PvESlice` với `AU08PvEGameMode` (kế thừa quy trình U07 `PreLogin` HMAC + `PostLogin` `claim-character` + `Logout` `release-character`). Các map cũ (`L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`) và các chế độ cũ (`AU03Encounter`, `AU06SparringArena`, `?U07SafeHub=1`) không bị sửa hành vi.
- **Kích hoạt opt-in của thành phần PvE:** `UU08PvEWorldSubsystem` chỉ kích hoạt trên `L_U08_PvESlice` (hoặc cờ tường minh `?U08PvE=1`). Khi chạy các bài test hồi quy `U00–U07`, `UU08PvEWorldSubsystem` ở trạng thái không hoạt động (`0` ảnh hưởng hiệu năng hay kết quả test).

### 1.2. Ranh giới tin cậy (bất biến từ U07)
| Vùng | Quyền hạn trong `U08` | Cấm tuyệt đối |
| :--- | :--- | :--- |
| **Client** *(Untrusted)* | Gửi ý định gameplay qua Server RPC (`ServerRequestInteract`, `ServerRequestAcceptQuest`, `ServerRequestTurnInQuest`, `ServerRequestEquipItem`, `ServerRequestMoveItem`, `ServerRequestClaimOverflow`, `ServerRequestUpgradeSkill`, `ServerRequestRespecSkills`, `ServerRequestRespawn`, `ServerSquadAction`). Hiển thị HUD/UI thuần C++ từ dữ liệu server replicate. | Tự cộng XP/tiền/đồ, tự hoàn thành nhiệm vụ, tự mở khóa checkpoint, tự hồi sinh trước 5 giây, gọi `/internal/v1/*` hay lưu tài sản vào `USaveGame`. |
| **UE Dedicated Server** *(Gameplay Authority)* | Chạy AI quái, va chạm & sát thương (`UU02CollisionWorld` Zero Rewind), sinh `AU08LootDropActor`, tính chia sẻ mục tiêu `<= 30 m`, xác thực Safe Zone / ngoài chiến đấu / khoảng cách tương tác, sinh `IdempotencyKey` xác định và gọi `/internal/v1/transactions/commit` bất đồng bộ. | Chặn GameThread bằng HTTP đồng bộ; áp dụng thay đổi tài sản bền trước khi Backend xác nhận `200 OK` (trừ khóa tạm `PendingCommit` chống bấm lặp). |
| **Backend (`Backend/U07/`)** *(Durable Truth)* | Xác thực `lease_epoch`, kiểm tra `catalog_manifest_v2.json`, thực thi giao dịch ACID nguyên tử trong `BEGIN IMMEDIATE`, lưu bền vào SQLite 3.50.4 WAL (`schema_version = 1`), trả biên nhận kèm trạng thái đồng bộ mới nhất (`items`, `quests`, `skill_ranks`, `respawn`). | Chấp nhận thao tác từ `lease_epoch` cũ/hết hạn; nhân đôi thưởng khi replay `IdempotencyKey`; rò rỉ bí mật vào log/response. |

---

## 2. Hợp đồng mở rộng Backend (`Backend/U07` + `catalog_manifest_v2.json`)

### 2.1. Bảo toàn lược đồ SQL (`schema_version = 1`) & Nâng cấp Catalog (`manifest_version = 2`)
- **Database Schema:** Giữ nguyên **`schema_version = 1`** (`Backend/U07/migrations/0001_initial.sql`). Toàn bộ bảng và ràng buộc `CHECK` hiện hành đã hỗ trợ đầy đủ mọi thao tác `U08`:
  - `characters.skill_ranks_json`, `skill_points_unspent`, `level`, `xp`, `respawn_map`, `respawn_anchor_id`, `last_safe_pos_cm_json`.
  - `character_items` (`equipped`, `bag`, `bank`, `quest_bag`, `reward_overflow`).
  - `character_quests` (`active`, `completed`, `rewarded`, `progress_json`).
  - `asset_transactions.tx_type` dùng các giá trị hiện có: `'reward_grant'`, `'item_move'`, `'build_switch'`, `'quest_update'`, `'respawn_update'`, `'composite'`.
  - `asset_ledger_entries.asset_kind` dùng các giá trị hiện có: `'currency'`, `'item'`, `'xp'`, `'level'`, `'skill_points'`, `'build'`, `'quest'`, `'respawn'`.
- **Static Catalog (`Backend/U07/catalog_manifest_v2.json`):**
  - `StaticCatalog` mặc định nạp `catalog_manifest_v2.json` (`manifest_version = 2`), đồng thời giữ tương thích hoàn toàn khi truyền đường dẫn `catalog_manifest_v1.json` qua tham số constructor.
  - Giữ nguyên 100% `29` kỹ năng `U06`, `5` vật phẩm `U07`, `Q_U07_SMOKE_01`, `SAFE_HUB_DEFAULT`, `COMBAT_LAB_SAFE`, `progression.xp_to_next_level`.
  - Bổ sung: `progression.skill_upgrade_rules`, 2 anchor `U08_HUB_GATE` & `U08_FIELD_OUTPOST`, 11 vật phẩm U08, 6 định nghĩa nhiệm vụ `Q_U08_01..Q_U08_06`, và metadata chỉ đọc `monster_archetypes`.

### 2.2. Bốn thao tác giao dịch bổ sung trong `POST /internal/v1/transactions/commit`

Tất cả vẫn tuân thủ tuyệt đối thứ tự `Active Lease & Fencing → Idempotency Check → Atomic Operations → state_version++ → Ledger → COMMIT`:

| Operation (`op`) | Payload | Quy tắc nguyên tử & Kiểm định | Lỗi trả về & Ledger |
| :--- | :--- | :--- | :--- |
| **`upgrade_skill`** | `{ "op": "upgrade_skill", "skill_code": 4001, "delta_rank": 1 }` | Kiểm tra `skill_code` nằm trong tập kỹ năng hợp lệ của `character.profession` (gồm `base_skills` + mọi `spec replacements` của nghề, loại trừ `basic_attack_excluded_from_slots`), `delta_rank >= 1`, `current_rank + delta_rank <= max_rank (3)`, và `skill_points_unspent >= cost` (`delta_rank * point_cost_per_rank`). Trừ `skill_points_unspent`, cập nhật `skill_ranks_json[str(skill_code)] = new_rank`. | Thiếu SP → `422 ERR_INSUFFICIENT_SKILL_POINTS`; quá trần bậc → `422 ERR_SKILL_MAX_RANK`; sai nghề/mã → `400 ERR_VALIDATION`. Ghi ledger `skill_points` + `build`. |
| **`respec_skills`** | `{ "op": "respec_skills" }` | Đặt `skill_ranks_json = "{}"`, hoàn trả nguyên tử `skill_points_unspent = max(0, level - 1)` với chi phí `0` vàng. Nếu đã ở trạng thái chưa cộng điểm, vẫn hợp lệ không lỗi (idempotent-safe). | Ghi ledger `skill_points` (`before`/`after`). |
| **`equip_item`** | `{ "op": "equip_item", "item_instance_id": "...", "target_slot_index"?: 0..7 }` | Tìm vật phẩm trong `bag` hoặc `equipped` của `character_id`. Kiểm tra `category == 'equipment'`, đúng nghề (`char_prof in allowed_professions`), xác định `equip_slot` (phụ kiện cho phép chọn `6` hoặc `7`, tự chọn ô trống nếu không truyền). Nếu `equipped[slot]` đã có món khác và nguồn đang ở `bag[src_slot]`: **hoán đổi nguyên tử** (dùng bước tạm `slot_index = NULL` trong cùng `BEGIN IMMEDIATE` để không vi phạm `idx_character_items_slot_unique`). Tự đặt `bound_to_character = 1` nếu `bind_on_equip == true`. | Không tìm thấy → `404 ERR_ITEM_NOT_FOUND`; sai nghề → `422 ERR_WRONG_PROFESSION`; không phải trang bị / sai ô → `400 ERR_VALIDATION`. Ghi ledger `item` cho cả 1 hoặc 2 món. |
| **`claim_overflow_item`** | `{ "op": "claim_overflow_item", "item_instance_id": "..." }` | Chỉ chấp nhận bản thể đang nằm trong `container = 'reward_overflow'`. Nếu `max_stack > 1`: ưu tiên gộp vào các stack cùng `(item_def_id, bound_to_character, instance_meta_json)` còn chỗ trong `bag`; phần dư (hoặc trang bị `max_stack == 1`) đặt vào ô trống nhỏ nhất `0..79` trong `bag`. Nếu túi đầy không đủ chỗ chứa toàn bộ số lượng → **`ROLLBACK` toàn bộ** và trả `422 ERR_INVENTORY_FULL` (**0 mất vật phẩm trong `reward_overflow`**). | Không tồn tại hoặc không thuộc `reward_overflow` → `404 ERR_ITEM_NOT_FOUND` / `400 ERR_VALIDATION`; đầy túi → `422 ERR_INVENTORY_FULL`. Ghi ledger `item`. |

### 2.3. Mở rộng phản hồi `commit_transaction` (tương thích ngược 100%)
Phản hồi `200 OK` của `POST /internal/v1/transactions/commit` giữ nguyên mọi khóa cũ của `U07` (`tx_id`, `idempotency_key`, `idempotent_replay`, `character_id`, `state_version`, `build_revision`, `level`, `xp`, `skill_points_unspent`, `wallets`, `results`) và bổ sung thêm các trường đồng bộ đầy đủ để Game Server không bao giờ lệch RAM so với SQLite:
- `skill_ranks`: object `{"4001": 2, ...}`
- `respawn_map`, `respawn_anchor_id`, `last_safe_pos_cm`
- `items`: danh sách đầy đủ `character_items` hiện tại của nhân vật (tối đa vài chục đến ~250 bản ghi, JSON nhỏ gọn, chỉ truyền nội bộ localhost `Backend ↔ Dedicated Server`).
- `quests`: danh sách đầy đủ `character_quests` hiện tại của nhân vật.

### 2.4. Quy ước `IdempotencyKey` xác định mới cho `U08`
Mọi giao dịch mới của `U08` tiếp tục dùng khóa xác định từ nguồn sự kiện (dài `8..160` ký tự):
- XP hạ quái: `mob_xp:<mob_spawn_id>:g<death_gen>:char:<cid>`
- Nhặt drop mặt đất: `drop:<mob_spawn_id>:g<death_gen>:char:<cid>`
- Nhận/cập nhật/trả thưởng nhiệm vụ:
  - Nhận: `quest:accept:<quest_id>:char:<cid>`
  - Tiến độ bước: `quest:prog:<quest_id>:s<step_sig>:char:<cid>`
  - Trả thưởng nguyên tử (`update_quest(rewarded)` + `grant_xp` + `grant_currency` + `grant_item(allow_overflow=true)`): `reward:quest:<quest_id>:char:<cid>`
- Nâng bậc / Phân lại kỹ năng: `skill:up:<cid>:v<state_ver>:c<code>:r<target_rank>` / `skill:respec:<cid>:v<state_ver>`
- Trang bị / Di chuyển / Rút Kho Thưởng: `item:equip:<cid>:v<state_ver>:<iid>` / `item:move:<cid>:v<state_ver>:<iid>` / `item:claim_ovf:<cid>:v<state_ver>:<iid>`
- Kích hoạt Checkpoint: `respawn:<cid>:anchor:<anchor_id>:v<state_ver>`

---

## 3. Hợp đồng tích hợp UE C++ (`Source/AnimeMMORPG/U08/`)

### 3.1. Cổng sát thương & AI trong `UU02CollisionWorld` (Zero Rewind `D1`)
- Bổ sung kiểm tra `UU08PvEWorldSubsystem::CanDamage(Src, Tgt)` trong `UU02CollisionWorld::CollectHitCandidates`, `CollectCurrent` (`FCombatEntityWorld`), và `ResolveHit` ngay sau `AU03Encounter` và `AU06SparringArena`:
  - Chỉ can thiệp khi `Src` hoặc `Tgt` là `AU08PvEMonster` hoặc thế giới đang chạy `U08PvE`.
  - Luật bất biến:
    - `Player ↔ Player` = **`false`** (không PvP tự do trong vùng PvE).
    - `Monster ↔ Monster` = **`false`**.
    - `Player ↔ AU08PvEMonster` = **`true`** khi và chỉ khi quái còn sống, **không ở trạng thái `Return` / Resetting**, và người chơi còn sống (người chơi trong Safe Hub không thể bị quái đánh).
- Mở rộng `FTimelineModel::Admit` & `TrackMonsterAtBarrier`:
  - Giữ nguyên `ECommand::Monster` cho `AU03Monster` trong `AU03Encounter`.
  - Cho phép `AU08PvEMonster` đăng ký kỹ năng `FSkillDefinition` (`7001..7007`) vào `Model->Registry()` và kích hoạt qua `ECommand::SkillSlot`, sử dụng chung toàn bộ `FCombatEntityWorld` (Projectile/Wall block), `FMotionSpec` (`PlanAuthorityMotion`/`CommitAuthorityMotion`), `MeleeCone`, `AoESphere`, và `UU03TelegraphComponent`.
- Hook thông báo sự kiện trên `UU02VitalComponent` (server-only):
  - `FOnAuthorityDamageApplied(AActor* Source, AActor* Target, const FDamageResult& Result, double At)`
  - `FOnAuthorityDefeated(AActor* Defeated, AActor* Killer, double At)`
  - Thêm `ConfigureAuthorityStats(int32 NewMaxHP, double NewAttackFactor, double NewDefense, bool bKeepHealthRatio = false)` để áp dụng chỉ số quái U08 và chỉ số PvE (Cấp + Trang bị) của người chơi mà không đụng giá trị mặc định `600`/`1000` của U02–U07.

### 3.2. Thành phần đồng bộ riêng cho chủ nhân vật (`UU08PlayerProgressComponent`)
- Gắn trên `AU01Character` (hoặc `AU01PlayerController`), **chỉ replicate với `COND_OwnerOnly`** (không gửi kho đồ/nhiệm vụ/bậc kỹ năng của người này sang người khác):
  - `FU08RepProgressSummary`: `Level`, `XP`, `XpToNextLevel`, `SkillPointsUnspent`, `Gold`, `StateVersion`, `RespawnAnchorId`, `RespawnDisplayName`, `bInPvEMode`.
  - `TArray<FU08RepSkillRank>` (`SkillCode`, `Rank`).
  - `TArray<FU07ItemInstance>` (phân nhóm `equipped`, `bag`, `bank`, `quest_bag`, `reward_overflow`).
  - `TArray<FU07QuestRecord>` (tiến độ & trạng thái 6 nhiệm vụ).
  - `FU08RepRespawnState`: `bAwaitingRespawn`, `RespawnReadyAtServerSeconds`, `AnchorDisplayName`.
  - `FU08RepSquadState`: `SquadId`, `LeaderCharacterId`, `TArray<FU08RepSquadMember>` (tên, nghề, HP/MaxHP, `bInShareRange30m`, `bAlive`), `PendingInviteFromName`.
  - `ClientShowErrorBanner(FString ErrorCode, FString Message, uint8 Severity)` (`Client, Reliable` RPC): gửi thông báo lỗi/cảnh báo tức thì lên HUD/Widget.
  - **Không bao giờ** đưa `SessionToken`, `LeaseId`, `JoinTicket`, `X-Server-Key` vào bất kỳ `UPROPERTY(Replicated)` hay Client RPC nào.

### 3.3. Quy tắc chỉ số PvE & Tách bạch tuyệt đối PvP (`U08.03`, `U06.07`)
- Hàm thuần C++ `AnimeMMORPG::U08::ComputeEffectivePvEStats(Level, Profession, EquippedItems)`:
  - `MaxHP = 1000 + (Level - 1) * 50 + SumEquipped(BonusMaxHP)`
  - `AttackFactor = 1.0 + (Level - 1) * 0.04 + SumEquipped(BonusAttackFactor)`
  - `Defense = (Level - 1) * 2.0 + SumEquipped(BonusDefense)`
  - `BonusCritChance = SumEquipped(BonusCritChance)` (cộng thêm vào nền `0.05`, kẹp trần `0.75`).
  - Mọi trang bị không hợp `Profession` hiện tại đều bị bỏ qua (`0` cộng chỉ số, hiển thị chữ `[KHONG HOP NGHE]` trên `[I]` theo [Description.md §3](../Description.md)).
  - **Cấm tuyệt đối:** Không có trường nào tăng tốc độ di chuyển hay rút ngắn thời lượng hoạt ảnh trên trang bị.
- Hàm mở rộng `FSkillDefinition::ResolveForCast(ERuleSet RuleSet, bool bTagEnhancement, int32 SkillRank = 1)`:
  - Khi `RuleSet == ERuleSet::PvE` và `SkillRank ∈ [2, 3]`: nhân `RawDamage`, `DoT.Magnitude`, `Shield.Magnitude`, `Heal.Magnitude` với `1.0 + 0.12 * (SkillRank - 1)` (làm tròn nửa lên, Rank 1 = `1.00×`, Rank 2 = `1.12×`, Rank 3 = `1.24×`).
  - Khi `RuleSet == ERuleSet::PvP`: **bỏ qua hoàn toàn `SkillRank`** (`1.00×`) và dùng `FPvPOverride` tường minh từ `U06`, đồng thời `UU02VitalComponent` dùng chỉ số chuẩn hóa PvP (`1000 HP, Attack 1.0, Def 0, Crit 5%`).

### 3.4. Bảng mã lỗi chuẩn hiển thị rõ trên UI (`U08.07`)
Mọi lỗi gửi tới Client đều đi qua hàm ánh xạ thống nhất `AnimeMMORPG::U08::FormatUserErrorMessage(Code, Detail)` (có tiền tố chữ phân loại phi-màu-đơn-thuần, không lộ bí mật):

| Nhóm lỗi (`U08.07`) | Mã lỗi (`Code`) | Tiền tố & Thông điệp hiển thị cho người chơi | Hành vi hệ thống |
| :--- | :--- | :--- | :--- |
| **Đầy kho** | `ERR_INVENTORY_FULL` | `[KHO DAY] Kho nhân vật (80/80 ô) đã đầy. Hãy dọn túi hoặc cất đồ vào Rương Kho trước khi nhận.` | Giữ nguyên drop trên đất hoặc giữ nguyên món trong `reward_overflow`; **0 mất đồ**. |
| **Tràn thưởng** *(thông tin)* | `INFO_REWARD_OVERFLOW` | `[KHO THUONG] Túi đồ đầy — vật phẩm thưởng đã chuyển an toàn vào Kho Nhận Thưởng ([I]).` | Không hết hạn, không tự xóa; mở `[I]` → tab Kho Thưởng để rút về túi. |
| **Thiếu điều kiện (Kỹ năng)** | `ERR_INSUFFICIENT_SKILL_POINTS` / `ERR_SKILL_MAX_RANK` | `[THIEU DIEU KIEN] Không đủ điểm kỹ năng (cần 1 SP) / Kỹ năng đã đạt bậc tối đa (3/3).` | Không trừ SP, giữ nguyên trạng thái. |
| **Thiếu điều kiện (Khu vực / Chiến đấu)** | `ERR_NOT_IN_SAFE_ZONE` / `ERR_IN_COMBAT` | `[THIEU DIEU KIEN] Chỉ thao tác được trong Khu An Toàn và ngoài chiến đấu đủ 10 giây.` | Từ chối đổi nghề, phân lại điểm, mở Rương Kho hoặc đổi trang bị khi đang đánh nhau. |
| **Thiếu điều kiện (Trang bị / Nhiệm vụ)** | `ERR_WRONG_PROFESSION` / `ERR_QUEST_PREREQ` / `ERR_OUT_OF_RANGE` | `[THIEU DIEU KIEN] Trang bị không hợp nghề / Cần hoàn thành nhiệm vụ trước / Đứng quá xa mục tiêu.` | Không ghi giao dịch, hiển thị rõ điều kiện còn thiếu. |
| **Chia sẻ mục tiêu** *(thông tin)* | `INFO_QUEST_SHARE_OUT_OF_RANGE` | `[NGOAI TAM 30m] Mục tiêu bị hạ ngoài phạm vi 30 m nên không được chia sẻ tiến độ.` | Chỉ cộng tiến độ cho thành viên thỏa đúng điều kiện `<= 30 m`. |
| **Mất mạng / Hết phiên / Lỗi Backend** | `ERR_NETWORK` / `ERR_SERVER_DISCONNECTED` / `ERR_LEASE_FENCED` / `ERR_SESSION_EXPIRED` | `[MAT KET NOI] Mất kết nối tới máy chủ / Backend tạm gián đoạn. Tiến trình đã lưu an toàn — bấm Thử lại hoặc Về màn hình Đăng nhập.` | Giữ UI phản hồi (không treo), mở con trỏ chuột và cung cấp nút quay về `L_Boot` đăng nhập lại; **0 lộ secret/token/URL nội bộ**. |

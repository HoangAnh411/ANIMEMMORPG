# U09-A0 — Hợp Đồng Kiến Trúc Tổ Đội, Instance, Dungeon 4 Người/Solo & PvP 1v1 (`U09.01`–`U09.07`)

- **Trạng thái:** `READY_FOR_REVIEW` (Đợt `U09-A0` — Hợp đồng kiến trúc, đặc tả nội dung Dungeon/PvP, `catalog_manifest_v3.json` & ma trận kiểm thử; **`0` thay đổi C++/Content/Config/Binary**).
- **Nền nguồn:** `origin/main` = `d94dfee06b193cc88f3211a79eec1a3d92b5b9d8` (`U00–U08` khép trọn theo `U08-Q6`, `177/177` Automation PASS, `15/15` Backend Unit Tests PASS, `4/4` Map Smoke PASS).
- **Nhánh cô lập:** `u09/a0-contracts` tại `Artifacts/U09/U09-A0/Source`.
- **Tệp đồng hành:** [DECISIONS.md](DECISIONS.md) · [DUNGEON_PVP_SPEC.md](DUNGEON_PVP_SPEC.md) · [catalog_manifest_v3.json](catalog_manifest_v3.json) · [TEST-MATRIX.md](TEST-MATRIX.md).

---

## 1. Kiến trúc tổng thể & Ranh giới tin cậy 3 vùng

### 1.1. Tách lớp sạch (`Source/AnimeMMORPG/U09/` & `Backend/U07/coordination.py`)
- **Không thêm plugin mới** trong `AnimeMMORPG.uproject` (`0` plugin mới), giữ nguyên module UE built-in `"HTTP"` và Python 3.13 stdlib + SQLite `3.50.4` WAL (`schema_version = 1` theo `U09-Q1`).
- **Hai bản đồ blockout cô lập mới:**
  1. `/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice` → `AU09DungeonGameMode` + `UU09DungeonWorldSubsystem`.
  2. `/Game/AnimeMMORPG/Maps/L_U09_PvPArena` → `AU09PvPGameMode` + `UU09PvPMatchSubsystem`.
- **Không làm nhiễm bản đồ & test cũ (`U00–U08`):** `UU09DungeonWorldSubsystem` chỉ kích hoạt khi bản đồ là `L_U09_DungeonSlice` (hoặc `?U09Dungeon=1`), và `UU09PvPMatchSubsystem` chỉ kích hoạt khi bản đồ là `L_U09_PvPArena` (hoặc `?U09PvP=1`). Các bài test `U00–U08`, `AU03Encounter`, `AU06SparringArena` (`L_NetworkLab`), và `UU08PvEWorldSubsystem` (`L_U08_PvESlice`) giữ nguyên 100% hành vi.

### 1.2. Ranh giới tin cậy (bất biến từ U07/U08)
| Vùng | Quyền hạn trong `U09` | Cấm tuyệt đối |
| :--- | :--- | :--- |
| **Client** *(Untrusted)* | Gọi `/api/v1/party/*`, `/api/v1/instances/dungeon/start`, `/api/v1/pvp/queue/*`, `/api/v1/characters/{cid}/active-assignment`, `/api/v1/characters/{cid}/join-ticket`. Gửi ý định gameplay qua Server RPC (`ServerRequestReviveTeammate`, `ServerRequestPvPForfeit`, `ServerRequestReturnToHub`, `ServerRequestPrepBuildSwitch`). | Tự tạo/sửa `instance_id`, tự cộng thưởng Dungeon/PvP, tự hồi sinh khi gục ngã, tự đổi đồ/uống thuốc trong PvP, tự sửa `lease_epoch` hoặc gọi `/internal/v1/*`. |
| **UE Dedicated Server** *(Gameplay Authority)* | Xác minh Join Ticket (`inst`/`pty`/`mode`) tại `PreLogin` + `claim-character`, kiểm tra roster thực của instance, chạy AI/Boss 3 cơ chế/Stagger, chạy hồi sinh 5s/30% HP & khóa trong Boss, thực thi 4 lớp cô lập PvE↔PvP, đánh giá thắng/thua/hòa/chết đồng thời/forfeit/reconnect grace, phát sinh `IdempotencyKey` và gọi `/internal/v1/transactions/commit` & `/internal/v1/instances/*` bất đồng bộ. | Chặn GameThread bằng HTTP đồng bộ; ghi đè build PvE bền từ thay đổi `Prep` của Arena (`U09-Q4`); phát thưởng trước khi Boss chết hoặc trước khi Backend trả `200 OK`. |
| **Backend (`Backend/U07/`)** *(Control Plane + Durable Truth)* | `U09CoordinationService` (RAM có `threading.RLock` + TTL reaper) giữ Party `1–4`, Hàng chờ PvP 1v1 FIFO, Instance Registry & định tuyến reconnect. SQLite WAL (`schema_version = 1`) bảo đảm `asset_transactions` ACID chống nhận trùng thưởng Dungeon/PvP và `lease_epoch` fencing. | Chấp nhận trùng `account_id` ghép 1v1 với chính mình; cấp Join Ticket sai instance khi nhân vật đang có phiên hoạt động; rò rỉ bí mật vào log/response. |

---

## 2. Hợp đồng Backend (`Backend/U07/coordination.py`, `server.py`, `repository.py`, `errors.py`)

### 2.1. Public Client API (`/api/v1/*`, yêu cầu `Authorization: Bearer <session_token>`)
Mọi endpoint kiểm tra quyền sở hữu `character_id` thuộc `session.account_id` và nhân vật chưa bị xóa (`deleted_at_utc IS NULL`).

| Method & Path | Payload / Query | Hành vi & Quy tắc kiểm định | Mã lỗi chính |
| :--- | :--- | :--- | :--- |
| `POST /api/v1/party/create` | `{ "character_id": "..." }` | Tạo tổ đội tối đa `4` người, đặt nhân vật làm Leader. Từ chối nếu đã có tổ đội, đang trong hàng chờ PvP hoặc đang trong instance PvP. | `409 ERR_ALREADY_IN_PARTY`, `409 ERR_IN_PVP_QUEUE` |
| `POST /api/v1/party/invite` | `{ "character_id": "...", "target_character_name": "..." }` | Chỉ Leader mời được; tổ đội chưa đủ 4 người; mục tiêu tồn tại và chưa ở tổ đội khác. Giới hạn chống spam: tối đa `5` lời mời gửi đi đang còn hạn / 60s (`TTL = 60 s`). | `403 ERR_NOT_PARTY_LEADER`, `404 ERR_CHAR_NOT_FOUND`, `409 ERR_PARTY_FULL`, `429 ERR_RATE_LIMITED` |
| `POST /api/v1/party/respond` | `{ "character_id": "...", "invite_id": "...", "accept": true\|false }` | Chấp nhận đưa nhân vật vào Party (nếu còn chỗ, chưa thuộc party khác, không đang trong hàng chờ PvP); từ chối xóa invite. | `404 ERR_PARTY_INVITE_NOT_FOUND`, `409 ERR_PARTY_FULL` |
| `POST /api/v1/party/leave` | `{ "character_id": "..." }` | Rời tổ đội. Nếu Leader rời và còn thành viên → tự chuyển quyền Leader cho thành viên gia nhập sớm nhất; nếu không còn ai → tự giải tán. | `404 ERR_NOT_IN_PARTY` |
| `POST /api/v1/party/kick` | `{ "character_id": "...", "target_character_id": "..." }` | Chỉ Leader đuổi được thành viên khác. Từ chối nếu mục tiêu đang giao tranh Boss trong instance (`Active` + Boss lock). | `403 ERR_NOT_PARTY_LEADER`, `404 ERR_NOT_IN_PARTY` |
| `POST /api/v1/party/disband` | `{ "character_id": "..." }` | Chỉ Leader giải tán toàn bộ tổ đội (xóa mọi lời mời đang chờ). | `403 ERR_NOT_PARTY_LEADER`, `404 ERR_NOT_IN_PARTY` |
| `GET /api/v1/party/me` | `?character_id=...` | Trả snapshot tổ đội hiện tại (`party_id`, `leader_character_id`, `members[]`, `pending_invites_received[]`, `active_instance`). | `404 ERR_CHAR_NOT_FOUND` |
| `POST /api/v1/instances/dungeon/start` | `{ "character_id": "...", "mode": "group4" \| "story_solo" }` | `group4`: nếu nhân vật có tổ đội → bắt buộc là Leader & `1..4` thành viên; nếu chưa có tổ đội → tự tạo party solo 1 người hoặc gán `party_id` đơn. `story_solo`: **cấm** nếu đang ở tổ đội `> 1` người (`ERR_SOLO_REQUIRES_NO_PARTY`). Không thành viên nào được đang ở hàng chờ PvP hoặc instance khác chưa đóng. Cấp `instance_id`, chọn Dungeon server đã đăng ký (hoặc fallback cấu hình), gắn `active_assignment` cho các thành viên. | `403 ERR_NOT_PARTY_LEADER`, `409 ERR_SOLO_REQUIRES_NO_PARTY`, `409 ERR_INSTANCE_ALREADY_ACTIVE`, `503 ERR_NO_GAME_SERVER_AVAILABLE` |
| `POST /api/v1/pvp/queue/join` | `{ "character_id": "..." }` | Vào hàng chờ PvP 1v1 không xếp hạng. Từ chối nếu đang trong Party `> 1` người hoặc đang có `active_assignment`. Ngay khi đủ 2 người khác `account_id` trong hàng chờ FIFO → ghép thành `instance_id` (`mode = "pvp_1v1"`, `server_role = "pvp"`). | `409 ERR_ALREADY_IN_PARTY`, `409 ERR_INSTANCE_ALREADY_ACTIVE`, `409 ERR_IN_PVP_QUEUE` |
| `POST /api/v1/pvp/queue/leave` | `{ "character_id": "..." }` | Rời hàng chờ PvP (idempotent nếu đang `idle`). | `404 ERR_CHAR_NOT_FOUND` |
| `GET /api/v1/pvp/queue/status` | `?character_id=...` | Trả `{ status: "idle" \| "queued" \| "matched", queue_position, instance_id, server_address, target_server_id }`. | `404 ERR_CHAR_NOT_FOUND` |
| `GET /api/v1/characters/{cid}/active-assignment` | *(không body)* | Trả phiên đang hoạt động (Dungeon đang mở hoặc PvP đang trong trận / cửa sổ grace reconnect) để UI Client tự hiện nút **Kết nối lại đúng phiên**. | `404 ERR_CHAR_NOT_FOUND` |
| `POST /api/v1/characters/{cid}/join-ticket` *(mở rộng)* | `{ "target_server_id"?: "...", "requested_instance_id"?: "..." }` | Nếu `cid` đang có `active_assignment` chưa kết thúc (không bị khóa bởi lease sống trên server khác, hoặc sau khi lease cũ đã release/hết hạn khi rớt mạng) → Backend **tự động định tuyến** `target_server_id`, `server_address`, `instance_id`, `party_id`, `mode` vào Join Ticket để reconnect vào đúng phiên đang dở. Nếu `requested_instance_id` được truyền và không khớp `active_assignment` → `409 ERR_INSTANCE_MISMATCH`. | `409 ERR_CHARACTER_ALREADY_ACTIVE`, `409 ERR_INSTANCE_MISMATCH` |

### 2.2. Internal Server API (`/internal/v1/*`, yêu cầu `X-Server-Key` + `X-Server-Instance-Id`)
- `POST /internal/v1/servers/register` & `POST /internal/v1/servers/heartbeat`:
  - Payload: `{ "server_address": "127.0.0.1:7778", "role": "hub"|"dungeon"|"pvp", "capacity": 16, "active_instance_ids": [...] }`.
- `GET /internal/v1/instances/{instance_id}`:
  - Dedicated Server tra cứu danh sách thành viên hợp lệ (`member_character_ids`, `mode`, `party_id`, `state`, `created_at_utc`) trước khi cho phép Spawn/Start.
- `POST /internal/v1/instances/{instance_id}/state`:
  - Chuyển pha: `Starting → Active → Completed | Failed | Closed`. Khi chuyển sang `Completed | Failed | Closed`, xóa `active_assignment` khỏi các thành viên để nhân vật tự do quay về Hub hoặc ghép trận mới.
- `POST /internal/v1/instances/{instance_id}/member-event`:
  - Payload: `{ "character_id": "...", "event": "connected" | "disconnected" | "forfeited" | "left", "grace_seconds"?: 45 }`.
  - Khi PvP 1v1 báo `"forfeited"` hoặc Dungeon báo `"left"`, giải phóng `active_assignment` của thành viên đó. Khi báo `"disconnected"`, giữ `active_assignment` suốt thời gian trận còn sống (Dungeon) hoặc trong `grace_seconds` (PvP 1v1).

### 2.3. Admin API (`/admin/v1/*`, localhost + `X-Admin-Key`)
- `GET /admin/v1/instances`: Liệt kê trạng thái các Party, PvP Queue size, Active/Recent Instances (`0` secrets).

### 2.4. Join Ticket `v: 1` tương thích ngược & Khóa chống lặp `IdempotencyKey`
- **Payload Join Ticket (`sign_join_ticket`):** Giữ nguyên toàn bộ trường `U07` (`v: 1, jti, acc, sid, cid, srv, iat, exp`). Chỉ thêm 3 khóa tùy chọn khi có assignment:
  - `"inst"`: `instance_id`
  - `"pty"`: `party_id` (rỗng/bỏ qua nếu solo hoặc PvP)
  - `"mode"`: `"group4" | "story_solo" | "pvp_1v1"`
- **`IdempotencyKey` mới (`8..160` ký tự, dùng `tx_type = "reward_grant"` đã có trong `0001_initial.sql`):**
  - Thưởng hoàn thành Dungeon (cá nhân, 1 lần/instance): `dungeon:<instance_id>:clear:char:<character_id>` (`allow_overflow = true`, gồm `grant_xp`, `grant_currency`, `grant_item`).
  - Thưởng XP hoàn thành PvP 1v1 (1 lần/instance): `pvp:<instance_id>:result:char:<character_id>` (`allow_overflow = true`, gồm `grant_xp` với `80`/`50`/`30`).

---

## 3. Hợp đồng tích hợp UE C++ (`Source/AnimeMMORPG/U09/`)

### 3.1. Mở rộng `UU07BackendSubsystem` & `FU07JoinTicketPayload`
- Bổ sung vào `FU07JoinTicketPayload` và `FU07JoinTicketResponse`: `InstanceId`, `PartyId`, `InstanceMode`, `ServerAddress`.
- Kiểm tra tại `HandleServerPreLogin` & `AU09DungeonGameMode` / `AU09PvPGameMode`:
  - Nếu Dedicated Server đang chạy một `instance_id` xác định hoặc đọc từ `JoinTicket.InstanceId`: xác thực `InstanceId` khớp phiên trên server và `CharacterId` nằm trong roster hợp lệ (`GET /internal/v1/instances/{id}` hoặc bộ đệm đồng bộ) — từ chối người ngoài không thuộc instance.
  - Bổ sung các hàm Client async trên `UU07BackendSubsystem` cho Party (`/api/v1/party/*`), Dungeon start (`/api/v1/instances/dungeon/start`), PvP queue (`/api/v1/pvp/queue/*`), và `CheckActiveAssignment`.

### 3.2. Cổng va chạm & Chết đồng thời trong `UU02CollisionWorld`
- Trong `UU02CollisionWorld::CollectHitCandidates`, `CollectCurrent` (`FCombatEntityWorld`), và `ResolveHit`:
  - Giữ nguyên thứ tự ưu tiên: `AU03Encounter` → `AU06SparringArena` → **`UU09PvPMatchSubsystem`** → **`UU09DungeonWorldSubsystem`** → `UU08PvEWorldSubsystem`.
  - **`UU09DungeonWorldSubsystem::CanDamage(Src, Tgt)`:**
    - `Player ↔ Player` = **`false`**.
    - `Monster/Boss/Core ↔ Monster/Boss/Core` = **`false`**.
    - `Player ↔ AU08PvEMonster / AU09DungeonBoss / AU09DungeonCoreActor` = **`true`** khi và chỉ khi mục tiêu & nguồn còn sống, quái không ở trạng thái `Return`/`Defeated`, và người chơi không ở trạng thái `Downed` hay đứng trong `Safe Zone`.
  - **`UU09PvPMatchSubsystem::CanDamage(Src, Tgt)`:**
    - Chỉ trả **`true`** khi `MatchState == EU09PvPMatchState::Active` và `(Src == FighterA && Tgt == FighterB)` hoặc `(Src == FighterB && Tgt == FighterA)`.
- **Hook `AfterBarrier` & Ngoại lệ Chết đồng thời `U09-Q3`:**
  - `UU02CollisionWorld::DrainAt` gọi `UU09DungeonWorldSubsystem::AfterBarrier(Stop)` và `UU09PvPMatchSubsystem::AfterBarrier(Stop)` tại cuối mỗi barrier `Stop`.
  - **Cơ chế `U09-Q3` chỉ áp dụng trong `L_U09_PvPArena`:** Nếu ở một barrier `Stop`, `FighterA` bị đánh chết bởi `FighterB` tại đúng timestamp `Stop`, **và** trong `Candidates` của đúng barrier `Stop` đó (tức `TimestampSeconds == Stop`) `FighterB` cũng có một hit hợp lệ đang nhắm vào `FighterA` có sát thương đủ giết `FighterB` (sau khi trừ khiên/đỡ) mà chỉ bị `IsAlive(Source)` chặn vì `FighterA` vừa xử lý trước theo `CandidateLess` → `UU09PvPMatchSubsystem` ghi nhận **`Draw_SimultaneousKO`** thay vì xử thắng lệch theo thứ tự GUID (`PawnId`). Hai hit có timestamp khác nhau dù chỉ `1 ms` vẫn phân thắng thua bình thường theo Zero Rewind `D1`.

### 3.3. Bốn lớp cô lập tuyệt đối PvE ↔ PvP (`U09.05`, `U09.07`, `U09-Q4`)
1. **Lớp 1 — Chuẩn hóa chỉ số (`ERuleSet::PvP`):** Khi pawn vào `AU09PvPGameMode`, đặt `Combat->SetRuleSetAuthority(ERuleSet::PvP)`. `FU08PvECatalog::ComputeEffectiveStats` và `SkillRankPvEMultiplier` ép `MaxHP = 1000`, `AttackFactor = 1.0`, `Defense = 0.0`, `BaseCritChance = 0.05`, `SkillRank = 1`, áp dụng `FPvPOverride` đầy đủ trên `29/29` kỹ năng `U06`.
2. **Lớp 2 — Thanh tẩy trước trận (Pre-Match Scrub):** Cả khi vào `PrepCountdown` lẫn đúng khoảnh khắc mở cổng sang `Active`:
   - `UU02CollisionWorld::RevokeAllForBuildSwitch(PawnId, Now)` (xóa 100% bẫy, vùng, đạn, DoT, StatMod, StateTag cũ).
   - `Vital->ClearShieldsForBuildSwitch(Now)` + `Vital->ConfigureAuthorityStats(1000, 1.0, 0.0, 0.05, false)`.
   - `Combat->ResetEncounterCombat(Now)` (hồi đầy Energy `100`, Ammo `8` nếu Cơ Xạ, reset CD/Charges/CC/Posture).
   - `Movement->ResetEncounterMotor()`.
3. **Lớp 3 — Khóa cứng đồ & thao tác PvE ngoài trận (`ERR_FORBIDDEN_IN_PVP`):**
   - Trong [UU08PvEWorldSubsystem](../../Source/AnimeMMORPG/U08/U08PvEWorldSubsystem.cpp) (`HandleUpgradeSkill`, `HandleRespecSkills`, `HandleEquipItem`, `HandleMoveItem`, `HandleClaimOverflowItem`): kiểm tra ngay đầu hàm — nếu `Combat->GetU06Loadout().RuleSet == uint8(ERuleSet::PvP)` **hoặc** `Combat->GetU06Loadout().bInActiveMatch` **hoặc** thế giới đang chạy `UU09PvPMatchSubsystem` → từ chối ngay với mã **`ERR_FORBIDDEN_IN_PVP`**.
   - Khóa dùng mọi vật phẩm tiêu hao/hồi phục từ kho trong đấu trường (`Description.md §13`).
   - Trong pha `Prep` (`20 s`), `ServerRequestPvPPrepBuild` cho phép chọn Biến Thức & 8 ô kỹ năng hợp nghề từ **toàn bộ bộ kỹ năng nghề** mà **KHÔNG** gọi `HandleServerPawnBuildSwitch` lên SQLite (`U09-Q4`). Khi cổng mở sang `Active`, khóa vĩnh viễn đến hết trận.
4. **Lớp 4 — Trả nhân vật về trạng thái PvE hợp lệ khi rời trận (Cổng thoát `U09`):**
   - Trước khi `ClientTravel` về Hub hoặc khi đóng phiên: xóa mọi thực thể/hiệu ứng trận đấu (`RevokeAllForBuildSwitch`, `ClearShieldsForBuildSwitch`, `ResetEncounterCombat`), trả `SetRuleSetAuthority(ERuleSet::PvE)`, gọi `HydrateFromSnapshot(OriginalPersistedSnapshot, true, false)` để khôi phục nguyên vẹn **Cấp, Trang bị PvE, `SkillRanks`, Biến Thức & 8 ô kỹ năng PvE gốc** với `100% HP`.

### 3.4. Bảng mã lỗi mới & Tiền tố UI tiếng Việt (`U09.01–U09.07`)
Mở rộng `Backend/U07/errors.py` và `AnimeMMORPG::U08::FormatUserErrorMessage` (giữ nguyên tiền tố phi-màu-sắc và lọc `100%` bí mật):

| Mã lỗi (`Code`) | HTTP | Tiền tố & Thông điệp hiển thị | Ngữ cảnh |
| :--- | :---: | :--- | :--- |
| `ERR_ALREADY_IN_PARTY` | `409` | `[TO DOI] Nhân vật hiện đã thuộc một tổ đội khác.` | Tạo/nhận lời mời/xếp hàng 1v1 |
| `ERR_NOT_IN_PARTY` | `404` | `[TO DOI] Bạn hiện không thuộc tổ đội nào.` | Rời/kick/giải tán/vào `group4` |
| `ERR_NOT_PARTY_LEADER` | `403` | `[TO DOI] Chỉ trưởng nhóm mới có quyền thực hiện thao tác này.` | Mời/kick/giải tán/khởi động Dungeon |
| `ERR_PARTY_FULL` | `409` | `[TO DOI] Tổ đội đã đủ tối đa 4 thành viên.` | Mời hoặc chấp nhận khi đầy 4/4 |
| `ERR_PARTY_INVITE_NOT_FOUND` | `404` | `[TO DOI] Lời mời tổ đội không tồn tại hoặc đã hết hạn.` | Phản hồi invite hết TTL 60s |
| `ERR_SOLO_REQUIRES_NO_PARTY` | `409` | `[TO DOI] Bản cốt truyện một người yêu cầu rời tổ đội trước khi vào.` | Chọn `story_solo` khi party > 1 |
| `ERR_IN_PVP_QUEUE` | `409` | `[HANG CHO PVP] Không thể thực hiện khi đang ở trong hàng chờ PvP 1v1.` | Lập party khi đang xếp hàng |
| `ERR_INSTANCE_ALREADY_ACTIVE` | `409` | `[PHIEN INSTANCE] Nhân vật đang có một phiên Dungeon hoặc PvP chưa kết thúc.` | Bắt đầu phiên mới khi phiên cũ còn mở |
| `ERR_INSTANCE_MISMATCH` | `409` | `[PHIEN INSTANCE] Join Ticket không khớp phiên Dungeon/PvP đang hoạt động.` | Kết nối sai instance |
| `ERR_NO_GAME_SERVER_AVAILABLE` | `503` | `[PHIEN INSTANCE] Hiện chưa có máy chủ Dungeon/PvP sẵn sàng.` | Hết slot hoặc chưa đăng ký server |
| `ERR_RATE_LIMITED` | `429` | `[TO DOI] Gửi lời mời quá nhanh — vui lòng chờ giây lát.` | Vượt 5 lời mời / 60s |
| `ERR_REVIVE_BOSS_LOCKED` | `422` | `[KHONG THE CUU] Không thể cứu đồng đội khi đang giao tranh Boss.` | Nhấn `[G]` cứu đồng đội trong phòng Boss |
| `ERR_REVIVE_INTERRUPTED` | `422` | `[KHONG THE CUU] Quá trình cứu đồng đội bị ngắt do sát thương hoặc di chuyển.` | Người cứu bị đánh/bấm hành động |
| `ERR_FORBIDDEN_IN_PVP` | `422` | `[CAM TRONG PVP] Không thể dùng trang bị ngoài trận, nâng bậc hay vật phẩm trong đấu trường PvP.` | Đổi đồ/nâng skill trong PvP |

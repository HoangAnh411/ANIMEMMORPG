# Quyết Định Kiến Trúc & Phạm Vi U08 (`U08-Q1..Q5`, kế thừa `D1–D6`, `Q1–Q6`, `U07-Q1..Q5`)

- **Ngày phê duyệt:** `2026-12-13` (`APPROVED_BY_USER` sau Báo cáo Review Kiến trúc Bước 0).
- **Nền nguồn:** `origin/main` = `e480c87194fd7ff51cb92601c36736ebc0fed02f` (U00–U07 khép trọn `100%`; source kiểm chứng binary `bc5a34db7650fc52a5c1f0751188abdd6009227a`; `168/168` Automation PASS; `10/10` Backend Unit Tests PASS; `3/3` Map Smoke PASS).
- **Vai trò tài liệu:** Chuẩn kiến trúc bất biến cho toàn bộ 4 đợt triển khai `U08-A0` → `U08-C` và làm nền nối tiếp sang Dungeon 4 người / PvP 1v1 của `U09`.

---

## 1. Năm quyết định kiến trúc tiền `U08.01` (`U08-Q1..Q5`)

1. **`U08-Q1` — Bản đồ blockout PvE chuyên biệt (`L_U08_PvESlice`):**
   - Tạo bản đồ blockout mới **`/Game/AnimeMMORPG/Maps/L_U08_PvESlice`** bằng Editor Commandlet cô lập (`UU08WorldAuthoringEditor::BuildPvESliceMap()`, cùng mô hình đã kiểm chứng ở `UU03AnimationEditor::BuildC2Lab()`), kèm `RecastNavMesh` bake sẵn, và bổ sung làm bản đồ thứ 4 trong `Config/DefaultGame.ini` (`+MapsToCook`) → nâng cổng Map Smoke đóng gói lên **`4/4 PASS`**.
   - **Bảo toàn nguyên byte** 3 bản đồ hiện hành (`L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`) và không làm tăng số tam giác quét `UU02CollisionWorld::CaptureEnvironment()` trên các bài test hồi quy `U00–U07`.
   - `L_U08_PvESlice` dùng `AU08PvEGameMode` (kế thừa quy trình xác thực 2 pha U07 `PreLogin`/`PostLogin`/`Logout`), giữ nguyên hoàn toàn định tuyến `?U03Regression=1`, `?U06Sparring=1`, `?U07SafeHub=1` trên `AU03EncounterGameMode`.

2. **`U08-Q2` — Phím tương tác `[G]` & Tổ hợp phím UI thuần C++ (bảo toàn 8 ô kỹ năng U06):**
   - Dùng đúng phím **`Interact`** mặc định **`G`** (theo [Description.md §4.2](../Description.md) và `U01Settings.cpp`, cho phép rebind trong Menu Điều khiển) cho mọi tương tác PvE: nói chuyện NPC, nhặt drop mặt đất, kích hoạt Checkpoint, mở Rương Kho thành phố.
   - **Giữ nguyên phím `[F]` là Ô kỹ năng 4 (`SkillF`)** trong bộ 8 ô `Q, E, R, F, 1–4` — tuyệt đối không chiếm dụng `[F]` để bảo toàn `100%` bài kiểm thử `U01SettingsTests` và `U06CoreTests`.
   - Phím mở cửa sổ UI thuần C++ (`0` plugin mới, `0` Blueprint UI bắt buộc): **`[I]`** Kho đồ / Trang bị / Kho Nhận Thưởng / Rương Kho; **`[K]`** Kỹ năng / Biến Thức / Nâng bậc & Phân lại điểm; **`[J]`** Nhật ký nhiệm vụ & Tổ đội tạm (đồng thời mở được qua NPC `[G]`).

3. **`U08-Q3` — Nhóm tạm nhẹ (`U08 Squad`) & Quy tắc chia sẻ mục tiêu đúng điều kiện (`U08.02`, `U08.06`):**
   - Triển khai lớp **Nhóm tạm (`UU08SquadSubsystem`)** tối đa `4` thành viên trên cùng Dedicated Server (mời/chấp nhận/rời nhóm) với ranh giới sạch để nâng cấp thành Party đầy đủ & Instance ở `U09.01`.
   - **Chia sẻ mục tiêu hạ địch ([Description.md §9](../Description.md)):** Chỉ chia sẻ cho thành viên cùng nhóm đang nhận cùng nhiệm vụ ở trạng thái `active`, ở cùng World/Instance, còn sống, ngoài Safe Hub và đứng trong bán kính 3D **`<= 30 m` (`3000 cm`)** tính từ vị trí quái tại thời điểm bị hạ. Thành viên đứng `> 30 m`, đã chết hoặc đứng AFK trong Hub bị từ chối rõ ràng. Người ngoài nhóm chỉ nhận tín dụng/drop khi trực tiếp gây sát thương dương hợp lệ trong lượt giao tranh chưa bị reset.
   - Nhiệm vụ đỉnh điểm **`Q_U08_06`** (hạ Tinh Anh) hoàn thành được cả khi **chơi đơn** (đảm bảo 1 người chơi mới vượt trọn cổng U08 không cần lệnh quản trị) lẫn **tổ đội** (kiểm chứng trực tuyến 2 Client ở `U08-C` cho cả hai chiều `<= 30 m` chia sẻ vs `> 30 m` từ chối).

4. **`U08-Q4` — Quy tắc đầy kho (`U08.05` vs `U08.07`), Giữ `schema_version = 1` & `catalog_manifest_v2.json`:**
   - **Nhặt drop mặt đất (`allow_overflow = false`):** Khi túi 80 ô đã đầy (`80/80`) → giữ nguyên drop trên mặt đất (**0 mất đồ**), Backend trả `422 ERR_INVENTORY_FULL` và Client hiển thị banner lỗi rõ ràng (`U08.07`).
   - **Thưởng nhiệm vụ (`tx_type = 'reward_grant'`, `allow_overflow = true`):** Khi túi 80 ô đã đầy → Backend tự động chuyển phần thưởng sang **`reward_overflow`** (không hết hạn, không tự xóa theo [Description.md §11](../Description.md)), Client hiển thị thông báo rõ và cho phép rút về túi qua `claim_overflow_item` tại `[I]` → tab Kho Nhận Thưởng khi có ô trống (nếu túi vẫn đầy khi bấm rút → báo rõ `ERR_INVENTORY_FULL`).
   - **Lược đồ DB & Catalog:** Giữ nguyên **`schema_version = 1`** trên SQLite 3.50.4 WAL (bảng `characters`, `character_items`, `character_quests`, `asset_transactions`, `asset_ledger_entries` ở `schema_v1.sql` đã chứa đủ cột/ràng buộc → bảo toàn nguyên vẹn `10/10` U07 Backend Unit Tests mà không cần migration phá vỡ). Nâng cấp danh mục tĩnh lên **`catalog_manifest_v2.json` (`manifest_version = 2`)** tương thích ngược 100% với mọi mã kỹ năng, vật phẩm, nhiệm vụ và điểm hồi sinh của `v1`.

5. **`U08-Q5` — Tiến trình Cấp 1–10, Nâng bậc kỹ năng & Tách bạch tuyệt đối PvE/PvP (`U08.03`, `U06.07`):**
   - **Đường cong XP tạm (`PROVISIONAL_U08_WORKING_BASELINE`):** Giữ nguyên mốc cấp `1 → 10` (`100, 250, 450, 700, 1000, 1400, 1900, 2500, 3200`; tổng `11.500 XP`, `+1 SP` mỗi cấp từ Cấp `2` → tối đa `9 SP` ở Cấp `10`, kẹp trần `closed_test_level_cap = 10`).
   - **Nâng bậc kỹ năng:** Mỗi kỹ năng nghề (trừ đòn đánh thường `Attack1..3` / `CX_BanThuong`) khởi đầu ở **Bậc `1`**, nâng tối đa **Bậc `3`** (`1 SP/bậc`, cộng **`+12%`** hiệu lực PvE mỗi bậc trên sát thương/khiên/hồi phục). Với 8 ô kỹ năng cần `16 SP` để tối đa nhưng Cấp 10 chỉ cấp `9 SP`, tạo ra đánh đổi build thực chất ([Description.md §10](../Description.md)). **Phân lại điểm miễn phí (`respec_skills`)** trong Khu An Toàn ngoài chiến đấu (`>= 10 s`).
   - **Tách bạch tuyệt đối PvE vs PvP:** Chỉ số cộng thêm từ Cấp độ (`+50 MaxHP`, `+0,04 AttackFactor`, `+2 Defense` mỗi cấp trên 1), Trang bị hợp nghề (`MaxHP`/`AttackFactor`/`Defense`/`CritChance`, **`0%`** tốc chạy hay rút hoạt ảnh theo [Description.md §3](../Description.md)) và Bậc kỹ năng (`Rank 1..3`) **CHỈ áp dụng khi `RuleSet == ERuleSet::PvE`**. Khi `RuleSet == ERuleSet::PvP`, toàn bộ hệ số trở về chuẩn hóa (`MaxHP=1000`, `Attack=1.0`, `Defense=0`, `Crit=5%`, `Rank=1`), đảm bảo **`0%` rò rỉ sức mạnh PvE sang PvP** ([Description.md §13](../Description.md), chuẩn bị sẵn cho `U09.07`).

6. **`U08-Q6` — Điều chỉnh phạm vi phê duyệt ngày `2026-12-13` (Hoãn phần Nhiệm vụ `U08.02` & Chia sẻ mục tiêu nhiệm vụ `DEFERRED`):**
   - Theo quyết định trực tiếp của người dùng trước khi mở đợt `U08-B`: **hoãn (`DEFERRED`) phần hệ thống Nhiệm vụ (`U08.02` — 6 nhiệm vụ hướng dẫn, NPC nhận/trả nhiệm vụ, UI Nhật ký `[J]` và phần chia sẻ mục tiêu nhiệm vụ trong `U08.06`)** sang giai đoạn sau (trước bản thử kín `U10` hoặc tuyến nội dung `U14.01`), theo đúng kỷ luật ghi nhận minh bạch như `U04-C2 DEFERRED`.
   - **Giữ nguyên toàn bộ phần nền đã kiểm chứng ở `U07` & `U08-A1`** (`character_quests`, `update_quest`, `ERR_QUEST_PREREQ`, `catalog_manifest_v2.json`, `EvaluateQuestShareEligibility`, `15/15` Backend tests, `171/171` Automation) để sẵn sàng kích hoạt lại mà không cần đổi DB hay phá kiến trúc.
   - **Phạm vi thực thi trọn vẹn của `U08-B` & `U08-C`:**
     - `U08.01` & `U08.04`: Bản đồ blockout `L_U08_PvESlice` (Safe Hub, Rương Kho, Checkpoint Hub & Tiền Đồn, 3 bãi quái thường Cận chiến/Tầm xa/Cơ động + Sân Tinh Anh) cùng AI phát hiện → tiếp cận → đánh (telegraph đọc được) → leash/reset sạch.
     - `U08.03`: Đánh quái & Tinh Anh nhận XP/Vàng → lên cấp `1–10` → nâng bậc kỹ năng `1→3` & respec miễn phí (tách bạch tuyệt đối PvE/PvP).
     - `U08.05`: Quái rớt Drop → nhặt `[G]` (`allow_overflow=false`, từ chối rõ & giữ nguyên drop khi túi `80/80` đầy), mặc/tháo trang bị, cất/rút Rương Kho (`bank` 160 ô), và **thưởng hạ Tinh Anh (`tx_type='reward_grant'`, `allow_overflow=true`)** tự đẩy vào **`reward_overflow`** khi túi đầy để kiểm chứng đầy đủ cơ chế Kho Nhận Thưởng tràn & rút đồ `claim_overflow_item`.
     - `U08.06` *(phần Checkpoint & Hồi sinh)*: Kích hoạt Checkpoint (`U08_HUB_GATE`, `U08_FIELD_OUTPOST`), chết → hồi sinh về Checkpoint gần nhất không cần lệnh quản trị, thoát/vào giữ nguyên tiến trình.
     - `U08.07`: UI thuần C++ cho Kho đồ/Trang bị/Rương Kho/Kho Nhận Thưởng `[I]`, Nâng bậc kỹ năng & Respec `[K]`, Hồi sinh và banner lỗi rõ ràng bằng tiếng Việt khi thiếu điều kiện, đầy kho hoặc mất mạng (`0` rò rỉ bí mật).

---

## 2. Các bất biến kế thừa bắt buộc từ `U00–U07`

- **Từ U05 (`D1–D6`):** Giữ nguyên Server-Authoritative Bảo Thủ (**Zero Rewind**, `D1`), `UU01CharacterMovement` + `FTimelineModel` + `UU02CollisionWorld` (`D2`), `UnrealEditor.exe -server` cho U07–U09 (`D5`, `Packaged Dedicated Server` tách riêng trước U10), tuyệt đối không chặn GameThread Dedicated Server bằng HTTP đồng bộ.
- **Từ U06 (`Q1–Q6`):** Không GAS (`Q1`), `0` plugin mới (`Q2`), Cơ Xạ khóa cứng `bHasGuard = false, bHasParry = false` (`Q3`), bảo toàn trọn 29 định nghĩa kỹ năng (`Q4`), đổi nghề/build chỉ hợp lệ trong Safe Zone & `OutOfCombat >= 10 s` (`Q5`), trình bày blockout kỹ thuật không dùng màu làm tín hiệu duy nhất (`Q6`, [Description.md §15](../Description.md)).
- **Từ U07 (`U07-Q1..Q5`):** Backend Python 3.13 stdlib + SQLite 3.50.4 WAL (`BEGIN IMMEDIATE`, `synchronous=FULL`), Strict Reject + `lease_epoch` fencing, mọi giao dịch tài sản/tiến trình đi qua Dedicated Server + `IdempotencyKey` xác định, client chỉ giữ `SessionToken` trong RAM và không bao giờ tự ghi tài sản/XP/đồ/nhiệm vụ, `0` rò rỉ bí mật trên toàn bộ log/UI/Package.
- **Kỷ luật kho & Toolchain:** Luôn pin `$env:UE_SDKS_ROOT='D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK'` (MSVC `14.51.36231`), `-NoHotReloadFromIDE`, `NO_PROXY=127.0.0.1,localhost,::1`, `ProxyHandler({})` trong Python, `Start-Process -Wait -PassThru` khi chạy Map Smoke; bảo toàn `168/168` Automation `U00–U07` + `10/10` Backend tests; dừng báo cáo sau từng đợt `U08-A0` → `U08-C`.

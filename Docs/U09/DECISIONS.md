# Quyết Định Kiến Trúc & Phạm Vi U09 (`U09-Q1..Q6`, kế thừa `D1–D6`, `Q1–Q6`, `U07-Q1..Q5`, `U08-Q1..Q6`)

- **Ngày phê duyệt:** `2026-12-14` (`APPROVED_BY_USER` sau Báo cáo Review Kiến trúc Bước 0).
- **Nền nguồn:** `origin/main` = `d94dfee06b193cc88f3211a79eec1a3d92b5b9d8` (`U00–U08` khép trọn theo phạm vi `U08-Q6`; source kiểm chứng binary `653f34eab7f5660e1f70aba0e18dad97b4c18dc0`; `177/177` Automation PASS; `15/15` Backend Unit Tests PASS; `4/4` Map Smoke PASS; `7/7` Live E2E `U08-C/E2E-8` PASS).
- **Vai trò tài liệu:** Chuẩn kiến trúc bất biến cho toàn bộ 4 đợt triển khai cô lập `U09-A0` → `U09-C` (`U09.01`–`U09.07` và cổng thoát `U09`), đồng thời giữ sạch ranh giới để nối sang `U10` (Bản thử kín & Nhịp dừng Art 1 `U10.A`).

---

## 1. Sáu quyết định kiến trúc tiền `U09.01` (`U09-Q1..Q6`)

1. **`U09-Q1` — Tách rành mạch Control Plane (RAM Backend) & Durable Assets (SQLite WAL `schema_version = 1`):**
   - Giữ nguyên **`schema_version = 1`** trên SQLite 3.50.4 WAL ([0001_initial.sql](../../Backend/U07/migrations/0001_initial.sql)), không cần migration phá vỡ hay thay đổi 13 bảng hiện hành.
   - Bổ sung lớp điều phối trực tuyến **`U09CoordinationService`** (`Backend/U07/coordination.py`, bảo vệ bằng `threading.RLock` + dọn rác TTL) để quản lý **Tổ đội (Party 1–4 thành viên)**, **Hàng chờ ghép 1v1 PvP**, và **Instance Registry** (kể cả định tuyến reconnect về đúng `instance_id` đang dở).
   - 100% tài sản bền, XP, vàng, vật phẩm và khóa nhận thưởng đúng 1 lần đi qua `asset_transactions` ACID SQLite WAL hiện có (`idempotency_key` xác định).

2. **`U09-Q2` — Bản đồ Đấu trường PvP 1v1 riêng (`L_U09_PvPArena`) & Bản đồ Dungeon (`L_U09_DungeonSlice`):**
   - Dựng 2 bản đồ blockout kỹ thuật độc lập bằng Editor Commandlet cô lập (cùng mô hình [UU08BuildPvESliceCommandlet](../../Source/AnimeMMORPG/U08/U08WorldAuthoringEditor.h)):
     - **`/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice`** (`UU09BuildDungeonSliceCommandlet`): Dungeon 3 phòng + Sảnh chuẩn bị (`Group4` và `StorySolo`).
     - **`/Game/AnimeMMORPG/Maps/L_U09_PvPArena`** (`UU09BuildPvPArenaCommandlet`): Đấu trường 1v1 đối xứng có 2 phòng xuất phát kèm cổng chắn và 4 trụ che tầm nhìn.
   - Đăng ký cả 2 bản đồ vào `+MapsToCook` trong `Config/DefaultGame.ini`, nâng cổng Map Smoke đóng gói lên **`6/6 PASS`**.
   - **Bảo toàn nguyên byte** `AU06SparringArena` trên `L_NetworkLab` (`?U06Sparring=1`) cùng toàn bộ 4 map cũ (`L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`, `L_U08_PvESlice`) và `177/177` bài test hồi quy `U00–U08`.

3. **`U09-Q3` — Quy tắc Chết đồng thời (Mutual KO) trong riêng `L_U09_PvPArena` (`U09.06`):**
   - Giữ nguyên thứ tự sắp xếp `CandidateLess` (mã chủ thể tăng dần) và gọi `MarkDead` ngay lập tức của [Description.md §4.5](../Description.md) trong lõi `UU02CollisionWorld` cho mọi chế độ chung (bảo toàn 100% test `U02–U08`).
   - Đánh giá kết thúc trận PvP 1v1 tại điểm chốt **`AfterBarrier`** sau mỗi barrier của `UU02CollisionWorld::DrainAt` và **áp dụng ngoại lệ tường minh chỉ trong `L_U09_PvPArena`**: nếu trong cùng một barrier cả hai đấu thủ đều nhận hit kết liễu ở **đúng cùng một timestamp (`|tA - tB| == 0`)** hoặc cả hai pawn cùng đạt trạng thái chết (`bDead == true`) trong cùng barrier đó → tuyên **Hòa do Chết đồng thời (`Draw_SimultaneousKO`)**.

4. **`U09-Q4` — Đổi build trong pha Chuẩn bị (`Prep`) của PvP 1v1 chỉ áp dụng tạm thời trong trận:**
   - Theo [Description.md §13](../Description.md), đấu trường mở toàn bộ kỹ năng nghề của nhân vật đang chọn để người chơi tùy biến Biến Thức và 8 ô kỹ năng trong pha `Prep` (`20 s`, trước khi cổng mở).
   - Thay đổi build trong pha `Prep` của `L_U09_PvPArena` **chỉ sống trong phiên đấu trường đó** (không ghi đè cấu hình build PvE bền trong SQLite). Khi rời trận (thắng/thua/hòa/thoát), Server tự động khôi phục `ERuleSet::PvE` và `HydrateFromSnapshot` từ dữ liệu PvE gốc trên Backend/SQLite (`0%` rò rỉ ngược từ PvP sang PvE và `0%` rò rỉ PvE sang PvP).

5. **`U09-Q5` — Thưởng XP tượng trưng cho trận PvP 1v1 hoàn thành hợp lệ (`U09.06`, `U09.07`):**
   - Gắn `IdempotencyKey = "pvp:<instance_id>:result:char:<character_id>"` (`tx_type = "reward_grant"`):
     - **Thắng (`Win_KO`, `Win_TimeoutHP`, `Win_Forfeit`, `Win_DisconnectTimeout`):** `80 XP`
     - **Hòa (`Draw_Timeout`, `Draw_SimultaneousKO`):** `50 XP`
     - **Thua hoàn thành trận (`Loss_KO`, `Loss_TimeoutHP`):** `30 XP`
     - **Bỏ trận (`Forfeit`) / Mất kết nối quá hạn grace (`DisconnectTimeout`) / Hủy do không vào (`Canceled_NoShow`):** `0 XP` (không gửi giao dịch XP; không mất đồ/trang bị theo [Description.md §13](../Description.md)).

6. **`U09-Q6` — Tách cân bằng chuẩn 15–20 phút với Cờ tăng tốc E2E non-Shipping & Topology Live 4-Client:**
   - Dữ liệu thông số chuẩn (`1,00×`) của `L_U09_DungeonSlice` được thiết kế cho phiên chơi thực **15–20 phút** và được kiểm thử nguyên gốc trong bộ UE Automation (`AnimeMMORPG.U09.*`).
   - Để kiểm chứng **Cổng thoát `U09`** (*4 client hoàn thành dungeon, thưởng đúng; mọi trận 1v1 kết thúc và trả nhân vật về trạng thái hợp lệ*) trên máy local thật mà không giả lập:
     - Chạy **Live E2E 4-Client thật** gồm `1` Backend Python (`SQLite 3.50.4 WAL`) + `1` Dedicated Server (`UnrealEditor.exe -server -nullrhi`) + **`4` Client thật (`UnrealEditor.exe -game -nullrhi`)** qua mạng TCP/UDP cục bộ (`NO_PROXY=127.0.0.1,localhost,::1`), dùng cờ test non-Shipping **`-U09FastE2EScale=`** để 4 client hoàn thành trọn 3 phòng + 3 cơ chế Boss + cứu đồng đội + khóa cứu Boss + Wipe/Reset + Reconnect trong `~2–4 phút`.
     - Song song chạy **Packaged Win64 + Map Smoke có đồ họa `6/6`** trên binary thực `Package-*\Windows\AnimeMMORPG\Binaries\Win64\AnimeMMORPG.exe` với `Start-Process -Wait -PassThru`.

---

## 2. Các bất biến kế thừa bắt buộc từ `U00–U08` & Lộ trình Art 2 nhịp

- **Lộ trình Art 2 nhịp ([ROADMAP.md](../ROADMAP.md)):** `U09` tiếp tục dùng blockout kỹ thuật & mannequin; **Nhịp dừng Art 1 (`U10.A1–U10.A3`)** bắt đầu ở `U10` và **Nhịp Art 2** ở `U14`.
- **Từ U05 (`D1–D6`):** Giữ Server-Authoritative Bảo Thủ (**Zero Rewind**, `D1`), `UU01CharacterMovement` + `FTimelineModel` + `UU02CollisionWorld` (`D2`), `UnrealEditor.exe -server` cho `U09` (`D5`, `Packaged Dedicated Server` tách riêng trước `U10`), không bao giờ chặn GameThread Dedicated Server bằng HTTP đồng bộ.
- **Từ U06 (`Q1–Q6`):** Không GAS (`Q1`), `0` plugin mới (`Q2`), Cơ Xạ khóa cứng `bHasGuard = false, bHasParry = false` (`Q3`), bảo toàn trọn `29` định nghĩa kỹ năng (`Q4`), `ExtendedControlCount = 8` bất biến, đổi nghề/build hợp lệ chỉ ở Safe Zone & `OutOfCombat >= 10 s` (ngoài ngoại lệ `Prep` tạm của PvP Arena theo `U09-Q4`), tín hiệu đọc đòn/UI không dùng màu làm tín hiệu duy nhất ([Description.md §15](../Description.md)).
- **Từ U07 (`U07-Q1..Q5`):** Backend Python 3.13 stdlib + SQLite 3.50.4 WAL (`BEGIN IMMEDIATE`, `synchronous=FULL`), Strict Reject + `lease_epoch` fencing, client không tự ghi tài sản/XP/tiền/đồ/thưởng, `0` rò rỉ bí mật trên toàn bộ log/UI/Package.
- **Từ U08 (`U08-Q1..Q6`):**
  - Tiếp tục giữ **`U08.02` (6 nhiệm vụ) và chia sẻ mục tiêu nhiệm vụ ở trạng thái `DEFERRED`** (mở lại ở `U10.03` / `U14.01`).
  - Bảo toàn phím `Interact = [G]` và `[F]` là Ô kỹ năng 4 (`SkillF`), UI `[I]`/`[K]` thuần C++ UMG.
  - Bảo toàn toàn bộ `177/177` Automation + `15/15` Backend Unit Tests + `4/4` Smoke nền cũ.
- **Kỷ luật Toolchain & Kho:** Luôn làm việc trên clone cô lập trong `D:\Data\AnimeMMORPG\Artifacts\U09\...` (sparse-checkout, `alternates`, LFS SHA-256), pin `$env:UE_SDKS_ROOT='D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK'` (MSVC `14.51.36231`), `-WaitMutex -NoHotReloadFromIDE` (KHÔNG `-FromMsBuild`), `NO_PROXY=127.0.0.1,localhost,::1`, Python `ProxyHandler({})`, hậu kiểm xóa `Build/` / `__pycache__` & khôi phục `Config/DefaultEngine.ini` (`generated-default-engine.diff`), và **dừng báo cáo trung thực sau mỗi đợt `U09-A0` → `U09-C`**.

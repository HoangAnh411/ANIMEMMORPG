# U09 — Ma Trận Kiểm Thử & Cổng Nghiệm Thu (`U09-A1` → `U09-C`)

Mọi đợt triển khai có chạm mã nguồn Unreal (`U09-A1`, `U09-B`, `U09-C`) đều bắt buộc bảo toàn **`177/177` bài Automation hồi quy `U00–U08`** (`0` fail) và **`15/15` Backend Unit Tests `U07–U08`** (`0` fail, `0` warnings dưới `-W error`) trên clone cô lập từ `origin/main` (toolchain cố định `LocalSDK` MSVC `14.51.36231`, `-WaitMutex -NoHotReloadFromIDE`), lưu đầy đủ raw logs, `hashes.json`, `manifest.json`, giữ nguyên mọi failed/invalid runs và **dừng báo cáo trung thực sau từng đợt**.

---

## 1. Đợt `U09-A1` — Backend Tổ đội / Queue / Instance & Lõi C++ `U09`

### 1.1. Backend Unit Tests (`Backend/U07/tests/test_u09_coordination.py` + `15/15` hồi quy `U07–U08`)
| Mã Test | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `T_U09_B01_CatalogV3ParityAndSchemaV1` | `U09-Q1` | `/api/v1/health` trả `schema_version = 1`, `manifest_version = 3`; bảo toàn 100% `29` kỹ năng U06, `16` vật phẩm U07–U08, `7` nhiệm vụ, `4` anchor cũ; nạp đủ `21` vật phẩm, `8` anchor, `6` archetype, `dungeon_modes`, `pvp_1v1_rewards`. |
| `T_U09_B02_PartyCreateInviteAcceptDecline` | `U09.01` | Tạo tổ đội tối đa `4` người, mời người chơi thứ 2–4 thành công, từ chối mời người thứ 5 (`409 ERR_PARTY_FULL`), kiểm tra rate limit `429 ERR_RATE_LIMITED` và hết hạn lời mời sau TTL `60 s`. |
| `T_U09_B03_PartyLeaveAutoPromoteKickDisband` | `U09.01` | Leader rời tổ đội tự chuyển quyền Leader cho thành viên vào sớm nhất; Leader kick thành viên; không phải Leader gọi kick/disband/invite bị từ chối `403 ERR_NOT_PARTY_LEADER`; giải tán tổ đội xóa sạch lời mời chờ. |
| `T_U09_B04_DungeonStartGroup4AndSoloGuard` | `U09.01`, `U09.04` | `group4` cấp `instance_id` cho party `1..4` thành viên; chặn thành viên không phải Leader (`403`); `story_solo` chặn nếu đang ở party `> 1` người (`409 ERR_SOLO_REQUIRES_NO_PARTY`). |
| `T_U09_B05_PvPQueueFifoAndDistinctAccount` | `U09.05` | Chặn vào hàng chờ khi đang ở party `> 1` hoặc đang có `active_assignment`; ghép cặp FIFO 2 nhân vật từ 2 `account_id` khác nhau thành `pvp_1v1`, cấm ghép 2 nhân vật cùng `account_id`; hỗ trợ rời hàng chờ. |
| `T_U09_B06_JoinTicketReconnectRouting` | `U09.01`, `U09.06` | `GET /api/v1/characters/{cid}/active-assignment` & `POST /join-ticket` tự gắn `inst`, `pty`, `mode`, `server_address` về đúng phiên đang dở khi reconnect; từ chối nếu `requested_instance_id` lệch (`409 ERR_INSTANCE_MISMATCH`). |
| `T_U09_B07_JoinTicketV1BackwardCompatibility` | `U09.01` | Join Ticket không có `inst`/`pty`/`mode` giữ nguyên cấu trúc `U07`; chữ ký HMAC-SHA256 hợp lệ & reject khi giả mạo payload. |
| `T_U09_B08_ServerRegisterInstanceStateAndMemberEvent` | `U09.01`, `U09.06` | `/internal/v1/servers/register`, `GET /internal/v1/instances/{id}`, `state` (`Starting → Active → Completed`) xóa `active_assignment`, `member-event` (`disconnected`/`forfeited`/`left`). |
| `T_U09_B09_DungeonAndPvPIdempotentRewards` | `U09.03`, `U09-Q5` | `dungeon:<id>:clear:char:<cid>` với `allow_overflow = true` (đầy túi vào `reward_overflow`) và `pvp:<id>:result:char:<cid>` (`80/50/30 XP`) phát **đúng 1 lần**, replay trả `idempotent_replay = true`, sửa payload trả `409 ERR_IDEMPOTENCY_CONFLICT`. |
| `T_U09_B10_AdminInstancesZeroSecrets` | `U07.07` | `/admin/v1/instances` chỉ nhận localhost + `X-Admin-Key` và `0` rò rỉ secret/token. |

### 1.2. UE Headless Automation C++ (`Source/AnimeMMORPG/Tests/U09CoreTests.cpp`)
| Mã Test | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `AnimeMMORPG.U09.A1.JoinTicketV3AndCodecParity` | `U09.01` | Round-trip HMAC-SHA256 & JSON cho cả Join Ticket `U07` (không `inst`) lẫn `U09` (có `inst`/`pty`/`mode`), từ chối sai server/hết hạn. |
| `AnimeMMORPG.U09.A1.DungeonScalingAndRewardCatalog` | `U09.04` | Kiểm tra `FU09DungeonModeProfile` (`Group4` vs `StorySolo`), 5 vật phẩm mới (`0%` tốc chạy/tốc đánh), và `FormatUserErrorMessage` cho mọi mã lỗi `U09` (`0` rò rỉ secret). |
| `AnimeMMORPG.U09.A1.PvPIsolationGuardBlocksGearAndRankUpgrades` | `U09.05`, `U09.07` | Khi `ERuleSet::PvP` hoặc `bInActiveMatch = true`: mọi thao tác `HandleUpgradeSkill`, `HandleRespecSkills`, `HandleEquipItem`, `HandleMoveItem`, `HandleClaimOverflowItem` bị chặn cứng với `ERR_FORBIDDEN_IN_PVP`, `0` thay đổi SQLite/Snapshot. |
| `AnimeMMORPG.U09.A1.PreMatchScrubAndValidPvEStateRestore` | `U09.07`, `U09-Q4` | Nhân vật Cấp 10 + trang bị + Bậc kỹ năng 3 + khiên/buff PvE vào `Prep`/PvP bị xóa sạch 100% buff/chỉ số PvE (`1000 HP / 1.0x / 0 Def`), đổi tạm build trong `Prep`, rời trận khôi phục nguyên vẹn build & chỉ số PvE gốc. |
| **Hồi quy bắt buộc A1** | `U00–U08` | Full **`177/177`** Automation U00–U08 PASS + **`15/15`** U07–U08 Backend + **`10/10`** U09 Backend PASS (`-W error`, `0` warnings). |

---

## 2. Đợt `U09-B` — Bản đồ `L_U09_DungeonSlice`, Boss 3 Cơ chế, Cứu đồng đội, Wipe & `StorySolo`

| Mã Test / Cổng | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `AnimeMMORPG.U09.B.DungeonMapAuthoringAndGates` | `U09.02` | Nạp `/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice`, đủ Safe Zone khởi đầu, 3 cổng phòng, Checkpoint `U09_DUNGEON_START` & `U09_DUNGEON_MID`, Boss `U09_BOSS_CORE_WARDEN`, `RecastNavMesh` hợp lệ. |
| `AnimeMMORPG.U09.B.BossThreeMechanicsAndBothClasses` | `U09.02` | Headless Game World: kiểm chứng Boss phát đủ 3 cơ chế (`8003` Vòng An Toàn xuyên đỡ, `8004` Thanh Thế ngắt được bằng cả Kiếm Vũ lẫn Cơ Xạ + pha Suy Yếu `+25%`, `8005/8006` Khóa mục tiêu & 2 Lõi phá được). |
| `AnimeMMORPG.U09.B.Revive5sInterruptAndBossLock` | `U09.03` | Đồng đội gục ngã: cứu đủ `5,0 s` hồi sinh với đúng **`30% MaxHP`**; nhận sát thương dương hoặc di chuyển giữa chừng hủy cứu ngay (`ERR_REVIVE_INTERRUPTED`); trong giao tranh Boss trả `ERR_REVIVE_BOSS_LOCKED`. |
| `AnimeMMORPG.U09.B.WipeResetCleanAndIdempotentClear` | `U09.03` | Toàn đội gục → reset về Checkpoint cao nhất, Boss hồi `100% HP` & mở cổng; sau đó hạ Boss xác nhận khóa `dungeon:<id>:clear:char:<cid>` chỉ phát thưởng **1 lần** và túi đầy `80/80` chuyển an toàn vào `reward_overflow`. |
| `AnimeMMORPG.U09.B.StorySoloScalingAndLowerReward` | `U09.04` | Vào chế độ `StorySolo`: xác minh HP/Sát thương/Thanh Thế/số Lõi giảm đúng bảng (`0,35×/0,65×/0,40×/1 lõi`), gục ngã hồi sinh Checkpoint sau `5 s`, phần thưởng hoàn thành thấp hơn `Group4` (`300 XP / 120 Gold / 1 Core`, không có trang bị hiếm `Group4`). |
| **Build + Package + 5/5 Smoke Gate** | `U00–U09` | Build Editor + Game (`LocalSDK`, `-WaitMutex -NoHotReloadFromIDE`), Package Win64 (`0` plugin mới), **`5/5` Map Smoke PASS** (thêm `L_U09_DungeonSlice`) + Full **`186/186`** Automation PASS. |

---

## 3. Đợt `U09-C` — PvP 1v1, Cô lập PvE↔PvP, UI Kết quả, Live E2E 4-Client & Khép `U09`

### 3.1. UE Headless Automation C++ (`U09PvPTests.cpp`)
| Mã Test | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `AnimeMMORPG.U09.C.PvPArenaMapAndSymmetricGates` | `U09.05` | Nạp `/Game/AnimeMMORPG/Maps/L_U09_PvPArena`, đủ Khoang A/B, Cổng A/B, 4 trụ che đối xứng và `RecastNavMesh`. |
| `AnimeMMORPG.U09.C.PvPPrepBuildTempAndZeroPvELeak` | `U09.05`, `U09.07`, `U09-Q4` | Đấu thủ Cấp 10 + đồ + rank 3 + buff vào Arena → chuẩn hóa `1000 HP / 1.0x / 0 Def / 0 buff`, đổi build tạm trong `Prep`, chặn `ERR_FORBIDDEN_IN_PVP`, sau trận trả đúng build/chỉ số PvE gốc. |
| `AnimeMMORPG.U09.C.PvPOutcomeKOAndTimeoutDrawWin` | `U09.06` | Kiểm chứng `Win_KO`/`Loss_KO`, hết giờ `300 s` hơn HP% thắng (`Win_TimeoutHP`), và hết giờ bằng HP% hòa (`Draw_Timeout`). |
| `AnimeMMORPG.U09.C.PvPSimultaneousKOAndForfeit` | `U09.06`, `U09-Q3` | Kiểm chứng 2 đòn kết liễu cùng timestamp barrier tuyên **`Draw_SimultaneousKO`**, và bỏ trận tuyên **`Win_Forfeit`**. |
| `AnimeMMORPG.U09.C.PvPDisconnectVulnerableAndReconnect` | `U09.06` | Mất kết nối khi `Active`: pawn giữ nguyên không bất tử, bị đánh giảm HP thật; reconnect kịp vào lại đúng pawn cũ với đúng HP/cooldown (**0 pawn thứ 2**); quá grace `45 s` xử thua `Win_DisconnectTimeout`. |
| `AnimeMMORPG.U09.C.ResultWidgetsPvPAndDungeon` | `U09.07` | Test tạo & hiển thị `UU09DungeonResultWidget` và `UU09PvPResultWidget` thuần C++ (đọc đúng kết quả, thống kê, phần thưởng, nút `Về Khu An Toàn`). |

### 3.2. Live E2E Thực Chiến (`Backend + Dedicated Server -nullrhi + Client thật -nullrhi`)
| Cổng kiểm chứng trực tiếp | Hạng mục Roadmap | Tiêu chí PASS bắt buộc |
| :--- | :---: | :--- |
| **Gate U09-C1 — Live E2E 4-Client Dungeon (`Group4`)** | Cổng `U09`, `U09.01–U09.03` | `4` nhân vật (2 Kiếm Vũ + 2 Cơ Xạ; 1 nhân vật túi đầy `80/80`) lập tổ đội qua Backend `/api/v1/party/*` → mở `instance_id` → kết nối vào Dedicated Server `L_U09_DungeonSlice` → vượt Phòng 1 (thử cứu đồng đội `5 s` hồi `30% HP`) → vượt Phòng 2 mở Checkpoint `U09_DUNGEON_MID` → 1 client ngắt kết nối & reconnect vào đúng `instance_id` → thử khóa cứu trong Boss (`ERR_REVIVE_BOSS_LOCKED`) + 1 lần Wipe reset sạch Boss → hạ Boss 3 cơ chế → xác minh cả 4 nhân vật nhận **đúng 1 lần thưởng** trên SQLite WAL (người túi đầy vào `reward_overflow`, `0` nhân đôi). |
| **Gate U09-C2 — Live E2E 1-Client Bản Cốt Truyện (`StorySolo`)** | `U09.04` | `1` client vào `story_solo` trên `L_U09_DungeonSlice`, hoàn thành dungeon với scaling `0,35×/0,65×/1 lõi`, nhận đúng phần thưởng solo thấp hơn `Group4` trên SQLite WAL. |
| **Gate U09-C3 — Live E2E 2-Client PvP 1v1 Đủ Nhánh & Trả Trạng Thái** | Cổng `U09`, `U09.05–U09.07` | `2` nhân vật PvE mạnh xếp hàng 1v1 qua Backend → ghép trận vào `L_U09_PvPArena` → xác minh chỉ số chuẩn hóa `1000 HP`, bị chặn đổi đồ (`ERR_FORBIDDEN_IN_PVP`), đổi build tạm `Prep` → kiểm chứng kết thúc trận (KO, Hòa/Hết giờ, Chết đồng thời hoặc Bỏ trận + Disconnect/Reconnect giữ nguyên pawn) → rời trận xác minh SQLite & Pawn trở về **đúng trạng thái PvE hợp lệ** (`MaxHP`, đồ, `SkillRanks`, `build_revision` gốc). |
| **Gate U09-C4 — Hồi quy Toàn cục, Package `6/6` Smoke & Quét Bí mật** | `U00–U09` | Full Automation PASS (`177+` cũ + toàn bộ `U09`), Full Backend PASS (`25+`, `-W error`), Package Win64 (`0` plugin mới, `0` tệp Backend/DB) + **`6/6` Map Smoke PASS**, **`0` rò rỉ bí mật** trên toàn bộ log/`Saved/`/Package, bảo toàn failed/invalid runs & Checkout/Editor gốc, chốt `Docs/U09/CLOSURE.md`. |

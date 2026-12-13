# U08 — Ma Trận Kiểm Thử & Cổng Nghiệm Thu (`U08-A1` → `U08-C`)

Mọi đợt triển khai có chạm mã nguồn Unreal (`U08-A1`, `U08-B`, `U08-C`) đều bắt buộc bảo toàn **`168/168` bài Automation hồi quy `U00–U07`** (`0` fail) và **`10/10` U07 Backend Unit Tests** (`0` fail, `0` warnings) trên clone cô lập từ `origin/main` (toolchain cố định `LocalSDK` MSVC `14.51.36231`, `-NoHotReloadFromIDE`), lưu đầy đủ raw logs, `hashes.json`, giữ nguyên mọi failed/invalid runs và dừng báo cáo sau từng đợt.

---

## 1. Đợt `U08-A1` — Mở rộng Backend & Lõi C++ Tiến trình / Kho / Nhiệm vụ / Chỉ số PvE

### 1.1. Backend Unit Tests (`Backend/U07/tests/test_u08_pve.py` + `10/10` hồi quy `test_u07_backend.py`)
| Mã Test | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `T_U08_B01_CatalogV2ParityAndSchemaV1` | `U08-Q4` | Xác nhận `/api/v1/health` trả `schema_version = 1`, `manifest_version = 2`; giữ nguyên 100% `29` kỹ năng U06, `5` vật phẩm U07, `Q_U07_SMOKE_01`, `SAFE_HUB_DEFAULT`, `COMBAT_LAB_SAFE`; nạp đủ `16` vật phẩm, `7` nhiệm vụ, `4` respawn anchors. |
| `T_U08_B02_SkillUpgradeAndFreeRespec` | `U08.03` | Lên cấp `1 → 10` nhận đúng `9 SP` (kẹp trần Cấp 10); nâng kỹ năng hợp nghề `1 → 2 → 3` trừ đúng SP & ghi ledger `skill_points`; từ chối nâng quá bậc 3 (`ERR_SKILL_MAX_RANK`), thiếu SP (`ERR_INSUFFICIENT_SKILL_POINTS`), kỹ năng sai nghề hay `5000 CX_BanThuong` (`ERR_VALIDATION`); `respec_skills` hoàn trả nguyên tử toàn bộ `level - 1` SP và đặt `skill_ranks = {}` với chi phí `0` vàng. |
| `T_U08_B03_EquipAtomicSwapAndProfessionGuard` | `U08.05` | `equip_item` mặc `WPN_KV_IRON_02` vào `equipped[0]` tự động hoán đổi nguyên tử với `WPN_KV_TRAIN_01` về đúng ô `bag` cũ mà không báo lỗi đầy ô; đặt `bound_to_character = 1`; từ chối Cơ Xạ mặc kiếm (`422 ERR_WRONG_PROFESSION`); phụ kiện lắp được vào ô `6` và `7`. |
| `T_U08_B04_OverflowClaimAndFullBagReject` | `U08.05`, `U08.07` | Lấp đầy `80/80` ô `bag`: (a) `grant_item(allow_overflow=false)` (nhặt drop đất) trả `422 ERR_INVENTORY_FULL`; (b) `grant_item(allow_overflow=true)` (thưởng nhiệm vụ) chuyển sang `reward_overflow` không hết hạn; (c) `claim_overflow_item` khi túi đầy trả `422 ERR_INVENTORY_FULL` và **giữ nguyên món trong `reward_overflow`**; (d) sau khi trống 1 ô, `claim_overflow_item` chuyển thành công vào `bag` (hoặc gộp stack vật liệu) và kiểm chứng replay `IdempotencyKey` trả `idempotent_replay=true` với `0` nhân đôi. |
| `T_U08_B05_QuestChainPrereqAndFullReceiptSync` | `U08.02`, `U08.06` | `commit_transaction` trả đầy đủ `items`, `quests`, `skill_ranks`, `respawn_anchor_id`; hoàn thành & trả thưởng `Q_U08_01..Q_U08_06` trong 1 transaction `composite` (`update_quest('rewarded') + grant_xp + grant_currency + grant_item`) chặn nhận thưởng lần 2 và chặn hoàn ngược trạng thái `rewarded`. |

### 1.2. UE Headless Automation C++ (`Source/AnimeMMORPG/Tests/U08CoreTests.cpp`)
| Mã Test | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `AnimeMMORPG.U08.A1.CatalogAndProgressionMath` | `U08.03` | Kiểm tra bảng XP `1–10`, `ComputeEffectivePvEStats` (Cấp 1 = đúng nền `1000 HP / 1.0× / 0 Def`; Cấp 10 + trang bị hợp nghề tăng đúng chỉ số, `0%` tốc chạy/tốc đánh; trang bị sai nghề bị vô hiệu `0` cộng). |
| `AnimeMMORPG.U08.A1.PvEStatsZeroLeakIntoPvP` | `U08.03`, `U06.07` | Nhân vật Cấp 10, trang bị đầy đủ & kỹ năng Bậc 3 chuyển giữa `ERuleSet::PvE` và `ERuleSet::PvP`: trong PvE áp đúng hệ số Bậc 3 (`1,24×`) + đồ; trong PvP trở về đúng chuẩn `1,00×` / `FPvPOverride` / `1000 HP` (**0% rò rỉ PvE vào PvP**). |
| `AnimeMMORPG.U08.A1.PersistenceCodecV2AndErrorFormat` | `U08.07` | Round-trip JSON `skill_ranks`, `move_item`, `equip_item`, `claim_overflow_item`, `upgrade_skill`, `respec_skills` và biên nhận đầy đủ; kiểm tra `FormatUserErrorMessage` trả tiếng Việt rõ kèm tiền tố phi-màu-đơn-thuần và **0 rò rỉ secret**. |
| **Hồi quy bắt buộc A1** | `U00–U07` | Full **`168/168`** Automation U00–U07 PASS + **`10/10`** U07 Backend + **`5/5`** U08 Backend PASS. |

---

## 2. Đợt `U08-B` — Bản đồ `L_U08_PvESlice`, AI 4 Loại Quái, 6 Nhiệm Vụ, Drop & Checkpoint/Hồi Sinh

| Mã Test / Cổng | Hạng mục | Nội dung kiểm chứng bắt buộc |
| :--- | :---: | :--- |
| `AnimeMMORPG.U08.B.MapAuthoringAndNavMesh` | `U08.01` | Xác nhận `/Game/AnimeMMORPG/Maps/L_U08_PvESlice` nạp sạch, có đủ Safe Hub, NPC, Rương Kho, 2 Checkpoint (`U08_HUB_GATE`, `U08_FIELD_OUTPOST`), 4 bãi quái (`Melee`, `Ranged`, `Mobile`, `Elite`), `RecastNavMesh` hợp lệ đi vòng qua vật cản rắn. |
| `AnimeMMORPG.U08.B.FourMonsterArchetypesAndLeashReset` | `U08.01`, `U08.04` | Headless Game World: kiểm chứng cả 4 loại quái phát hiện đúng tầm, `Ranged` bắn đạn qua `FCombatEntityWorld` bị tường `ECC_GameTraceChannel2` chặn, `Mobile` lao `FMotionSpec`, `Elite` ra đòn AoE xuyên đỡ (`bBlockable=false, bParryable=false`) và bị Interrupt ở đòn đột kích; kéo vượt Leash → hủy chiêu, miễn sát thương lúc `Return`, về trong `50 cm` hồi `100% HP` & xóa bảng đóng góp cũ; `Player ↔ Player` luôn bị chặn sát thương (`0` friendly fire). |
| `AnimeMMORPG.U08.B.SixQuestsAndDefenseBothClasses` | `U08.02` | Xác minh chuỗi điều kiện `Q_U08_01..Q_U08_06`, đặc biệt `Q_U08_03` hoàn thành được cho **cả Kiếm Vũ (Đỡ/Parry) lẫn Cơ Xạ (Né rời vùng đánh)**; chặn bỏ cóc nhiệm vụ chưa xong tiên quyết. |
| `AnimeMMORPG.U08.B.SquadShareRadiusAndRespawnTimer` | `U08.06` | Kiểm chứng luật chia sẻ mục tiêu: đồng đội cùng Squad ở khoảng `25 m` (`<= 30 m`) nhận tiến độ `kill_elite: 1/1`, đồng đội đứng `35 m` (`> 30 m`) hoặc chết bị từ chối rõ; người chơi chết bị khóa hồi sinh trước `5,0 s`, hồi sinh tại đúng Checkpoint đã lưu với `100% HP`, `0` mất XP/đồ. |
| **Build + Package + 4/4 Smoke Gate** | `U00–U08` | Build Editor DLL + Game Win64 (`LocalSDK`, `-NoHotReloadFromIDE`), `BuildCookRun` Package Win64 (`0` plugin mới), **`4/4` Map Smoke PASS** (`L_Boot`, `L_CharacterCombatLab`, `L_NetworkLab`, `L_U08_PvESlice`) + Full **`168+`** Automation PASS. |

---

## 3. Đợt `U08-C` — UI Thuần C++, Live E2E Vòng PvE Hoàn Chỉnh, Lỗi Mạng/Đầy Kho & Khép `U08`

| Cổng kiểm chứng trực tiếp (Live `Backend + Dedicated Server + 2 Client`) | Hạng mục Roadmap | Tiêu chí PASS bắt buộc |
| :--- | :---: | :--- |
| **Gate U08-C1 — Vòng chơi mới hoàn chỉnh 6 nhiệm vụ không cần lệnh quản trị** | Cổng U08, `U08.01–U08.06` | Tài khoản mới (tạo nhân vật Kiếm Vũ hoặc Cơ Xạ Cấp 1) vào `L_U08_PvESlice`: hoàn thành tuần tự `Q_U08_01` (di chuyển + Hub Checkpoint) → `Q_U08_02` (hạ 3 Melee + nhặt đồ) → `Q_U08_03` (phòng thủ + hạ 2 Melee) → `Q_U08_04` (nâng bậc kỹ năng `[K]` + đổi build + hạ Ranged & Mobile) → `Q_U08_05` (mặc trang bị `[I]` + kích hoạt Checkpoint Tiền Đồn `U08_FIELD_OUTPOST`) → `Q_U08_06` (hạ Tinh Anh). Toàn bộ không dùng bất kỳ lệnh admin nào. |
| **Gate U08-C2 — Thoát hẳn & Đăng nhập lại tiếp tục nguyên vẹn** | Cổng U08 | Giữa chuỗi nhiệm vụ (ví dụ đang làm `Q_U08_04`, đã nâng bậc kỹ năng, mặc giáp và lưu Checkpoint Tiền Đồn) → thoát Client sạch → đăng nhập lại → spawn tại đúng `U08_FIELD_OUTPOST`, giữ nguyên 100% Cấp, XP, SP, `skill_ranks`, trang bị, túi đồ, tiến độ nhiệm vụ đang dở và tiếp tục hoàn thành đến hết `Q_U08_06`. |
| **Gate U08-C3 — Tổ đội 2 Client: Chia sẻ `<= 30 m` vs Từ chối `> 30 m` + Chết/Hồi sinh** | `U08.06` | Client A & Client B lập Nhóm tạm cùng giữ `Q_U08_06`: (a) Khi Client B đứng `> 30 m` lúc quái chết → Client B **KHÔNG** tăng tiến độ + nhận thông báo `[NGOAI TAM 30m]`; (b) Khi Client B đứng `<= 30 m` (cùng chiến đấu Tinh Anh) → cả A và B tăng `1/1`; (c) Client A để Tinh Anh đánh chết → đếm ngược `5 s` → hồi sinh sạch tại `U08_FIELD_OUTPOST`, `0` mất XP/đồ. |
| **Gate U08-C4 — Kho đầy (`80/80`), Tràn `reward_overflow` & UI lỗi rõ (`U08.07`)** | `U08.05`, `U08.07` | (a) Lấp đầy `80/80` ô túi: nhặt drop ngoài đất bị chặn & hiện banner `[KHO DAY]` (`ERR_INVENTORY_FULL`, drop còn nguyên trên đất); trả nhiệm vụ đẩy thưởng vào `reward_overflow` & hiện thông báo `[KHO THUONG]`; bấm rút khi túi đầy báo `[KHO DAY]`; cất 1 món vào Rương Kho (`bank`) rồi rút từ `reward_overflow` thành công; (b) Thử nâng kỹ năng khi `0 SP`, đổi build ngoài Safe Zone, mặc đồ sai nghề đều hiện banner `[THIEU DIEU KIEN]` rõ; (c) Tắt đột ngột Backend hoặc Dedicated Server → Client hiện banner `[MAT KET NOI]` thân thiện, không treo và quay về `L_Boot` được. |
| **Gate U08-C5 — Hồi quy toàn cục, Quét bí mật & Niêm phong khép `U08`** | `U00–U08`, `U07.07` | Full **`168+` Automation PASS** (`168/168` U00–U07 + toàn bộ U08), Full Backend Unit Tests PASS, Package Win64 (`0` plugin mới, `0` tệp Backend/DB) + **`4/4` Map Smoke PASS**, **`0` rò rỉ bí mật** trên toàn bộ log/`Saved/`/Package, bảo toàn mọi failed/invalid run, Editor gốc & checkout gốc nguyên vẹn, chốt `Docs/U08/CLOSURE.md`. |

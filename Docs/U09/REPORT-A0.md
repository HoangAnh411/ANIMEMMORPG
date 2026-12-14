# U09-A0 — Hồ Sơ Bàn Giao Hợp Đồng Kiến Trúc Tổ Đội, Dungeon 4 Người/Solo & PvP 1v1 (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-14`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Chỉ hợp đồng kiến trúc, đặc tả không gian/encounter Dungeon & PvP, `catalog_manifest_v3.json` & ma trận kiểm thử; chưa triển khai code `U09-A1`, **`0` thay đổi C++/Content/Config/Binary**, chưa merge `main`).*
- **Nền `origin/main`:** `d94dfee06b193cc88f3211a79eec1a3d92b5b9d8` (`U00–U08` khép trọn theo `U08-Q6`; source kiểm chứng binary `653f34eab7f5660e1f70aba0e18dad97b4c18dc0`; `177/177` Automation PASS; `15/15` Backend Unit Tests PASS; `4/4` Map Smoke PASS; `7/7` Live E2E `U08-C/E2E-8` PASS).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U09\U09-A0\Source` trên nhánh `u09/a0-contracts` *(khởi tạo cô lập bằng `alternates` + `sparse-checkout` bỏ qua `Docs/U01–U04` và `Evidence`, tắt LFS smudge vì `U09-A0` không build UE và `0` thay đổi C++/Content/Config/Binary)*.

---

## 1. Danh mục 6 tệp bàn giao trong `U09-A0`

1. [DECISIONS.md](DECISIONS.md) — Ghi nhận chính thức 6 quyết định bước 0 đã được người dùng phê duyệt (`U09-Q1..Q6` đều theo phương án khuyến nghị `A`: giữ SQLite `schema_version = 1` + `U09CoordinationService` RAM trên Backend, dựng 2 map blockout riêng `L_U09_DungeonSlice` & `L_U09_PvPArena` nâng Smoke lên `6/6`, luật Chết đồng thời cùng timestamp barrier riêng trong `L_U09_PvPArena`, đổi build tạm `Prep` không ghi đè PvE, thưởng XP tượng trưng `80/50/30/0` idempotent, và Live E2E `4-Client` `-nullrhi` kèm cờ non-Shipping `-U09FastE2EScale=`) cùng toàn bộ bất biến kế thừa `U05–U08`.
2. [CONTRACTS.md](CONTRACTS.md) — Đặc tả ranh giới tin cậy 3 vùng, bộ API điều phối Party (1–4)/Dungeon Launch/PvP Queue/Active Assignment/Server Registry (`/api/v1/*`, `/internal/v1/*`, `/admin/v1/*`), Join Ticket `v: 1` mở rộng tương thích ngược (`inst`, `pty`, `mode`), khóa `IdempotencyKey` (`dungeon:<id>:clear:char:<cid>`, `pvp:<id>:result:char:<cid>`), cổng sát thương & hook `AfterBarrier` trong `UU02CollisionWorld`, 4 lớp cô lập tuyệt đối PvE↔PvP, và bảng 14 mã lỗi `U09` kèm tiền tố tiếng Việt phi-màu-sắc.
3. [DUNGEON_PVP_SPEC.md](DUNGEON_PVP_SPEC.md) — Đặc tả không gian số đo `106 m × 36 m` của `L_U09_DungeonSlice` (Sảnh Chuẩn Bị `U09_DUNGEON_START`, Phòng 1 Nhóm quái 2 đợt, Phòng 2 Tinh Anh & Checkpoint `U09_DUNGEON_MID`, Phòng 3 Boss `U09_BOSS_CORE_WARDEN` mã chiêu `8001..8006` với 3 cơ chế giải được bằng mọi tổ hợp Kiếm Vũ/Cơ Xạ + Thanh Thế), luật cứu đồng đội `5,0 s / 30% HP` & khóa trong Boss & Wipe/Reset, bảng đối chiếu `Group4` vs `StorySolo`, thiết kế đối xứng `40 m × 30 m` của `L_U09_PvPArena` + máy trạng thái đủ 7 nhánh kết thúc, và bảng 5 vật phẩm Dungeon mới (`0%` tốc chạy/anim).
4. [catalog_manifest_v3.json](catalog_manifest_v3.json) — Danh mục tĩnh chỉ đọc v3 (`manifest_version = 3`), tương thích ngược `100%` với `v1` & `v2` (giữ nguyên toàn bộ `29` mã kỹ năng U06, `16` vật phẩm U07–U08, `7` nhiệm vụ, `4` anchor cũ) và bổ sung `4` anchor U09 (`8` tổng), `5` vật phẩm U09 (`21` tổng), `2` archetype Boss/Core (`6` tổng), `dungeon_modes`, và `pvp_1v1_rewards`.
5. [TEST-MATRIX.md](TEST-MATRIX.md) — Ma trận kiểm thử chi tiết cho `U09-A1` (`10` Backend tests + `15/15` hồi quy, `4` Automation C++ + `177/177` hồi quy), `U09-B` (`5` Automation C++ Dungeon/Boss/Revive/Wipe/StorySolo + Package + `5/5` Smoke), và `U09-C` (`6` Automation C++ PvP + Live E2E `4-Client` Dungeon + `1-Client` StorySolo + `2-Client` PvP 1v1 + Package `6/6` Smoke + quét `0` bí mật).
6. [REPORT-A0.md](REPORT-A0.md) — Báo cáo bàn giao đợt `U09-A0` này.

---

## 2. Xác nhận kiểm tra kỹ thuật & bảo toàn môi trường

- **Kiểm chứng tự động trên các tệp `U09-A0` (Python `3.13.9`, SQLite `3.50.4` WAL):**
  - **UTF-8:** `6 / 6` tệp trong `Docs/U09/` hợp lệ UTF-8 không BOM (`badUtf8Files = 0`).
  - **Đối chiếu `catalog_manifest_v3.json`:**
    - Hợp lệ JSON; nạp thành công trực tiếp bằng `Backend/U07/catalog.py::StaticCatalog` (`manifest_version = 3`).
    - Khớp nguyên vẹn `100%` với `Backend/U07/catalog_manifest_v1.json` và `Docs/U08/catalog_manifest_v2.json` trên toàn bộ `professions`, `account_limits`, `currencies`, `containers`, `appearance_bounds`, `xp_to_next_level`, `skill_upgrade_rules`, `16` vật phẩm cũ, `7` nhiệm vụ, `4` respawn anchor cũ và `4` archetype quái cũ.
    - Đối chiếu trực tiếp với `Source/AnimeMMORPG/U06/U06KiemVuCatalog.h` (`14` mã `4001..4202`) & `U06CoXaCatalog.h` (`15` mã `5000..5202`): khớp **`29 / 29`** mã kỹ năng.
    - Xác minh đủ `21` `item_definitions`, `7` `quest_definitions`, `8` `respawn_anchors`, `6` `monster_archetypes`, `dungeon_modes` (`group4`, `story_solo`) và `pvp_1v1_rewards`.
  - **Tương thích `schema_v1.sql` (`SQLite 3.50.4` WAL):** Thực thi nạp sạch `13` bảng (`schema_version = 1`, `journal_mode = wal`, `PRAGMA integrity_check = ok`) và xác nhận `INSERT` thử với khóa `dungeon:<id>:clear:char:<cid>` và `pvp:<id>:result:char:<cid>` (`tx_type = 'reward_grant'`, `asset_kind` thuộc `xp/currency/item/level/skill_points`) vượt qua mọi ràng buộc `CHECK` của `0001_initial.sql` (`0` thay đổi DDL).
- **Bảo toàn tuyệt đối môi trường gốc:**
  - Checkout gốc `D:\Data\AnimeMMORPG` giữ nguyên `HEAD = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8` cùng đúng `4` mục cục bộ riêng của người dùng (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
  - Tiến trình `UnrealEditor` gốc và toàn bộ bằng chứng niêm phong `Artifacts\U04`–`U08` hoàn toàn không bị chạm tới.
  - Thay đổi trong `U09-A0`: chỉ thêm `6` tệp trong `Docs/U09/` trên nhánh cô lập `u09/a0-contracts`; **`0` thay đổi C++, Content, Config, Plugin hay binary**.

---

## 3. Điểm dừng review trước `U09-A1`

Mời người dùng rà soát bộ hợp đồng `U09-A0` ([DECISIONS.md](DECISIONS.md), [CONTRACTS.md](CONTRACTS.md), [DUNGEON_PVP_SPEC.md](DUNGEON_PVP_SPEC.md), [catalog_manifest_v3.json](catalog_manifest_v3.json), [TEST-MATRIX.md](TEST-MATRIX.md)).

Sau khi người dùng duyệt `U09-A0`, bước tiếp theo sẽ triển khai đợt **`U09-A1`** trên clone/nhánh cô lập `u09/a1-party-instance-core`: bổ sung `Backend/U07/coordination.py` + endpoint `/api/v1/party/*`, `/api/v1/instances/*`, `/api/v1/pvp/queue/*`, `/internal/v1/*`, `catalog_manifest_v3.json`, `10` Backend tests (`25/25` PASS dưới `-W error`) và lõi C++ `Source/AnimeMMORPG/U09/` + mở rộng `UU07BackendSubsystem` & khóa PvP trên `UU08PvEWorldSubsystem` (`181/181` Automation PASS).

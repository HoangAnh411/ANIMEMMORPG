# U08-A0 — Hồ Sơ Bàn Giao Hợp Đồng Kiến Trúc, Đặc Tả PvE & Danh Mục v2 (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-13`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Chỉ hợp đồng kiến trúc, đặc tả nội dung PvE, `catalog_manifest_v2.json` & ma trận kiểm thử; chưa triển khai code `U08-A1`, **`0` thay đổi C++/Content/Config/Binary**, chưa merge `main`).*
- **Nền `origin/main`:** `e480c87194fd7ff51cb92601c36736ebc0fed02f` (`U00–U07` khép trọn `100%`; source kiểm chứng binary `bc5a34db7650fc52a5c1f0751188abdd6009227a`; `168/168` Automation PASS; `10/10` Backend Unit Tests PASS; `3/3` Map Smoke PASS).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U08\U08-A0\Source` trên nhánh `u08/a0-contracts` *(khởi tạo cô lập bằng `alternates` + `sparse-checkout` bỏ qua `Docs/U01–U04` và `Evidence`, bỏ qua LFS smudge vì `U08-A0` không build UE và `0` thay đổi C++/Content/Config/Binary)*.

---

## 1. Danh mục 6 tệp bàn giao trong `U08-A0`

1. [DECISIONS.md](DECISIONS.md) — Ghi nhận chính thức 5 quyết định bước 0 đã được người dùng phê duyệt (`U08-Q1..Q5`: map blockout riêng `L_U08_PvESlice` qua Commandlet cô lập + `4/4` Smoke, giữ phím `Interact = [G]` bảo toàn `[F]` là Ô kỹ năng 4 + UI `[I]/[K]/[J]`, lớp Nhóm tạm `U08 Squad` chia sẻ mục tiêu `<= 30 m` & `Q_U08_06` hoàn thành được cả đơn lẫn nhóm, giữ DB `schema_version = 1` + nâng `catalog_manifest_v2.json` + tách rành mạch `ERR_INVENTORY_FULL` drop đất vs `reward_overflow` thưởng nhiệm vụ, tiến trình Cấp `1–10` / nâng bậc kỹ năng `1→3` / respec miễn phí tách bạch tuyệt đối `ERuleSet::PvE` vs `ERuleSet::PvP`) cùng toàn bộ bất biến kế thừa từ `U05–U07`.
2. [CONTRACTS.md](CONTRACTS.md) — Đặc tả ranh giới tin cậy 3 vùng, 4 thao tác giao dịch bổ sung cho `Backend/U07/repository.py` (`upgrade_skill`, `respec_skills`, `equip_item` hoán đổi nguyên tử, `claim_overflow_item`), mở rộng biên nhận giao dịch đồng bộ đủ `items`/`quests`/`skill_ranks`/`respawn`, quy ước `IdempotencyKey` xác định mới, cổng sát thương `UU08PvEWorldSubsystem::CanDamage` trong `UU02CollisionWorld`, thành phần replicate `COND_OwnerOnly` (`UU08PlayerProgressComponent`), công thức chỉ số PvE/PvP tách bạch và bảng mã lỗi UI phi-màu-đơn-thuần (`U08.07`).
3. [PVE_CONTENT_SPEC.md](PVE_CONTENT_SPEC.md) — Đặc tả không gian số đo `126 m × 68 m` của `L_U08_PvESlice` (Safe Hub, NPC, Rương Kho, Checkpoint Hub & Tiền Đồn, 3 bãi quái thường + Sân Tinh Anh), thông số & telegraph của 4 loại quái (`U08_MELEE`, `U08_RANGED`, `U08_MOBILE`, `U08_ELITE`, mã chiêu `7001..7007`), luật Leash/Reset sạch, chuỗi 6 nhiệm vụ (`Q_U08_01..Q_U08_06` tương thích cả Kiếm Vũ & Cơ Xạ), bảng 10 món trang bị PvE (`0%` tốc chạy/tốc đánh) và bảng cấp 1–10 tạm.
4. [catalog_manifest_v2.json](catalog_manifest_v2.json) — Danh mục tĩnh chỉ đọc v2 (`manifest_version = 2`), tương thích ngược `100%` với `catalog_manifest_v1.json` (bảo toàn nguyên vẹn `29` mã kỹ năng U06, `5` vật phẩm U07, `Q_U07_SMOKE_01`, `SAFE_HUB_DEFAULT`, `COMBAT_LAB_SAFE`) và bổ sung `skill_upgrade_rules`, 2 điểm hồi sinh U08, 11 vật phẩm U08 (`16` tổng), 6 nhiệm vụ U08 (`7` tổng) và 4 archetype quái.
5. [TEST-MATRIX.md](TEST-MATRIX.md) — Ma trận kiểm thử chi tiết phủ trọn `U08-A1` (`5` cụm test Backend mới + `10/10` U07 + `3` bài Automation C++ mới + `168/168` hồi quy), `U08-B` (`4` bài Automation map/AI/nhiệm vụ/chia sẻ/hồi sinh + Package + `4/4` Smoke) và `U08-C` (5 cổng Live E2E gồm trọn vòng chơi không lệnh quản trị, thoát/vào tiếp tục nguyên vẹn, tổ đội `<= 30 m` vs `> 30 m`, kho đầy/tràn `reward_overflow`/mất mạng & quét `0` rò rỉ bí mật).
6. [REPORT-A0.md](REPORT-A0.md) — Báo cáo bàn giao đợt `U08-A0` này.

---

## 2. Xác nhận kiểm tra kỹ thuật & bảo toàn môi trường

- **Kiểm chứng tự động trên các tệp `U08-A0`:**
  - **UTF-8:** `6 / 6` tệp trong `Docs/U08/` hợp lệ UTF-8 (`badUtf8Files = 0`).
  - **Đối chiếu `catalog_manifest_v2.json`:**
    - Hợp lệ JSON; nạp thành công trực tiếp bằng `Backend/U07/catalog.py::StaticCatalog` hiện hành (`manifest_version = 2`).
    - Khớp nguyên vẹn `100%` với `Docs/U07/catalog_manifest_v1.json` trên toàn bộ `professions`, `account_limits`, `currencies`, `containers`, `appearance_bounds`, `xp_to_next_level`, `5` vật phẩm U07, `2` respawn anchor U07 và `Q_U07_SMOKE_01`.
    - Đối chiếu trực tiếp với `Source/AnimeMMORPG/U06/U06KiemVuCatalog.h` (`14` mã `4001..4202`) & `U06CoXaCatalog.h` (`15` mã `5000..5202`): khớp **`29 / 29`** mã kỹ năng.
    - Xác minh đủ `16` `item_definitions`, `7` `quest_definitions`, `4` `respawn_anchors`, `4` `monster_archetypes`.
  - **Tương thích `schema_v1.sql` (`SQLite 3.50.4`):** Thực thi nạp sạch `13` bảng (`PRAGMA integrity_check = ok`) và xác nhận `100%` các giá trị `tx_type` & `asset_kind` dùng trong `Docs/U08/CONTRACTS.md` đều nằm sẵn trong ràng buộc `CHECK` của `schema_v1.sql` (`0` thay đổi DDL, giữ nguyên `schema_version = 1`).
- **Bảo toàn tuyệt đối môi trường gốc:**
  - Checkout gốc `D:\Data\AnimeMMORPG` giữ nguyên `HEAD = 08da7811bbf877b99d97a2452c7bf6e8e5079447` cùng nguyên 7 mục cục bộ (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, 3 bản vá `.cpp` playtest U06/U07, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
  - Tiến trình `UnrealEditor` gốc và toàn bộ bằng chứng niêm phong `Artifacts\U04`–`U07` hoàn toàn không bị chạm tới.
  - Thay đổi trong `U08-A0`: chỉ thêm `6` tệp trong `Docs/U08/` trên nhánh cô lập `u08/a0-contracts`; **`0` thay đổi C++, Content, Config, Plugin hay binary**.

---

## 3. Điểm dừng review trước `U08-A1`

Mời người dùng rà soát bộ hợp đồng `U08-A0` ([DECISIONS.md](DECISIONS.md), [CONTRACTS.md](CONTRACTS.md), [PVE_CONTENT_SPEC.md](PVE_CONTENT_SPEC.md), [catalog_manifest_v2.json](catalog_manifest_v2.json), [TEST-MATRIX.md](TEST-MATRIX.md)).

Sau khi bạn xác nhận `U08-A0`, bước tiếp theo sẽ là triển khai đợt **`U08-A1`** trên clone/nhánh cô lập `u08/a1-backend-core`: mở rộng `Backend/U07` (`upgrade_skill`, `respec_skills`, `equip_item`, `claim_overflow_item`, `catalog_manifest_v2.json`, receipt đồng bộ đầy đủ + bộ unit test `10 U07 + 5 U08`) và lõi C++ `Source/AnimeMMORPG/U08/` (Catalog, `UU08PlayerProgressComponent`, chỉ số PvE tách bạch PvP, codec U07 mở rộng + Build Editor & Full Automation `168+`).

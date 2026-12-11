# U06-A0 — Hồ Sơ Bàn Giao Hợp Đồng & Thiết Kế Kỹ Năng (`READY_FOR_REVIEW`)

- **Ngày lập:** 2026-12-11
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Chỉ hợp đồng & đặc tả thiết kế; chưa triển khai code `U06-A1`, chưa merge `main`).*
- **Nền `origin/main`:** `0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` (U00–U05 khép trọn, `146/146` Automation PASS).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U06\U06-A0\Source` trên nhánh `u06/a0-contracts` *(khởi tạo cô lập bằng `alternates` + bỏ qua LFS smudge vì `U06-A0` chỉ soạn tài liệu, 0 thay đổi C++/Content/Config, 0 build/test)*.

---

## 1. Danh sách tài liệu bàn giao trong `U06-A0`

1. [CONTRACTS.md](CONTRACTS.md) — Hợp đồng kiến trúc Data-Driven trên nền `U02`/`U03` (0 GAS, 0 thêm plugin/module), lược đồ `FSkillDefinition`, mở rộng `FHitId`/`FResolveLedger`, tài nguyên & `FAmmoState`, `FEffectContainer`, `FCombatEntityWorld` (Projectile/Trap/Zone), `PlanAuthorityMotion`, `FClassCapabilities`, đổi nghề sạch tại Safe Zone (`OutOfCombat >= 10s`), `Settings v3`, Tooltip & chế độ Sparring 1v1.
2. [SKILLS_SPEC.md](SKILLS_SPEC.md) — Bảng thiết kế hoàn chỉnh **20 kỹ năng gốc (10 Kiếm Vũ + 10 Cơ Xạ)** chọn 8 ô + **4 Biến Thức** (*Phản Công / Truy Kích* cho Kiếm Vũ; *Cơ Động / Bẫy* cho Cơ Xạ; mỗi hướng thay đúng 2 kỹ năng với đánh đổi rõ) + bảng tổng hợp Feint/Interrupt/Parry (`U06.08`) + bảng điều chỉnh PvE/PvP tường minh (`U06.07`).
3. [TEST-MATRIX.md](TEST-MATRIX.md) — Ma trận Automation, Package, Dedicated Network (`RTT 0/60/120 ms` cho D1) và Playtest phím vật lý (`D6`) phủ trọn `U06-A1` → `U06-D`.

---

## 2. Xác nhận bảo toàn & phạm vi

- **Checkout gốc `D:\Data\AnimeMMORPG`:** Giữ nguyên `main` tại `0611aa1c9f371d97c5d2a0e3d5976bad3b287d52` cùng đúng 4 mục cục bộ chưa commit (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
- **`UnrealEditor` gốc & bằng chứng lịch sử `Artifacts\U04`, `Artifacts\U05`:** Không chạm tới, 0 ghi đè.
- **Thay đổi trong `U06-A0`:** Chỉ thêm 4 tệp Markdown trong `Docs/U06/` trên nhánh cô lập `u06/a0-contracts`; **0 thay đổi C++, Content, Config, Plugin hay binary**; không chạy build/test lại vô ích.

---

## 3. Điểm dừng review trước `U06-A1`

Mời người dùng duyệt:
1. Hợp đồng kiến trúc trong [CONTRACTS.md](CONTRACTS.md) (đặc biệt phần Đạn/Nạp đạn `8` viên / `1,50 s` / phím `C`, `RMB` ngắm Cơ Xạ 0 Guard/Parry, và quy tắc đổi nghề sạch tại Safe Zone).
2. Bộ **20 kỹ năng + 4 Biến Thức + bảng PvE/PvP** trong [SKILLS_SPEC.md](SKILLS_SPEC.md) (có muốn điều chỉnh tên, vai trò, thông số thô hay đánh đổi Biến Thức nào trước khi đóng băng cho `U06-A1` không?).

Sau khi bạn phê duyệt `U06-A0`, bước tiếp theo sẽ là triển khai **`U06-A1` (Lõi Data-Driven `U06.01`)** trên clone cô lập đầy đủ LFS + build sạch `LocalSDK` + full `146/146` hồi quy + Automation tests mới của `U06.01`.

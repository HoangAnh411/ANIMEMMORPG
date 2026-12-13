# U08-A1 — Báo Cáo Hoàn Thành Backend Mở Rộng & Lõi C++ Tiến Trình PvE (`READY_FOR_REVIEW`)

- **Ngày lập:** `2026-12-13`
- **Trạng thái:** **`READY_FOR_REVIEW`** *(Đợt `U08-A1`: Backend U07 mở rộng + lõi C++ U08 tiến trình/kho/kỹ năng tách bạch PvE/PvP + Build Editor Win64 + Full Automation `171/171` & Backend Unit Tests `15/15`; chưa triển khai map/AI/nhiệm vụ vòng chơi `U08-B` và UI `U08-C`, chưa merge/push `origin/main`).*
- **Nền kế thừa:** `U08-A0` (`884fca9a0d6af54d9419b25144627ad4e61a29c0`, nhánh `u08/a0-contracts`, nền `origin/main = e480c87194fd7ff51cb92601c36736ebc0fed02f`).
- **Clone cô lập & nhánh:** `D:\Data\AnimeMMORPG\Artifacts\U08\U08-A1\Source` trên nhánh `u08/a1-backend-core` *(dùng `alternates` + `sparse-checkout` bỏ qua `Docs/U01–U04` & `Evidence`, đã giải nén & xác minh SHA-256 đủ `815/815` tài sản LFS từ kho read-only cục bộ)*.
- **Toolchain cố định (`AGENTS.md §4.5`):** `UE_SDKS_ROOT = D:\Data\AnimeMMORPG\Artifacts\U04\C1\IsolationDiagnostic-01\LocalSDK` (MSVC `14.51.36231`), build với `-NoHotReloadFromIDE`.
- **Dung lượng ổ `D:` còn trống sau đợt:** `132,28 GiB`.

---

## 1. Phạm vi thay đổi đã triển khai trong `U08-A1`

### 1.1. Mở rộng Backend Python stdlib + SQLite WAL (`Backend/U07/`) — Giữ nguyên `schema_version = 1`
- **`Backend/U07/catalog_manifest_v2.json`** *(mới, đồng nhất byte-for-byte với `Docs/U08/catalog_manifest_v2.json`)*: giữ nguyên `catalog_manifest_v1.json` để tương thích ngược; bổ sung `skill_upgrade_rules`, `16` vật phẩm, `7` nhiệm vụ, `4` điểm hồi sinh và `4` archetype quái.
- **`Backend/U07/errors.py`**: bổ sung 4 mã lỗi HTTP `422`: `ERR_INSUFFICIENT_SKILL_POINTS`, `ERR_SKILL_MAX_RANK`, `ERR_WRONG_PROFESSION`, `ERR_QUEST_PREREQ`.
- **`Backend/U07/catalog.py`**: mặc định nạp `catalog_manifest_v2.json` (tự fallback `v1` nếu không truyền path), phân tích `skill_upgrade_rules` và `monster_archetypes`, thêm `upgradeable_skill_pool(profession)` loại trừ đòn đánh thường Cơ Xạ `5000` (`CX_BanThuong`).
- **`Backend/U07/repository.py`**:
  - Bổ sung 4 thao tác giao dịch nguyên tử trong `commit_transaction`: `upgrade_skill` (kiểm tra điểm kỹ năng, trần bậc `3`, đúng nghề, loại trừ `5000`), `respec_skills` (hoàn toàn bộ điểm miễn phí, kiểm tra Safe Zone + Out of Combat phía Server), `equip_item` (kiểm tra slot hợp lệ, đúng nghề, tự động hoán đổi nguyên tử món cũ về túi nếu slot đang có đồ), `claim_overflow_item` (chuyển từ `reward_overflow` về `bag`, trả `422 ERR_INVENTORY_FULL` khi túi `80/80` đầy và bảo toàn món trong `reward_overflow`).
  - Bổ sung kiểm tra tiên quyết chuỗi nhiệm vụ (`ERR_QUEST_PREREQ`) khi chuyển `update_quest` từ chưa nhận sang `active`.
  - Mở rộng biên nhận `commit_transaction` trả đầy đủ trạng thái hậu giao dịch (`skill_ranks`, `respawn_map`, `respawn_anchor_id`, `last_safe_pos_cm`, `items`, `quests`) để UE Server đồng bộ sạch sau mỗi giao dịch.
- **`Backend/U07/tests/test_u08_pve.py`** *(mới)*: 5 cụm kiểm thử `T_U08_B01..T_U08_B05` phủ parity danh mục v2 & giữ nguyên `schema_version = 1`, nâng bậc kỹ năng/respec miễn phí, hoán đổi trang bị nguyên tử/khóa nghề, nhận thưởng tràn kho/từ chối khi kho đầy, chuỗi tiên quyết nhiệm vụ & biên nhận đầy đủ.

### 1.2. Hook C++ tối giản vào `U01/U02/U03/U06/U07` (`0` plugin mới, `0` thay đổi `.uproject`/`Config/`/`Content/`)
- **`Source/AnimeMMORPG/U06/U06SkillTypes.h`**: mở rộng `ResolveForCast(RuleSet, bTagEnhancementActive, int32 SkillRank = 1)` nhân hệ số `1 + 0.12 * (Rank - 1)` (làm tròn half-up) cho sát thương/DoT/hồi máu/khiên **chỉ khi `RuleSet == ERuleSet::PvE` và không phải đánh thường**; bỏ qua hoàn toàn trong `ERuleSet::PvP`.
- **`Source/AnimeMMORPG/U02/U02VitalModel.h`**, **`U02VitalComponent.h/.cpp`**, **`U02CollisionWorld.cpp`**: thêm `BaseCritChance` (mặc định `0.05`), `GetDefense()`, `GetBaseCritChance()`, `ConfigureAuthorityStats(...)`, tham số tùy chọn `AActor* SourceActor` khi áp sát thương/DoT và delegate phía Server `OnAuthorityDamageApplied` / `OnAuthorityDefeated` (phục vụ chia sẻ mục tiêu & hạ quái ở `U08-B`).
- **`Source/AnimeMMORPG/U03/U03ActionModel.h/.cpp`**, **`U02/U02CombatComponent.h/.cpp`**: lưu bảng `SkillRanks`, thêm `SetSkillRanksAuthority` / `GetEffectiveSkillRank` (cưỡng bức trả về `1` trong `ERuleSet::PvP`), và delegate `OnRuleSetChanged` bắn khi chuyển `PvE ↔ PvP`.
- **`Source/AnimeMMORPG/U07/U07PersistenceTypes.h/.cpp`**, **`U07BackendSubsystem.h/.cpp`**: thêm `FU07SkillRankEntry`, trường `SkillRanks` trên `FU07CharacterSnapshot`, factory & JSON codec v2 cho `move_item`, `equip_item`, `claim_overflow_item`, `upgrade_skill`, `respec_skills`, phân tích đầy đủ `FU07TransactionReceipt`, và `ApplyReceiptToServerSession` đồng bộ thẳng về `Snapshot` + `Pawn->U07Identity` + `Pawn->Progress`.
- **`Source/AnimeMMORPG/U01/U01Character.h/.cpp`**, **`U03/U03Encounter.cpp`**: gắn `UU08PlayerProgressComponent* Progress` lên `AU01Character` và nạp dữ liệu đồng bộ trong `CompleteU07PlayerHydration`.

### 1.3. Lõi C++ `Source/AnimeMMORPG/U08/` & Kiểm thử Automation (`Tests/U08CoreTests.cpp`)
- **`Source/AnimeMMORPG/U08/U08PvETypes.h/.cpp`**:
  - `FU08PvECatalog`: danh mục C++ khớp 100% `catalog_manifest_v2.json` (`16` vật phẩm, `6` nhiệm vụ U08, `4` archetype quái, `4` điểm hồi sinh, bảng XP cấp `1–10`).
  - `ComputeEffectiveStats(...)`: tính chỉ số PvE (`+50 MaxHP`, `+0.04 Attack`, `+2 Defense` mỗi cấp > 1 + cộng trang bị đang mặc hợp nghề, `0%` tác động tốc chạy/tốc đánh); trong `ERuleSet::PvP` cưỡng bức chuẩn hóa về `1000 HP / 1.0 Attack / 0 Def / 5% Crit` (`0%` rò rỉ PvE sang PvP).
  - `EvaluateQuestShareEligibility(...)`: luật chia sẻ mục tiêu `<= 3000 cm` (`30 m`), cùng instance, còn sống, ngoài Safe Hub, cùng tổ đội hoặc có gây sát thương hợp lệ.
  - `FormatUserErrorMessage(...)`: định dạng thông báo lỗi tiếng Việt có tiền tố phi-màu-đơn-thuần (`[KHO DAY]`, `[KHO THUONG]`, `[THIEU DIEU KIEN]`, `[MAT KET NOI]`, `[NGOAI TAM 30m]`, ...) và tự động lọc sạch token/bí mật máy chủ.
- **`Source/AnimeMMORPG/U08/U08PlayerProgressComponent.h/.cpp`**: thành phần replicate riêng tư `COND_OwnerOnly` giữ trạng thái cấp/XP/điểm kỹ năng/bậc kỹ năng/kho đồ/nhiệm vụ/checkpoint/nhóm tạm/banner lỗi; tự động lắng nghe `Combat->OnRuleSetChanged` và `OnBuildSwitchCommitted` để tính lại `Vital` ngay lập tức.
- **`Source/AnimeMMORPG/Tests/U08CoreTests.cpp`**: 3 bài Automation mới (`AnimeMMORPG.U08.A1.CatalogAndProgressionMath`, `AnimeMMORPG.U08.A1.PvEStatsZeroLeakIntoPvP`, `AnimeMMORPG.U08.A1.PersistenceCodecV2AndErrorFormat`).

---

## 2. Bằng chứng Build & Kiểm thử (Lưu nguyên cả lượt lỗi trước khi sửa)

### 2.1. Backend Unit Tests (Python 3.13.9 stdlib + SQLite 3.50.4 WAL, `-W error`)
- **Lượt 1 (thất bại do shell):** PowerShell 5.1 đặt `$ErrorActionPreference = 'Stop'` làm dừng sớm khi `unittest` ghi dòng tiến độ đầu tiên ra `stderr` (không phát sinh lỗi code Python).
- **Lượt 2 (`backend-test-2.log`, PASS):**
  - Lệnh: `python -W error -m unittest discover -s Backend\U07\tests -p "test_*.py" -v`
  - Kết quả: **`Ran 15 tests in 11.851s — OK`** (**`15 / 15` PASS**, `0` fail, `0` warnings: `10/10` U07 giữ nguyên + `5/5` U08 mới `T_U08_B01..T_U08_B05`, `exit 0`).

### 2.2. Build `AnimeMMORPGEditor Win64 Development` (`LocalSDK` MSVC `14.51.36231`)
- **Lượt đầu (`build-editor-2.log`, PASS):** Build sạch toàn bộ thay đổi U08-A1 trong `121,21s`, `exit 0`, `0` lỗi biên dịch, `0` cảnh báo mới trong mã nguồn U08.
- **Lượt tăng dần sau sửa test (`build-editor-3.log`, PASS):** Biên dịch lại `U08CoreTests.cpp` + link `UnrealEditor-AnimeMMORPG.dll` trong `14,79s`, `exit 0`.
- **SHA-256 `Binaries/Win64/UnrealEditor-AnimeMMORPG.dll`:** `185cbefdea486d3c534cf3d50aac186e07f1e4400899567eb3c5377528c1af90`.

### 2.3. Full UE Automation Suite (`UnrealEditor-Cmd.exe -NullRHI`)
- **Lượt 1 (`Automation-1` — bảo lưu trung thực kết quả lỗi):**
  - Kết quả: **`170 / 171` PASS, `1` FAIL** (`168/168` U00–U07 PASS; `2/3` U08.A1 PASS; `AnimeMMORPG.U08.A1.PvEStatsZeroLeakIntoPvP` FAIL vì test dựng `UWorld` trần chưa chạy `FTestWorldWrapper::BeginPlayInTestWorld()` nên `Combat::BeginPlay()` chưa khởi tạo `Model`).
  - Khắc phục: chuyển `U08CoreTests.cpp` sang dùng `FTestWorldWrapper` + `AGameModeBase` + `BeginPlayInTestWorld()` tương tự `U07PersistenceTests.cpp`.
- **Lượt 2 (`Automation-2` — PASS toàn bộ):**
  - Kết quả: **`171 / 171` PASS (`85` Succeeded + `86` SucceededWithWarnings, `0` Failed, `0` NotRun, tổng `15,39s`, `exit 0`)**:
    - Hồi quy `U00–U07`: **`168 / 168` PASS** (`0` fail).
    - Bài mới `U08.A1`: **`3 / 3` PASS** (`CatalogAndProgressionMath` `0` warn/err, `PersistenceCodecV2AndErrorFormat` `0` warn/err, `PvEStatsZeroLeakIntoPvP` `6` warn chuẩn NullRHI không mesh / `0` err).
- **Vệ sinh cấu hình sau khi chạy `UnrealEditor-Cmd`:** `UnrealEditor-Cmd` tự chèn dòng `SecurityToken=...` vào `Config/DefaultEngine.ini` trong clone cô lập; đã hoàn nguyên `Config/DefaultEngine.ini` về nguyên bản trước khi commit để đảm bảo **`0` thay đổi `.uproject`/`Config/`/`Content/`**.

---

## 3. Bảo toàn môi trường gốc & Điểm dừng review trước `U08-B`

- **Checkout gốc `D:\Data\AnimeMMORPG`:** nguyên vẹn `HEAD = 08da7811bbf877b99d97a2452c7bf6e8e5079447` cùng đúng 7 mục cục bộ ban đầu (`M AnimeMMORPG.uproject`, `M Config/DefaultEngine.ini`, 3 bản vá `.cpp` playtest, `?? Docs/Maintenance/`, `?? Scripts/Maintenance/`).
- **Tiến trình `UnrealEditor` gốc & bằng chứng `Artifacts\U04`–`U07`, `U08-A0`:** hoàn toàn không bị chạm tới.
- **Bước kế tiếp sau khi người dùng duyệt `U08-A1`:** triển khai đợt **`U08-B`** (`u08/b-world-ai-quests`) — tạo map blockout `L_U08_PvESlice` qua Commandlet cô lập (`4/4` Smoke), triển khai `UU08PvEWorldSubsystem` + 4 archetype quái AI (`U08_MELEE`, `U08_RANGED`, `U08_MOBILE`, `U08_ELITE`) + 6 nhiệm vụ `Q_U08_01..06` + Drop/Loot/Checkpoint/Hồi sinh/Tổ đội chia sẻ mục tiêu `<= 30 m` + Automation `U08.B` & đóng gói Win64.

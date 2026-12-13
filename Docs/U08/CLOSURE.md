# Hồ sơ khép U08 (`CLOSED ON MAIN` · 2026-12-13)

**U08 (Vòng PvE đầu tiên: `U08.01`, `U08.03`, `U08.04`, `U08.05`, Checkpoint/Chết/Hồi sinh trong `U08.06`, và `U08.07`; hạng mục `U08.02` 6 nhiệm vụ cùng chia sẻ mục tiêu nhiệm vụ trong `U08.06` được hoãn `DEFERRED` theo quyết định `U08-Q6` đã được người dùng phê duyệt) đã hoàn tất trọn vẹn cả 4 đợt cô lập (`U08-A0`, `U08-A1`, `U08-B`, `U08-C`) và vượt qua mọi cổng kiểm chứng kỹ thuật.** [Roadmap](../ROADMAP.md) · [Quyết định U08-Q1..Q6](DECISIONS.md) · [Hợp đồng U08](CONTRACTS.md) · [Báo cáo U08-C](REPORT-C.md)

**U09 chưa bắt đầu** (nhánh `u08/closure-final` đã được phê duyệt kiểm toán tiền-push và đồng bộ fast-forward `--atomic` kèm đối tượng Git LFS `L_U08_PvESlice.umap` lên `origin/main` với `0` thay đổi C++/Content/Config so với mốc binary kiểm chứng `653f34ea`).

---

## 1. Danh tính nguồn & binary kiểm chứng cuối U08

- **Nền `origin/main` (U07 đã khép):** `e480c87194fd7ff51cb92601c36736ebc0fed02f` (`168/168` Automation PASS, `10/10` Backend PASS, `3/3` Smoke PASS).
- **Toolchain cố định:** UE `5.8.4` (`CL 58902052`), `LocalSDK` MSVC `14.51.36231` (compiler `14.51.36260`), Windows SDK `10.0.26100.0`, Python `3.13.9` stdlib + SQLite `3.50.4` WAL (`0` plugin UE mới, `0` gói Python bên thứ ba).
- **Source/Binary commit kiểm chứng cuối U08 (`u08/c-ui-e2e-closure`):** **`653f34eab7f5660e1f70aba0e18dad97b4c18dc0`**
  - **Tài sản LFS:** **`816 / 816`** tệp xác minh SHA-256 (`815` tệp gốc + `1` bản đồ mới `Content/AnimeMMORPG/Maps/L_U08_PvESlice.umap`, `131.893 B`, `oid sha256: cef848ce77f608a9b9615e6950ef7667abbf6eee652a844a99d0b505738378b4` lưu dưới dạng Git LFS pointer sạch).
  - **Cấu hình:** `0` thay đổi `.uproject`, `0` thay đổi `Config/DefaultEngine.ini`, chỉ bổ sung 1 mục map thứ 4 (`L_U08_PvESlice`) trong `Config/DefaultGame.ini` ở `U08-B`.
  - **Editor Win64 Development (`U08-C/build-editor-6.log`, `exit 0`):** `UnrealEditor-AnimeMMORPG.dll` SHA-256 **`b74c454050b3d731fdfc6e58d1e28814d0cd0d3724f1e3dda32c21238e3532b4`**.
  - **Game Win64 Development (`U08-C/build-game-2.log`, `exit 0`):** `AnimeMMORPG.exe` SHA-256 **`8545be1aa36061693852c6eeb6b162cfac0680375f910a2cf7e2b56a94d2dd52`**.
  - **Package Win64 (`U08-C/package-2.log`, `BuildCookRun` 4 map, `exit 0`):** **`48` tệp (`1.046,96 MB`)**, `Package-2/Windows/AnimeMMORPG/Binaries/Win64/AnimeMMORPG.exe` khớp nguyên byte `8545be1a...`, launcher `Package-2/Windows/AnimeMMORPG.exe` SHA-256 `de088f5191b0cdba77e47f71fbae8321fe128c6edde75975a34037f432a5272e`, **`0` tệp Backend/DB và `0` bí mật** trong cây Package (`Smoke-3/package-audit.json`).
  - **Smoke 4 map đóng gói (`U08-C/Smoke-3`):** **`4 / 4 PASS`** (`L_Boot` `3,55 s`, `L_CharacterCombatLab` `3,36 s`, `L_NetworkLab` `3,34 s`, `L_U08_PvESlice` `3,35 s`; `exitCode = 0`, `worldLoaded = true`, `cleanExit = true`, `u07LogLines = 0`).
  - **Full Automation (`U08-C/Automation-4` trên DLL cuối):** **`177 / 177 PASS`** (`0` fail, `0` notRun: `168` U00–U07 + `3` U08.A1 + `4` U08.B + `2` U08.C; `15,12 s`).
  - **Backend Unit Tests (`U08-C/backend-test-3.log`):** **`15 / 15 PASS`** (`10` U07 + `5` U08, `0` warnings dưới `-W error`).
  - **Live E2E (`U08-C/E2E-8`):** **`7 / 7 GATES PASS`** (`1m00s`, `13` giao dịch `committed` `state_version = 13`, `99` bút toán `asset_ledger_entries`, `0` rò rỉ bí mật trên `31` tệp).
- **Commit khép tài liệu (`u08/closure-final` → `origin/main`):** Chỉ bổ sung/cập nhật tài liệu (`Docs/U08/REPORT-C.md`, `Docs/U08/CLOSURE.md`, `Docs/ROADMAP.md`), **`0` thay đổi C++/Content/Config**; danh tính binary kiểm chứng giữ nguyên `653f34ea`.

---

## 2. Đối chiếu hạng mục `U08.01–U08.07` & Cổng thoát Roadmap

| Hạng mục / Cổng Roadmap | Phán định | Bằng chứng chính & phạm vi xác minh |
| :--- | :---: | :--- |
| **Review kiến trúc tiền `U08.01`** | **ĐẠT (`U08-Q1..Q6`)** | Chốt bản đồ blockout độc lập `L_U08_PvESlice`, 4 archetype quái thuần C++ kế thừa `AU03Monster`/`UU02CollisionWorld` giữ Zero Rewind (`D1`), tách bạch chỉ số PvE/PvP (`0%` rò rỉ vào `ERuleSet::PvP`), catalog v2 tương thích ngược v1 (`schema_version = 1` không đổi), và điều chỉnh phạm vi `U08-Q6`. [DECISIONS.md](DECISIONS.md) · [CONTRACTS.md](CONTRACTS.md) |
| **U08.01** Một trung tâm, một vùng nhỏ, ba quái thường (cận chiến / tầm xa / cơ động) và một tinh anh | **ĐẠT** | Bản đồ `L_U08_PvESlice.umap` (`UU08BuildPvESliceCommandlet`, 4 map cooked & `4/4` Smoke PASS), Trung tâm An toàn (`SafeZone`, Checkpoint Cổng Trung Tâm, Rương Kho 160 ô), Trạm Tiền Đồn + 3 loại quái thường (`U08_MELEE`, `U08_RANGED` bắn projectile `FCombatEntityWorld`, `U08_MOBILE` lướt) + 1 Tinh Anh (`U08_ELITE` 3 kỹ năng telegraph đỏ/vàng). Kiểm chứng qua `U08.B.FourMonsterArchetypesAndSkills`, `U08.B.CheckpointDeathRespawnAndMapAsset` & `E2E-7`. |
| **U08.02** Sáu nhiệm vụ giới thiệu di chuyển, đánh, phòng thủ, kỹ năng, trang bị và tổ đội | **`DEFERRED` (`U08-Q6`)** | Hoãn theo yêu cầu người dùng trước đợt `U08-B` (tương tự cơ chế `U04-C2 DEFERRED`) để mở lại tại `U10` / `U14.01`. Hạ tầng lưu trữ nhiệm vụ `character_quests`, kiểm tiên quyết `ERR_QUEST_PREREQ` và định nghĩa `Q_U08_01..06` trong `catalog_manifest_v2.json` đã hoàn thiện & được kiểm thử sẵn (`15/15` Backend PASS). |
| **U08.03** Tiến trình cấp 1–10, XP, lên cấp và nâng kỹ năng | **ĐẠT** | Trần cấp 10 (`xp_to_next_level` 1→10), `+1 SP`/cấp từ cấp 2, nâng bậc kỹ năng `1→3` (`upgrade_skill`), phân lại điểm miễn phí tại Khu An Toàn (`respec_skills`), cách ly 100% chỉ số PvE khỏi `ERuleSet::PvP` (`U08.A1.CatalogAndProgressionMath`, `U08.A1.PvEStatsZeroLeakIntoPvP`, `U08.C.InventorySkillAndRespawnWidgets`, `E2E-7` lên `Lv.3` & nâng `4001` lên Bậc 2 qua Backend thật). |
| **U08.04** AI phát hiện, tiếp cận, đánh, rút về/reset | **ĐẠT** | Máy trạng thái `Idle → Chase → Attack → Returning → Defeated` trong `AU08PvEMonster`, phát hiện theo tầm nhìn/bán kính, telegraph rõ trước khi ra đòn, rút về khi vượt bán kính leash hoặc người chơi chạy vào Khu An Toàn, bất khả xâm phạm khi đang rút về và phục hồi đủ HP + xóa thù hận khi về vị trí gốc (`U08.B.AILeashResetAndSafeZoneProtection`). |
| **U08.05** Drop, nhặt đồ, kho và kho nhận thưởng khi đầy | **ĐẠT** | Rơi vàng + vật phẩm gắn `IdempotencyKey` xác định (`drop:<mob>:<gen>:char:<cid>`), nhặt `[G]` với `allow_overflow = false` từ chối sạch khi túi `80/80` (`ERR_INVENTORY_FULL` / `[KHO DAY]`, giữ nguyên đồ trên đất), thưởng Tinh Anh dùng `allow_overflow = true` tự chuyển vào `reward_overflow` (`[KHO THUONG]`), Rương Kho `160` ô + đeo trang bị `8` ô + giao diện `[I]` 4 tab (`U08.B.DropBagFullOverflowAndBankSwap`, `U08.C.InventorySkillAndRespawnWidgets`, `E2E-7` cổng `E2–E3`). |
| **U08.06** Checkpoint, chết/hồi sinh và chia sẻ mục tiêu nhiệm vụ đúng điều kiện | **ĐẠT** *(Checkpoint & Chết/Hồi sinh)* · **`DEFERRED`** *(chia sẻ nhiệm vụ — `U08-Q6`)* | Lưu Checkpoint `U08_HUB_GATE` / `U08_FIELD_OUTPOST` lên SQLite (`update_respawn`), chết khóa điều khiển & tự hiện màn hình `UU08RespawnWidget`, hồi sinh về đúng Checkpoint sau cooldown `5 s` authority với `0` lệnh quản trị (`U08.B.CheckpointDeathRespawnAndMapAsset`, `E2E-7` cổng `E4–E5`). Hàm thuần đánh giá phạm vi chia sẻ `30 m` (`EvaluateQuestShareEligibility`) đã kiểm thử sẵn ở `U08.A1` và giữ chờ nối sang Party `U09.01` / Quest khi mở lại `U08.02`. |
| **U08.07** UI lỗi rõ khi thiếu điều kiện, đầy kho hoặc mất mạng | **ĐẠT** | `FormatUserErrorMessage` + `UU08PlayerProgressComponent` + `U08PvEHUD` + `UU08InventoryWidget` hiển thị thông báo tiếng Việt có tiền tố phi-màu sắc rõ ràng (`[KHO DAY]`, `[KHO THUONG]`, `[THIEU DIEU KIEN]`, `[MAT KET NOI]`) và lọc sạch `100%` bí mật (`U08.C.ErrorBannerAndDisconnectRedaction`, `E2E-7` cổng `E3` `[KHO DAY]`, cổng `E6` `[MAT KET NOI]` khi ngắt Backend, cổng `E7` `0` rò rỉ trên `31` tệp). |
| **Cổng U08** Vòng đánh → thưởng → chỉnh build → thử thách mới; thoát/vào tiếp tục được không cần lệnh quản trị | **ĐẠT** *(theo phạm vi `U08-Q6`)* | Chứng minh trực tiếp bằng **`E2E-7` (`7/7` GATES PASS)**: đánh quái thường & Tinh Anh → nhận XP/vàng/đồ/kho thưởng tràn → cất Rương Kho → đeo Nhẫn Tinh Anh → nâng bậc kỹ năng → chết & hồi sinh tại `U08_FIELD_OUTPOST` → thoát Client #1 & vào lại Client #2 nạp nguyên vẹn 100% từ SQLite WAL (`0` lệnh quản trị). |

---

## 3. Minh bạch lịch sử failed/invalid runs toàn giai đoạn `U08` (bảo toàn 100%)

1. **`U08-A1`:** `Automation-1` (`170/171`, `PvEStatsZeroLeakIntoPvP` thiếu `FTestWorldWrapper::BeginPlayInTestWorld()`) → sửa sạch `171/171` tại `Automation-2`.
2. **`U08-B`:** `build-editor-1.log` (lệch tên trường struct ban đầu, sạch ở `build-editor-2..3.log`); `Automation-1` (`174/175`, `SpawnHeadlessFloor` thiếu `SetMobility(Movable)`, sạch `175/175` ở `Automation-2`); `Smoke-1` (gọi nhầm launcher ngoài trong sandbox, sạch `4/4` ở `Smoke-2`).
3. **`U08-C`:** `build-editor-1..2.log` (sửa kiểu con trỏ `UTextBlock` & cảnh báo `C4458`, sạch ở `build-editor-3..6.log`); `Automation-1` (`175/177`, gắn `ULocalPlayer` cho widget test & bổ sung ánh xạ `ERR_SAFE_ZONE_REQUIRED`/`ERR_UNAUTHORIZED`, sạch `177/177` ở `Automation-2..4`); `E2E-1..E2E-6` (4 lỗi harness + 1 lỗi thực `tx_type`/`HandleMoveItem` đã vá ở `build-editor-5.log` + tách `u08_fill_bag` ≤ 64 ops → sạch `7/7` ở `E2E-7` và **`E2E-8`** trên bản đã gia cố `653f34ea`); `backend-test-2.log` (thiếu `-t .`, sạch `15/15` ở `backend-test-3.log`); `Smoke-1` (bị sandbox chặn GUI Win32, sạch `4/4` ở `Smoke-2` và **`Smoke-3`**).

---

## 4. Danh mục niêm phong SHA-256 các đợt `U08`

| Đợt (`Artifacts/U08/...`) | Nhánh & Commit | `hashes.json` SHA-256 | Vai trò |
| :--- | :--- | :--- | :--- |
| `U08-A0` | `u08/a0-contracts` (`884fca9a`) | `c00329a5d43f1416675ed87578adf8d9b54d59f216f43d6048d94a49eede680d` | Quyết định `U08-Q1..Q5`, `CONTRACTS.md`, `PVE_CONTENT_SPEC.md`, `catalog_manifest_v2.json`, `TEST-MATRIX.md`, `REPORT-A0.md` |
| `U08-A1` | `u08/a1-backend-core` (`d9cb1d72`) | `61751a8c128cd5e43e1dc4031fa9fe17a9c32da806a937d802c4bbd47c1210bb` | Backend v2 (`upgrade_skill`, `respec_skills`, `equip_item`, `claim_overflow_item`), `U08PvETypes`, `U08PlayerProgressComponent` (`15/15` Backend, `171/171` Auto) |
| `U08-B` | `u08/b-world-ai-loop` (`d33c375d`) | `4d1b5d07d8867017e3783ae84a06944743f1470de0f26839dc8ef30112819c8e` | `U08-Q6` deferral, AI 4 archetype & 7 kỹ năng, `L_U08_PvESlice.umap` (LFS), Checkpoint/Storage/Drop (`175/175` Auto, Package + `4/4` Smoke) |
| `U08-C` | `u08/c-ui-e2e-closure` (`653f34ea` / `31ff6700`) | `fd9e47a1ed9b286e6e0b740924f96524403c6f96ae53816b92046cd1f7e083d3` | UI thuần C++ (`[I]`, `[K]` nâng bậc, Hồi sinh, HUD `[G]`, banner lỗi), vá tích hợp Server↔Backend + gia cố tiền-push, **`177/177` Auto**, **`15/15` Backend**, **`7/7` Live E2E**, **Package + `4/4` Smoke**, Hồ sơ khép `U08` (`48` tệp niêm phong) |
| `U08-Push-01` | `u08/closure-final` → `origin/main` | *(chứng thực push)* | Xem `Artifacts/U08/U08-Push-01/REPORT.md` — Push `--atomic` fast-forward + tải đối tượng LFS `L_U08_PvESlice.umap` (`cef848ce...`) lên `origin/main` + `origin/u08/closure-final` |

---

## 5. Điểm bàn giao sang `U09` (chưa bắt đầu)
- Nền `U08` đã sẵn sàng trực tiếp cho `U09 — Dungeon bốn người và PvP 1v1`:
  - Tách bạch tuyệt đối `ERuleSet::PvE` vs `ERuleSet::PvP` (`0%` rò rỉ chỉ số cấp/trang bị/bậc kỹ năng PvE sang PvP — hỗ trợ thẳng `U09.07`).
  - Giao dịch nguyên tử `allow_overflow = true`, `IdempotencyKey` xác định và Checkpoint/Respawn server-authoritative tái dùng trực tiếp cho thưởng cá nhân 1 lần và checkpoint/wipe Dungeon (`U09.03`).
  - Khung nhiệm vụ `U08.02` & chia sẻ mục tiêu (`EvaluateQuestShareEligibility`) giữ trạng thái `DEFERRED` rõ ràng để mở lại ở `U10` / `U14.01` khi cần.

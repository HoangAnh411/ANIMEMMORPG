# U09 — Báo Cáo Khép Giai Đoạn `Dungeon Bốn Người và PvP 1v1` (`CLOSED ON MAIN`)

- **Ngày khép:** `2026-12-14`
- **Trạng thái tổng thể:** **`CLOSED ON MAIN`** *(Toàn bộ `U09.01`–`U09.07` và Cổng thoát `U09` đã hoàn thành, kiểm chứng đầy đủ qua `4` đợt `U09-A0` -> `U09-A1` -> `U09-B` -> `U09-C` trên clone cô lập và đồng bộ lên `origin/main` qua `U09-Push-01`; commit khép `u09/closure-final` chỉ cập nhật tài liệu với `0` thay đổi C++/Content/Config).*
- **Chuỗi nhánh & commit cô lập (nền `origin/main = d94dfee06b193cc88f3211a79eec1a3d92b5b9d8`):**
  1. `U09-A0` (`u09/a0-contracts`, `ea4f84e69c6992aa95d6658d4a793123aaa8e47c`): `CONTRACTS.md`, `DECISIONS.md` (`U09-Q1..Q6`), `DUNGEON_PVP_SPEC.md`, `catalog_manifest_v3.json`, `TEST-MATRIX.md`.
  2. `U09-A1` (`u09/a1-party-instance-core`, `1b92e42ccbdc6d06049eebd58e899184ec8cff44`): Backend `U09CoordinationService` (Party `1..4`, Queue 1v1 FIFO, Instance Registry, Reconnect Join Ticket `v1`), lõi C++ `U09Types`, khóa `ERR_FORBIDDEN_IN_PVP`, `ScrubAllEffectsAndResetForPvP`, Backend **`25/25` PASS** & Automation **`181/181` PASS**.
  3. `U09-B` (`u09/b-dungeon-4p-solo`, `24222c7c3c0e6730b7d1f8f9d0462fd17f4a4480`): Bản đồ `L_U09_DungeonSlice.umap`, `AU09DungeonGameMode`, `UU09DungeonWorldSubsystem`, Boss `AU09DungeonBoss` (`U09_BOSS_CORE_WARDEN`, 3 cơ chế + Thanh Thế), Cứu đồng đội `5 s / 30% HP` & Khóa giao tranh Boss, Wipe/Reset, `StorySolo`, Thưởng cá nhân idempotent, `5/5` Map Smoke & Automation **`186/186` PASS**.
  4. `U09-C` (`u09/c-pvp-1v1-and-e2e`, `aae6bc8a231b3665c6c36cf19e7127db4853e0b5`): Bản đồ `L_U09_PvPArena.umap`, `AU09PvPGameMode`, `UU09PvPMatchSubsystem`, Chết đồng thời `U09-Q3`, Bảo toàn Pawn khi disconnect & Reconnect đúng Pawn, 4 lớp cô lập PvE ↔ PvP + trả về PvE hợp lệ, `UU09PvPResultWidget`, Automation **`192/192` PASS**, Package Win64 **`48` tệp / `1.049,92 MB`**, **`6/6` Map Smoke PASS**, Live E2E **`E2E-13` `4/4` cổng PASS (`0` rò rỉ bí mật)**.

## Bằng Chứng Niêm Phong (`SHA-256`)

- `Artifacts\U09\U09-A0\hashes.json`: `9eedeca24a376da06be1b682601ea94fc4e660c0aa1b8354dc613d704d73821a`
- `Artifacts\U09\U09-A1\hashes.json`: `7db1305d87eb042ed9a1d76d8392f3a589bf3f479af8710d7d979e734138a152`
- `Artifacts\U09\U09-B\hashes.json`: `f8339916f72d98580327c856d5d8b88df0f1f9cc085e2880c1d0d3578b150c7d`
- `Artifacts\U09\U09-C\hashes.json`: `3ff4f815994ce3ec8a6891ee7c5bb9ef22daed37fe8dc6b8f5353b1c7fbf5248`
- Git LFS `Content/AnimeMMORPG/Maps/L_U09_DungeonSlice.umap`: `oid sha256:807ccac1cc7c5090dd32e86e82ec8fab2652309b65ef7690313ee7d8ad03e9ff` (`82.669 B`)
- Git LFS `Content/AnimeMMORPG/Maps/L_U09_PvPArena.umap`: `oid sha256:1be5f3ff8e56bbae35f9377346f435479f87fccbc3d527ecfb9c59a0bfff5b15` (`61.933 B`)

---

## Đối Chiếu Yêu Cầu & Cổng Thoát `U09` (`Docs/ROADMAP.md`)

| Mục | Nội dung Roadmap | Trạng thái | Bằng chứng xác thực |
| :--- | :--- | :---: | :--- |
| `U09.01` | Mời/rời/giải tán tổ đội, instance & kết nối lại đúng phiên | **`[x]`** | `Backend/U07/coordination.py` (`T_U09_B02..B08`), `U09-C1` client #3 reconnect vào đúng `inst_c99f...` |
| `U09.02` | Dungeon 3 phòng (quái, tinh anh, boss 3 cơ chế; mọi tổ hợp 2 nghề) | **`[x]`** | `L_U09_DungeonSlice.umap`, `AU09DungeonBoss`, `BossThreeMechanicsAndBothClasses`, `U09-C1` |
| `U09.03` | Cứu đồng đội `5s/30% HP`, khóa Boss, checkpoint, wipe/reset, thưởng 1 lần | **`[x]`** | `Revive5sInterruptAndBossLock`, `WipeResetCleanAndIdempotentClear`, `U09-C1` (`1x` clear key & `reward_overflow`) |
| `U09.04` | Bản cốt truyện một người (`StorySolo`), chỉnh encounter & thưởng thấp hơn | **`[x]`** | `StorySoloScalingAndLowerReward`, `U09-C2` (`Boss 6300 HP`, `300 XP / 120 Gold / 1 Core`) |
| `U09.05` | Ghép 1v1 không xếp hạng, chuẩn hóa build, cấm đồ ngoài trận | **`[x]`** | `T_U09_B05`, `PvPPrepBuildTempAndZeroPvELeak`, `U09-C3` (`1000 HP`, `ERR_FORBIDDEN_IN_PVP`) |
| `U09.06` | Đủ nhánh bắt đầu/kết thúc/hòa/chết đồng thời/bỏ trận/reconnect | **`[x]`** | `PvPOutcomeKOAndTimeoutDrawWin`, `PvPSimultaneousKOAndForfeit`, `PvPDisconnectVulnerableAndReconnect`, `U09-C3` (`750 HP` reconnect) |
| `U09.07` | Ngăn buff/chỉ số PvE lọt vào PvP; bảng kết quả Dungeon & 1v1 dễ hiểu | **`[x]`** | `PreMatchScrubAndValidPvEStateRestore`, `ResultWidgetsPvPAndDungeon`, `U09-C3` (`1380 HP` + `build_revision` `[2,2]`) |
| **Cổng thoát `U09`** | **4 client thật hoàn thành Dungeon, thưởng đúng; trận 1v1 kết thúc & trả nhân vật về trạng thái hợp lệ** | **`[x]` PASS** | **`Automation-4` `192/192` + `Backend` `25/25` + `Smoke-3` `6/6` + `E2E-13` 4-client Dungeon & 2-client PvP 1v1 (`0` bí mật)** |

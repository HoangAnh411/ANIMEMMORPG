# Quyết Định Kiến Trúc & Phạm Vi U06 (`Q1–Q6`, `D1`, `D6`)

Tài liệu này ghi nhận toàn bộ quyết định đã được người dùng phê duyệt xuyên suốt giai đoạn **U06 (Kỹ năng & Hai nghề bản thử: Kiếm Vũ và Cơ Xạ)** làm chuẩn bất biến cho U07–U10.

---

## 1. Sáu quyết định kiến trúc tiền `U06.01` (`Q1–Q6`)

1. **Q1 — Giữ & mở rộng lõi Data-Driven Authority Combat (KHÔNG chuyển sang Unreal GAS):**
   - Mở rộng trực tiếp trên nền `U02`/`U03` (`FTimelineModel`, `FDefenseState`, `FVitalModel`, `FResolveLedger`, `UU02CollisionWorld`, `UU01CharacterMovement`).
   - Bảo toàn 100% bất biến U00–U05: đồng hồ `SimulationTime` tại `DrainAt`, Zero Rewind, `IgnoreRootMotion`, và toàn bộ `146/146` bài hồi quy U00–U05 PASS ở mọi đợt.
2. **Q2 — Thuần C++ (`FName` + enum/bitmask + `UDataAsset`), `0` plugin/module mới:**
   - Không sửa `AnimeMMORPG.uproject` hay `AnimeMMORPG.Build.cs` để nạp thêm plugin/framework ngoài.
3. **Q3 — Cơ chế Cơ Xạ & ranh giới nghề cứng (`U06.08`):**
   - Băng đạn `8` viên, tự nạp khi bắn (`LMB`) ở `0` đạn, nạp chủ động phím `C` (rebind được trong `Settings v3`), giữ `RMB` = Ngắm (`FOV 72°`, đi `2,5 m/s`, `AimSteady` sau `0,25 s`).
   - **Khóa cứng ở authority:** Cơ Xạ có `bHasGuard = false, bHasParry = false` (`ECommand::Guard` trả `EAdmission::Unsupported`); toàn bộ đạn/lựu đạn/bẫy/vùng có `bParryable = false`.
4. **Q4 — Bộ 20 kỹ năng gốc & 4 Biến Thức bản làm việc tạm thời (data-driven):**
   - Triển khai đủ 29 định nghĩa (`14` Kiếm Vũ + `15` Cơ Xạ gồm `CX_BanThuong`) theo [SKILLS_SPEC.md](SKILLS_SPEC.md) trên kiến trúc data-driven để dễ điều chỉnh hoặc thay mới về sau mà không sửa lõi combat.
5. **Q5 — Không gian Safe Zone & Luyện đấu 1v1 (`Sparring`):**
   - Đặt Safe Zone rõ ràng tại `L_CharacterCombatLab` và `L_NetworkLab?U06Sparring=1` (`bInSafeZone && OutOfCombat >= 10 s`).
   - Tách riêng chế độ `AU06SparringArena` trên sàn sạch `(14000, -1200)` của `L_NetworkLab`, độc lập 100% với 4 station PvE của `AU03Encounter`.
6. **Q6 — Trình bày blockout kỹ thuật:**
   - Vũ khí hình khối (`SwordRoot ↔ RifleRoot`), `IgnoreRootMotion`, telegraph depth-tested không chỉ dựa vào màu (khung nét đôi xuyên đỡ, tia cảnh báo bắn tỉa, vòng nét đứt/liền + dấu X bẫy, tâm ngắm co giãn + khung vuông `AimSteady`). Art anime tiếp tục `DEFERRED` sang `U14`.

---

## 2. Xử lý hai quyết định kế thừa từ U05 (`D1` & `D6`)

### D1 (`U05.06`) — Chính sách bù trễ cho bắn đạn Cơ Xạ
- **Kết luận chốt cho U06–U10:** **Giữ nguyên Server-Authoritative Bảo Thủ (Zero Rewind)**, không bổ sung lag-compensation rewind ở giai đoạn hiện tại.
- **Căn cứ thực nghiệm (`U06-C / RTTMatrix-4`):** Trên Dedicated Server + 2 Client với RPC bắn thật qua UDP trễ tại `RTT 42,97 / 71,32 / 116,62 ms` (`3/3` PASS, 100% đồng thuận 3 vai trò):
  - Ở cự ly `12 m` trên đích chạy ngang `5 m/s`, thời gian vật lý của đạn (`0,12 s` startup + `0,33 s` bay ở `36 m/s` = `0,45 s`, dịch ngang `2,25 m`) lớn gấp `~4×` độ trễ RTT `120 ms` (`~0,60 m`).
  - Khi ngắm đón đầu theo quỹ đạo đạn, biên dung sai hurtbox + đạn (`±45 cm` ≈ `±90 ms`) cho phép bắn trúng ổn định trên cả 3 mức RTT, trong khi Zero Rewind bảo đảm `0` phát trúng hồi tố khi Kiếm Vũ né `Shift` đúng nhịp cảnh báo `CX_XuyenGiap`.

### D6 — Playtest cảm giác phím vật lý tay người thật (`LLKHF_INJECTED = 0`) ở RTT `~120 ms`
- **Ghi nhận minh bạch:** Trong quá trình khép U06, **`0` phiên bấm phím vật lý tay người thật (`LLKHF_INJECTED = 0`) được thực thi tự động hay giả lập** (không bao giờ giả mạo input phần cứng).
- **Hạng mục đã bàn giao & bảo lưu:** Toàn bộ bộ công cụ playtest 1 lệnh ở RTT `~120 ms` (`Artifacts/U06/U06-D/PlaytestKit/Play-U06-Sparring-RTT120.ps1`, bộ ghi nhận phần cứng chỉ đọc `Record-PhysicalInput-D6.py`, và `PLAYTEST-CHECKLIST-D6.md`) đã được hoàn thiện và kiểm chứng hạ tầng `L_NetworkLab?U06Sparring=1?Ruleset=PvP` qua `SparringNet-3` (`6/6` PASS). Phiên chơi tay người thật được bảo lưu để người dùng chạy bất kỳ lúc nào (và bắt buộc tổng hợp trong phản hồi bản thử kín **U10**).

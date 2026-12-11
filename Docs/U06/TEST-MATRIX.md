# U06 — Ma Trận Kiểm Thử & Cổng Nghiệm Thu (`U06-A1` → `U06-D`)

Mọi đợt code U06 đều chạy **full hồi quy 146/146 bài Automation U00–U05** (0 fail) cộng thêm bộ bài kiểm thử tương ứng bên dưới trên clone cô lập từ `origin/main`, kèm raw logs, `hashes.json` và bảo toàn toàn bộ failed/invalid runs.

---

## 1. Đợt `U06-A1` — Lõi Data-Driven (`U06.01`)

| Mã Test (`AnimeMMORPG.U06.A1.*`) | Nội dung kiểm chứng bắt buộc |
| :--- | :--- |
| `DataDrivenDefinitionAndCapture` | Nạp `FSkillDefinition` từ dữ liệu; chụp bất biến theo `Version` + `ERuleSet`; 6 action nền U03 giữ nguyên 100% hành vi/timing. |
| `MultiHitWindowsAndDedup` | Kỹ năng 3 cửa sổ (`HitIndex 0,1,2`) đánh đúng 3 hit lên 1 mục tiêu (mỗi hit dedup độc lập), không nhân hit trong cùng window, cutoff giữa hit 1 và hit 2 dừng sạch hit 2–3. |
| `EffectsDoTHealShieldStatMod` | `DoT` tick đúng sub-frame barrier, **chết là ngừng DoT ngay lập tức**, block không chặn DoT đã gắn; `Heal` kẹp trần `MaxHP`; `Shield` giữ thứ tự deadline/source; `StatMod` kẹp giới hạn và không đổi duration action. |
| `AmmoAndReloadLifecycle` | Bắn tiêu đạn, tự nạp khi đạn=0, nạp chủ động `C` đúng `1,50 s` nửa mở (`1,499999` chưa nạp, `1,50` đầy `8/8`), hủy nạp bằng Né/Interrupt/HardCC/LostGround không hoàn đạn, bắn khi thiếu đạn trả `Resource` không tiêu Energy/CD. |
| `ParameterizedGeometryAndMotion` | `MeleeBox` tùy kích thước, `MeleeCone`, `AoESphere`, tường chặn từng hurtbox; `PlanAuthorityMotion` swept capsule CCD đa pawn, dừng trước tường/vực, 0 i-frame. |
| `CombatEntityProjectileTrapZone` | Projectile 3D đa mục tiêu, tường chặn, pierce có giới hạn, không parry mặc định; Trap `ArmDelay`/trigger/max-count/thay bẫy cũ; Zone tick định kỳ; **chết hoặc reset life hủy sạch mọi Projectile/Trap/Zone đang tồn tại**. |
| `LoadoutCapabilitiesAndCleanSwitch` | Cơ Xạ bị từ chối `Guard`/`Parry` (`Unsupported`); kiểm tra điều kiện `SafeZone && OutOfCombat(>=10s)`; đổi nghề/đổi build xóa sạch 100% action/buff/debuff/DoT/shield/trap/zone/projectile/pending. |
| `ExplicitPvEPvPRuleSet` | Resolver nạp đúng `PvPOverride` tường minh khi `ERuleSet::PvP`, không sai lệch khi `ERuleSet::PvE`, không có hệ số ẩn. |
| `SettingsV3Migration` | Đọc `v1` & `v2` giữ nguyên binding hợp lệ và bổ sung mặc định cho `R, F, 1–4, C, K` không ghi đè file; từ chối trùng phím/phím reserved/tổ hợp. |

---

## 2. Đợt `U06-B` — Kiếm Vũ + 2 Biến Thức (`U06.02–04`, `U06.08`)

| Mã Test / Cổng | Nội dung kiểm chứng bắt buộc |
| :--- | :--- |
| `AnimeMMORPG.U06.B.KiemVuTenSkillsAndSlots` | Đủ 10 kỹ năng gốc + 8 ô không trùng; `Q` Hư Trảm & `E` Phá Thế khớp 100% luật U03; `KV_PhaGiap` xuyên đỡ & không parry; `KV_KiemKhi` bị tường chặn & không parry. |
| `AnimeMMORPG.U06.B.ParryCounterAndNoInfiniteLoop` | `Parry` cấp `ParryCounterReady` (`1,20 s` / `1,40 s`), `KV_PhanKiem`/`KV_NghichTram` chỉ khuếch đại khi có tag, vẫn chịu startup/cost/CD và **trượt được nếu địch né**; kiểm chứng không thể tạo vòng hủy vô hạn giữa skill/Feint/combo ở `30/60/120 Hz`. |
| `AnimeMMORPG.U06.B.SpecializationsTradeoffs` | Biến Thức Phản Công thay đúng `KV_PhanKiem` & `KV_TruyPhong`; Biến Thức Truy Kích thay đúng `KV_PhanKiem` & `KV_ThoatThan`; đổi Biến Thức không để sót `ParryCounterReady`, `Shield`, hay `DoT`. |
| **Package + Network Gate** | Build Editor + Game Win64 + Package Win64 + `3/3` map smoke + Dedicated server + 2 client đồng thuận HP/ParryCounter/Motion/DoT. |

---

## 3. Đợt `U06-C` — Cơ Xạ + Đạn/Bẫy + 2 Biến Thức (`U06.02–03`, `U06.05`, `U06.08`)

| Mã Test / Cổng | Nội dung kiểm chứng bắt buộc |
| :--- | :--- |
| `AnimeMMORPG.U06.C.CoXaNoGuardNoParryAuthority` | Cơ Xạ không có Guard/Parry kể cả khi gửi trực tiếp RPC `Guard`; `RMB` kích hoạt `AimMode` (`2,5 m/s`, `AimSteady` sau `0,25 s`). |
| `AnimeMMORPG.U06.C.ProjectilesAmmoAndInterrupt` | Bắn thường & 4 kỹ năng projectile ngắm 3D (pitch+yaw), tường sát mặt không bắn xuyên tường, `CX_XuyenGiap` xuyên đỡ & Feint được, `CX_DanNo` gây Interrupt, nạp đạn thường (`1,50s`) và `CX_NapNhanh` (`0,55s`) đều bị Interrupt/HardCC ngắt sạch. |
| `AnimeMMORPG.U06.C.TrapsZonesAndSpecializations` | `CX_BayGiamToc`, `CX_BayChoang`, `CX_VungCam`, Biến Thức Cơ Động (`CX_NhayBat`, `CX_TapKichChay`) và Biến Thức Bẫy (`CX_BayKep`, `CX_VungMin`) đúng `ArmDelay`, chống nổ chồng, tự thu hồi sạch khi chết/đổi build. |
| **Network RTT Matrix (Căn cứ D1)** | Dedicated Editor server + 2 client đo bắn đạn Cơ Xạ trên mục tiêu di chuyển/né tại **RTT `0 / 60 / 120 ms`**, xác nhận đồng thuận 3 vai trò (`Server/ClientA/ClientB`) và báo cáo trung thực mức khả chơi dưới **Zero Rewind (D1)**. |

---

## 4. Đợt `U06-D` — UI, Đổi nghề sạch, PvE/PvP, Đối kháng 2 nghề & Playtest (`U06.06–07`, `D1`, `D6`)

| Mã Test / Cổng | Nội dung kiểm chứng bắt buộc |
| :--- | :--- |
| `AnimeMMORPG.U06.D.TooltipMatchesAuthorityData` | Kiểm chứng tự động 100% số liệu hiển thị trên Tooltip (chi phí, CD, tầm, timing, PvE vs PvP) khớp đúng `FSkillDefinition` của server, không số cứng tách rời trên UI. |
| `AnimeMMORPG.U06.D.ClassSwitchZeroLeak` | Chuỗi đổi nghề qua lại `Kiếm Vũ → Cơ Xạ → Kiếm Vũ` trong Safe Zone sau khi đã bật đủ buff, Shield, `ParryCounterReady`, DoT, Trap, Zone, Projectile đang bay: kiểm tra `0` thực thể/hiệu ứng/tài nguyên nghề cũ còn sót; kiểm tra server từ chối đổi nghề khi ngoài Safe Zone hoặc trong cửa sổ `10 s` chiến đấu. |
| `AnimeMMORPG.U06.D.SparringPvEPvPAndMatchup` | Chế độ Luyện đấu 1v1 (`Sparring`) trên `L_NetworkLab`: đối chiếu 1 đòn có `PvPOverride` giữa ruleset `PvE` vs `PvP`, xác minh Kiếm Vũ vs Cơ Xạ đều hạ được nhau qua đúng cơ chế đối phó, 3 vai trò đồng thuận kết quả. |
| **Playtest Tay Người Thật (`D6`)** | Phiên chơi thật bấm phím vật lý (`LLKHF_INJECTED = 0`) trên bản package/dedicated ở RTT ~`120 ms`: xác nhận cảm giác né/parry Kiếm Vũ, ngắm/bắn/nạp đạn Cơ Xạ và độ dễ đọc telegraph không chỉ dựa vào màu; chốt kết luận cuối cho **D1** (giữ Zero Rewind hay mở đề xuất rewind giới hạn) và **D6**. |

# U04-D — Quyết định nghiệm thu

**ACCEPTED · 6/6 cổng.** Reviewer khép hồ sơ soak U04-D. Map, Combat, Focus, Settings và Media đạt trên Build-03 của C1. Retry đạt trên Game chẩn đoán từ commit `2881dbf`. Quyết định này khép bước review của [ledger sáu cổng trước nghiệm thu](../../Artifacts/U04/D/Media-Review/ledger-six.json).

| Cổng | Binary | Kết quả được duyệt | Bằng chứng |
|---|---|---|---|
| Map | Build-03 | 5/5 vòng Lab → Boot → Lab; mỗi lần trở về, pawn mới nhận W và di chuyển. | [Ledger play/reopen](../../Artifacts/U04/D/Runs/U04D-89d8044bce894d6b83b99e503dfd02af/ledger.json) |
| Combat | Build-03 | Scorer cộng 601,024 giây combat hợp lệ trong cùng run. | [Điểm sau từng encounter](../../Artifacts/U04/D/Runs/U04D-89d8044bce894d6b83b99e503dfd02af/play/encounters.jsonl) |
| Focus | Build-03 | Trên cùng pawn/life, hai mẫu sau Resume ghi W còn giữ, gate đóng và vận tốc bằng 0. Sau W-up/Rearm, cạnh W mới đưa pawn lên 273,067 cm/s. | [Receipt hậu kiểm Focus](../../Artifacts/U04/D/Focus-PostReview/focus-receipt.json) |
| Settings | Build-03 | Save Backward=H và Quit qua UI. Process mới dùng cùng User, đọc lại H và Quit qua UI lần hai. | [Exit proof play](../../Artifacts/U04/D/Runs/U04D-89d8044bce894d6b83b99e503dfd02af/play/process-exit.json) · [Exit proof reopen](../../Artifacts/U04/D/Runs/U04D-89d8044bce894d6b83b99e503dfd02af/reopen/process-exit.json) |
| Media | Build-03 | Reviewer chấp nhận lời xác nhận hồi tưởng về quan sát trực tiếp ở combat, Retry, travel và focus. Người quan sát thấy hình ở cả bốn đoạn, nghe tiếng ở combat và Retry, và cho biết không nghe thấy tiếng ở travel và focus. | [Lời xác nhận theo stage](../../Artifacts/U04/D/Media-Review/ledger-six.json) · [Chỉ mục clip, UTC và sample](../../Artifacts/U04/D/Final-Pair/media.json) |
| Retry | Chẩn đoán `2881dbf` | 10/10 giao dịch riêng biệt nối được mẫu trước reset, click UI, snapshot authority sau Publish và receipt accepted. | [Bảng 10 giao dịch](../../Artifacts/U04/D/Recovery-01/diagnostic-transactions.md) · [Receipt kết quả và exit](../../Artifacts/U04/D/Recovery-01/diagnostic-runs/U04D-1247899117bb4d6db5f29dd13cb4dc13/diagnostic-result.json) |

[Build-03](../../Artifacts/U04/C1/Runs/Build-03/BUILD-IDENTITY.json) dùng run `U04D-89d8044bce894d6b83b99e503dfd02af`, play PID 3100 và reopen PID 14872. [Binary chẩn đoán](../../Artifacts/U04/D/Recovery-01/diagnostic-build.json) dùng run `U04D-1247899117bb4d6db5f29dd13cb4dc13`, PID 11004.

## Phạm vi quyết định

U04.04/C2 vẫn mở. C2-B và LOS-AB giữ **NOT ACCEPTED**. U04.06 chưa khép cho toàn U04. Reviewer chỉ cấp quyền khép hồ sơ D; merge và chuyển U05 chưa được duyệt.

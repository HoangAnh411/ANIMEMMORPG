# Hồ sơ khép U04

**Kết luận trình duyệt: U04 hoàn thành theo phạm vi điều chỉnh; C2 hoãn.** Người dùng duyệt giữ Build-03 và chuyển mục tiêu tích hợp một tối ưu đạt cổng A/B sang backlog. Trạng thái toàn U04 vẫn là INCOMPLETE cho đến khi reviewer duyệt commit, tích hợp và xác minh trên remote main. U05 chưa mở. [Roadmap](../ROADMAP.md)

| Cổng | Quyết định và phạm vi bằng chứng |
|---|---|
| U04.01–02 | A ACCEPTED trên binary từ `b35ef63`, trong phạm vi hồi quy và input Windows đã nghiệm thu. [Acceptance A](ACCEPTANCE-A.md) |
| U04.03 | B ACCEPTED trên native `8cbcb6a`, theo profile Solo và cadence đã nghiệm thu tại 30/60/120 FPS. [Acceptance B](ACCEPTANCE-B.md) |
| U04.04 | C1 ACCEPTED trên Build-03 `13b4f34`, gồm 36 lượt timing, 12 lượt memory và 3 cặp overhead. Bằng chứng isolation riêng thuộc module Editor `80858ed`. C2 DEFERRED. [Cổng C1](C1/GATES.json) |
| U04.05 | D ACCEPTED 6/6. Map, Combat, Focus, Settings và Media thuộc Build-03. Retry 10/10 thuộc binary chẩn đoán `2881dbf`. [Acceptance D](ACCEPTANCE-D.md) |
| U04.06 | Dùng báo cáo đối soát ACCEPTED làm hồ sơ chứng cứ cuối theo phạm vi điều chỉnh. [Báo cáo cục bộ](/D:/Data/AnimeMMORPG/Artifacts/U04/U04.06-Review/README.md) · [Chi tiết kiểm liên kết và hash](/D:/Data/AnimeMMORPG/Artifacts/U04/U04.06-Review/link-audit.json) |

## Giới hạn tái kiểm U04.06

A còn 563/563 mục công bố. Cả 560 mục có kích thước khai báo đều khớp. Chỉ 3/563 đường dẫn nguồn còn hiện diện, cả ba là script. Bản công bố của `original-editors.json` đã lược thông tin và được giữ nguyên. Lần nghiệm thu A ghi đã kiểm 563 liên kết/hash, 48 tệp package và module Editor. [Acceptance A](ACCEPTANCE-A.md)

B còn 743/743 mục công bố đúng kích thước. Tại hai cây raw lịch sử, số nguồn còn hiện diện là 0/553 và 0/190. Kết quả 69 verdict khớp và 21 video dựa trên lần kiểm đã ghi trước đó. Lượt đối soát xác nhận sự hiện diện và kích thước của bản công bố A/B. Phạm vi đó chưa xác nhận khả năng truy cập toàn bộ bản nguyên gốc. Nếu tìm được archive, đối chiếu manifest lịch sử trước khi bổ sung vị trí. [Verification B](R1b/Continuation/VERIFICATION.json)

Lượt đối soát đã băm lại riêng ba manifest C1 có đường dẫn dễ nhầm và cả ba khớp GATES. Với D, lần đối soát mở được 12/12 đích bằng kho Artifacts gốc và dùng kết quả hash trong các receipt đã duyệt. Lượt khép tài liệu này kiểm đường dẫn, không băm lại tập raw A/B/C1/D. [Phạm vi kiểm từng tập](/D:/Data/AnimeMMORPG/Artifacts/U04/U04.06-Review/link-audit.json)

## Backlog C2 — DEFERRED

Baseline cho lần xem xét sau là Build-03, Game SHA-256 `282fcefc5156be5f5aa81caf2bc3a764949f2eaf76de081f9c62aa0e2e54e5a5`. Cả hai candidate vẫn ở nhánh riêng. [Baseline ledger](/D:/Data/AnimeMMORPG/Artifacts/U04/C1/CC-B-Foreground-Control-20261124-111304/baseline-ledger.json)

| Thử nghiệm | Verdict và điểm dừng |
|---|---|
| C2-B `862ea59` | NOT ACCEPTED. Median P99 giảm 6,550 ms nhưng max frame 49,777 ms vượt trần 39,674 ms. [Verdict C2-B](/D:/Data/AnimeMMORPG-C2-B/Evidence/U04/C2-B/Verdict.md) |
| LOS-AB `0d160b7` | NOT ACCEPTED. Chỉ 1/3 hiệu P99 dương, median −0,969 ms. Max frame 74,781 ms vượt trần 45,004 ms và hai số đếm tail tăng. [Verdict LOS-AB](/D:/Data/AnimeMMORPG-LOS-AB/Evidence/U04/LOS-AB/README.md) |
| ForSubject trên Build-03 | MEASUREMENT_INCONCLUSIVE, dừng tại 1/3 launch. P99 26,588 ms thấp hơn cận so sánh C1 27,347 ms khoảng 0,759 ms. Có 59 mẫu PROVEN_REPEAT. Mức giảm P99 nếu bỏ lượt lặp vẫn chưa xác định. [Quyết định pilot](/D:/Data/AnimeMMORPG-C2-B/Evidence/U04/C2-B/ForSubject-Pilot/Pilot-01/decision.json) · [Manifest trước launch](/D:/Data/AnimeMMORPG-C2-B/Evidence/U04/C2-B/ForSubject-Pilot/Pilot-01/method.json) |

Với mỗi candidate A/B, 12 lượt timing đối chứng và 18 lượt memory giữ NOT_RUN theo cổng dừng sớm. Muốn mở lại C2, đề xuất phải nêu thao tác cụ thể có thể giảm, cách quy chi phí của thao tác trên binary đích, bất biến gameplay phải giữ và điều kiện dừng. Quyết định backlog cấp 0 build và 0 launch mới.

Các liên kết tương đối ở trên thuộc Git. Các liên kết bắt đầu bằng /D:/Data/ cần kho Artifacts tại workspace gốc hoặc Evidence tại clone nghiên cứu C2-B và LOS-AB. Người chỉ có clone Git cần quyền truy cập các kho đó để tái kiểm raw.

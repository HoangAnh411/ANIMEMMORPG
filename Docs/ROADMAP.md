# ANIMEMMORPG — ROADMAP UNREAL ENGINE

## 1. Mục tiêu và hiện trạng

Project chính: `D:\Data\AnimeMMORPG`; engine mục tiêu Unreal Engine 5.8.4. Thiết kế tại [Description.md](Description.md), khảo sát baseline Unreal tại [REPORT-A](U00/REPORT-A.md) và [ENVIRONMENT](U00/ENVIRONMENT.md). `UNITY_REFERENCE.md` là tên tham chiếu cũ không còn trong repo sau cleanup, không dùng làm bằng chứng nghiệm thu U03 hiện hành.

Baseline khảo sát 2026-11-02: project Third Person C++ có ba variant Combat/Platforming/SideScrolling; EngineAssociation ghi 5.8. Lịch sử khảo sát lưu tại [REPORT-A](U00/REPORT-A.md) và [ENVIRONMENT](U00/ENVIRONMENT.md). Hiện U00 đã được người dùng nghiệm thu sau lượt F: clone GitHub/LFS, compile Editor/Game, 4/4 Automation tests trên binary đĩa, tool registration sau khởi động mới, package Windows và kiểm tra thủ công packaged game đủ 5 vòng, Thoát/mở lại đều đạt. Nguồn build `9d6a81b24c9dbf75ad8fcf4c47de78c72f95eb80`; UE 5.8.4 CL 58902052; UBT chọn MSVC 14.51.36260, SDK 10.0.26100.0. Xem [REPORT-F](U00/REPORT-F.md), [manifest](U00/F-MANIFEST.json) và [hash artifact](U00/F-ARTIFACTS.csv). Không kế thừa nghiệm thu Unity; U01-A đã nghiệm thu tại 4216ff874872f5d7112cc792b52d008937441f7c; B đã nghiệm thu trên package tại2e0e89f theo xác nhận người dùng; Editor gốc chưa xác nhận nạp code mới.

Bản thử kín: Kiếm Vũ và Cơ Xạ, một trung tâm nhỏ, một vùng, dungeon bốn người, PvP 1v1 không xếp hạng, tiến trình lưu được cấp 1–10. Đích đầy đủ: sáu nghề, cấp 50, raid tám người, phân khu 40 người, PvP 1v1/3v3.

Mỗi đợt bàn giao có commit, test, nguồn/build, bằng chứng và giới hạn; dừng để giám sát trước đợt kế tiếp. Không tự thêm tính năng, đổi cân bằng, mua asset hoặc đăng ký dịch vụ. C++ giữ luật; Blueprint cấu hình asset/UI/trình bày. Animation không xác nhận damage. Chỉ qua cổng khi đạt hoặc có lý do chấp nhận lỗi còn lại. Không hứa lịch phát hành trước khi đo năng lực thực tế.

## 2. Các giai đoạn

### U00 — Công cụ và nền project

- [x] U00.01 Xác nhận Editor 5.8.4, toolchain C++, compile và Windows packaging. Bằng chứng: [C](U00/REPORT-C.md), [F](U00/REPORT-F.md).
- [x] U00.02 Gọi tool/MCP đọc project/map/actor/log thật; phân biệt cấu hình, kết nối và gọi thành công. Bằng chứng: [A](U00/REPORT-A.md), [D](U00/REPORT-D.md), [F: đăng ký sau khởi động mới](U00/REPORT-F.md).
- [x] U00.03 Git/LFS/ignore, quyền phân phối asset, cấu hình máy và khôi phục. Bằng chứng: [B](U00/REPORT-B.md), [kiểm kê asset](U00/ASSET_REGISTER.csv), [F: clone và hash](U00/REPORT-F.md). Phân loại/quyền giữ theo nguồn và phạm vi đã ghi; không áp giấy phép chung lên asset Epic.
- [x] U00.04 Khảo sát template hiện có; tổ chức C++/Blueprint/data/UI/test, không xóa source tùy tiện. Bằng chứng: [A](U00/REPORT-A.md), [D](U00/REPORT-D.md), [E](U00/REPORT-E.md).
- [x] U00.05 Map khởi động, sân nhân vật/combat, map thử mạng và menu chuyển map. Bằng chứng: [E](U00/REPORT-E.md), [F: packaged game, xác nhận thủ công người dùng](U00/REPORT-F.md).
- [x] U00.06 Chốt đơn vị/hướng/clock; test tự động và build Windows tối thiểu. Bằng chứng: [hợp đồng Foundation](U00/FOUNDATION.md), [D](U00/REPORT-D.md), [F: 4/4 tests và build](U00/REPORT-F.md).

U00 đã nghiệm thu theo xác nhận người dùng. Kết quả packaged UI là xác nhận thủ công, không phải AI điều khiển input. Giữ lịch sử lỗi/warning trong báo cáo; camera template cần giữ chuột là giới hạn U00, không nghiệm thu điều khiển U01, hiệu năng U04 hoặc mạng U05.

Phạm vi U00: giữ một runtime module hiện có; chỉ tạo nền tối thiểu, không triển khai điều khiển U01, combat, backend hoặc framework dự phòng. Giữ template làm baseline; chỉ xóa/di chuyển sau kiểm tra tham chiếu và có nhiệm vụ riêng.

Thứ tự các đợt U00 và bằng chứng:

| Đợt | Công việc | Nghiệm thu và bằng chứng |
| --- | --- | --- |
| A | Ghi project/engine/toolchain thực tế; xác minh active project và các phép đọc MCP; kiểm kê nguồn gốc asset | Báo cáo môi trường, kết quả gọi thật, danh mục asset và quyền phân phối còn thiếu; không coi tên plugin là kết nối |
| B | Git/LFS trước lần add đầu, ignore, baseline và khôi phục | Commit giữ Source/Config/Content/Docs; `.uasset`/`.umap` qua LFS; cache không tracked; phục hồi thử nguồn và LFS từ bản sao |
| C | Generate project files; compile Editor và Game Win64 Development bằng engine đã khóa | Exit code thành công, log compiler/SDK thực chọn, mở không thiếu module; chưa dựa vào Live Coding |
| D | Tổ chức phần mới trong Source/AnimeMMORPG theo Foundation/Bootstrap/Tests và Content/AnimeMMORPG theo Maps/Blueprints/UI/Data/Tests; chỉ tạo thư mục/asset thực dùng | Quy ước đơn vị/hướng/clock và Automation tests chuyển đơn vị, hướng, biên deadline đạt; không chuyển hàng loạt template |
| E | L_Boot, L_CharacterCombatLab, L_NetworkLab; menu chọn sân/quay lại; cấu hình startup và danh sách cook | Boot vào từng sân và quay lại đúng map/player; sân có nền, ánh sáng, PlayerStart, thước 1 m/10 m; map mạng có ít nhất hai điểm spawn; log và ảnh/video |
| F | Script compile/test/package có tham số project/output; package Windows và tái lập từ checkout sạch có LFS | Executable ngoài Editor vào được hai sân và thoát; test thực chạy, không chấp nhận 0 test; log, report, manifest commit/engine/toolchain và SHA-256 build |

Ignore `.vs`, Binaries, Intermediate, DerivedDataCache, Saved, solution sinh tự động và output package. Giữ `__ExternalActors__`, `__ExternalObjects__` và tài nguyên Build viết tay. Không commit bí mật/cấu hình cá nhân; bằng chứng cần giữ phải đưa ra khỏi thư mục bị ignore. Chọn nơi sao lưu/remote với chủ project trước khi sử dụng dịch vụ.

Quản lý asset: ghi nguồn/giấy phép; quy ước tên và đường dẫn; kiểm tra Blueprint compile/missing reference. Đổi tên/di chuyển qua Editor và kiểm tra redirector. Cook rõ các map cần dùng, kiểm tra asset trong package; nội dung Editor/test chỉ được đóng gói khi có mục đích thử được ghi rõ. Không dựng hệ thống quản lý asset tổng quát tại U00.

Cổng: mở, compile, test và packaged Windows vào được sân thử từ nguồn quản lý phiên bản. Tên plugin không chứng minh kết nối.

### U01 — Điều khiển, camera, animation và mạng cơ bản (kỹ thuật)

Phụ thuộc: U00.

**U01 KỸ THUẬT HOÀN TẤT** theo nghiệm thu G tại9c89d08, gồm sửa focus A/B. [Hồ sơ cuối](U01/REPORT-G.md), [đối chiếu ma trận](U01/G-MATRIX-CLOSURE.md).23/23Automation,56/56kiểm tra input, smoke3/3, phiên600.23giây.1080p/internal100% đạt30/60FPS;120FPS chưa đạt/chưa kiểm chứng. Art anime/carry chính thức **DEFERRED**; chưa nghiệm thu Server đóng gói. Profile mạng review: hai client60/server30. **Chưa bắt đầu U02.** Các trạng thái chờ ở các đoạn lịch sử dưới đây được kết quả cuối này thay thế.

U01-A bắt đầu từ main U00 `f10e9252767f134e8e6d5698c326a2b045b8f1d3`. Quyết định người dùng: kỹ thuật trước bằng mannequin/clip hiện có và kiếm hình khối; camera/chuột là ưu tiên chơi thử đầu tiên, di chuột xoay ngay không giữ nút. Nghiệm thu kỹ thuật tách khỏi art sản phẩm. Model/rig/kiếm anime **DEFERRED**, chưa hoàn thành và không chặn cổng kỹ thuật. Không sửa luật gameplay trong Description. Hợp đồng, asset và ma trận tại [Docs/U01](U01/CONTRACTS.md), [báo cáo A](U01/REPORT-A.md).

Mỗi đợt riêng trên `u01/<tên-đợt>` từ main đã nghiệm thu; commit/push, bàn giao rồi dừng, không tự merge hoặc chuyển đợt: A hợp đồng/khả thi → B camera/chuột/menu tối thiểu → C motor/sân đo → D animation/kiếm thử → E rebind/settings/khóa → F server riêng/hai client → G Windows tích hợp. B–F có smoke packaged phần mới; G full build/Automation/package từ clone SHA đã push, giữ Editor gốc mở.

B đã triển khai trên `u01/b-camera`: [báo cáo](U01/REPORT-B.md), [checklist chơi thử](U01/B-MANUAL-CHECKLIST.md). Full build, 6/6 Automation và smoke Windows ba map đạt từ source `b6cf1ebfdfd34a4dbfcdb52c1507401a3096ef00`; checklist package **PASS theo xác nhận người dùng tại2e0e89f**. Người dùng cho phép khép B/fast-forward main và bắt đầu riêng C; chưa nghiệm thu U01 tổng hợp. Native class mới chưa được coi là đã nạp tái lập trong Editor gốc qua patch; bản package độc lập dùng để chơi thử.

C triển khai trên `u01/c-motor` từ main `72ad2be02364ace08588bb5e78aa3a491b3f2776`: [báo cáo](U01/REPORT-C.md), [checklist C](U01/C-MANUAL-CHECKLIST.md). Source `a374081a6c681662407c9024e36168a41c1e6111` full build, 11/11 tests và smoke Windows3/3 đạt; motor/slope đo bằng input fixture trong Game world. Checklist package C PASS theo xác nhận người dùng tại0cba933; đã cho phép khép hồ sơ/fast-forward main và triển khai riêng D. Editor gốc chưa xác nhận nạp native code mới. Các bước mô phỏng1/30–1/120s không là FPS render đã đo.

D đã triển khai riêng trên `u01/d-animation` từ main868df83 (C đã khép hồ sơ/push/fast-forward): [báo cáo D](U01/REPORT-D.md), [checklist](U01/D-MANUAL-CHECKLIST.md), [video input Windows](U01/Evidence/D-PLAY.mp4). Source7152384 full build/cold MCP14/14, package/smoke3/3; mesh/skeleton/AnimBP/BlendSpace và kiếm khối riêng, motor/apex đo lại giữ kết quả C. Đã sửa lỗi dữ liệu BlendSpace đứng cứng do video phát hiện, có test hồi quy bắt lỗi cũ. **READY_FOR_REVIEW**, còn đánh giá foot sliding/chuyển động và xác nhận người dùng; chưa merge D/chạy E–G, art anime DEFERRED. Editor gốc giữ mở, chưa xác nhận nạp native mới.

Bản sửa D1/D2/D3 sau review941bc3d dùng source **819fbd0**: landing đang di chuyển vào locomotion ngay, blend tường minh0,10s; landing đứng yên tối đa0,25s và bị hủy khi chạy/nhảy/rơi. Socket đã hiệu chỉnh trên mesh thực, thêm PoseAsset chỉ ngón tay phải; motor/input C giữ nguyên. Full build/cold MCP **16/16**, package/smoke **3/3**. [Báo cáo hiện tại](U01/REPORT-D.md), [checklist ngắn](U01/D-MANUAL-CHECKLIST.md), [video trước](U01/Evidence/D-Revision/Before.mp4)/[sau](U01/Evidence/D-Revision/After.mp4). Capture màn hình thực khoảng25–26FPS, không chứng minh blend100ms mượt. **READY_FOR_REVIEW**, chờ cảm giác chuyển động/cách cầm trên package; chưa merge D hoặc bắt đầu E, art anime DEFERRED. Lịch sử941 giữ riêng trong REPORT-D-941-HISTORY.

Bổ sung carry sau review4c8: người dùng xác nhận cách nắm, còn quỹ đạo tay không làm kiếm xuyên thân. Source **6ef6ec3** thêm PoseAsset mang kiếm nhánh vai/cánh tay phải trước grip đã xác nhận; socket/grip giữ nguyên hash, motor/chân không đổi. Full build/MCP **17/17**, smoke **3/3**, test1270mẫu có clearance proxy dương và video input thật từ sau/trước qua sprint–nhảy–đáp/đổi hướng. [Báo cáo mới](U01/REPORT-D.md), [video](U01/Evidence/D-Carry/Front.mp4). **READY_FOR_REVIEW**, còn review quỹ đạo/độ tự nhiên của carry; chưa nghiệm thu/merge D hoặc làm E, anime DEFERRED. Các đoạn715/819 phía trên giữ lịch sử.

D được người dùng **nghiệm thu kỹ thuật/blockout tại1e46f71**. Carry hiện tại là tư thế tạm: cầm đúng tay, tránh xuyên thân rõ rệt, ổn khi đi/nhảy; art anime và animation chiến đấu **DEFERRED**, chưa nghiệm thu, sẽ thay/tinh chỉnh theo bộ chính thức. Hồ sơ khép D giữ source package6ef6ec3 và lịch sử kiểm chứng; người dùng cho phép push hồ sơ/fast-forward D vào main rồi triển khai riêng **E rebind/settings/khóa điều khiển**. Không coi đây là nghiệm thu tổng hợp U01 hoặc F/G.

D đã khép hồ sơ và fast-forward/push vào main **e867af9**. E triển khai riêng trên `u01/e-settings`, source **c8df4ff**: menu Điều khiển, tám binding local, SaveGame versioned có phục hồi từng phần/kiểm hỏng binary, gate theo binding mới và fixtures Interacting/Defeated. Full build Editor/Game, MCP **21/21 PASS**, package/smoke **3/3**, **58 kiểm tra hậu xử lý input thật PASS**; có hồi quy Ctrl đơn/tổ hợp/cuộn, Alt-Tab, giữ input qua Resume, lưu/mở lại, lỗi file và năm vòng Boot. [REPORT-E](U01/REPORT-E.md), [checklist review](U01/E-MANUAL-CHECKLIST.md). **READY_FOR_REVIEW**, chưa nghiệm thu/merge E, chưa bắt đầu F/G. Editor gốc giữ mở, chưa xác nhận nạp native E; art anime/animation chiến đấu vẫn DEFERRED.

E đã được người dùng nghiệm thu tại **cb46c52**, giữ package nguồn **c8df4ff**; hồ sơ đã push và fast-forward main tại **9936322**. Đoạn READY_FOR_REVIEW phía trên giữ lịch sử trước xác nhận. F triển khai riêng trên `u01/f-network`, nguồn **df897f6**: CMC saved moves/prediction, server kiểm sprint/jump/ownership, animation proxy theo packet velocity; full build Editor/Game, MCP **23/23**, smoke package **3/3**, dedicated Editor server và hai client OS riêng đã kiểm input thật, correction, menu/settings độc lập và reconnect không ghost pawn. [REPORT-F](U01/REPORT-F.md), [checklist](U01/F-MANUAL-CHECKLIST.md). **F READY_FOR_REVIEW, chưa nghiệm thu/merge**, G chưa chạy. Runtime dùng `-DisablePython` để tránh editor-only toolsets; lỗi không flag vẫn ghi nhận. Capture có cảnh báo VRAM, không nghiệm thu FPS G hoặc Server đóng gói; Editor gốc giữ mở, art anime/combat DEFERRED.

F sau review điều khiển: người dùng giữ các mục control đã đạt nhưng **chưa nghiệm thu F** vì FPS thấp/cảm giác trễ một giây. [Điều tra và bản sửa](U01/REPORT-F-PERFORMANCE.md), native diagnostics/build/package **0f02c77**: xác định contention GPU/VRAM cùng máy và timer resolution của server ẩn; profile review4GiB + thu nhỏ Editor (không đóng) + process-local timer hint đạt gần30FPS cả server/A/B trong bốn lượt13s, kể cả client nền. Native packet/mesh onset tổng30–72ms, không phải scanout latency. Không đổi tần suất mạng/smoothing/motor/renderer backend; giảm cache/pool và internal resolution50% chỉ per-process cho review, **đồ họa gốc vẫn chưa ổn với workload đó**. Cold MCP23/23, package/smoke3/3; controls giữ PASS, profile FPS/độ trễ mới chờ review người dùng. Không merge F hoặc bắt đầu G, anime/combat vẫn DEFERRED.

F60 từ412bc7b đã đo lại với cap client tách server: A hai30, B một60 review, C hai60 review, D một60 gốc100%/900×540; mỗi lượt120s sau warm-up≥30s và đọc cvar thật. C đạt≈59,96/59,99FPS, p95≈17,2ms, server≈29,9; tăng phần dừng hẳn được giải thích bằng số đo offset/công thức Exponential không sửa. Chọn default **hai client60/server30**, F3 chạy300s liên tục đạt, frame>100ms0. Native diagnosticsEDF885A cold Editor build/MCP23/23; package0f02c77 tái dùng sau xác minh48hash, không build lại vô ích. [Báo cáo](U01/REPORT-F-PERFORMANCE.md), [manifest](U01/Evidence/F60/MANIFEST.json). **READY_FOR_REVIEW, chưa khép/merge F, chưa G**; một client gốc đạt60 ở900×540 không chứng minh cấu hình sản phẩm/độ phân giải mục tiêu đạt.

F ?? ???c ng??i d?ng nghi?m thu t?i **2bd9b56**, profile m?ng client60/server30; dedicated Editor server, kh?ng Server ??ng g?i/?? h?a s?n ph?m1080p. Cho ph?p kh?p h? s?/push/fast-forward main v? tri?n khai ri?ng **G ki?m t?ch h?p**: clone commit main ?? merge, full build/Automation/package/h?i quy/lifecycle; Editor g?c ti?p t?c m?. L?ch s? F READY_FOR_REVIEW ph?a tr?n gi? nguy?n.

- [x] U01.01 Chốt mannequin/clip nguồn theo register U00 cho phép thử kỹ thuật. Model/rig/kiếm anime hợp giấy phép: **DEFERRED**, nghiệm thu art riêng.
- [x] U01.02 Character/CharacterMovement và Enhanced Input: đi 5 m/s, sprint 7 m/s, nhảy 1,2 m, dốc 45°, đi chéo không nhanh hơn.
- [x] U01.03 Camera tự do/đổi vai/tránh vật cản, tách hướng thân/di chuyển/ngắm.
- [x] U01.04 Skeleton/retarget/socket kiếm, Animation Blueprint idle/đi/chạy/nhảy/rơi/tiếp đất; motor giữ quyền dịch chuyển.
- [x] U01.05 Menu/focus/Resume, rebind/settings; camera dùng được khi khóa hành động, xóa lệnh cũ.
- [x] U01.06 Sân dốc/bậc/trần/vực/hành lang/vật cản có số đo; Windows chơi được với mannequin kỹ thuật.
- [x] U01.07 Chốt chính sách root motion cho bộ clip đầu: CharacterMovement giữ quyền dịch chuyển cơ bản, AnimBP trình bày; không để root motion và code cùng dịch chuyển một hành động. Ghi rõ ngoại lệ nếu có và kiểm thử displacement thực.
- [x] U01.08 Thử kỹ thuật bằng UnrealEditor.exe -server và hai client riêng localhost ngay từ A; phân biệt với target Server đóng gói, không mặc định installed engine hỗ trợ. Nếu không chạy được, bàn giao lỗi và phương án engine, không tự tải source/nâng engine. F kiểm spawn/possess/ownership, server ghi nhận đi/sprint/nhảy, hai client thấy di chuyển/animation, reconnect và settings độc lập; log từng PID/world/net mode/pawn. Chưa prediction combat hoặc mạng xấu U05.

Cổng kỹ thuật: Windows điều khiển được, chuột xoay ngay, menu/focus/Resume/settings đúng; motor và animation đo theo Description, không trượt chân nghiêm trọng. U00 Foundation 4/4 và ma trận U01 thực chạy, có source SHA/log/video; server riêng/hai client đạt trước U02. Art anime vẫn DEFERRED, mannequin không là nghiệm thu hình ảnh sản phẩm. Xem [ma trận](U01/TEST-MATRIX.md).

### U02 — Một đòn đánh hoàn chỉnh

**U02 KỸ THUẬT HOÀN TẤT A–F**: F được nghiệm thu tại **d5fb4b0/source8580651**; [ACCEPTANCE-F](U02/ACCEPTANCE-F.md), [REPORT-F](U02/REPORT-F.md), [ma trận khép](U02/CLOSURE-F.md).61/61 Automation,134/134 input assertions +36/36 bổ sung; dedicated Editor server/hai client trong điều kiện đã đo. Windows E giữ package source1f1c359 và nghiệm thu903e139. Cảm giác đổi focus đã được xác nhận khi nghiệm thu bản sửa32061ba; chưa Server đóng gói, mạng xấu/bù trễ U05 hoặc art sản phẩm. Các trạng thái chờ bên dưới là lịch sử. U03 mới được phép khảo sát/lập kế hoạch, **chưa triển khai trước review kế hoạch**.

Hồi quy hiệu năng đổi focus đã **ACCEPTED tại32061ba**, gồm xác nhận cảm giác đổi focus “ok rồi”; giữ nghiệm thu combat. [Báo cáo Focus](U02/FOCUS-REGRESSION.md), [căn cứ](U02/ACCEPTANCE-FOCUS.md): sửa launcher/window placement và profile render review;10 lượt trước/sau,197 evidence hashes,71 input +55 gate đạt. U02 hoàn thành kỹ thuật A–F, không phát hiện lỗi chặn còn mở qua lần rà soát cuối. Các ghi chú cảm giác chưa xác nhận ở review F ban đầu là lịch sử; không mở rộng thành art sản phẩm/U05. Lượt khép này chỉ push/fast-forward main rồi dừng, không triển khai U03.

**U02-B ACCEPTED** tại95a83ca/source94ebcc7; Editor gốc đã refresh và kiểm PIE/Live Coding; [closure B](U02/ACCEPTANCE-B.md). Cho phép triển khai riêng C, chưa nghiệm thu C–F.

**U02-A / U02.00 ACCEPTED** theo reviewer tại914f7af, source kiểm chứng f11c944; người dùng cho phép khép hồ sơ/fast-forward main và triển khai riêng B. [Căn cứ](U02/ACCEPTANCE-A.md), [báo cáo A](U02/REPORT-A.md). B–F chưa nghiệm thu; giữ ranh giới model/runtime và ba ràng buộc interval/replay-release gate/sweep geometry.

Phụ thuộc: U01, gồm thử server/hai client. Thực hiện U02.00 trước U02.01–05, sau đó U02.06.

- [x] U02.00 Bàn giao hợp đồng một action: chủ sở hữu trạng thái/quyền sửa, clock/deadline, thời gian nhận lệnh và xử lý, ID chủ thể/action/event ổn định, thứ tự resolve theo Description. Chốt xử lý frame đi qua cả đầu/cuối active và nguồn dữ liệu animation. Đánh giá giải pháp action tối thiểu; chỉ thử framework/GAS nếu có yêu cầu cụ thể và phép so sánh, không mặc định cài thêm. Test bằng clock điều khiển được trước khi nhân rộng.

- [x] U02.01 Action instance/deadline/phase/quyền hành động, đòn 1 theo Description.
- [x] U02.02 Montage theo phase, không dùng notify làm nguồn quyết định hit.
- [x] U02.03 Hurtbox/query/sweep/tường/chống trùng/thứ tự resolve ổn định.
- [x] U02.04 HP/damage/crit/khiên/death, hình nộm/reset, HUD/log tối thiểu.
- [x] U02.05 Test biên active, hủy startup, nhiều collider, chết đồng thời; Windows một đòn chơi được.
- [x] U02.06 Một đòn qua server riêng/hai client: server nhận và kiểm tra lệnh, quyết định hit/HP; client hiển thị kết quả xác nhận. Thử đánh hụt/trúng/tường và gửi lặp cùng action ID; không nhân hit, hai client đồng thuận HP. Bàn giao log có ID lệnh/action/hit, lý do từ chối và video; chưa nghiệm thu bù trễ hoặc prediction đầy đủ.

U02.03 phải bàn giao collision matrix/profile trong Config và fixture: môi trường/thân nhân vật/hurtbox; vị trí chân khác tâm capsule; kích thước đầy đủ khác half extent API; world/local space; tường chặn nhưng cơ thể đối thủ không tự chặn kiếm; nhiều hurtbox vẫn một hit/mục tiêu/action. Query/sweep phải kiểm chứng khi khoảng active nằm giữa hai lần cập nhật, không chỉ kiểm tra phase tại cuối frame.

Cổng: đúng active, không xuyên tường hoặc nhân hit, một đòn được server xác nhận và hai client thống nhất; không sao chép giả định FixedUpdate/PhysX Unity.

### U03 — Combat Kiếm Vũ đầy đủ

Phụ thuộc: U02. Bàn giao lần lượt A–D.

**Trạng thái hiện hành: U03 hoàn tất kỹ thuật; người dùng xác nhận chơi thử blockout tích hợp D ngày 2026-11-16.** Các dấu hoàn thành U03.01–U03.09 áp dụng phạm vi kỹ thuật/blockout theo nghiệm thu từng đợt và [ma trận CLOSURE-D](../CLOSURE-D.md): [A0](U03/ACCEPTANCE-A0.md), [A1](U03/ACCEPTANCE-A1.md), [B1](U03/ACCEPTANCE-B1.md), [B2](U03/ACCEPTANCE-B2.md), [C1](U03/ACCEPTANCE-C1.md), [C2](U03/ACCEPTANCE-C2.md), [D-R1](U03/ACCEPTANCE-D-R1.md). Reviewer AI đối chiếu source/hash/log; người dùng đánh giá cảm giác và hình ảnh blockout qua chơi thử.

Giữ đúng mốc D-R1: nghiệm thu kỹ thuật `a7737f9`, source/binary kiểm chứng `0b25523`, khép kỹ thuật D `89358c5`, ghi nhận chơi thử `3439fed`. Commit hồ sơ không phải nguồn binary. Xác nhận D tích hợp không suy ngược rằng người dùng đã chơi các package B2/C1 cũ. Art/animation sản phẩm, hiệu năng U04, mạng xấu U05 và Server đóng gói **chưa được nghiệm thu**; bước model/world 30/60/120 không thay FPS render thực.

Hồ sơ U03 **ACCEPTED** theo reviewer tại `b2199687dba33f5348a723506169dd1cfc8628a6`, không có lỗi chặn. Ngày 2026-11-17, người dùng giao khép hồ sơ, fast-forward/push main và tiếp tục **U04-A** từ main mới đã xác minh; không triển khai U04-B/C/D. Bước khép chỉ sửa tài liệu, không build/tests/game hoặc tác động Editor. Các đoạn bàn giao A–D phía sau là lịch sử; source/binary `0b25523`, nghiệm thu kỹ thuật `a7737f9`, khép kỹ thuật D `89358c5`, xác nhận chơi thử `3439fed` giữ nguyên. Commit hồ sơ không phải nguồn binary.

- [x] U03.01 A0/A1: ba đòn 60/70/90, buffer 0,15 giây, chuỗi 1,45 giây, quyền hủy/hướng.
- [x] U03.02 A0/A1: năng lượng/cooldown, ưu tiên lệnh/reset combo.
- [x] U03.03 B1: né hai lượt 3 m/0,25 giây, hồi tuần tự, chặn tường/người/vực, không i-frame.
- [x] U03.04 B2: đỡ/parry/thế đỡ/phá đỡ, CC/chống khóa/X tại timestamp hit.
- [x] U03.05 C1/C2: Q Feint/E Interrupt, quái báo đòn phát hiện 10 m/leash 15 m, Tab, thắng/thua/thử lại.
- [x] U03.06 D: animation/kiếm/VFX/âm/HUD blockout kỹ thuật, kết quả/rebind/save/load và sân thử; không nghiệm thu art sản phẩm.
- [x] U03.07 Retry reset sân thử, không thay hồi sinh sản phẩm; giữ trạm hồi quy U01.

Cổng: luật Description được kiểm chứng trên Unreal (G02 A–E chỉ là tham chiếu lịch sử). Các đợt A–D giữ quyền quyết định trên server và chạy hồi quy hai client ở mạng cục bộ cho hành động vừa thêm; bàn giao log trạng thái/HP thống nhất. Chưa nghiệm thu hiệu năng đầy đủ hoặc mạng xấu U05.

### U04 — Windows và hiệu năng

Phụ thuộc: U03.

**U04 đã hoàn thành theo phạm vi điều chỉnh tại 070c43e; Build-03 là bản bàn giao; C2 hoãn (DEFERRED).** *(Mốc lịch sử lúc khép U04 ghi “U05 chưa mở”; U05 hiện đã hoàn tất và khép bên dưới.)* [Hồ sơ khép và backlog C2](U04/CLOSURE.md)

**Mốc lịch sử khi khép A/B.** A được nghiệm thu tại `50b738506f210a9c3de94c091826c7c8c2f6d49a`, binary `b35ef63c7e9ffdfbb4088544350317a8f958723c`; [Acceptance A](U04/ACCEPTANCE-A.md). B được reviewer chấp nhận tại **`251335895394c5ddb260d875a05d26462fbd1d70`**, native/binary **`8cbcb6a6d6dfc4e29bff8731a6aaab187f887cb4`**, analyzer entry-4; [Acceptance B](U04/ACCEPTANCE-B.md), [report tổng hợp](U04/R1b/Continuation/REPORT.md), [matrix69 PASS](U04/R1b/Continuation/MATRIX.csv). Đủ21 ô FPS thực30/60/120 theo profile Solo1280×720/internal50 và cadence game-thread collector entry;21 video minh họa riêng. Người dùng giao khép tài liệu, merge/push và xác minh main ngày2026-11-20. Commit khép không phải source binary mới; không chạy lại build/tests/game hoặc tác động Editor. Giữ nguyên mọi batch halted/FAIL/INVALID và evidence lịch sử. Không chứng nhận1080p/60FPS sản phẩm, GPU present/scanout, Server đóng gói, profiling C hoặc soak D. **C/D chưa triển khai; reviewer sẽ khảo sát và lập kế hoạch C.**

- [x] U04.01 Hồi quy luật/tích hợp/camera/input dưới tải trong phạm vi A đã nghiệm thu, giữ mọi lượt fail.
- [x] U04.02 Build đúng nguồn/hash; input Windows, xác nhận đúng map/player/tick trước đo trong phạm vi A đã nghiệm thu.
- [x] U04.03 FPS thực 30/60/120: đi/sprint 50/70 m trong 10 giây mô phỏng sau tăng tốc (±0,5 m), né 3 m ±0,05 m; combo 1,45 giây/220 damage với fixture riêng tắt crit — ACCEPTED trong profile/cadence B đã review.
- [x] U04.04 Profiling CPU/GPU/cấp phát C1 ACCEPTED trên Build-03. Tối ưu C2 DEFERRED theo quyết định điều chỉnh phạm vi.
- [x] U04.05 D ACCEPTED 6/6. Map, Combat, Focus, Settings và Media trên Build-03. Retry 10/10 trên binary chẩn đoán `2881dbf`.
- [x] U04.06 Hồ sơ theo từng binary đã đối soát. Phạm vi hash và giới hạn truy cập raw gốc A/B được ghi trong [hồ sơ khép](U04/CLOSURE.md).

Kế hoạch bàn giao ban đầu: A — U04.01–02 xác minh binary/hồi quy; B — U04.03 tính đúng ở các FPS; C — U04.04 profiling và sửa điểm nghẽn; D — U04.05 soak/input/vòng map. U04.06 áp dụng mỗi đợt, giữ cả lượt fail. Benchmark 40 mục tiêu/hurtbox đo truy vấn combat, không chứng minh tải 40 người chơi/server. Ghi cấu hình máy và FPS đo thực; không đạt FPS yêu cầu thì báo thiếu bằng chứng, không thay bằng giá trị cap.

Cổng: không lỗi chặn gameplay; số đo đạt trên binary thực. Cap/filename/vòng lặp mô phỏng/soak đứng menu không thay bằng chứng gameplay. Mạng cơ bản đã thử từ U01–U03; qua U04 mới nghiệm thu ma trận mạng xấu U05.

### U05 — Kiểm chứng combat qua mạng

Phụ thuộc: U04. Không sản xuất thêm nghề trước khi qua giai đoạn này.

**Trạng thái hiện hành: U05 ĐÃ KHÉP TRÊN `origin/main` (2026-12-10)** tại bàn giao kỹ thuật `6a779f624984a507311cff687fccbd209b766728` (source kiểm chứng `0ce839b24ef825412c123f7fdf128b231aa350f6`, bản vá runtime `f6833ad`) theo 6 quyết định **D1–D6**; **U06 chưa bắt đầu** (chờ review kiến trúc trước `U06.01`). [Quyết định D1–D6](U05/DECISIONS.md) · [Hồ sơ khép U05](U05/CLOSURE.md)

- [x] U05.01 Đạt theo **D2** (`U05.01`–`IncomingJitterE-01`, `OwnerDodgeResponse-02`, `RemoteDodgeMotion-02`, bản vá `AuthorityProgress-07` `f6833ad`): giữ CMC + Authority Combat Timeline ([Quyết định D1–D6](U05/DECISIONS.md), [Hồ sơ khép U05](U05/CLOSURE.md)).
- [x] U05.02 Đạt cho topology `UnrealEditor.exe -server` + 2 client `-game` trên `L_NetworkLab`; `Packaged Dedicated Server` tách thành deliverable riêng trước U10 theo **D5** ([Hồ sơ khép U05](U05/CLOSURE.md)).
- [x] U05.03 Đạt cho lát cắt di chuyển/ngắm/đòn/HP/né/CC/chết/parry trên dedicated + 2 client (`DeathConsensus-01`, `DodgeControl-02`, `ParryMatrix-01` 9/9, `VisualReactiveDodge-01/02`); cổng 2-owner `<= 100 ms` khép theo 2 tầng chứng cứ **D4 = 4A** ([Hồ sơ khép U05](U05/CLOSURE.md)).
- [x] U05.04 Đạt theo **D2** & **D6** (`U01.F.SavedMoveReplay`, `RemoteDodgeMotion-02/B120-01` hội tụ `0,005 cm`, `OwnerDodgeResponse-02`, `VisualReactiveDodge-01/02`; giữ rõ giới hạn video Client B và bảo lưu cảm giác tay người thật sang playtest U06).
- [x] U05.05 Đạt theo **D3 = 3A**: authority tách khỏi montage; `ProjectileFixture-03` đạt `PASS_PROJECTILE_LOCALHOST` (flight `0,543 s`, receipt 14 khớp 3 vai trò) và giữ cô lập làm bằng chứng U05.05 để thiết kế sạch projectile Cơ Xạ ở U06.
- [x] U05.06 Đạt theo **D1**: chốt chính sách Server-Authoritative Bảo Thủ (**Zero Rewind**) kèm Phụ lục 1.3 timing parry mạng (`ParryNetwork-09` + `ParryMatrix-01` 9/9 PASS, `RTT200-LateHit` 0 rollback HP) ([DECISIONS.md](U05/DECISIONS.md)).
- [x] U05.07 Đạt cho 4 pha disconnect/reconnect (`Startup-01`, `Active-01`, `DodgeClose-01`, `DeadReconnect-02`), duplicate/wrong-life (`DodgeRequestAdmission-02`) và lower-sequence `1 → 3 → 2 → 4` tích hợp vào `U02NetworkTests.cpp` (`AuthorityLowerSequence` PASS trong `146/146` Automation).
- [x] U05.08 Đạt cho cả 4 quyền authority (tốc độ, damage, hồi chiêu, quyền dùng kỹ năng) trong phạm vi build/lab hiện hành (`146/146` Automation PASS + runtime U01.F/U03/U05).

Ma trận: RTT 0/60/120/200 ms, mất gói 0/1/3%, có jitter; ngắt khi startup/active/né/chết; hai người đánh hoặc CC gần đồng thời.

Cổng: hai client thống nhất HP/chết, không nhân đôi hit; RTT 120 ms vẫn đọc và điều khiển được. Nếu phải đổi cấu trúc combat, sửa tại đây trước khi mở rộng nội dung.

### U06 — Kỹ năng và hai nghề bản thử

Phụ thuộc: U05.

**Trạng thái hiện hành: U06 ĐÃ KHÉP TRÊN `origin/main` (2026-12-12)** trên source kiểm chứng `fe69ca519e53768c2eb20e4cb709fafccc249ecc` (`164/164` Automation PASS gồm `146/146` U00–U05, Package Win64 `48` tệp + `3/3` Smoke PASS, `RTTMatrix-4` `3/3` PASS ở RTT `43/71/117 ms`, `SparringNet-3` `6/6` đồng thuận 3 vai trò) theo các quyết định **Q1–Q6**, **D1** (giữ Zero Rewind) và **D6** (bàn giao `PlaytestKit` chạy tay thật RTT `~120 ms`, ghi minh bạch `0` phiên phím vật lý chạy tự động). **U07 chưa bắt đầu** (bước tiếp theo là chốt ranh giới game server, xác thực và lưu dữ liệu trước `U07.01`). [Quyết định U06](U06/DECISIONS.md) · [Hồ sơ khép U06](U06/CLOSURE.md)

- [x] U06.01 Dữ liệu kỹ năng, tài nguyên, hiệu ứng, vùng đánh và quyền hủy — Đạt theo **Q1–Q2** (`U06-A0`, `U06-A1` `8816676`, `155/155` Automation PASS, `0` plugin mới). [REPORT-A1](U06/REPORT-A1.md)
- [x] U06.02 Thiết kế 10 kỹ năng mỗi nghề, chọn tám ô — Đạt (`10` kỹ năng gốc Kiếm Vũ + `10` kỹ năng gốc Cơ Xạ + `CX_BanThuong`, chọn `8` ô không trùng `Q, E, R, F, 1–4`, bản làm việc tạm thời data-driven theo **Q4**). [SKILLS_SPEC](U06/SKILLS_SPEC.md)
- [x] U06.03 Hai Biến Thức mỗi nghề; mỗi hướng thay ít nhất hai kỹ năng với đánh đổi rõ — Đạt (`Kiếm Vũ`: Phản Công / Truy Kích; `Cơ Xạ`: Cơ Động / Bẫy; mỗi hướng thay đúng 2 kỹ năng có đánh đổi rõ). [Hồ sơ khép U06](U06/CLOSURE.md)
- [x] U06.04 Kiếm Vũ: áp sát, áp lực, phản công và thoát vị trí bất lợi — Đạt (`U06-B` `5edeb39`, `158/158` PASS, Package + `3/3` Smoke + `Network-2` `6/6` đồng thuận 3 vai trò). [REPORT-B](U06/REPORT-B.md)
- [x] U06.05 Cơ Xạ: bắn, đạn/nạp đạn, cơ động, bẫy và kiểm soát đường đi — Đạt theo **Q3 & D1** (`U06-C` `d26fa69`, `161/161` PASS, `RTTMatrix-4` `3/3` PASS ở RTT `43/71/117 ms`, khóa cứng `0` Guard / `0` Parry). [REPORT-C](U06/REPORT-C.md)
- [x] U06.06 Bộ kỹ năng, tooltip, màn hình nghề và đổi nghề tại Safe Zone — Đạt theo **Q5–Q6** (`U06-D` `fe69ca5`, `164/164` PASS, `U06TooltipFormatter` 100% từ dữ liệu authority, màn hình `[K]`, HUD theo nghề, `ClassSwitchZeroLeak` `0` rò rỉ, `SparringNet-3` `6/6` PASS). [REPORT-D](U06/REPORT-D.md)
- [x] U06.07 Ghi rõ điều chỉnh PvE/PvP nếu khác; không sửa ngầm theo chế độ — Đạt (`FPvPOverride` tường minh trên 29/29 định nghĩa, hiển thị mục `Điều chỉnh PvP` / `PvE = PvP` trên Tooltip và kiểm chứng trực tuyến PvE `115/125` vs PvP `100/105` trên `SparringNet-3`). [Hồ sơ khép U06](U06/CLOSURE.md)

Cổng: hai nghề có cách đối phó lẫn nhau; đổi build không để sót skill/buff; mỗi lựa chọn công cụ có chi phí ô kỹ năng hoặc đánh đổi. **ĐẠT** (bảo lưu phiên bấm phím vật lý `LLKHF_INJECTED = 0` qua `PlaytestKit` cho playtest người thật / U10).

### U07 — Tài khoản và lưu dữ liệu

Phụ thuộc: U06.

**Trạng thái hiện hành: U07 ĐÃ KHÉP TRÊN `origin/main` (2026-12-13)** trên source kiểm chứng `bc5a34db7650fc52a5c1f0751188abdd6009227a` (`168/168` Automation PASS gồm `164/164` U00–U06 + `4/4` U07, `10/10` Backend Unit Tests PASS, `U07-B/NetAuth-2` `17/17` PASS, `U07-C/Resilience-2` `4/4` cổng thảm họa `C1–C4` PASS, Package Win64 `48` tệp + `3/3` Smoke PASS + `0` rò rỉ bí mật) theo các quyết định **U07-Q1..Q5** (`0` plugin mới, chỉ thêm module UE `"HTTP"`, opt-in `-U07BackendUrl=`). **U08 chưa bắt đầu.** [Quyết định U07](U07/DECISIONS.md) · [Hợp đồng U07](U07/CONTRACTS.md) · [Hồ sơ khép U07](U07/CLOSURE.md)

Trước U07.01, chốt ranh giới game server, xác thực và lưu dữ liệu; hợp đồng API/quyền truy cập, lỗi và giao dịch. Chọn backend theo yêu cầu đã đo; không mặc định UObject replication là lưu bền hoặc client được ghi tài sản trực tiếp.

- [x] U07.01 Tài khoản thử kín theo lời mời, xác thực và quản lý phiên — Đạt (`U07-A1` `T_A1_01/02/07`, `U07-B/NetAuth-2`, `U07AuthFlowWidgets`; mã mời & bearer token lưu SHA-256, mật khẩu `scrypt`, phân quyền 3 namespace). [REPORT-A1](U07/REPORT-A1.md) · [REPORT-B](U07/REPORT-B.md)
- [x] U07.02 Tạo nhân vật, tên, ngoại hình tạm và nghề — Đạt (`T_A1_03` trần `4` nhân vật/tài khoản, tên duy nhất không phân biệt hoa/thường, chặn `Monster`, `BuildHydrationAndCosmeticZeroImpact` ngoại hình tạm `0%` tác động chỉ số/capsule/hurtbox). [REPORT-B](U07/REPORT-B.md)
- [x] U07.03 Lưu cấp/XP, điểm, build, đồ, tiền, nhiệm vụ và điểm hồi sinh — Đạt (`schema_v1.sql` 13 bảng SQLite WAL, `T_A1_05/06`, `NetAuth-2` lưu bền Biến Thức & 8 ô qua Safe Zone, `Resilience-2` lưu bền vàng/vật phẩm/cấp/XP/SP/build/nhiệm vụ). [CLOSURE](U07/CLOSURE.md)
- [x] U07.04 Tách dữ liệu thiết kế với tài sản sở hữu; một phiên hoạt động mỗi nhân vật — Đạt (`catalog_manifest_v1.json` 29/29 kỹ năng read-only; xác thực 2 pha `PreLogin` HMAC `< 0,1 ms` + `PostLogin` `claim-character`, Strict Reject `409 ERR_CHARACTER_ALREADY_ACTIVE` & `lease_epoch` fencing, `0` pawn thứ 2). [REPORT-B](U07/REPORT-B.md)
- [x] U07.05 Giao dịch nguyên tử và mã chống thực hiện lặp cho tiền/đồ — Đạt (`BEGIN IMMEDIATE` + `synchronous=FULL`; kiểm chứng thực tế `taskkill /F` Dedicated Server trước commit `Gate C1` = `0` mất tài sản và ngay sau commit `Gate C2` = `idempotent_replay=true`, `0` nhân đôi, sửa payload → `409 ERR_IDEMPOTENCY_CONFLICT`). [REPORT-C](U07/REPORT-C.md)
- [x] U07.06 Version dữ liệu, migration, sao lưu và khôi phục — Đạt (`0001_initial.sql`, kiểm checksum & `ERR_SCHEMA_MISMATCH`, `T_A1_08` migration `v1→v2`, kiểm chứng thực tế `Gate C3` sao lưu nóng `T1` → phá hủy DB/WAL `T2` → khôi phục sạch `T1` → đăng nhập lại khớp 100% và giao dịch tiếp bình thường). [REPORT-C](U07/REPORT-C.md)
- [x] U07.07 Công cụ nội bộ tra lịch sử tài sản và lỗi; bí mật chỉ ở server — Đạt (`Backend/U07/admin_cli.py` chỉ localhost với `X-Admin-Key`, `T_A1_09`, `Gate C4` audit `6` giao dịch/`16` bút toán + `ERR_IDEMPOTENCY_CONFLICT`, **`0` rò rỉ bí mật** trên `54` tệp log/`Saved/` và `48` tệp `1.044,13 MB` `Package-1`). [REPORT-C](U07/REPORT-C.md)

Cổng: tắt server giữa lúc thưởng, đăng nhập lại và gửi lại yêu cầu không mất/nhân tài sản; khôi phục thành công một bản sao lưu thử. **ĐẠT** (`U07-C/Resilience-2`, `168/168` Automation PASS, Package + `3/3` Smoke PASS).

### U08 — Vòng PvE đầu tiên

Phụ thuộc: U07.

**Trạng thái hiện hành: U08 ĐÃ KHÉP TRÊN `origin/main` THEO PHẠM VI ĐIỀU CHỈNH `U08-Q6` (2026-12-13)** trên source kiểm chứng `653f34eab7f5660e1f70aba0e18dad97b4c18dc0` (`177/177` Automation PASS gồm `168/168` U00–U07 + `9/9` U08, `15/15` Backend Unit Tests PASS, Live E2E `E2E-8` `7/7` cổng PASS với `13` giao dịch SQLite WAL `committed` / `99` bút toán ledger / `0` rò rỉ bí mật trên `31` tệp, Package Win64 `48` tệp + `4/4` Map Smoke PASS gồm `L_U08_PvESlice.umap`). Hạng mục **`U08.02` (6 nhiệm vụ) và phần chia sẻ mục tiêu nhiệm vụ trong `U08.06` được hoãn (`DEFERRED`) theo quyết định `U08-Q6`** đã được người dùng phê duyệt (hạ tầng DB/catalog nhiệm vụ đã kiểm thử sẵn để mở lại ở `U10`/`U14.01`). **U09 chưa bắt đầu.** [Quyết định U08](U08/DECISIONS.md) · [Hợp đồng U08](U08/CONTRACTS.md) · [Hồ sơ khép U08](U08/CLOSURE.md)

- [x] U08.01 Một trung tâm, một vùng nhỏ, ba quái thường cận chiến/tầm xa/cơ động và một tinh anh — Đạt (`U08-B` `d33c375d`, bản đồ `L_U08_PvESlice.umap` LFS `131.893 B` + `4/4` Smoke PASS, 4 archetype `U08_MELEE`/`U08_RANGED`/`U08_MOBILE`/`U08_ELITE` & 7 kỹ năng `7001..7007`, giữ Zero Rewind `D1`). [REPORT-B](U08/REPORT-B.md)
- [ ] U08.02 Sáu nhiệm vụ giới thiệu di chuyển, đánh, phòng thủ, kỹ năng, trang bị và tổ đội — **DEFERRED (`U08-Q6`)** theo phê duyệt người dùng (hạ tầng `character_quests` & `catalog_manifest_v2.json` đã kiểm thử sẵn ở `U08-A1`, mở lại ở `U10`/`U14.01`). [DECISIONS](U08/DECISIONS.md)
- [x] U08.03 Tiến trình cấp 1–10, XP, lên cấp và nâng kỹ năng — Đạt (`U08-A1` + `U08-C`: trần cấp 10, `+1 SP`/cấp từ cấp 2, nâng bậc `1→3` & phân lại điểm miễn phí tại Khu An Toàn trên `[K]`, `0%` rò rỉ sang `ERuleSet::PvP`, kiểm chứng `E2E-7`). [REPORT-A1](U08/REPORT-A1.md) · [REPORT-C](U08/REPORT-C.md)
- [x] U08.04 AI phát hiện, tiếp cận, đánh, rút về/reset — Đạt (`AU08PvEMonster` trạng thái `Idle/Chase/Attack/Returning/Defeated`, telegraph rõ, leash & bảo vệ Khu An Toàn, bất khả xâm phạm khi rút về và hồi đầy HP khi reset; `U08.B.AILeashResetAndSafeZoneProtection`). [REPORT-B](U08/REPORT-B.md)
- [x] U08.05 Drop, nhặt đồ, kho và kho nhận thưởng khi đầy — Đạt (Drop gắn `IdempotencyKey` xác định, đầy túi `80/80` chặn sạch `[KHO DAY]` giữ nguyên đồ trên đất, thưởng Tinh Anh đổ an toàn `reward_overflow` `[KHO THUONG]`, Rương Kho `160` ô, mặc trang bị `8` ô và UI `[I]` 4 tab; `E2E-7` cổng `E2–E3`). [REPORT-C](U08/REPORT-C.md)
- [x] U08.06 Checkpoint, chết/hồi sinh *(Đạt)* và chia sẻ mục tiêu nhiệm vụ đúng điều kiện *(DEFERRED theo `U08-Q6`; hàm `EvaluateQuestShareEligibility` `30 m` đã kiểm thử sẵn)* — Lưu Checkpoint `U08_HUB_GATE`/`U08_FIELD_OUTPOST` bền trên SQLite WAL, chết hiện `UU08RespawnWidget` và hồi sinh tại Checkpoint sau `5 s` với `0` lệnh quản trị (`E2E-7` cổng `E4–E5`). [CLOSURE](U08/CLOSURE.md)
- [x] U08.07 UI lỗi rõ khi thiếu điều kiện, đầy kho hoặc mất mạng — Đạt (`FormatUserErrorMessage` + `U08PvEHUD` + `UU08InventoryWidget` tiền tố phi-màu sắc `[KHO DAY]` / `[KHO THUONG]` / `[THIEU DIEU KIEN]` / `[MAT KET NOI]`, lọc sạch `100%` bí mật; kiểm chứng `U08.C.ErrorBannerAndDisconnectRedaction` & `E2E-7` cổng `E3/E6/E7`). [REPORT-C](U08/REPORT-C.md)

Bàn giao: vòng nhận mục tiêu → đánh → thưởng → chỉnh build → thử thách mới. Cổng: người mới hoàn thành chuỗi, thoát/vào vẫn tiếp tục được, không cần lệnh quản trị. **ĐẠT theo phạm vi điều chỉnh `U08-Q6`** (`E2E-7` `7/7` GATES PASS, `177/177` Automation PASS, `15/15` Backend PASS, Package + `4/4` Smoke PASS).

### U09 — Dungeon bốn người và PvP 1v1

Phụ thuộc: U08.

**Trạng thái hiện hành: U09 ĐÃ KHÉP TRÊN `origin/main` (2026-12-14)** trên source kiểm chứng `aae6bc8a231b3665c6c36cf19e7127db4853e0b5` (`192/192` Automation PASS gồm `177/177` U00–U08 + `15/15` U09, `25/25` Backend Unit Tests PASS với `0` warnings dưới `-W error`, Live E2E `E2E-13` `4/4` cổng PASS với 4-client Dungeon thật & 2-client PvP 1v1 thật / `18` giao dịch SQLite WAL `committed` / `144` bút toán ledger / `0` rò rỉ bí mật trên `33` tệp, Package Win64 `48` tệp `1.049,92 MB` + `6/6` Map Smoke PASS gồm `L_U09_DungeonSlice.umap` & `L_U09_PvPArena.umap`). **U10 chưa bắt đầu.** [Quyết định U09](U09/DECISIONS.md) · [Hợp đồng U09](U09/CONTRACTS.md) · [Hồ sơ khép U09](U09/CLOSURE.md)

- [x] U09.01 Mời/rời/giải tán tổ đội, instance và kết nối lại đúng phiên — Đạt (`U09-A1` `1b92e42c`: `Backend/U07/coordination.py` `U09CoordinationService` Party `1..4`/Instance Registry/Join Ticket `v1` + `T_U09_B02..B08`; `U09-C1` client #3 reconnect vào đúng instance đang dở). [REPORT-A1](U09/REPORT-A1.md) · [REPORT-C](U09/REPORT-C.md)
- [x] U09.02 Dungeon 15–20 phút: nhóm quái, tinh anh, boss ba cơ chế; không bắt buộc nghề chưa có — Đạt (`U09-B` `24222c7c`: bản đồ `L_U09_DungeonSlice.umap` LFS `82.669 B`, 3 chặng nhóm quái/Tinh Anh/Boss `AU09DungeonBoss` `U09_BOSS_CORE_WARDEN` 3 cơ chế + Thanh Thế, vượt qua với mọi tổ hợp `Kiếm Vũ`/`Cơ Xạ`, `BossThreeMechanicsAndBothClasses` & `U09-C1`). [REPORT-B](U09/REPORT-B.md)
- [x] U09.03 Cứu đồng đội, checkpoint, wipe/reset và thưởng cá nhân đúng một lần — Đạt (`U09-B` + `U09-C1`: cứu `5 s` hồi `30% HP` bị ngắt khi dính đòn & khóa cứu khi giao tranh Boss, checkpoint nội bộ, Wipe/Reset sạch Boss & phòng, thưởng cá nhân gắn `IdempotencyKey` + `reward_overflow` chống mất/nhân đồ; `Revive5sInterruptAndBossLock`, `WipeResetCleanAndIdempotentClear`). [REPORT-B](U09/REPORT-B.md) · [CLOSURE](U09/CLOSURE.md)
- [x] U09.04 Bản cốt truyện một người, chỉnh encounter/phần thưởng — Đạt (`U09-B` + `U09-C2`: chế độ `StorySolo` tái dùng `L_U09_DungeonSlice` với hệ số Boss `6.300 HP` và thưởng `300 XP / 120 Gold / 1 Core`; `StorySoloScalingAndLowerReward`). [REPORT-B](U09/REPORT-B.md) · [REPORT-C](U09/REPORT-C.md)
- [x] U09.05 Ghép 1v1 không xếp hạng, chuẩn hóa build, cấm đồ ngoài trận — Đạt (`U09-A1` + `U09-C`: hàng chờ FIFO không xếp hạng `T_U09_B05`, bản đồ `L_U09_PvPArena.umap` LFS `61.933 B`, chuẩn hóa `1.000 HP`, khóa `ERR_FORBIDDEN_IN_PVP`, build tạm trong pha chuẩn bị `PvPPrepBuildTempAndZeroPvELeak`, kiểm chứng `U09-C3`). [REPORT-C](U09/REPORT-C.md)
- [x] U09.06 Bắt đầu/kết thúc/hòa/chết đồng thời/bỏ trận/reconnect — Đạt (`U09-C` `aae6bc8a`: đủ nhánh KO/Hòa hết giờ/Chết đồng thời `U09-Q3`/Bỏ trận/Bảo toàn Pawn dễ tổn thương khi disconnect & reclaim chính xác Pawn `750 HP` khi reconnect ở `U09-C3`; `PvPOutcomeKOAndTimeoutDrawWin`, `PvPSimultaneousKOAndForfeit`, `PvPDisconnectVulnerableAndReconnect`). [REPORT-C](U09/REPORT-C.md)
- [x] U09.07 Ngăn buff/chỉ số PvE lọt vào PvP; bảng kết quả dễ hiểu — Đạt (`U09-A1` + `U09-C`: 4 lớp cô lập PvE ↔ PvP, `ScrubAllEffectsAndResetForPvP`, trả đúng trạng thái PvE `1.380 HP` & `build_revision` `[2,2]` ở `U09-C3`, bảng kết quả thuần C++ `UU09DungeonResultWidget` & `UU09PvPResultWidget`; `PreMatchScrubAndValidPvEStateRestore`, `ResultWidgetsPvPAndDungeon`). [CLOSURE](U09/CLOSURE.md)

Cổng: bốn client hoàn thành dungeon, thưởng đúng; mọi trận 1v1 kết thúc và trả nhân vật về trạng thái hợp lệ. **ĐẠT** (`E2E-13` `4/4` GATES PASS với 4-client Dungeon + 2-client PvP 1v1 + `0` rò rỉ bí mật, `192/192` Automation PASS, `25/25` Backend PASS, Package + `6/6` Smoke PASS).

### U10 — Bản thử kín & Nhịp dừng Art 1 (Art Vertical Slice)

Phụ thuộc: U09.

**Quyết định lộ trình Art 2 nhịp (chốt ngày 2026-12-13):** Thay vì dồn 100% model và animation tới tận `U14`, dự án chia sản xuất Art thành **2 nhịp rõ ràng**:
- **Nhịp Art 1 (`U10.A`, ngay sau `U09` và khung build kỹ thuật `U10.01–U10.03`):** Dừng một nhịp gọn để dựng **pipeline Art Anime chuẩn** (Skeleton dùng chung 6 nghề, 1–2 model anime mẫu, toon shader/outline, vũ khí & bộ animation nền cho 2 nghề đầu `Kiếm Vũ` + `Cơ Xạ`, 1 mẫu quái/boss đại diện). Bản thử kín 4–8 người thật (`U10.04–U10.07`) chạy trên lát cắt này để khóa luôn cảm giác đọc đòn, camera, tầm vũ khí và FPS GPU thực trước khi mở rộng sang 6 nghề (`U11`).
- **Nhịp Art 2 (`U14`):** Sản xuất hàng loạt phần model, animation, VFX, âm thanh và bản đồ còn lại theo đúng khuôn Skeleton/Shader/ngân sách GPU đã khóa ở `U10.A`, cuốn chiếu từng lát cắt.

- [ ] U10.01 Build Windows có phiên bản, kiểm tra tương thích server và truy cập giới hạn.
- [ ] U10.02 Báo lỗi kèm phiên bản/phiên chơi/log phù hợp.
- [ ] U10.03 Hướng dẫn trong game (có thể mở lại phần hướng dẫn tân thủ từ `U08.02` `DEFERRED`), cài đặt hình/âm và thoát an toàn.
- [ ] U10.A1 *(Nhịp Art 1 — Pipeline & Rig chuẩn)* Chốt 1 bộ Skeleton/Rig anime dùng chung cho cả 6 nghề, quy ước tỷ lệ/socket vũ khí, cấu trúc thư mục và quyền phân phối asset.
- [ ] U10.A2 *(Nhịp Art 1 — Model & Shader mẫu)* Dựng 1–2 model nhân vật anime mẫu, Toon Shader/Outline chuẩn, vũ khí mẫu `Kiếm Vũ` & `Cơ Xạ` và 1 mẫu quái/boss đại diện (`0%` tác động capsule/hurtbox/tầm đánh authority).
- [ ] U10.A3 *(Nhịp Art 1 — Animation & Hiệu năng thực)* Bộ animation nền (locomotion, né, đỡ/parry, combo và kỹ năng đại diện 2 nghề đầu), đối soát khớp hit/telegraph/camera và đo FPS GPU thực (mở lại `U04-C2` khi cần) trước khi bước vào `U11`.
- [ ] U10.04 Mời 4–8 người trước trên bản Vertical Slice, tăng theo sức tải đo được.
- [ ] U10.05 Đo FPS (CPU/GPU thực với model anime), memory, thời gian khung server, băng thông, lệch vị trí và lỗi lưu.
- [ ] U10.06 Quan sát đọc đòn, latency, camera, nguyên nhân thua và khả năng tự học.
- [ ] U10.07 Thông báo dữ liệu có thể xóa; không nhận tiền hoặc hứa giữ tiến trình.

Cổng: không lỗi tài sản/quyền tài khoản nghiêm trọng đã biết; không lỗi chặn dungeon; hai nghề đối phó được; pipeline Skeleton/Rig/Shader/Animation mẫu đạt cảm giác đọc đòn và ngân sách FPS GPU thực; người mới hoàn thành hướng dẫn không cần giải thích trực tiếp. Bàn giao báo cáo sửa ưu tiên. Sửa combat/mạng và chuẩn rig trước mở rộng thế giới.

### U11 — Sáu nghề và chiều sâu build

Phụ thuộc: U10 (bao gồm cổng Art Vertical Slice `U10.A`). Thứ tự: Phá Trận → Hộ Ước → Ấn Sư → Ảnh Quyền, lần lượt kiểm chứng tầm dài, hỗ trợ/khiên, vùng tác dụng và bắt/quật. Các nghề mới kế thừa trực tiếp bộ Skeleton/Rig & quy ước Toon/Socket đã khóa tại `U10.A` (dùng vũ khí/clip tạm hoặc tái dùng rig chuẩn trong khi hoàn thiện cơ chế; sản xuất bộ model/animation riêng hàng loạt ở `U14`).

- [ ] U11.01 Mỗi nghề đi qua thiết kế, hoạt ảnh, mạng, PvE và PvP.
- [ ] U11.02 Kiểm tra tương tác CC, khiên, projectile, bẫy và vùng kỹ năng.
- [ ] U11.03 Kiểm tra 21 cặp nghề tính cả cùng nghề.
- [ ] U11.04 Hoàn thiện Biến Thức, ghi nhận đóng góp nghề hỗ trợ.
- [ ] U11.05 Công cụ tạo kỹ năng/encounter và kiểm tra dữ liệu tự động.

Cổng: thêm nghề không sao chép toàn bộ combat; không khóa vô hạn hoặc bộ kỹ năng vô hiệu hóa hoàn toàn nghề khác.

### U12 — Cấp 50, trang bị và kinh tế

Phụ thuộc: U11.

- [ ] U12.01 Các dải 1–10, 11–20, 21–35, 36–50; chốt XP/chỉ số/vật liệu trước sản xuất hàng loạt.
- [ ] U12.02 Sáu phẩm chất, bộ 2/4/6, ngọc, nâng +10.
- [ ] U12.03 Chế tạo theo ngân sách thuộc tính và danh sách hiệu ứng hợp lệ.
- [ ] U12.04 Tháo đồ, kho thành phố, giao dịch trực tiếp.
- [ ] U12.05 Nguồn tạo và tiêu tiền/đồ; ngăn vòng lặp kiếm tài sản vô hạn.
- [ ] U12.06 Kiểm thử đổi nội dung sau xác nhận, gửi lặp, mất mạng giữa giao dịch.
- [ ] U12.07 Ngưỡng thưởng boss ghi nhận cả damage, hồi máu và bảo vệ.

Cổng: lên cấp/đổi build không ngõ cụt; kinh tế không có lỗi nhân tài sản hoặc công thức tạo tiền vô hạn.

### U13 — Thế giới 40 người, raid và PvP đội

Phụ thuộc: U12.

Trước U13.01, chốt vòng đời instance/phân khu, nơi giữ quyền sở hữu nhân vật khi chuyển khu và ngân sách tải bằng thử nghiệm đo được; không mặc định một map lớn hoặc số kết nối tương đương sức tải MMORPG.

- [ ] U13.01 Phân khu 40 người, ưu tiên tổ đội cùng nơi, đồng bộ theo phạm vi quan tâm.
- [ ] U13.02 Chuyển khu không mất/nhân nhân vật; boss thế giới và thưởng cá nhân.
- [ ] U13.03 Raid tám người, nhiều cấu hình nghề, xử lý bỏ dở/reconnect.
- [ ] U13.04 PvP 3v3; xếp hạng 1v1/3v3 riêng, chuẩn hóa sức mạnh.
- [ ] U13.05 Ghép theo trình độ, vùng mạng và thời gian chờ; xử lý bỏ trận/thông đồng.
- [ ] U13.06 Bạn bè, bang hội, chat, tìm nhóm, chặn/báo cáo và công cụ xử lý vi phạm.

Cổng: 40 nhân vật thật sự di chuyển và chiến đấu trong phân khu, không chỉ 40 kết nối đứng yên; raid/trận đội và chuyển khu có kết quả nhất quán.

### U14 — Nội dung và hình ảnh sản phẩm đầy đủ *(Nhịp dừng Art 2 — Sản xuất hàng loạt)*

Phụ thuộc: U13 và bộ khuôn Skeleton/Rig/Shader đã khóa tại `U10.A`; sản xuất cuốn chiếu từng lát cắt nội dung theo chuẩn đã kiểm chứng, không dồn dựng lại pipeline từ đầu.

Ngân sách nội dung đầu: một thành phố, bốn vùng theo dải cấp, bốn dungeon, một raid, hai boss thế giới, hai bản đồ đấu trường, sáu nghề tối thiểu 10 kỹ năng/nghề chọn tám và hai Biến Thức.

- [ ] U14.01 Tuyến chính nối đủ cấp 1–50 (tích hợp hoàn chỉnh tuyến nhiệm vụ mở đầu `U08.02` `DEFERRED`), nhiệm vụ phụ theo nhu cầu XP/khám phá.
- [ ] U14.02 Thay asset tạm bằng bộ thống nhất và có quyền phân phối.
- [ ] U14.03 Animation, VFX, âm thanh, UI; kiểm tra lại hit khi thay model/clip.
- [ ] U14.04 Tối ưu texture/mesh/ánh sáng/hiệu ứng/số đối tượng.
- [ ] U14.05 Trang phục không giấu tín hiệu nghề hoặc tạo lợi thế thị giác.

Cổng: đi từ tạo nhân vật tới cấp 50 bằng nội dung có mục đích, không lặp vô lý để bù khoảng thiếu.

### U15 — Alpha đầy đủ và beta

Phụ thuộc: U14.

- [ ] U15.01 Vòng tài khoản → cấp 50 → PvE endgame → PvP → kinh tế.
- [ ] U15.02 Lỗi server/mạng trong mọi giao dịch nhạy cảm; yêu cầu giả, spam và dữ liệu sai.
- [ ] U15.03 Kiểm tra quyền quản trị, logging và bảo vệ thông tin nhạy cảm.
- [ ] U15.04 Tăng người chơi theo đợt có giới hạn; chốt cấu hình PC tối thiểu qua đo.
- [ ] U15.05 Tải combat, thưởng/chuyển khu đồng thời, thử dài hạn phát hiện leak.
- [ ] U15.06 Vá phiên bản, bảo trì, migration và khôi phục.
- [ ] U15.07 Chính sách tài khoản, riêng tư, hỗ trợ, phát hành; thời điểm wipe cuối trước cam kết giữ tiến trình.

Cổng: không còn lỗi nghiêm trọng tài sản/bảo mật/tiến trình/kết thúc trận; quy trình khôi phục đã thử thành công.

### U16 — Phát hành và vận hành

Phụ thuộc: U15.

- [ ] U16.01 Khóa release candidate, chỉ nhận sửa lỗi cần thiết; rà quyền phân phối asset.
- [ ] U16.02 Cài/cập nhật, thông báo bảo trì, hỗ trợ và giới hạn người chơi theo tải/ngân sách.
- [ ] U16.03 Cảnh báo lỗi server/lưu, tải, đăng nhập và giao dịch bất thường.
- [ ] U16.04 Rollback code và khôi phục dữ liệu có quy trình riêng; không coi chúng là cùng một việc.
- [ ] U16.05 Ưu tiên lỗi tài sản/kết nối/tiến trình trước thêm nội dung.
- [ ] U16.06 Theo dõi kinh tế, cân bằng, ghép trận và chi phí/người chơi đồng thời.
- [ ] U16.07 Nội dung mới đi qua thiết kế → thử kín → kiểm thử → phát hành.

Cổng nền tảng: game vận hành ổn định, dữ liệu được bảo vệ, có quy trình hỗ trợ và khôi phục. Game online vẫn cần bảo trì liên tục.

## 3. Hợp đồng và ranh giới hệ thống

| Nhóm | Nội dung thống nhất |
| --- | --- |
| Lệnh | Số thứ tự, hành động, hướng và thời gian; server kiểm tra quyền |
| Nhân vật | Vị trí, hành động, HP, tài nguyên, CC, cooldown và phiên bản trạng thái |
| Kỹ năng | ID ổn định, nghề, các pha, chi phí, mục tiêu, vùng đánh, hiệu ứng, quyền hủy |
| Vật phẩm | Tách định nghĩa món và bản thể sở hữu; không dùng tên hiển thị làm ID |
| Combat | Nguồn/đích, kỹ năng, thời gian, hit, damage, lý do từ chối |
| Tiến trình | XP/cấp, build, nhiệm vụ, checkpoint, phiên bản dữ liệu |
| Tài sản | Mã giao dịch duy nhất, nguyên tử, lịch sử và chống gửi lặp |
| Instance | Thành viên, vòng đời, kết quả, quyền thưởng |

Luật combat không nằm trong animation/UI. Server không tin damage, tiền hoặc kết quả hit tự khai từ client. Chi tiết thư viện/schema được chốt trong nhiệm vụ tương ứng trước khi nhân rộng, không chọn chỉ vì đã có tên package trong project.

Hợp đồng nền chốt tại U00, cụ thể hóa action/collision tại U02:

- Dữ liệu thiết kế dùng mét/giây; transform Unreal dùng centimet, 1 m = 100 cm. Đổi tại ranh giới, tên trường ghi rõ Meters/Cm/Seconds; test phép đổi và round-trip.
- X tiến, Y phải, Z lên; góc dùng độ. Ghi rõ world/local, vị trí chân/tâm capsule, hướng thân/di chuyển/ngắm; không suy ra từ orientation của mesh nhập vào.
- Clock gameplay theo mô phỏng world/session, không dùng giờ hệ điều hành hoặc số frame. Khi chạy mạng, server giữ quyền thời gian; đồng bộ/bù trễ hoàn thiện ở U05. Test dùng clock điều khiển được.
- Khoảng thời gian nửa mở `[start,end)`, đúng deadline là hết hiệu lực; frame vượt biên vẫn phải xét phần khoảng thời gian liên quan. Thứ tự sự kiện cùng thời điểm theo Description; không dựa vào thứ tự callback collider.
- Menu không pause thế giới theo luật sản phẩm. Chính sách reset clock khi đổi world/session phải được ghi rõ; không dùng deadline cũ sang phiên mới.
- Montage/notify phục vụ trình bày; không xác nhận hit/damage. Luật sở hữu action; animation phản ánh phase và kết quả đã xác nhận.

## 4. Kiểm thử xuyên suốt

- Luật: damage, timing, buffer, charge, CC, XP và ngọc.
- Tích hợp: vào trận, thưởng, đổi nghề, save/load và migration.
- Mạng: latency/jitter/loss, reconnect, sai thứ tự và gửi lặp.
- Nội dung: dữ liệu thiếu, Blueprint/asset mất tham chiếu, vùng đánh sai, nhiệm vụ không hoàn thành được.
- Hiệu năng: build thực, máy mục tiêu, phiên dài và combat đông người.
- Người chơi: học điều khiển, đọc đòn, hiểu thất bại và động lực chơi tiếp.

Mỗi U01–U03 có smoke test packaged Windows ngoài Editor cho nội dung vừa thêm, kiểm tra Blueprint compile, missing reference và map cook. Mỗi báo cáo ghi nguồn/commit, engine/toolchain, lệnh, exit code, số test pass/fail và giới hạn; không coi 0 test là đạt. U04 giữ vai trò nghiệm thu hiệu năng đầy đủ. Bằng chứng kỹ thuật không thay kiểm tra cảm giác điều khiển và khả năng đọc đòn.

Công cụ theo nhu cầu: sân combat, hiển thị vùng đánh/trạng thái/cooldown, tạo build thử, giả lập mạng xấu, kiểm tra dữ liệu, nhật ký tài sản và phục hồi tài khoản thử. Chức năng debug không cấp quyền cho client phát hành.

## 5. Kiểm soát phạm vi và rủi ro

Bản thử kín chỉ dựng bộ Art Vertical Slice mẫu `U10.A` cho 2 nghề đầu để khóa chuẩn Skeleton/Rig/Shader/FPS; chưa làm bốn nghề còn lại, raid, thế giới 40 người, xếp hạng, giao dịch, bang hội đầy đủ, kinh tế cấp 50 hoặc sản xuất art hàng loạt của `U14`. Đây là hoãn theo giai đoạn, không tự xóa mục tiêu sản phẩm.

Không thêm gacha, cửa hàng, thú cưỡi, lãnh thổ hoặc tính năng ngoài Description vào đường phát triển chính.

| Rủi ro | Cách xử lý |
| --- | --- |
| Combat không vui | Thử từ U03/U06/U10; sửa trước mở nội dung |
| Mạng buộc viết lại | Server/hai client từ U01, một đòn qua server ở U02, hồi quy U03; mạng xấu U05 trước sản xuất nghề hàng loạt |
| Khối lượng art vượt sức | Asset hợp giấy phép, rig/bộ hình thống nhất, thay dần |
| Mất/nhân tài sản | Giao dịch nguyên tử, chống lặp, log và thử khôi phục |
| Không đủ tải hoặc tiền | Giới hạn thử, đo chi phí trước mở rộng; không hứa số CCU toàn hệ |
| AI tạo thay đổi khó kiểm soát | Nhiệm vụ nhỏ, review diff, kiểm tra nghiệm thu và commit có thể hoàn tác |

## 6. Bước bắt đầu và cập nhật lịch

Đường phụ thuộc: U00 → U01 → U02 → U03 → U04 → U05 → U06 → U07 → U08 → U09 → U10 *(kèm Nhịp Art 1: U10.A)* → U11 → U12 → U13 → U14 *(Nhịp Art 2: sản xuất hàng loạt)* → U15 → U16.

Thứ tự đầu: quản lý phiên bản → build sạch/sân thử U00 → nhân vật và server/hai client U01 → hợp đồng action/collision và một đòn qua server U02 → combo/phòng thủ U03 → Windows/hiệu năng U04 → mạng xấu U05. Mốc kiểm chứng MMORPG quan trọng nhất là combat hai client qua server dưới mạng xấu; phép thử mạng cơ bản không được bỏ qua để chờ U05.

Cuối mỗi phiên ghi việc hoàn thành, bằng chứng, lỗi mới và nhiệm vụ tiếp theo. Cuối mỗi giai đoạn cập nhật thời gian thực tế, backlog và phạm vi. Lập lịch tuần sau U05 dựa vào năng lực thực tế, không quy đổi một câu trả lời AI thành thời gian sản xuất nội dung đã hoàn thành.

## 7. Bổ sung combat: Parry, Counter, Feint và Interrupt

Các nhiệm vụ này bổ sung vào giai đoạn hiện có, không chờ tới giai đoạn mới sau phát hành.

- [x] U03.08 Parry qua nút đỡ: cửa sổ 0,12 giây, khoảng cách mở 0,60 giây, một hit/cửa sổ; giữ nút thành đỡ thường, không tự phản đạn, gây choáng hoặc bất tử.
- [x] U03.09 Hạ tầng Feint/Interrupt bằng kỹ năng thử: Feint đúng startup, ưu tiên trước combo, khóa 0,20 giây và giới hạn 1 giây; Interrupt đúng hit/pha và không hoàn tài nguyên.
- [x] U05.09 Đạt **`10 / 10` PASS** trên `f6833ad` (`ParryNetwork-09` L0 `PASS_PARRY_LOCALHOST` + `ParryMatrix-01` 9/9 PASS: RTT `70,9/133,4/202,6 ms`, Loss `1%/3%`, Jitter `5–55 ms`, `RTT200-LateHit` Zero Rewind, `RTT120-EarlyBlock`, `L0-CooldownRepeat` chống gửi lặp `0,60 s`), cửa sổ parry cố định `0,12 s`, 3 vai trò đồng thuận ([DECISIONS.md](U05/DECISIONS.md), [CLOSURE.md](U05/CLOSURE.md)).
- [ ] U06.08 Chốt đòn nghề có Feint, pha bị ngắt và kỹ năng khai thác parry. Kiếm Vũ thiên phản công, Hộ Ước bảo vệ; không tự cấp parry cho Cơ Xạ/Ấn Sư.

Cổng U03 bổ sung: thử parry tại 0, ngay trước/đúng 0,12 giây; mở lại trước/đúng 0,60; sai hướng, hết thế đỡ, giữ nút, đòn bắt/xuyên đỡ, đòn không parry được nhưng đỡ được, nhiều hit/người tấn công đồng thời. Xác nhận parry không tự counter và không ngắt boss. Thử Feint ngoài startup, khi đang hồi, ưu tiên lệnh với combo; ngắt không tự gây choáng. Chạy biên thời gian ở 30/60/120 FPS.

Cổng U05 bổ sung: hai client đồng thuận kết quả parry/đỡ/trúng; không lợi dụng gửi lặp hoặc thời gian client để mở thêm cửa sổ. Cổng U06 bổ sung: phản công có điều kiện/đánh đổi rõ, không bảo đảm trúng và không tạo chuỗi hủy vô hạn.

## Lịch sử bàn giao và nghiệm thu U03 — từ 2026-11-07

Các giới hạn “chưa giao đợt sau”, “chưa chơi thử” và “chưa khép U03” dưới đây mô tả thời điểm từng đợt. Trạng thái tổng hợp hiện hành nằm tại mục U03 ở trên; không sửa ngược manifest, bằng chứng hoặc failed runs theo trạng thái tài liệu mới.

Giữ ID U03.01–U03.09 và luật gameplay. Chia A–D thành A0 hợp đồng/model, A1 combo, B1 né/motor, B2 defense/CC/X, C1 Q/E, C2 encounter/Tab/Retry, D presentation/settings/integration. Mỗi đợt nhánh riêng từ main đã nghiệm thu đợt trước; build/test clone đã commit, báo cáo và dừng review. ACCEPTED không tự cho merge hoặc đợt sau. A0 không có gameplay mới nên không package/launcher; A1–D giữ cổng package/input thật/dedicated Editor+hai client. Chỉ A0 được giao. [Contracts](U03/CONTRACTS.md), [Tests](U03/TEST-MATRIX.md).

**U03-A0 ACCEPTED về kỹ thuật tại32603b1, source kiểm chứngc33f2fc.** [Nghiệm thu](U03/ACCEPTANCE-A0.md), [báo cáo](U03/REPORT-A0.md):70/70 Automation, Generate/Editor/Game thành công; chỉ hợp đồng/model. Giữ lịch sử NOT ACCEPTED tại6abfbf4 và6f7b7b7 cùng bằng chứng gốc. Người dùng đã giao khép hồ sơ và fast-forward main; không chạy lại build/tests khi chỉ sửa tài liệu. Chưa nghiệm thu gameplay/input/collision adapter/hai client U03, chưa khép U03 tổng thể và **chưa giao A1**. Dừng sau khép/merge A0.


**U03-A1 ACCEPTED về kỹ thuật tại `6ae268e`, source kiểm chứng `0957867e`**: combo/dispatcher/resource runtime, cooperative collision barrier, ba clip blockout và HUD. Editor/Game thành công; Automation78/78, package Windows/smoke3/3, input thật46+16 checks và network19+reconnect2 checks. Reviewer đối chiếu165/165 artifact,147 bản text và34 source blob; không chạy lại build/tests. [Nghiệm thu A1](U03/ACCEPTANCE-A1.md), [báo cáo](U03/REPORT-A1.md), [ma trận](U03/A1-TEST-MATRIX.md). Animation vẫn blockout, đòn1 giữ clip U02, đòn2–3 riêng; montage không quyết định hit/damage, chưa nghiệm thu hình ảnh sản phẩm. Người dùng đã giao khép tài liệu và fast-forward/push main; không sửa nguồn hoặc chạy lại build/tests. Dừng sau khép/merge A1, chưa tạo nhánh hoặc triển khai B1. A1 được giao sau khi A0 đã khép; các câu về chưa giao A1 phía trên mô tả thời điểm khép A0.

**U03-B1 được giao riêng ngày2026-11-12 từ main04f902e; READY_FOR_REVIEW**, source `6603c30`: né/motor swept capsule,2 lượt hồi tuần tự, buffer, startup replacement, snapshot/HUD và reuse locomotion blockout. Editor/Game/package thành công; Automation90/90 gồm12 B1 mới; smoke3/3; input/video38+17, network20/reconnect2. [Báo cáo](U03/REPORT-B1.md), [hợp đồng](U03/B1-CONTRACTS.md), [ma trận](U03/B1-TEST-MATRIX.md), [checklist](../Play-U03-B1-CHECKLIST.md). Giữ failed/invalid runs và giới hạn trong báo cáo. Các câu chưa giao B1 phía trên là lịch sử A1. Chưa ACCEPTED, không merge main hoặc bắt đầu B2; art sản phẩm/prediction/U04 còn ngoài phạm vi.

**Review B1 b2c9676: NOT ACCEPTED**, lỗi preview/commit khác vị trí tại timestamp giữa bước. Bằng chứng90 tests và216 artifacts giữ nguyên, hợp lệ cho ca đã kiểm; [review và lịch sử](U03/REVIEW-B1-b2c9676.md). **B1 R1 READY_FOR_REVIEW**, source `3fd6c3d`: retained swept trajectory dùng chung cho collect/commit, scope StepUp survivor, relative pawn CCD. Cold Editor/Game/package thành công;93/93 Automation, smoke3/3, input/video38+17, dedicated+hai client20 và live reconnect2 mới. [Báo cáo hiện tại](U03/REPORT-B1.md), [hợp đồng R1](U03/B1-R1-CONTRACTS.md), [manifest riêng](U03/Evidence/B1-R1/MANIFEST.json). Không đổi luật hướng/cost/timing, chưa ACCEPTED/merge/B2; đoạn READY source6603c30 phía trên là lịch sử bàn giao cũ.


**U03-B1 ACCEPTED (technical) at `4a8b7e82c10b16c31a89bb0a0c25ce06019b6cc4`, verified source `3fd6c3d82e3c85a1eda6be8d35961c863019d4f7`.** The user authorized documentation closure and fast-forward/push of main. [Acceptance](U03/ACCEPTANCE-B1.md), [report](U03/REPORT-B1.md), [matrix](U03/B1-TEST-MATRIX.md). Previously reviewed results:93/93 Automation, Editor/Game/package succeeded, smoke3/3, physical input38+17, network20/reconnect2. No builds/tests were rerun for documentation closure. Keep the earlier NOT ACCEPTED review and all evidence/failed runs unchanged. Animation/presentation remain blockout; no product visual acceptance or overall U03 closure. Earlier READY_FOR_REVIEW/no-merge statements above are historical. Stop after B1 closure/merge; **B2 is not assigned**.


**U03-B2 READY_FOR_REVIEW**, branch `u03/b2-defense-cc`, based on main `88244cf`, verified native source `515f8190a35afbc8663669419c6ce502967e3df3`. Defense/parry/posture/CC/anti-lock/X use the existing authority timeline and resolver. Cold Editor/Game/package succeeded;107/107 Automation, three-map smoke3/3, physical input/video22, ordered two-note output loopback, dedicated Editor+two clients21 live checks plus6 independent sample comparisons, dodge network regression22 and live reconnect2. [Report](U03/REPORT-B2.md), [contracts](U03/B2-CONTRACTS.md), [matrix](U03/B2-TEST-MATRIX.md), [manifest](U03/Evidence/B2/MANIFEST.json). Original Editor/private config are preserved; failed/invalid runs remain. Historical unassigned-B2 statements above describe earlier deliveries. No ACCEPTED, main merge, C1/C2, packaged Server or product visual acceptance.


**U03-B2 ACCEPTED (technical) at `fa5c74cbd9853faa23a642d8c73c667c7e3682d2`, verified source `515f8190a35afbc8663669419c6ce502967e3df3`.** The user explicitly authorized documentation closure and fast-forward/push of main. **The user has not playtested B2; presentation remains blockout, and feel/readability/product visuals are not accepted.** [Acceptance](U03/ACCEPTANCE-B2.md), [report](U03/REPORT-B2.md), [matrix](U03/B2-TEST-MATRIX.md). Existing recorded results are preserved without reruns; original evidence/manifests and failed/invalid runs are unchanged. This closure changes documentation only, with no runtime/config/tooling changes or Editor interaction. Earlier READY_FOR_REVIEW/no-merge statements are historical. Stop after remote SHA verification; no C1/C2 assignment or overall U03 closure.


**U03-C1 READY_FOR_REVIEW** tại bàn giao `db592ff`, branch `u03/c1-skills` từ main `f826371b9409c39453e5bd2ed8f8414749f1d34b`, verified native/content source `dbe10dab1cd6a9b14c28c732aba66f21d525ac69`: Q/E, Feint và direct-hit Interrupt qua authority timeline/resolver hiện có. Cold Editor/Game/package đạt;117/117 Automation U00–C1, smoke3/3, input/video24, network35+10 independent comparisons, dodge regression22, reconnect2, launcher hash refusal guards3. [Report](U03/REPORT-C1.md), [contracts](U03/C1-CONTRACTS.md), [matrix](U03/C1-TEST-MATRIX.md), [manifest](U03/Evidence/C1/MANIFEST.json), [checklist](../Play-U03-C1-CHECKLIST.md). Giữ failed/invalid runs, private config nguyên byte và Editor gốc không save/restart; nút Play Editor gốc chưa bảo đảm C1. Người dùng chưa chơi B2/C1; presentation vẫn blockout, chưa nghiệm thu feel/art. Các câu chưa giao C1 phía trên là lịch sử. Đây là trạng thái trước nghiệm thu kỹ thuật bên dưới; không khép U03/C2 hoặc packaged Server.

**U03-C1 ACCEPTED (technical) tại bàn giao `db592ff99ea48042b48e404781ec6db728b66520`, native/content source `dbe10dab1cd6a9b14c28c732aba66f21d525ac69`.** Người dùng cho phép khép tài liệu sau sửa lỗi dấu checklist, commit/push nhánh và fast-forward/push main. [Hồ sơ nghiệm thu](U03/ACCEPTANCE-C1.md), [report](U03/REPORT-C1.md), [matrix](U03/C1-TEST-MATRIX.md). **Người dùng chưa chơi thử B2/C1; presentation vẫn blockout, chưa nghiệm thu feel/readability/art/âm sản phẩm.** Giữ nguyên runtime/config/bằng chứng và các kết quả đã ghi; không build/tests hoặc tác động Editor trong lượt khép. READY_FOR_REVIEW/không merge ở hồ sơ trước là lịch sử. Dừng sau xác minh SHA remote; chưa C2 hoặc khép U03 tổng thể.


**U03-C2 ACCEPTED (technical)** at delivery `b5eed4b6fd1043eb17f4e082a95ec2b225f97203`, verified source `b43b15d7178fb5a7ca55cef667946d20fc1591d8`. The reviewer AI compared source/hash/log evidence and all647 published files,131/131 Automation, Editor/Game/package/three-map smoke, combat24/Return11/Tab15/network26 and41 independent network comparisons, without rerunning builds/tests. Documentation closure and fast-forward/push main are explicitly authorized. [Acceptance](U03/ACCEPTANCE-C2.md), [report](U03/REPORT-C2.md), [matrix](U03/C2-TEST-MATRIX.md). **The user has playtested C2, but has not confirmed all feel/visuals; presentation remains blockout.** B2/C1 playtest status is unchanged. Monster B not attacking A is intentional owner-encounter isolation; C2 is not a shared monster area. LatestReview/LatestSolo now point to post-delivery play sessions; historical evidence/manifest and failed/invalid runs remain unchanged. Closure changes documentation only, with no runtime/config/scripts/evidence changes, build/test reruns or Editor interaction. Earlier no-C2/no-merge statements are historical. Stop after remote SHA verification; **no D and no overall U03 closure**.


**U03-D-R1 ACCEPTED về kỹ thuật tại bàn giao `a7737f9a99bfe8a8637bcf86d09c4f190add7e16`, source kiểm chứng `0b255233df021f2cc148313e638d918d41a4a11e`.** Reviewer AI đối chiếu source/hash/log và bằng chứng, không chạy lại build/tests/game: LOS nhãn/audio và depth-tested telegraph khắc phục lỗi D trước;562 raw/published, hai binary,48 package files khớp hash;140/140 Success, visibility20/audit17/network26/independent41 PASS. [Acceptance](U03/ACCEPTANCE-D-R1.md), [report](U03/REPORT-D.md), [coverage](../CLOSURE-D.md). Cho phép khép hồ sơ D và fast-forward/push main; chỉ sửa tài liệu, giữ riêng bằng chứng D bị từ chối và R1, không chạy lại tests hoặc tác động Editor/config/Maintenance. **Chưa khép toàn U03 hoặc bắt đầu U04. Người dùng vẫn cần chơi thử D để xác nhận đọc đòn/âm/pose/HUD/điều khiển; art/animation vẫn blockout, chưa phải hình ảnh sản phẩm.** Các câu chưa giao D trước đây là lịch sử. Dừng sau xác minh remote.

**U05 ĐÃ KHÉP TRÊN `origin/main` (2026-12-10)** từ bàn giao kỹ thuật `6a779f624984a507311cff687fccbd209b766728` trên nhánh cô lập `u05/closure-final` (nền `origin/main` `3301759a7dcfafbbffb4ea9fe79d00096961e607`, source kiểm chứng `0ce839b24ef825412c123f7fdf128b231aa350f6` gồm bản vá `AuthorityProgress-07` `f6833ad` + `LowerSequence-02` theo **D3 = 3A**): **146/146** Automation PASS (`U05-Integration-01`), Editor + Game Win64 (`54df3769...`) + Package Win64 (`48` tệp) + **3/3** map smoke PASS (`U05-Closure-01`), **10/10** parry mạng PASS (`ParryNetwork-09` L0 + `ParryMatrix-01` 9/9), và chuỗi thị giác RTT ~120 ms (`VisualReactiveDodge-01` + `VisualReactiveDodge-02/A35x2-Immediate` PASS `motionLead +129,14 ms` ở tổng trễ `224,15 ms`). Khép kỹ thuật **U05.01–U05.09** theo 6 quyết định **D1–D6** ([DECISIONS.md](U05/DECISIONS.md), [CLOSURE.md](U05/CLOSURE.md)); giữ nguyên lịch sử fail/invalid (`ParryNetwork-04..08`, `ReactiveDodge-01..03`, `VisualReactiveDodge-02/A35x2-HumanBudget180ms`) và ghi minh bạch giới hạn 1-desktop (`D4 = 4A`), `Packaged Server` trước U10 (`D5`), `0` phím vật lý người chơi trong U05 (`D6`, bảo lưu sang playtest U06). Người dùng đã duyệt và fast-forward/push `origin/main` (`U05-Push-01`); lượt chốt câu chữ cuối chỉ sửa 2 tệp tài liệu (0 build/test/code), **U06 chưa bắt đầu**.

# Chemistry Lab 3D — Active UE 5.9 Project (``)

> **Lưu ý quan trọng:** Đây là nhánh phát triển **chính hiện tại** (Unreal Engine `5.9`, Windows PC trước, hỗ trợ Ultra DX12 & Potato DX11, lõi `ChemSimCore` C++20/C99 ABI sẵn sàng cho Mobile sau này).
> **Nhánh chính (`main` / `ue5`)** chỉ chứa dự án UE 5.9 độc lập ở thư mục gốc. Bản Unity cũ được lưu riêng tại nhánh `unity-mobile`.

## Phase 6 · Kính và dung dịch

[Duyệt ảnh trước và sau](Reports/Phase6_Optics/index.html) · [Tóm tắt và giới hạn](Reports/Phase6_Optics/Summary.md) · [So sánh FPS và P95](Reports/Phase6_Optics/BenchmarkComparison.json)

Game dùng Slab cho kính High/Ultra và Unlit với cubemap cho Potato. Kính và dung dịch không dùng khúc xạ màn hình. Mặc định sắp xếp theo cụm bình. Cờ `-LabAVB` dành cho đối chiếu trên DX12 SM6.

Trình tạo map đọc trực tiếp năm đoạn HLSL trong [Optics59](Reports/Optics59/README.md). Khoảng cách được tính bằng cm trong không gian bình. Snapshot RGB dùng `exp(-tau)` với đường chuẩn 1 cm. Màu chai từ catalog được chuẩn hóa theo đường kính trong của chai. Phổ UV–Vis tiếp tục dùng hấp thụ thập phân. Phạm vi đo từ 380 đến 750 nm. Đỉnh ngoài dải được ghi rõ ở biên phổ.

## Lịch sử Phase 5 · Hai bản Win64 Shipping ngày 29/12/2026

[Xem ảnh, thời gian khung hình và kiểm thử](Reports/Overnight_Phase5/index.html) · [Đọc bản tóm tắt](Reports/Overnight_Phase5/MorningReview.md) · [Kiểm tra gói](Reports/Overnight_Phase5/ShippingVerify.json)

| Bản ngày 29/12 | Dung lượng | Chất / hợp đồng | High DX12 | Potato DX11 |
|---|---:|---:|---:|---:|
| Demo | 634,76 MiB | 47 / 12 | 103,38 FPS | 314,11 FPS |
| Full | 636,33 MiB | 102 / 30 | 103,28 FPS | 318,99 FPS |

Trung bình của năm góc trên RTX 3050 Laptop 6 GB. High chạy 1920 × 1080 ở 85%, Potato chạy 1280 × 720 ở 60%. Mỗi bản đạt 5/5 góc High từ 60 FPS. Đo với VSync và âm thanh tắt. Mỗi gói có 30 tệp, chỉ mục và dữ liệu .pak dùng AES, không có JSON rời.

Demo có chương 1–2, Giám định Tập sự và một vé thử 30 phút. Full có 5 chương, 11 vật liệu tự nhiên và Giám định Vô tận. Cả hai hỗ trợ UV–Vis, chuẩn độ pH và 20 bài huấn luyện. Hai bản có hồ sơ riêng. Wishlist và phản hồi đang dùng tìm kiếm Steam cho đến khi có địa chỉ sản phẩm và diễn đàn.

[Kiểm tra giao diện](Reports/Overnight_Phase5/index.html#matrix) trên từng bản gồm 36 tổ hợp DX12 và 12 ngôn ngữ Potato 720p. Tổng cộng 1.776 ảnh, 46.056 lượt đo nhãn Slate, 0 cảnh báo bố cục. Đã xem ảnh đại diện. Khi di chuyển báo cáo, giữ nguyên vị trí tương đối của `Reports/VisualReview` và `Reports/Overnight_Phase5`.

## Lịch sử Phase 4B · Win64 Shipping RC

[Đối chiếu ảnh GPU và FPS](Reports/Phase4B/index.html) · [Kết quả nghiệm thu](Reports/Phase4B/Summary.md)

- 91 thuốc thử, 30 hợp đồng trong 5 chương, Endless Forensic Dispatch, phổ UV–Vis và đường chuẩn độ pH. Mỗi ngôn ngữ có 407 khóa.
- Ba hệ Niagara xử lý khói theo tủ hút, bọt theo mực dung dịch, tia Na/K và lửa Bunsen bảy màu. Tay trái xoay nắp khi nhấn **Q**. Chuyển pose mất 180 ms, hoặc tức thì khi bật Giảm chuyển động.
- Shipping đọc `Content/Data` qua UFS và `chemsim_create_from_memory`. Editor ưu tiên `ChemSimData`. Gói `.pak` không mã hóa danh mục.
- RC ngày 28/12/2026 gồm 32 tệp, 862,8 MiB. Hai launcher Ultra DX12 và Potato DX11 đã chạy và thoát sạch. Đã chụp 36/36 tổ hợp DX12 và 12 ngôn ngữ ở 720p DX11.
- Trên RTX 3050 Laptop 6 GB, High DX12 1080p với TAAU 85% đạt 5/5 góc trên 60 FPS. Shipping trung bình 108,39 FPS, thấp nhất 100,61 FPS, góc phản ứng 108,91 FPS. [Các lượt đo và tải nền](Reports/Phase4B/Summary.md#hiệu-năng).

## Tài liệu cốt lõi

- [Phase 4A trong UE Development](Reports/Phase4A/index.html) · [Điều khiển và phạm vi mô hình](Reports/Phase4A/Playtest.md) · [Kiểm thử](Reports/Phase4A/Summary.md).

- [Duyệt Phase 2](Reports/Phase2/index.html) · [Số đo High 1080p trước và sau](Reports/Phase2/Comparison.json) · [Kiểm tra vật liệu và kệ thuốc thử](Reports/Phase2/Smoke.json). Bản Development dùng TAAU ở High 85%, giữ Lumen và bóng ảo.
- [Bảng tiến độ tương tác](Reports/progress_vi.html) · [Đối chiếu tiến độ với M1–M5](Reports/roadmap_audit_vi.md) · [Màn hình mở đầu](Reports/UI_review.html#43)
- **Kế hoạch tầm nhìn gần/xa & Tiêu chuẩn kiểm tra đầy đủ:** [ROADMAP_AND_SPEC.md](ROADMAP_AND_SPEC.md)
- [Bảng kiểm phát hành](Reports/global_release_checklist.md) · [Kiểm thử Shipping Phase 5](Reports/Overnight_Phase5/index.html)

- [Đối chiếu giao diện cũ và mới](Reports/UI_review.html) · [Nguồn tham khảo và quyết định thiết kế](Reports/UI_design_vi.md)

## Mở & chạy nhanh

- **Chơi thử ngay** trong thư mục Windows của bản đã chọn. Giữ nguyên các thư mục con.
  - Demo · [Ultra DX12](Builds/Demo_Win64/Windows/Play_Ultra_DX12.cmd) · [Potato DX11](Builds/Demo_Win64/Windows/Play_Potato_DX11.cmd)
  - Full · [Ultra DX12](Builds/Full_Win64/Windows/Play_Ultra_DX12.cmd) · [Potato DX11](Builds/Full_Win64/Windows/Play_Potato_DX11.cmd)
- **Mở chỉnh sửa trong Unreal Engine 5.9:**
  - `UnrealProject/ChemistryLabUE5.uproject`
- **Kết nối Editor tại máy này** bằng [ConnectUE.cmd](UnrealProject/ConnectUE.cmd) khi đã đóng các phiên Unreal khác. Trình mở kiểm tra đường dẫn dự án và sử dụng cầu nối ConnectUE cài sẵn ở máy Windows, với cổng MCP tích hợp của UE là 8059 cho lần mở này. Chỉ chạy khi muốn các tài khoản Connect dùng chung cầu nối trên máy có quyền điều khiển Editor. Thoát Editor để ngắt kết nối. Trình mở không cài plugin và không thêm tập lệnh vào quá trình khởi động mặc định.
  - Dùng `UnrealProject\ConnectUE.cmd --status` để kiểm tra dự án, bản đồ, số actor và trạng thái Play. Lệnh báo lỗi khi trỏ vào bản sao `editor-test` hoặc một dự án khác.
  - Có thể mở dự án và chơi độc lập khi không có ConnectUE.
- **Mở bằng IDE / AI / Git:**
  - Mở thư mục cha `chemistryLAB/` (gốc Git, có `AGENTS.md`).

## Điều khiển và tiến trình

Ở Sảnh, chọn **Chơi** để mở bốn thẻ chế độ. Cài đặt có năm trang riêng.

- **Đồ họa** cho phép chuyển chế độ cửa sổ, độ phân giải, giới hạn FPS và VSync. Nhấn vào giá trị để chuyển sang lựa chọn kế tiếp. Thay đổi API đồ họa cần khởi động lại với DX11 hoặc DX12 tương ứng.
- **Âm thanh** lưu riêng âm lượng và trạng thái tắt tiếng của từng nhóm. Bật tiếng trở lại giữ mức âm lượng trước đó.
- **Điều khiển** có độ nhạy chuột, đảo trục Y và ba nhóm phím. Gán một phím đã dùng sẽ hoán đổi hai phím. Khôi phục mặc định đặt lại cả chuột và bàn phím.
- **Tổng quát** cho phép chọn một trong 12 ngôn ngữ.
- **Lối chơi & trợ năng** có Giảm chuyển động, Lớp học và Khắc nghiệt. Lớp học và Khắc nghiệt mặc định tắt và loại trừ nhau. Sự cố nghiêm trọng khi bật Khắc nghiệt có thể đặt lại sự nghiệp.


Để chuyển sang tiếng Việt, chọn **Settings → General → VI Tiếng Việt**. Hồ sơ v1–4 được nâng lên v5 khi nạp.

- **Điểm danh** thưởng tín dụng và vật tư một lần mỗi ngày. Ngày 3 và 7 có thêm vé Phòng Đặc Biệt. Thời gian vé chỉ giảm khi chơi trong phòng. Có thể mở vĩnh viễn ở Cửa hàng. Tiền thưởng trả nợ trước. Thông báo hiển thị dư nợ và số tín dụng thực nhận.
- **Quản lý phòng lab** mở Sự nghiệp và đơn đối tác. **Phòng Đặc Biệt** dùng vật tư không giới hạn, tách tiền và an toàn khỏi Sự nghiệp.
- **Nhắm dụng cụ và nhấn H** để mở nhanh bài liên quan. Nhấn lại H hoặc Esc để trở về phòng. Có thể đổi phím trong Cài đặt. Khi đang thực hành, game ưu tiên bài ứng với bước hiện tại. Trong cửa hàng, mở ảnh lớn của thiết bị rồi chọn Hướng dẫn. Esc đưa bạn về đúng món vừa xem.
- **Hướng dẫn** có 20 bài, chia thành **Cơ bản**, **Thiết bị**, **Trong phòng** và **Đo và quan sát**. Chọn bài bên trái hoặc dùng ← và →. Vạch sáng chỉ vị trí hiện tại trong bốn nhóm. Mỗi bài hiển thị phím đang được gán. Ở chế độ tự do, chọn **Thực hành với H₂O** để tìm chai, cầm, mở nắp, rót vào một bình, xem thành phần của bình đó rồi đặt chai xuống. Trở lại Hướng dẫn để dừng sớm.
- **Giữ chuột phải** để nhìn gần. Khi ngắm bình với tay trống, **V** mở thành phần, **I** đổi chỉ thị và **R** rửa bình. Thanh dưới hiện tên chỉ thị theo ngôn ngữ đang dùng hoặc **Tắt**.
- Trong phòng, dùng **Tab** hoặc **Esc** để mở menu. **Esc** quay về cấp trước. Trong ô trả lời, **Esc** bỏ tiêu điểm trước. **Tab** chuyển giữa các điều khiển khi đang mở menu. Khi cần tắm khẩn cấp, **Esc** vẫn mở được menu để chỉnh cài đặt, tiếp tục hoặc thoát game. Các thao tác trong phòng chỉ mở lại sau khi dùng vòi sen.
- **E** cầm hoặc đặt dụng cụ, **Q** mở hoặc đóng nắp, **chuột trái** thao tác trên bình. Con lăn thay đổi lưu lượng hoặc lượng chất rắn theo nấc 0,05 g. Nhấp burette để cấp 0,05 mL, giữ để cấp liên tục theo từng giọt. Van xoay khi đang cấp. Bật **V** khi nhìn vào bình để xem thành phần. Khi không thể đặt dụng cụ, tay vẫn giữ món đó và game phát âm báo.
- **Shift + E** nhấc cốc rỗng. Tại bồn rửa, **E** ưu tiên cốc đang cầm, sau đó đến bình gần nhất trong phạm vi 1,8 m. Bình ở bàn khác nằm ngoài phạm vi sẽ giữ nguyên mẫu.
- **Tủ hóa chất** có hai chỗ cho chai trong, hai chỗ cho hũ bột và một chỗ cho chai màu hổ phách. Khi thay hóa chất trên khay, nắp tự trở về vị trí ban đầu.
- **Bình thu khí** ở đầu bàn cạnh cân. Nút nối chỉ ghép được với bình nguồn cách bộ thu tối đa 1,8 m. Khi bình đầy, tấm kính đóng ở đầu thu và đường thoát ở nguồn mở. Khởi động lại phòng xóa mẫu khí. Kết thúc hướng dẫn sẽ khôi phục thí nghiệm trước đó.
- Vào **Sự nghiệp** để chấm mẫu. Mỗi hợp đồng đạt 100 lần đầu thưởng 100 Credits, cộng 25 khi không có sự cố và 25 cho mẫu tổng hợp có độ tinh khiết từ 95%. Nếu còn dưới 50 Credits, có thể nhận lại trợ cấp 50 bằng cách nạp lại và hoàn thành hợp đồng điều tra đầu tiên. Chấm lại cùng mẫu không cộng thưởng.
- **Cửa hàng** có bảy mục bên trái. Dải xanh lá báo đã sở hữu, dải xanh lam ghi giá. Chọn thẻ để xem công dụng, số dư sau giao dịch và chỉnh số lượng vật tư. Nhấn **Mua** để xác nhận hoặc **Esc** để quay lại lưới.

| Nhóm | Xem trên thẻ | Khi mở chi tiết |
| --- | --- | --- |
| Hóa chất và khoáng chất | Tên, công thức, ảnh và giá hoặc trạng thái | Kiểm tra tồn kho và mua thêm |
| Thiết bị | Tên, ảnh và trạng thái sở hữu | Xem công dụng, mở hướng dẫn hoặc mua |
| Đồ bảo hộ | Phân biệt đã mua và đã trang bị | Mua, đeo hoặc tháo từng món |
| Vé và mở khóa | Vé 30 phút và quyền vĩnh viễn | Xem quyền truy cập Phòng Đặc Biệt |

Sự nghiệp cấp sẵn một gói cho mỗi loại KI, NaOH và NH₃. Ba hũ LiCl, CaCl₂ và glucose ở phía trái bàn cần mua lượt cấp đầu trong Sự nghiệp. Mua thêm sẽ tăng lượng dùng được ngay trên dụng cụ. Chơi tự do mở sẵn toàn bộ thiết bị và bỏ qua chi phí cùng hình phạt.

## Ca làm việc ở phòng lab trên núi

**Đồ bảo hộ trong Sự nghiệp.** Mở **Cửa hàng → Đồ bảo hộ** hoặc dùng **E** ở bảng trên tủ bảo hộ. Mua áo, găng, kính và ủng với giá 10 mỗi món, mặt nạ giá 150. Chọn **Đeo** từng món và kiểm tra góc phải HUD đủ **5/5** trước khi thao tác với mẫu. Bộ đầy đủ giá 190 trong số 200 tín dụng ban đầu. Hồ sơ lưu riêng các món đã mua và các món đang đeo (`EquippedKit`). Khi nạp lại, game chỉ đeo những món đã chọn mà người chơi còn sở hữu. Nếu thiếu tiền mua đồ bảo hộ, nút mua hiện khoản nợ sẽ phát sinh. Thu nhập tiếp theo sẽ trả dần khoản này. Các thiết bị khác cần đủ tiền khi mua.

- **Máy tính** ở bàn phân tích mở bằng **E**. Chọn giờ, xem số dư, phí duy trì, phép đo gần nhất, truy cập hợp đồng, kho và nhật ký. Một vòng ngày đêm kéo dài 12 phút khi game đang chạy. Nhìn về cửa kính có tay nắm cạnh bàn phục hồi nước, nhấn **E** mở cửa trượt ra sân, rồi dùng **E** trên cánh cửa để đóng. Sân có ghế và lan can. Phạm vi đi bộ dừng ở lan can.
- **Ngăn kéo** mở bằng **E** hoặc con lăn khi tay trống. Mở từ 60% để lấy đồ. Cầm một món vừa khay và nhấn **E** vào ngăn trống đã mở để cất. Dùng **Q** trên mặt ngăn để đóng khi còn đồ. Mở lại và nhấn **E** để lấy. Mỗi ngăn giữ một món trong phiên.
- **Dụng cụ cơ bản** gồm bình, bốn ống nghiệm, ống đong 100 mL, phễu lọc, pipet, burette, kẹp, đầu đo pH và đèn. Mở khóa cân với 60, máy đo màu với 75 và bếp khuấy với 90 tín dụng. Nhấn chuột trái để đo. Máy đo màu đọc độ hấp thụ mô phỏng theo ba kênh RGB.
- **Phễu** dùng con lăn chọn mL. Nhấp vào mẫu nguồn rồi bình nhận, hoặc chọn lại nguồn để hủy. Chất rắn ở lại. Game từ chối chuyển khi không đủ thể tích, bình nhận quá đầy, mẫu có chỉ thị hoặc có pha ester.
- **Bàn cạnh cửa sổ** có nhiệt kế đo °C và đũa khuấy miễn phí. Giữ chuột trái để khuấy thủ công, giúp glucose tan nhanh hơn. Pipet bầu giá 45 chuyển 5 mL mỗi lượt giữa hai bình theo cách chọn nguồn và đích giống phễu. Pipet từ chối mẫu có cặn.
- **Mục tiêu** gồm 30 hợp đồng trong 5 chương và chế độ Giám định vô tận. Chọn tên nhiệm vụ để mở điều kiện, sau đó nhấn **Nhận nhiệm vụ**. Chọn lại tên để đóng. Việc đang làm nằm trên cùng. Khi có hợp đồng tổng hợp, so sánh số đo bên trái với mục tiêu bên phải trên máy tính hoặc trang Sự nghiệp. Với mẫu chuẩn glucose, theo dõi cả khối lượng đã tan và mol/L. Khi điểm chưa đủ và còn sai lệch, dòng chênh lệch cho biết số đo trừ mục tiêu. Dấu âm là thiếu và dấu dương là vượt. Một mẫu đủ khối lượng vẫn có thể sai nồng độ hoặc còn tạp chất. Điểm dự kiến không cộng tiền cho tới khi nộp. Tạp chất tính theo mol trong mô hình chấm điểm, loại dung môi và các ion được hợp đồng cho phép. Mẫu trắng chưa có tỷ lệ tinh khiết.
- **Hậu quả trong game.** Phí duy trì là 15 sau mỗi ba hợp đồng thành công. Khi đeo đủ bảo hộ, phơi nhiễm khí độc ngoài phạm vi hút trừ 15 sức khỏe và 10 tín dụng, quá nhiệt trừ 20 và 15. Dùng đèn làm nổ mẫu dễ cháy trừ 75 và 80. Phơi nhiễm chất ăn mòn khi thiếu bảo hộ trừ 15 và 10. Chất oxy hóa gặp chất dễ cháy hoặc bị đun nóng trừ 10 sức khỏe khi đủ bảo hộ, 25 khi thiếu và 15 tín dụng. Thiệt hại tức thời tính một lần mỗi đợt. Lớp học và Chơi tự do được miễn các khoản phạt này.
- **Phục hồi.** Trong Sự nghiệp thông thường, hết sức khỏe hoặc vỡ bình sẽ khóa thao tác và yêu cầu đến vòi sen khẩn cấp. Phí xử lý là 20 tín dụng, khoản thiếu được ghi nợ. Chế độ Hardcore đưa người chơi về sảnh khi tử vong, xóa tiến độ nghề nghiệp, thành tựu, sổ tay, thiết bị và tồn kho, cấp lại vốn ban đầu và giữ cài đặt.

- **Sổ tay** chung lưu từng phương trình duy nhất, gồm cả các bước trung gian. Lần đầu phát hiện trong Career cộng 10 Credits. **Thành tựu** có 59 mốc trong Full và 38 mốc trong Demo, bao gồm gương bạc và bộ bảy màu lửa. Chỉ thao tác thử lửa ở đèn Bunsen mới tính vào bộ sưu tập, mỗi màu một lần. Xem bảng thành phần bằng **V** để đọc công thức và lượng chất theo mmol. Sau khi chấm mẫu giám định, **V** và phương trình được mở lại. Các công thức nối bằng dấu / thể hiện tổng lượng của cả nhóm. Các thông báo xếp hàng, mỗi thông báo 3 giây khi HUD hiện.
- Hồ sơ JSON phiên bản 5 đọc được các phiên bản từ 1 đến 5 và giữ các mã thành tựu cũ. Khi gặp tệp không đọc được hoặc phiên bản mới hơn, game báo lỗi và giữ nguyên tệp. Các chế độ kiểm thử Editor dùng riêng `Saved/Automation/LabUserProfile.json`.

Đây là mô phỏng giáo dục. Các mức thưởng, phạt và tác dụng của vật phẩm chỉ là quy tắc trong game.

### Thử ca đầu

1. Chọn Sự nghiệp, mua và mặc đủ năm món. Nếu đang khám phá bản đồ, chọn Chơi tự do trước để tập thao tác.
2. Chọn **Tổng hợp** và nạp bài **Pha loãng · C₆H₁₂O₆** vào một bình trống. Lúc này mẫu đã có sẵn chất tan. Trên máy tính, khối lượng mục tiêu không đổi, còn nồng độ sẽ giảm khi tăng thể tích dung dịch.
3. Dùng phễu định lượng nước từ ống đong sang bình mục tiêu trong game. Kiểm tra thêm bằng **V**. Nếu mất dấu bình, tìm bình mang tên vừa hiện khi nạp hợp đồng. So sánh hai số đo và điểm dự kiến trước khi nộp.
4. Sau nhiệm vụ đầu, dành lại 15 tín dụng cho phí định kỳ. Mở khóa cân nếu muốn làm mẫu chuẩn glucose. Dùng **chuột phải + con lăn** khi hướng hũ mở nắp vào khay cân để điều chỉnh từng 0,001 g.

### Thử lọc và xem cặn bằng kính hiển vi

1. Mặc đủ 5/5 món trong **Sự nghiệp**. Chọn **Tổng hợp → Lọc và thu CaCO₃**. Hợp đồng cấp sẵn mẫu trong một bình.
2. Đến bàn có ống đong và giá kẹp. Cầm phễu rời bằng **E**. Nhấp chuột trái vào bình nhiệm vụ để chọn mẫu, quay lại bàn, ngắm giá lọc rồi nhấn **E**. Giá lọc chuyển toàn bộ dịch lọc vào cốc bên dưới và giữ cặn trên kính đồng hồ. Cốc và kính đều phải trống khi bắt đầu.
3. Xem khối lượng cặn trên HUD hoặc máy tính và nộp kết quả ở trang Sự nghiệp. Giá và phễu đều miễn phí. Trước khi thu cặn, bạn chưa thể đạt 100 điểm. Khối lượng cặn trong game được tính theo chất rắn khô. Bộ lọc xử lý tối đa 5 g khoáng chất mà mô hình hỗ trợ.
4. Mua kính hiển vi với 65 tín dụng hoặc dùng miễn phí trong Chơi tự do. Nhấn **E** ở kính cạnh máy tính rồi chọn **10×, 40× hoặc 100×**. Hình minh họa dựa vào màu và dạng hạt của pha rắn chiếm ưu thế. Kính dùng chung mẫu cặn trên bàn lọc.
5. Nộp bài trước khi dọn bàn. Đặt dụng cụ xuống, dùng **Q** khi nhìn giá để bỏ cặn và **R** khi nhìn cốc nhận để rửa cốc.

### Bàn cạnh cửa ra sân

| Dụng cụ | Mở khóa trong Sự nghiệp | Thao tác trong game |
|---|---|---|
| Bộ sinh hàn | 115 tín dụng | Chọn hợp đồng **Thu 50 mL H₂O từ nước muối** để nhận mẫu trong bình cầu. Dùng con lăn chỉnh mức thu theo nấc 5 mL. Nhấn **E** để bắt đầu hoặc tạm dừng. Đọc số mL đã thu bên trái và mức đặt bên phải. |
| Thìa lấy bột | Miễn phí | Mở nắp hũ bột bằng **Q** và đặt xuống. Cầm thìa, dùng con lăn chọn 0,05–2 g rồi nhấp vào hũ. **Q** bỏ lượng vừa lấy. Dùng chuột trái trên bình để cấp mẫu. |
| Cối và chày | 35 tín dụng | Với hợp đồng **Glucose nghiền mịn**, mang thìa hoặc khay cân chứa glucose đến cối, nhấn **E** để nghiền, sau đó cấp vào bình nhiệm vụ. Kho chỉ trừ lúc chuyển bột vào bình. |
| Chổi ống nghiệm | Miễn phí | Nhấn chuột trái vào một ống để rửa riêng ống đó. Có thể dùng **R** để rửa nhanh. |

Mẫu trong bộ sinh hàn chỉ hỗ trợ nước muối. Cốc nhận phải sạch và còn chỗ. Mô hình lý tưởng hóa việc tách nước, không tính các giai đoạn đun sôi và làm lạnh. Hợp đồng kiểm tra cả lượng nước thu hồi lẫn nồng độ NaCl còn lại. Rót bớt dung dịch sang cốc khác không hoàn thành mục tiêu này.

Trong trò chơi, chỉ glucose có phân biệt bột nghiền và hạt thô. Bột nghiền tan nhanh hơn. Hợp đồng đòi hỏi đủ khối lượng đã nghiền, đủ lượng hòa tan và đạt nồng độ quy định. Có thể so sánh kết quả trên máy tính trước khi nộp.

## Cân, bếp và ống nghiệm

- **Cân phân tích** ở đầu bàn bên phải khi vào lab. Nhìn vào thân cân và bấm **E** để trừ bì với khay rỗng đặt trên đĩa. Cầm hũ bột đã mở, nhắm vào cân và dùng **chuột trái** để nạp một phần mẫu vào khay. Giữ **chuột phải** và cuộn để chỉnh lượng theo nấc 0,001 g. Bấm **E** khi nhìn vào khay để cầm, rồi dùng **chuột trái** trên bình để chuyển mẫu. **Q** bỏ mẫu đang cầm. Cửa hàng trừ kho khi mẫu được chuyển vào bình.
- **Bếp khuấy từ** ở bàn phụ. Nhìn vào thân bếp, bấm **E** để bật hoặc tắt gia nhiệt, cuộn chuột để chọn 30–80 °C theo nấc 5 °C và dùng **chuột trái** để bật hoặc tắt khuấy. Máy giữ nhiệt độ đặt bằng công suất có giới hạn. Khuấy thúc đẩy hòa tan glucose trong cốc. Chế độ Giảm chuyển động giữ thanh khuấy đứng yên về mặt hình ảnh.
- **Giá bốn ống nghiệm** ở đầu bàn còn lại. Mỗi ống chứa tối đa 20 mL và có pH, chỉ thị, thành phần và trạng thái riêng. Có thể rửa từng ống bằng **R**.
- Trong **Chơi tự do**, cân và bếp dùng được ngay. Trong **Sự nghiệp**, mở **Cửa hàng → Thiết bị** để mua cân với 60 Lab Credits và bếp với 90 Lab Credits. Mua một lần và quyền sử dụng được lưu vào hồ sơ hiện có.

## Cấu trúc thư mục

| Thư mục | Vai trò |
|---|---|
| `ChemSimCore/` | Lõi C++20, 50 hàm C99 ABI, chỉ bổ sung hàm. Release `/MD` đạt 87/87 bài và 15.576/15.576 phép kiểm. |
| `ArtPipeline/` | Blender 5.2, tay 43 xương, 10 mesh LOD1, 102 nhãn 1024 × 1024, 107 ảnh danh mục và 20 tệp WAV. |
| `UnrealProject/` | Unreal 5.9 và Slate. Bản đồ Full có 17 bình hoặc chậu, 40 vật dụng, 139 trạm tương tác và một bộ thu khí. Mỗi ngôn ngữ có 537 khóa Full và 500 khóa Demo. |
| `Builds/Demo_Win64/` và `Builds/Full_Win64/` | Hai bản chạy độc lập. Mỗi thư mục có Windows và SHA256.txt. |
| `Reports/` | Ảnh GPU DX11/DX12 (`VisualReview/`), kết quả kiểm thử gameplay, SHA-256 và báo cáo đóng gói. |

## Dựng thư viện trên Windows

Bản sao mã nguồn mới cần dựng ChemSimCore trước khi biên dịch UE. Trong cửa sổ cmd.exe, từ thư mục gốc repo, dùng bộ công cụ MSVC 14.38 và Ninja.

~~~bat
cd ChemSimCore
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.38
cmake -S . -B build/msvc_win64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
cmake --build build/msvc_win64 -j 4
ctest --test-dir build/msvc_win64 --output-on-failure
if not exist lib\Win64 mkdir lib\Win64
copy /Y build\msvc_win64\ChemSimCore.lib lib\Win64\ChemSimCore.lib
~~~

Trong PowerShell từ thư mục gốc repo, đóng Editor rồi biên dịch bằng lệnh sau.

~~~powershell
& "$HOME/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" ChemistryLabUE5Editor Win64 Development -Project="$PWD/UnrealProject/ChemistryLabUE5.uproject" -WaitMutex -FromMsBuild
~~~

## Tạo lại cảnh và âm thanh

Chạy từ thư mục gốc repo khi thay đổi các tài sản liên quan. Máy cần Blender 5.2, Python có Pillow và phông Arial Bold của Windows để vẽ tranh.

~~~powershell
& "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python-exit-code 1 --python ArtPipeline/build_alpine_lab.py
python ArtPipeline/alpine_prints.py
python ArtPipeline/generate_lab_audio.py
python UnrealProject/Scripts/ue5_build_playable_lab.py --check-sources
~~~

Để dựng lại ảnh cửa hàng và icon trước khi nhập bản đồ, dùng bộ FBX và nhãn hiện có trong `ArtPipeline/Exports`. Hai lệnh Node dùng thư mục tạm của UE. Người chơi không cần cài những công cụ này.

~~~powershell
& "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python-exit-code 1 --python ArtPipeline/render_catalog.py
npm.cmd install --prefix UnrealProject/Saved/UIAssets --ignore-scripts lucide-static@1.96.0 @resvg/resvg-js@2.6.2
node ArtPipeline/render_ui_icons.cjs
~~~

## Kiểm tra sau khi biên dịch Editor

Từ thư mục gốc repo, chạy từng lệnh sau khi lệnh trước đã kết thúc. Kiểm tra Blender cần bản 5.2 có bpy. Không mở thêm Editor trong lúc kiểm tra.

~~~powershell
& "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python-exit-code 1 --python ArtPipeline/verify_ue5_assets.py
python ArtPipeline/verify_media.py
$env:PYTHONIOENCODING = "utf-8"
python UnrealProject/validate_ue5_scaffold.py
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Verify_FontCoverage.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Run_UE5_ImportAndBuildMap.ps1
python UnrealProject/Scripts/ue5_check_gameplay.py
python UnrealProject/Scripts/ue5_capture_visual_review.py
python UnrealProject/Scripts/ue5_capture_visual_review.py --phase2
python UnrealProject/Scripts/ue5_capture_visual_review.py --phase2 --potato --720p
python UnrealProject/Scripts/ue5_capture_visual_review.py --compact --potato --lang=de
python UnrealProject/Scripts/ue5_capture_visual_review.py --wide --lang=ja
python UnrealProject/Scripts/ue5_benchmark_high.py --require-idle
# Chụp nối tiếp 12 ngôn ngữ × 3 tỷ lệ và 1080p tiếng Việt, dùng lại bộ còn mới.
python UnrealProject/Scripts/verify_ui_review.py --capture-missing
~~~

### Kiểm tra riêng cho bản 0.2.1

Nếu bản đồ đã có đủ tài nguyên, dùng `-Refresh GlassLOD` để sửa pháp tuyến của LOD1 và bổ sung LOD còn thiếu. Khi cần cập nhật ảnh chế độ, chụp `--cards`, xem bốn ảnh rồi sao chép các tệp `Scene_*.png` vừa chụp từ `Reports/VisualReview/Waves_ModeCards` vào `ArtPipeline/Exports/Catalog`. Chạy `-Refresh ModeCards` để nhập lại đúng bốn texture. Hai thao tác này giữ nguyên bản đồ.

~~~powershell
$s = 'UnrealProject/Scripts'
$env:PYTHONIOENCODING = 'utf-8'
$env:LAB_WAVE_RELEASE = 'candidate'
python "$s/ue5_capture_visual_review.py" --playability --waves
python "$s/ue5_contact_audit.py"
python "$s/ue5_contact_audit.py" --potato
python "$s/phase5_capture.py" shell Dev
python "$s/ue5_benchmark_high.py" --require-idle
~~~

### Quy trình đóng gói Phase 5

Bản 0.2.1 dùng lại quy trình này. Từ `ue5_nextgen`, đặt biến môi trường như phần trên và `$env:LAB_BENCH_IDLE = '1'`. Chạy lần lượt, dừng nếu một lệnh báo lỗi. Đóng Editor, dùng thư mục dựng sạch, giữ C còn trên 25 GiB trước mỗi lần cook và kiểm tra GPU rảnh trước khi đo. Thư mục `Builds/WaveCandidates` chứa bản chờ kiểm tra.

1. Trong `UnrealProject/Scripts` chạy `python phase5_package.py Demo prepare`, `python phase5_demo_tests.py` rồi `python phase5_package.py Demo package`. Trình dựng lọc dữ liệu và bản đồ Demo, chạy `RunUAT.bat BuildCookRun` rồi gọi `repair_win64_bootstrap.py`. Chạy `python phase5_verify.py Demo` và `python phase5_symbols.py Demo` để đối chiếu UFS với nguồn, tách PDB và lập SHA-256. Lặp lại với `Full`, bỏ qua bước chỉ thử Demo.
2. Chạy `python phase5_launch.py Demo Full`. Với từng bản, chạy `python phase5_shipping.py Demo benchmark effects matrix --final` rồi `python phase5_matrix.py Demo _Final`, thay `Demo` bằng `Full` khi kiểm tra bản đủ. Duyệt ảnh trong [trang đối chiếu](Reports/Waves/index.html).
3. Chạy `python phase5_private_check.py` và `python phase5_final_check.py`. Khi đạt, sao lưu hai bản cũ trước khi chuyển hai thư mục `Demo_Win64` và `Full_Win64` đã kiểm tra từ `Builds/WaveCandidates` sang `Builds`. Giữ riêng `P5D` và `P5F` cùng dữ liệu khóa do UAT sinh.
4. Trở về thư mục gốc repo, chạy các lệnh sau để thử launcher tại vị trí giao và lập danh sách SHA-256 theo đường dẫn tương đối từ `Builds`. Chỉ chia sẻ thư mục `Windows` và `SHA256.txt` của bản tương ứng.

~~~powershell
$env:LAB_WAVE_RELEASE = 'published'
& "$s/Smoke_Win64.ps1" -Archive @('Builds/Demo_Win64/Windows','Builds/Full_Win64/Windows')
python "$s/phase5_private_check.py"
python "$s/phase5_final_check.py"
~~~

### Quy trình lịch sử của Phase 4B

Các lệnh bên dưới dành cho bản RC cũ tại `Builds/Windows-x64/Windows`. Một số lệnh ghi lại báo cáo dùng chung. Dùng quy trình Demo và Full ở trên cho bản hiện hành.

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Build_Phase4B.ps1
python UnrealProject/Scripts/ue5_rc_boot.py
python UnrealProject/Scripts/ue5_capture_visual_review.py --phase4b --shipping
python UnrealProject/Scripts/ue5_capture_visual_review.py --phase4b --shipping --potato --720p
foreach ($size in '1920x1080','1920x1200','2560x1080','1280x720') {
    python UnrealProject/Scripts/ue5_rc_review.py matrix --size $size
    if ($LASTEXITCODE) { throw "GPU $size" }
}
python UnrealProject/Scripts/ue5_benchmark_high.py --phase4b
python UnrealProject/Scripts/ue5_benchmark_high.py --phase4b --shipping
python UnrealProject/Scripts/ue5_rc_glyph_review.py
~~~

Sau khi đo, đối chiếu các cảnh báo trong bảng TSV và `GlyphScreen.json` với ảnh mới. Cập nhật `Reports/Phase4B/ReviewNotes.json` theo kết quả quan sát rồi chạy `python UnrealProject/Scripts/ue5_report_phase4b.py` và `python UnrealProject/Scripts/verify_phase4b_dashboard.py` (Edge và Playwright). Giữ thư mục `Reports/VisualReview` cạnh `Reports/Phase4B` khi sao chép báo cáo.

Các bài thử dùng Python 3.11 trở lên với Pillow và psutil. Tham số `-LabRCReview` chỉ chạy một kịch bản kiểm tra cố định, lưu hồ sơ riêng trong `Saved/LabRC`. Xem [phương pháp và giới hạn](Reports/Phase4B/Summary.md) trước khi so sánh FPS.
### Kiểm tra cửa hàng trong bản Windows

Sau khi đóng gói, mở PowerShell tại thư mục gốc repo và chạy lần lượt hai lệnh dưới đây. Bài kiểm tra gửi phím vào đúng cửa sổ game vừa mở và sử dụng hồ sơ tạm. Mỗi lần thử vào cửa hàng từ sảnh, chọn thiết bị cuối, mua cối và chày, kiểm tra số dư rồi trở về lưới. Xem [ảnh và kết quả](Reports/global_release_checklist.md#bản-windows-đã-kiểm-tra).

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Review_Win64_Shop.ps1 -Tier Potato
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Review_Win64_Shop.ps1 -Tier Ultra
~~~

### Kiểm tra cửa sổ hẹp

Lệnh dưới dùng hồ sơ thử tiếng Anh 948 × 847. Script lấy mẫu độ sáng cửa sổ riêng sau khi nhận diện đúng tiến trình. Log thời gian tính từ lúc chạy trình mở. Không dùng kết quả này để chứng nhận khởi động nguội.

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Review_Win64_Shop.ps1 -Tier Potato -TitleProbe
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Review_Win64_Shop.ps1 -Tier Ultra -TitleProbe
python UnrealProject/Scripts/verify_ui_review.py --narrow
~~~

### Kiểm tra trang so sánh

Xem [bảng màu và nguyên tắc bố trí](DESIGN.md). [Mở trang đối chiếu](Reports/UI_review.html) bằng trình duyệt tại máy. Chọn nhóm, dùng phím mũi tên để duyệt ảnh hoặc chọn ảnh để xem PNG gốc. 17 cảnh tiếng Việt 1080p có thanh kéo và hai nút Cũ / Mới. Mở trực tiếp [Sự nghiệp](Reports/UI_review.html#11), [Cửa hàng](Reports/UI_review.html#20), [Bếp khuấy từ](Reports/UI_review.html#18) hoặc [Khí và lửa](Reports/UI_review.html#03). Ảnh chụp dùng hồ sơ thử riêng. Cấu hình Potato giữ toàn bộ chữ và nút ở độ phân giải của giao diện trong khi cảnh 3D có thể dựng ở tỉ lệ thấp hơn.

Để kiểm tra 37 bộ ảnh và bảng tiến độ, chạy các lệnh dưới đây sau khi dựng bản đồ và kiểm thử gameplay. Bước cuối dùng Chrome và Playwright để thử lần lượt từng ảnh trong trang. Có thể đặt `CHROME_PATH` nếu Chrome nằm ở thư mục khác.

~~~powershell
python UnrealProject/Scripts/verify_ui_review.py --capture-missing
python UnrealProject/Scripts/audit_roadmap.py
npm.cmd install --prefix UnrealProject/Saved/UIAssets --ignore-scripts lucide-static@1.96.0 @resvg/resvg-js@2.6.2
node ArtPipeline/render_ui_icons.cjs
~~~

Kiểm tra thêm bản xem trước Potato và thư viện ảnh cũ bằng các lệnh sau.

~~~powershell
$languages = (Get-Content UnrealProject/Content/Data/localization.json -Encoding utf8 -Raw | ConvertFrom-Json).PSObject.Properties.Name
foreach ($lang in $languages) {
    python UnrealProject/Scripts/ue5_capture_visual_review.py --720p --potato "--lang=$lang"
    if ($LASTEXITCODE) { throw "GPU $lang" }
}
python UnrealProject/Scripts/verify_ui_review.py
npm.cmd install --prefix UnrealProject/Saved/GalleryTests --ignore-scripts playwright-core@1.66.1
$env:NODE_PATH = "$PWD/UnrealProject/Saved/GalleryTests/node_modules"
node UnrealProject/Scripts/verify_ui_gallery.cjs
~~~

## Phụ thuộc thư mục cha còn lại

- Chơi game (`Builds/`) và mở `ChemistryLabUE5.uproject` không cần Unity.
- Chỉ riêng script lắp map từ nguồn (`UnrealProject/Scripts/ue5_build_playable_lab.py`) hiện còn đọc `ModernLabKit.fbx` và texture phòng từ `../Assets/ChemistryLab/Art/ModernLab/`. Nếu muốn tách `` độc lập 100%, copy thư mục đó vào `ArtPipeline/` và đổi biến `KIT`.

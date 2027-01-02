# Chemistry Lab 3D · Phòng lab trên núi · UE 5.9

## Win64 Shipping · Demo và Full · 02/01/2027

Hai bản dùng mã nguồn `62f79e6`. Mỗi lượt cook kết thúc với 0 lỗi và 0 cảnh báo. Sau khi tách ký hiệu gỡ lỗi, cả hai gói đều có 30 tệp, không có JSON rời. Mỗi gói mã hóa chỉ mục và cả 5.302 mục trong `.pak` bằng AES với [khóa riêng](Waves/Shipping/PrivateCheck.json).

| Bản | Dung lượng | Hóa chất | Hợp đồng | Khóa mỗi ngôn ngữ | Khởi chạy |
|---|---:|---:|---:|---:|---|
| [Demo](Waves/Shipping/DemoVerify.json) | 615,27 MiB | 47 | 12 | 514 | [DX11 và DX12 đạt](Waves/Shipping/DemoLaunchers.json) |
| [Full](Waves/Shipping/FullVerify.json) | 619,64 MiB | 102 | 30 | 551 | [DX11 và DX12 đạt](Waves/Shipping/FullLaunchers.json) |

- **Thư mục phát hành.** [Bốn lượt chạy thử](shipping_smoke.json) trên Potato DX11 và Ultra DX12 đều phản hồi sau 17,04–17,24 giây. Game và trình khởi chạy đều thoát mã 0. [Kết quả nghiệm thu](Waves/Shipping/Delivery.json) xác nhận hồ sơ người chơi không đổi. [Bảng SHA-256](SHA256.txt) khớp đủ 60 tệp, đường dẫn tính từ `Builds/`.
- **Hiệu năng.** [Development High DX12](benchmark_high.json) đạt 92,90–110,14 FPS, P95 10,45–12,08 ms. Cả hai bản [Shipping](../ROADMAP_AND_SPEC.md#hiệu-năng-win64-shipping) đều đạt 5/5 góc trên High DX12 và Potato DX11. Đo trên RTX 3050 Laptop 6 GB với âm thanh tắt.
- **Âm thanh.** Cả hai danh sách UFS có đủ 23 cặp `.uasset` và `.ubulk` cho 3 bản nhạc nền stereo và 20 âm thanh còn lại. Đã đối chiếu [đầu vào của từng bản cook](Waves/Shipping/AudioAssets.json) và xem ảnh trang âm thanh có năm thanh chỉnh. Chưa đánh giá bằng tai.
- **Giao diện.** Mỗi bản chạy 12 ngôn ngữ ở bốn độ phân giải. Demo có 912 ảnh và 23.508 nhãn, Full có 864 ảnh và 24.324 nhãn. Lượt Full 1920×1200 đầu tiên thiếu dòng ghi nhận trang trợ năng tiếng Trung giản thể. Lượt chạy lại có đủ 216 ảnh và bản ghi tương ứng. Slate báo một cảnh báo ngắt dòng cho mỗi bản tại Phòng Đặc Biệt tiếng Việt ở 1920×1200. [Đối chiếu hai ảnh gốc](Waves/Shipping/LayoutReview.json) xác nhận đủ dấu, hai dòng chữ nằm trong cột và còn 2 px bên phải.
- **Hiệu ứng.** [Demo](Waves/Shipping/Effects_Demo_Final.json) và [Full](Waves/Shipping/Effects_Full_Final.json) đều đạt 42/42 phép kiểm tự động. Ảnh `Jar_Lift` của Demo DX11 và Full DX12 chỉ thấy bàn, không thấy tay cầm hũ. Ảnh `10_Powder` trong [lượt kiểm tra tủ trước đó](Cabinet/Cabinet_dx12_1920x1080_vi.json) cho thấy thao tác rót bột.

## Phase 4B · Win64 Shipping RC

[Báo cáo Phase 4B](Phase4B/index.html) · [Phương pháp kiểm tra](Phase4B/Summary.md) · [Gói Windows](Phase4B/ShippingVerify.json) · [SHA-256 của 32 tệp](Phase4B/SHA256-pending.txt)

Ngày 28/12/2026, bản RC 862,8 MiB đã chạy DX11 và DX12. Gói chứa 60 ảnh danh mục UI, 91 thuốc thử và 30 hợp đồng trong 5 chương. Ba JSON được trích từ pak và đối chiếu với nguồn. High DX12 1080p đạt 5/5 góc, trung bình 108,39 FPS. Đã chụp 432 ảnh ma trận DX12 và 144 ảnh Potato DX11.

## Hồ sơ các bản trước Phase 4B

Kiểm thử trên Windows ngày 28/12/2026. Xem [hướng dẫn chơi](../README.md) để bắt đầu ca đầu và tìm các dụng cụ.

[Bảng tiến độ tương tác](progress_vi.html) · [Đối chiếu roadmap](roadmap_audit_vi.md) · [Đo High 1080p](Phase2/Historical.json)

## Lõi, tài nguyên và gameplay

- [ChemSimCore](chemsim_tests.txt) đạt 49/49 bài và 1.746/1.746 phép kiểm. [Chương trình C99](chemsim_abi.txt) thoát mã 0. Thư viện Release MSVC 14.38 dùng liên kết động CRT. Có 26 hàm C và 22 trường snapshot. Kiểm thử mẫu chuẩn gồm khối lượng hòa tan, tạp chất, pha loãng đúng và quá mức.
- [Kiểm định Blender](../ArtPipeline/ue5_art_audit_report.json) đạt. Media gồm 19 nhãn 512×512, hai tranh và 12 âm thanh PCM WAV 44,1 kHz. [Scaffold](scaffold.txt) xác nhận 229 khóa cho mỗi ngôn ngữ trong 12 ngôn ngữ và hai danh mục khớp. Font Regular và Bold qua kiểm tra ký tự.
- Editor Development biên dịch thành công. [Nhập bản đồ](ue5_import_report.json) trả `UE5_PLAYABLE_LAB_PASS`, danh sách cảnh báo trong báo cáo nhập trống. [NullRHI](ue5_smoke_report.json) kiểm tra 16 bình, 19 chai/lọ, 13 dụng cụ khác, 126 ngăn kéo và 12 trạm khác.
- [Gameplay](ue5_progress_report.json) dùng hồ sơ kiểm thử riêng. Đã kiểm tra cả 126 tay nắm bằng tia ngắm từ độ cao 155 cm, kéo đến nấc 40%, mở hết và đóng lại. Vùng va chạm lồi của tủ từng che mặt ngăn, nên khi ngắm tủ hoặc ngăn kéo, game dò theo bề mặt chi tiết. Đã thử lưu một lọ, đóng, mở lại và lấy ra ở một ngăn. Truy vết phím tương tác mở được máy tính và tủ bảo hộ.
- Đã kiểm tra pipet bầu và phễu lấy tổng cộng 10 mL từ ống đong 100 mL, nhiệt kế đọc từ bình, đũa khuấy, máy đo màu và quyền sở hữu thiết bị sau khi nạp lại hồ sơ. Bài kiểm tra cân dùng mẫu 0,351 g, bếp giữ 55 °C và bốn ống từ chối vượt mức 20 mL.
- Kiểm thử Sự nghiệp gồm mất tiến trình khi thiếu bảo hộ, mua rồi mặc từng món, dự báo điểm không nhận thưởng, một lần nổ trừ 75 sức khỏe, hồi phục, lưu nợ và khấu trừ nợ. Đây là quy tắc trong trò chơi.

## Giao diện và không gian

[So sánh ảnh](UI_review.html) · [Phân tích và nguồn](UI_design_vi.md) · [Kiểm thử trong game](ue5_progress_report.json)

- 20 bài học có hình theo bốn nhóm. Đã thử lật từ bài 2 đến bài 20 và quay về bài 1, kiểm tra hai đầu danh sách, dừng mô phỏng, Esc, phím H đã gán cho thao tác khác và phím hướng dẫn sau khi lưu. Thử với máy đo màu mở bài 18. Bài H₂O kiểm tra năm bước trong phòng.
- 29 biểu tượng và 28 ảnh minh họa. Cửa hàng có lưới ba cột, danh mục ở trái và số dư bên phải. Có [6 hóa chất](UI_review.html#10), [7 thiết bị](UI_review.html#20) và [5 món bảo hộ](UI_review.html#48). Ảnh trên thẻ và ảnh lớn là hình kết xuất tĩnh.
- Kiểm thử nút Slate bằng hồ sơ riêng đã xác nhận xem trước không trừ tiền, mua [cối và chày](UI_review.html#79) một lần, chặn mua lại, tăng đúng lượng glucose và chỉ tính tiền găng tay khi mua. Đã thử đeo rồi tháo găng, kiểm tra số dư và nạp lại hồ sơ. Mũi tên đưa tiêu điểm tới hàng cuối, Enter mở đúng món và Esc đưa tiêu điểm về cùng thẻ. PgUp và PgDn đổi nhóm.
- Sàn 17 × 12 m. Kích thước hai mặt bàn là 1,44 × 3,10 m và 1,08 × 2,50 m. Kiểm tra 48 vật trên bản đồ bằng tia dọc tại tâm và bốn vị trí quanh tâm đáy. Cả 192 điểm xung quanh nằm trong ngưỡng 0,05 cm. Tia qua tâm vòng đỡ bình cầu chạm mặt bên dưới, cách 0,9 cm. Kiểm thử thao tác từ chối vị trí đặt bị hụt cạnh.
- [Luồng khí và ngọn lửa](UI_review.html#03) dùng vật liệu không khúc xạ, làm mềm biên theo hướng nhìn. Màu và cường độ vẫn lấy từ mô phỏng. So sánh hai ảnh toàn cảnh DX12 cho thấy tỷ lệ điểm ảnh có độ chói dưới 30/255 giảm từ 27,18% xuống 11,00%. Góc máy thay đổi nên đây là thống kê hình ảnh tổng thể.

## Duyệt cảnh trong UE

- [Phòng lab](VisualReview/01_Lab_Overview.png) · [Cảnh ban ngày](VisualReview/22_Alpine_Day.png) · [Trăng sao](VisualReview/23_Alpine_Night.png) · [Hoàng hôn](VisualReview/29_Evening.png)
- [Tủ và ngăn kéo](VisualReview/24_Drawers.png) · [Tranh H₂O và pH](VisualReview/26_Prints.png) · [Máy tính trong phòng](VisualReview/25_Terminal.png) · [Giao diện máy tính](VisualReview/27_LabPC.png)
- [Thiết bị](VisualReview/20_Equipment_Shop.png) · [Bảo hộ](VisualReview/48_Protection.png) · [Hóa chất](VisualReview/10_Shop.png) · [Chưa mặc bảo hộ](VisualReview/28_OffDuty.png) · [Sự cố](VisualReview/32_Incident.png) · [Mất sự nghiệp](VisualReview/14_Evacuation.png)
- [Bàn lọc và đo màu](VisualReview/33_FilterStation.png) · [Pipet bầu, nhiệt kế và đũa](VisualReview/31_PrecisionTools.png) · [Cân](VisualReview/17_Analytical_Scale.png) · [Bếp](VisualReview/18_Magnetic_Hotplate.png) · [Ống nghiệm](VisualReview/19_Test_Tube_Rack.png)

[Kiểm tra ảnh GPU](ui_review_checks.json) đạt 2.923 ảnh, gồm 79 ảnh cho mỗi cấu hình. Các bộ chính là [DX12 tiếng Việt 1920 × 1080](visual_review.json), [DX11 tiếng Đức 1280 × 800](visual_review_dx11_1280x800_de.json) và [DX12 tiếng Nhật 2560 × 1080](visual_review_dx12_2560x1080_ja.json). Cả 12 ngôn ngữ được chụp ở 1280 × 720, 1280 × 800 và 2560 × 1080. DX12 gồm tiếng Nhật 21:9 và tiếng Việt 1080p. Các bộ khác dùng DX11. Mỗi lượt kiểm tra thời điểm chụp, kích thước và cảnh báo ký tự thiếu. Với 18 món trên 37 cấu hình, đã kiểm tra đủ 666 lần hiển thị tên, giá và hình. Mỗi ảnh sản phẩm được đối chiếu bằng cách lấy mẫu màu so với ảnh Blender tương ứng, dung sai cho phép nội suy khi thu nhỏ. Kiểm tra theo vùng ảnh xác nhận thêm 851 ô hình có độ tương phản, 740 vạch chỉ đúng bài và 185 tiêu đề thực hành hiển thị hai dòng. Đã xem 79 ảnh 1080p theo nhóm thu nhỏ, phóng lớn các màn hình chính và xem mẫu ở các độ phân giải khác. Không duyệt từng ảnh trong cả 37 cấu hình bằng mắt. Chưa đọc thủ công toàn bộ bản dịch.

[Trang so sánh](UI_review.html) đã qua [kiểm thử trình duyệt](ui_gallery_check.json) với 1.850 ảnh, 17 thanh so sánh, các nút Cũ / Mới, liên kết trực tiếp và phím mũi tên. Chiều rộng thử nghiệm là 360, 780, 1280, 1920 và 2560 pixel.

### Giảm chói và kiểm tra bố cục

[Xem ba phiên bản mở đầu](progress_vi.html) gồm nền phủ kem, nền nâu và nền than chì có đường chéo ngà. Bộ kiểm tra lấy hai đầu đường chéo, xác nhận độ lệch ngang 14–18% bề rộng cột.

Các số dưới đây là trung bình toàn ảnh 8 bit sau chuyển sang thang xám bằng Pillow. So sánh ở 1920 × 1080 tiếng Việt trên DX12. Tại sảnh, góc nhìn xoay theo thời gian nên hai ảnh có thể lệch nhẹ về góc. Không điều chỉnh độ phơi sáng gameplay. Ảnh trước được giữ trong thư mục [BeforeSplit](VisualReview/BeforeSplit/).

| Màn hình | Trước | Sau |
|---|---:|---:|
| [Mở đầu](UI_review.html#43) | 154,08 | 82,19 |
| [Sảnh](UI_review.html#07) | 153,26 | 81,48 |
| [Cài đặt](UI_review.html#06) | 235,03 | 92,68 |
| [Sự nghiệp](UI_review.html#11) | 237,69 | 107,38 |
| [Hướng dẫn](UI_review.html#44) | 236,57 | 107,06 |
| [Hóa chất](UI_review.html#10) | 233,21 | 117,14 |
| [Thiết bị](UI_review.html#20) | 234,10 | 119,41 |
| [Bảo hộ](UI_review.html#48) | 231,24 | 105,48 |

Sáu ảnh 01–06 theo mục 3.3 đo lần lượt 132,87 · 93,88 · 99,10 · 103,96 · 116,47 · 92,68. Cả sáu thuộc khoảng 85–135. Ảnh 07 và 43 có cột than, nằm ngoài bộ sáu ảnh. Các cặp chữ và nền đặc trong [bảng màu](../DESIGN.md) có tương phản thấp nhất 4,97 trên 1. Phép thử chữ CHEMISTRY tách vùng tím nhạt của tiêu đề, đếm 9 cụm ký tự và kiểm tra chúng nằm trên cùng một dòng. Kiểm tra riêng phần nền phòng, phần giấy và vị trí thanh tiêu đề cửa hàng.

Đã sửa lỗi mất số bước và cuối câu ở [tiếng Bồ Đào Nha](VisualReview/dx11_1280x720_pt-BR/53_Pour.png) và [tiếng Ba Lan](VisualReview/dx11_1280x720_pl/53_Pour.png). Đối chiếu [tiếng Việt 720p](VisualReview/dx11_1280x720_vi/53_Pour.png). Ảnh chụp bằng bản Development trên GPU, tắt âm thanh. Đã kiểm tra tệp WAV và khả năng nạp tài sản. Chưa đánh giá bằng tai.

- Ultra dùng DX12 Lumen với `r.Lumen.AsyncCompute=0`. Potato DX11 dùng vật liệu chất lỏng không khúc xạ. Chưa chứng nhận hiệu năng trên iGPU.
- Đã kiểm tra [bàn lọc](VisualReview/34_Gravity_Filter.png), [kính hiển vi](VisualReview/35_Microscope.png), [sân ngoài trời](VisualReview/37_Terrace_Day.png), [bộ sinh hàn](VisualReview/40_Condenser.png) và [bàn nghiền](VisualReview/42_Powder_Bench.png).

## Bản Windows đã kiểm tra

Các số liệu dưới đây thuộc bản Windows trước Phase 4B. Xem đầu trang để biết kết quả của hai bản Shipping hiện tại.

- [Ảnh cửa sổ hẹp DX11](VisualReview/Shipping/DX11/Narrow/43_Title.png) · [DX12](VisualReview/Shipping/DX12/Narrow/43_Title.png) · [Số đo](shipping_title.json). Tiếng Anh 948 × 847, cả hai giữ trọn chín chữ CHEMISTRY. Từ lúc gọi trình mở đến mẫu đầu tiên có điểm sáng trên 10/255 là 2,010 giây DX11 và 2,402 giây DX12. Mẫu đầu đo được sau 1,979 và 2,357 giây. Phần trước đó chưa quan sát được. Không thể kết luận màn hình đen kéo dài trên hay dưới 2 giây khi khởi động nguội.
- [Kiểm tra ảnh](../UnrealProject/Scripts/verify_ui_review.py) ban đầu báo sai ảnh pipet bầu bản DX11. Tâm khay rơi giữa hai pixel. Đã giữ tọa độ phân số tới bước lấy mẫu cuối cùng và giữ nguyên ngưỡng 70%. Kết quả khớp 87,2%. Ảnh đối chứng sai thiết bị (kính hiển vi) chỉ khớp 39,7%.
- Kiểm tra Authenticode báo NotSigned cho tệp mở game và tệp Win64 Shipping. [Đo hiệu năng](Phase2/Historical.json) được thực hiện hai lượt trên bản Development sau khi đổi nền, kết quả lượt sau là 42,73–57,25 FPS. Chưa đạt 60 FPS ở High trên RTX 3050 Laptop 6 GB.


- [BuildCookRun](UAT_Diagonal.log) hoàn tất trên UE 5.9. Có cảnh báo phụ thuộc ToolsetRegistry của plugin Fab. BuildConfiguration.xml vẫn giới hạn bốn tác vụ và đặt bAllowUBALocalExecutor=false. UE 5.9 báo tùy chọn này đã cũ, log hiển thị UBA với các tác vụ biên dịch NoUba. UAT xuất bản Win64 vào `Builds/Windows-x64`. Lần kiểm tra đầu phát hiện thư mục con vẫn có manifest cũ. Đã đối chiếu bản mới với staging rồi đồng bộ sang thư mục `Windows` có hai nút Play. Đã cập nhật đường dẫn khởi động cho cả hai thư mục.
- Bảng SHA-256 lúc đó xác nhận 36 tệp, gồm hai tệp Play. Kiểm tra danh sách đóng gói thấy đủ 57 tài sản giao diện. Hai danh mục mô phỏng, 12 ngôn ngữ và giấy phép Lucide khớp với nguồn.
- Kiểm tra khởi động sử dụng hồ sơ tạm, cấu hình cửa sổ 1280 × 800, tắt âm thanh. Potato DX11 phản hồi sau 17,19 giây và Ultra DX12 sau 17,08 giây. Cả game và trình mở đều thoát mã 0. Thời điểm kiểm tra này bao gồm khoảng chờ chủ động.
- [Kiểm tra cửa hàng Win64](../UnrealProject/Scripts/Review_Win64_Shop.ps1) chạy riêng với [Potato DX11](shipping_shop_DX11.json) và [Ultra DX12](shipping_shop_DX12.json). Mỗi lượt tạo hồ sơ tiếng Việt riêng, dùng bàn phím từ màn hình đầu đến cửa hàng và chụp 12 ảnh cửa sổ game ở 1280 × 720. Đã đối chiếu 18 thẻ trong từng bản và kiểm tra cối và chày đã lưu, giá 35, số dư từ 200 còn 165. Các ảnh dưới đây lấy trực tiếp từ bản đóng gói.

| API | Sảnh | Ba danh mục | Mua cối và chày | Esc về lưới |
| --- | --- | --- | --- | --- |
| DX11 | [Sảnh chính](VisualReview/Shipping/DX11/07_Lobby.png) | [Hóa chất](VisualReview/Shipping/DX11/10_Shop.png) · [Thiết bị](VisualReview/Shipping/DX11/20_Equipment_Shop.png) · [Bảo hộ](VisualReview/Shipping/DX11/48_Protection.png) | [Trước](VisualReview/Shipping/DX11/80_Mortar.png) · [Sau](VisualReview/Shipping/DX11/81_Transaction.png) | [Hàng cuối](VisualReview/Shipping/DX11/79_Equipment_Last.png) |
| DX12 | [Sảnh chính](VisualReview/Shipping/DX12/07_Lobby.png) | [Hóa chất](VisualReview/Shipping/DX12/10_Shop.png) · [Thiết bị](VisualReview/Shipping/DX12/20_Equipment_Shop.png) · [Bảo hộ](VisualReview/Shipping/DX12/48_Protection.png) | [Trước](VisualReview/Shipping/DX12/80_Mortar.png) · [Sau](VisualReview/Shipping/DX12/81_Transaction.png) | [Hàng cuối](VisualReview/Shipping/DX12/79_Equipment_Last.png) |

### Điều hướng nhiệm vụ bằng bàn phím

Cả hai bản đều cho phép thu gọn hàng đầu, dùng Tab chuyển qua nút ẩn đến nhiệm vụ thứ hai và cuộn đến nút nhận việc cuối. Khi thu gọn, hàng kế tiếp có thể nằm dưới con trỏ. Phép đo nhận cả màu nền thường và màu khi rê chuột, đồng thời kiểm tra vị trí các hàng và nút hành động.

| API | Mở đầu | Thu gọn | Chọn hàng hai | Cuộn đến cuối |
| --- | --- | --- | --- | --- |
| DX11 | [Danh sách](VisualReview/Shipping/DX11/82_Jobs.png) | [Đóng](VisualReview/Shipping/DX11/83_Jobs_Collapsed.png) | [Mở](VisualReview/Shipping/DX11/84_Jobs_Second.png) | [Nhận việc](VisualReview/Shipping/DX11/85_Jobs_Last.png) |
| DX12 | [Danh sách](VisualReview/Shipping/DX12/82_Jobs.png) | [Đóng](VisualReview/Shipping/DX12/83_Jobs_Collapsed.png) | [Mở](VisualReview/Shipping/DX12/84_Jobs_Second.png) | [Nhận việc](VisualReview/Shipping/DX12/85_Jobs_Last.png) |

## Còn trong roadmap

- Ống đong, bình phản ứng và giá ống nằm cố định. Ngăn kéo giữ đồ trong phiên. Tiếp tục chưa khôi phục từng bình.
- M3 còn biểu đồ quang phổ, AnimBlueprint, tay trái mở nắp và hiệu ứng Niagara riêng. M4 còn nội dung bổ sung, lightmap và benchmark iGPU. Ký số và phát hành Steam thuộc M5. [Roadmap](../ROADMAP_AND_SPEC.md)

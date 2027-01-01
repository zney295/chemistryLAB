# Phase 4A · Chemistry Lab 3D

**Đạt các mốc nghiệm thu trên bản Development.** 91 thuốc thử, 30 hợp đồng, 5/5 góc High DX12 đạt từ 60 FPS trong lượt đo khi máy rảnh. Dừng để duyệt trước Phase 4B. Chưa đóng gói Shipping.

[Bảng kết quả và ảnh GPU](index.html) · [Hướng dẫn chơi thử](Playtest.md) · [Kết quả UE](Regression.json) · [Số đo từ DLL](Measurements.json)

## Trải nghiệm trong bản Development

- 91 thuốc thử có 91 nhãn 512 × 512. Khay cấp phát dùng ba vị trí cho chai trong, chai hổ phách và hũ bột. Tủ dùng 72 nhãn, các hóa chất còn lại có sẵn ở các vị trí cũ. Shop thêm ba gói oxi hóa–khử, phức chất và hữu cơ. Máy đo màu hỗ trợ quét nhanh tại bàn.
- Nút xác nhận hủy dùng màu đỏ. Khi tốc độ sủi bọt và độ đục của luồng khí đều không dương, Sổ tay hiển thị “Không có”.
- Mỗi chương có sáu nhiệm vụ. 12 ID cũ vẫn truy cập được. Các nhiệm vụ mới thuộc chương 2–5 yêu cầu lần lượt 3, 6, 9 và 12 hợp đồng khác nhau đã hoàn thành. Nghiền glucose nằm ở chương 1, hai ca nhận diện ion đơn nằm ở chương 2.
- Giám định vô tận tạo mẫu theo seed và độ khó. Các tổ hợp ion hữu hạn có nồng độ thay đổi. Điểm nhận diện tối đa 70, tiết kiệm 15, an toàn 15. Chỉ cấp thưởng khi đúng đủ tập ion. Mẫu chưa giải được che thành phần cả sau khi lọc.

## Kiểm tra chức năng

| Hạng mục | Kết quả |
|---|---|
| [ChemSimCore](Core.log) | MSVC 14.38 Release [/MD](Directives.log), 63/63 ca, 11.651 phép kiểm tra, C99 trả mã 0. Đối chiếu hàm và struct cũ theo [bản gốc](abi-baseline.json). ABI hiện có 42 hàm, thêm 12. |
| [Dữ liệu](Content.json) | Hai danh mục trùng từng byte giữa lõi và UE. 18 mô hình quang học. 407 khóa × 12 ngôn ngữ, 0 thiếu, 0 rỗng, 0 chuỗi lỗi theo bộ kiểm tra. |
| [Tài nguyên](Assets.json) và [scaffold](Scaffold.log) | Không có lỗi tài nguyên. Ba thumbnail gói mới có nền #101824. Kiểm tra tệp nguồn, liên kết ABI và cấu hình đạt. |
| [Editor](Editor.log) và [bản đồ](Map.json) | UE 5.9 Win64 Development build thành công. Có cảnh báo cấu hình UBT cũ và phụ thuộc Fab. Log import ghi UE5_PLAYABLE_LAB_PASS. |
| Hồi quy | [Smoke](Smoke.json), [gameplay](Gameplay.json), [khởi động lại cài đặt](SettingsRestart.json) và [Phase 3](Phase3Regression.json) đạt. Hồ sơ v1/v2/v3 nâng lên v4, kiểm tra 32 trường. |
| [Chiến dịch](Regression.json) | Chạy lại thao tác qua API gameplay UE trên hồ sơ thử với 200 tín dụng. Khóa chương 5 khi chưa đủ điều kiện, mua thiết bị và hóa chất, hoàn tất 30/30, còn 3.920 tín dụng. Mở lại giữ 30 điểm tốt nhất đều là 100. Sáu ca chương 5 từ chối nộp thiếu bước. |
| Giám định | Đã thử nộp sai, sau đó đúng ba cấp, chuỗi 3 và 600 XP sau khi khởi động lại. Kiểm tra không nhận thưởng hai lần. Hồ sơ người chơi giữ nguyên mã băm. |
| Tương tác | Kiểm tra tia ngắm và phím E với tủ, khay và dụng cụ, chặn chai đóng nắp, trừ kho, pipette 5 mL, burette và đầu đọc cầm tay. Bài chạy tự động dùng API cho 30 quy trình, không thay thế việc chơi tay từng hợp đồng. |

## Đọc số đo

Mỗi phổ có 371 điểm từ 380 đến 750 nm. Trong bài chạy UE, nước cho 0 AU, KMnO₄ đạt đỉnh ở 526 nm, [Fe(SCN)]²⁺ ở 480 nm. CuSO₄ đạt giá trị cao nhất trong cửa sổ tại 750 nm. Đây là biên đo. Đồ thị trên trang báo cáo dùng các mẫu chuẩn của DLL với nồng độ riêng nên chiều cao đỉnh có thể khác bài chạy UE.

Sau 400 lần nhỏ 0,05 mL bằng burette, đồ thị có 401 điểm gồm trạng thái ban đầu. Độ dốc lớn nhất 86,51 pH/mL tại trung điểm 9,975 mL. Dữ liệu DLL kèm cả chiều tăng và giảm pH. Phổ Gaussian, độ tan theo nhóm và cân bằng là mô hình giáo dục giản lược. Không dùng số đo hoặc nhãn trong game làm hướng dẫn thực hành ngoài đời.

## Đối chiếu hình ảnh

Đã mở xem từng ảnh trong [biên bản 79 ảnh](VisualReview.json). Mỗi ảnh có SHA-256 và nhận xét. [Kiểm thử Edge](Dashboard.json) đã đổi đủ năm chương, năm bộ ảnh, chín phổ và hai đường chuẩn độ trong trang HTML ngoại tuyến.

- 19 ảnh tiếng Việt ở mỗi chế độ High DX12 1920×1080 và Potato DX11 1280×720. Hai màu đỏ và xanh Phổ tách biệt, lớp tím nằm phía trên pha nhạt. Viền chai trong mờ hơn ở Potato, các biểu tượng GHS nhỏ ở 720p. Có thể mở ảnh gốc trong thư viện để xem nhãn.
- 36 ảnh mẫu F–04 trên DX11 với Reduced Motion, 12 ngôn ngữ × 1280×720, 1280×800 và 2560×1080. Đã sửa bộ đếm bảo hộ xuống dòng ở 1280×800 và xem lại đủ 12 ảnh ở cỡ này. Một số bản dịch dài cần cuộn thẻ nhiệm vụ để xem hết các thao tác. Phạm vi rà soát 12 ngôn ngữ bằng ảnh là màn F–04.
- 5 ảnh góc máy chuẩn High DX12. Các ảnh Phase 1–3 được giữ riêng.

## Hiệu năng

RTX 3050 Laptop 6 GB, UE 5.9 Development chạy -game, DX12 High, đầu ra 1920×1080, Screen Percentage 85%. Mỗi góc bỏ qua 120 khung rồi đo 300 khoảng thời gian giữa các lần Tick, tắt tiếng, hiệu ứng góc 03 được dựng sẵn. Ngưỡng nghiệm thu là FPS trung bình của **từng** góc ≥ 60.

[Lượt nghiệm thu](Benchmark.json) đạt **5/5, trung bình 97,84 FPS**. Năm [mẫu trước khi chạy](BenchmarkCool.csv) ghi nhận xung 210 MHz, nhiệt độ 46 °C, công suất 4,17–4,26 W và mức sử dụng 24–30%. Phần trăm sử dụng tại xung thấp không thể hiện cùng khối lượng công việc như khi GPU tăng xung.

| Góc | FPS | p95 (ms) | Khung lâu nhất (ms) |
|---|---:|---:|---:|
| Toàn cảnh | 107,21 | 10,50 | 11,64 |
| Bàn dụng cụ và nhãn | 95,92 | 11,82 | 13,50 |
| Phản ứng và ngọn lửa | 98,88 | 11,55 | 12,81 |
| Tay ở góc nhìn thứ nhất | 93,73 | 11,96 | 13,20 |
| HUD | 93,48 | 12,07 | 12,89 |

Ba lượt trước trên cùng bản build có tải nền khác nhau. Đã xem thêm 15 ảnh và lưu cùng số liệu từng lượt. [Lượt giảm tải](BenchmarkReduced.json) đạt 3/5, trung bình 65,06 FPS. Góc 02 đạt 59,98 và góc 05 đạt 59,18 FPS. [Lượt tải dao động](BenchmarkVariable.json) đạt 1/5, trung bình 47,46 FPS. Kết quả lúc máy rảnh không bảo đảm 60 FPS khi chạy cùng trò chơi khác.

[Lượt GPU bận](BenchmarkBusy.json) đạt 0/5, trung bình 21,91 FPS. Năm mẫu tải GPU trước khi chạy là 100%, 100%, 100%, 100%, 70%. Hai ứng dụng khác đang dùng GPU. Góc 01 và 05 có khung kéo dài hơn 2 giây. Không thể quy toàn bộ mức giảm cho một nguyên nhân từ số đo này.

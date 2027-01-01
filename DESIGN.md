# Chemistry Lab 3D · Precision Dark Lab

## Màu và độ tương phản

Giá trị sRGB được chuyển sang màu tuyến tính trong [LabPalette.h](UnrealProject/Source/ChemistryLabUE5/Private/LabPalette.h). [LabUiStyles.cpp](UnrealProject/Source/ChemistryLabUE5/Private/LabUiStyles.cpp) cung cấp các điều khiển dùng chung.

| Vai trò | Mã sRGB | Cách dùng |
| --- | --- | --- |
| Lớp phủ | `#080C12` | Modal 72%, màn hình chính chuyển dần từ 86% về 0% |
| Khung | `#0F151E` | Nền 93%, góc bo 10 |
| Thẻ | `#161F2C` | Nền 88% |
| Rê chuột | `#1E2B3D` | Nền 95% |
| Ô nhập | `#0B1017` | Viền `#253447`, tiêu điểm `#38BDF8` |
| Chữ | `#F1F5F9` | Nhãn phụ `#94A3B8`, công thức `#E0F2FE` |
| Thao tác chính | `#22D3EE` | Chữ `#071018` |
| Trạng thái | `#10B981`, `#F59E0B`, `#EF4444` | Đạt, cảnh báo, nguy hiểm |

Trên nền đặc, tỉ lệ tương phản chữ chính và chữ phụ trên thẻ tương ứng là 15,14 và 6,47. Nút xanh cyan với chữ tối đạt 10,60. Cần kiểm tra ảnh GPU ở cả vùng cửa sổ sáng và vùng tối vì nền trong suốt.

## Chữ và bố cục

- Dùng Roboto, DroidSansFallback và bộ ký tự bổ sung từ LabFont với Slate FreeType. Giữ nguyên ký hiệu hóa học trong mọi ngôn ngữ.
- Tên game 42, tiêu đề trang 24, nhãn nhóm 12, nội dung 13–14. Nhịp khoảng cách 4, 8, 12, 16, 24 và 32.
- Màn hình chính dùng chung các lệnh với sảnh, hiển thị Tiếp tục khi đã có tiến trình. Giữ bàn thí nghiệm phía phải trong tầm nhìn.
- Giao diện con có cột điều hướng bên trái. Dùng viền sáng cho tiêu điểm bàn phím. Tránh lấy sự kiện chữ khi ô nhập đang có tiêu điểm.

## Khi tương tác

- Sảnh để lộ phòng bên phải. Trang chức năng đặt điều hướng ở trái, giữ một tiêu đề và một nhóm thao tác chính. Chỉ hiện hướng dẫn đúng ngữ cảnh.
- Cửa hàng giữ ba cột, thanh danh mục và số dư cố định. Mỗi thẻ là một nút. Chỉ thẻ đang được trỏ hoặc chọn mới cần kính lúp. Hóa chất giữ công thức và lượng mỗi gói. Hiện trạng thái khi đã mua hoặc trang bị. Mở ảnh lớn để đọc tồn kho, công dụng, cảnh báo và xác nhận mua.
- Hợp đồng hiện tên trước, mở điều kiện theo lựa chọn. Không giấu phí, nợ, thiếu bảo hộ hoặc thao tác làm mất tiến độ. HUD đặt cả thao tác chính lẫn lệnh phụ ở chân màn hình. Tâm ngắm là chấm 3 đơn vị. Trong bài tập, tránh nhắc lại cùng một chỉ dẫn. Thành phần chi tiết mở bằng phím được gán.
- Thay đổi tiêu điểm và phản hồi nút tức thì. Góc nhìn sảnh xoay chậm và dừng khi bật Giảm chuyển động.

## Kiểm tra

Thử chuột, phím mũi tên, Enter, Esc và trang cuối. Xem ảnh GPU ở 720p, 16:9, 16:10 và 21:9, gồm tên dài, tiếng Việt, CJK và Cyrillic. Xem lại bản Win64 trên DX11 và DX12. Đối chiếu ảnh thực tế ở độ phân giải gốc.

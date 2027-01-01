# Chemistry Lab 3D · Nghiệm thu 29/12/2026

[Mở bảng ảnh và kiểm thử](index.html)

5A PASS · 5B PASS · 5C PARTIAL. Cả hai bản chạy độc lập, có hồ sơ riêng. Phần còn chờ là địa chỉ Steam chính thức cho Demo.

## Hai bản Win64 Shipping

- [Demo](../../Builds/Demo_Win64/Windows/ChemistryLabUE5.exe) · 634,76 MiB · 47 chất, 12 hợp đồng · [SHA-256](../../Builds/Demo_Win64/SHA256.txt) · AES PASS · 0 JSON rời.
- [Full](../../Builds/Full_Win64/Windows/ChemistryLabUE5.exe) · 636,33 MiB · 102 chất, 30 hợp đồng · [SHA-256](../../Builds/Full_Win64/SHA256.txt) · AES PASS · 0 JSON rời.

Trong mỗi thư mục Windows có Play_Ultra_DX12.cmd và Play_Potato_DX11.cmd. Bản Demo chỉ giữ chương 1–2 và Giám định Tập sự. Full có 5 chương. Khóa AES-256 riêng theo bản dùng DPAPI của tài khoản Windows. Giữ riêng thư mục dựng P5D và P5F vì có siêu dữ liệu khóa của UAT.

## FPS theo thứ tự toàn cảnh, bàn, phản ứng, tay và HUD

| Bản | 01 | 02 | 03 | 04 | 05 | TB |
|---|---:|---:|---:|---:|---:|---:|
| Dev DX12 | 105,85 | 93,86 | 97,61 | 92,09 | 92,91 | 96,46 |
| Demo DX12 | 113,55 | 98,64 | 103,99 | 99,55 | 101,16 | 103,38 |
| Demo DX11 | 298,01 | 325,61 | 328,99 | 311,67 | 306,25 | 314,11 |
| Full DX12 | 113,53 | 98,76 | 103,65 | 99,65 | 100,81 | 103,28 |
| Full DX11 | 297,90 | 340,15 | 334,05 | 315,27 | 307,57 | 318,99 |

RTX 3050 Laptop 6 GB, DX12 High 1080p 85%, DX11 Potato 720p 60%. Không bật VSync hoặc âm thanh khi đo. Xem p95 và khung dài nhất trong bảng ảnh.

Ở góc phản ứng, lượt Development đầu ghi nhận một khung 122,27 ms với trung bình 94,33 FPS. Lượt cuối có khung dài nhất 13,33 ms và trung bình 97,61 FPS. Chưa xác định nguyên nhân của khung chậm ban đầu. [Lượt đầu](Phase5B_benchmark_dx12_1920x1080_vi.json)

## 10 hạng mục Spark_Na

1. **Màu dung dịch** · Màu lấy từ catalog. Đã đối chiếu CuSO₄, FeCl₃, KMnO₄, CoCl₂, I₂, NiSO₄ và K₂Cr₂O₇.
2. **Nước và NaOH** · Giảm độ đục khi hấp thụ gần 0. Nền và ánh sáng ấm vẫn nhìn thấy qua kính.
3. **Na và K** · Viên nổi, lửa, bọt H₂ và đèn cùng vị trí. Đã bỏ bóng viên lặp do khúc xạ. Reduced Motion giữ viên đứng yên.
4. **Chậu và chắn** · Có chậu miệng rộng, chắn trong suốt, cảnh báo bình cổ hẹp và hai biểu tượng GHS trên nhãn Na/K.
5. **Khói và phơi nhiễm** · Cột khí mờ đi khi bật hút. Khi tắt hút, mức mờ đo được 0,3772, về 0 ở Lớp học.
6. **Vỡ bình** · Thử sốc nhiệt, H₂ và ba chế độ. Chuẩn trừ tín dụng, yêu cầu vòi sen. Lớp học không vỡ. Khắc nghiệt đặt lại sự nghiệp.
7. **Lớp kính** · Tách thứ tự lớp nước, kết tủa, thành kính, chai và khói. Dời chai sau cổ bình, thêm bóng chân.
8. **Cửa sổ** · Dải mờ và sương làm dịu nền. Độ sâu trường ảnh rõ hơn ở góc cận DX12. Cây xa vẫn thấy cạnh trên Potato.
9. **Ngắm và HUD** · Viền cyan theo vật đang ngắm. Cảnh báo và thông số nằm ngoài phần chính của dung dịch.
10. **Tay và âm thanh** · Blend 180 ms, đổi ngay khi giảm chuyển động. Kiểm tra tiếp xúc nắp, rung nhẹ và 16 tổ hợp tắt tiếng. Chưa đo tín hiệu loa.

## Kiểm chứng và giới hạn

1776 ảnh. Mỗi bản có 36 tổ hợp DX12 và 12 lượt Potato. Đã kiểm tra kích thước, độ biến thiên ảnh và 46056 lượt đo nhãn Slate. Đã xem trực tiếp ảnh đại diện, gồm HUD và khay. Có 0 cảnh báo kích thước chữ.

Wishlist và phản hồi dùng tìm kiếm Steam. Cần điền StoreUrl và FeedbackUrl trong [Lab.PublicLinks] khi có trang chính thức. Chưa truy cập liên kết bên ngoài. Đã kiểm tra mức âm và 16 tổ hợp tắt tiếng, chưa ghi đầu ra loa. Potato được đo trên RTX 3050, chưa thử iGPU.

70/70 bài ChemSimCore, C99, Blender, Editor, bản đồ và hồi quy đạt. Đã đối chiếu đường dẫn hồ sơ trước và sau. Ảnh Loading dùng widget thật ở tiến độ kiểm thử 68%. Các cảnh chụp có kịch bản, chưa thử chơi tự do dài hạn.

Đã sửa thiếu tài nguyên khi chụp DX11 lúc khởi động, màu truyền qua dung dịch và độ rộng nhãn. [Lần cook Demo đầu](DemoUAT.1798479071187128200.log) thiếu ChemistryLabUE5Editor.target. Sau khi bổ sung tệp, UAT đã hoàn tất cho [Demo](DemoUAT.log) và [Full](FullUAT.log). [Nhật ký các lượt chạy](Gates.jsonl).

Mỗi chỉ mục và 5.304/5.304 tệp trong từng .pak đều được mã hóa. Đối chiếu dữ liệu qua UFS và SHA-256. Bản Demo loại 55 chất và 18 hợp đồng. Chỉ phân phối thư mục Windows của từng bản cùng SHA256.txt. [Xác minh gói](ShippingVerify.json).

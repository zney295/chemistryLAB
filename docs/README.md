# Chemistry Lab 3D

Chemistry Lab 3D là game mô phỏng phòng thí nghiệm hóa học ở góc nhìn thứ nhất.
Bạn tự lấy hóa chất, đặt mẫu lên khay, nạp vào bình và quan sát phản ứng trong
phòng lab 3D. Game hỗ trợ tiếng Việt và tiếng Anh, với nội dung hướng đến việc
học hóa học qua mô phỏng.

## Tải game

**[Tải Chemistry Lab 3D v1.0 cho Windows 64-bit (.zip)](https://github.com/zney295/chemistryLAB/releases/download/v1.0/ChemistryLab3D-Windows-x64-v1.0.zip)**

Giải nén toàn bộ tệp ZIP, sau đó mở `ChemistryLab3D.exe` trong thư mục vừa giải
nén. Xem ghi chú phiên bản và mã kiểm tra SHA-256 trên [GitHub Releases](https://github.com/zney295/chemistryLAB/releases/latest).

![Bàn thí nghiệm, tủ hút và kệ hóa chất nhìn từ góc nhìn người chơi](gameplay/desktop-lab-3d.png)

## Bạn làm gì trong game?

- **Chuẩn bị thí nghiệm.** Lấy mẫu từ kệ, đặt lên khay cạnh bình rồi nạp vào bình.
- **Quan sát phản ứng.** Theo dõi phương trình và hiện tượng như đổi màu, sủi bọt
  hoặc tạo kết tủa. Nhiệt độ và nồng độ có thể ảnh hưởng đến kết quả.
- **Quản lý phòng lab.** Hoàn thành nhiệm vụ, lưu phát hiện vào nhật ký, thu sản phẩm
  để tái sử dụng và dùng thiết bị bảo hộ để hạn chế mất sức khỏe và tín dụng trong game.

Xem [hướng dẫn điều khiển Việt–Anh](gameplay/player-guide-vi-en.md) hoặc mở
[ma trận ion tương tác](https://zney295.id.vn/chemistryLAB/docs/chemistry/compound-matrix-2d.html).

## Tài liệu dự án

Xem [README của dự án Unity](../README.md) để biết cách mở mã nguồn, cài đặt
môi trường và tạo bản build.

### Kiến trúc

- [Mô hình đối tượng, cấu trúc dữ liệu, thuật toán và luồng xử lý](architecture/oop-data-algorithms.html)

### Hóa học

- [Cấu trúc ma trận anion × cation, cân bằng điện tích và phạm vi kiểm chứng](chemistry/compound-generation-matrix.md)
- [Bảng tương tác 2D về thành phần ion](chemistry/compound-matrix-2d.html)
- [Cơ chế suy ra phản ứng và phân loại nguy cơ](chemistry/dynamic-reaction-engine.md)
- [Hóa học hữu cơ, nhóm chức và thuốc thử vô cơ](chemistry/organic-chemistry-engine.md) ([JSON](chemistry/organic-chemistry-engine.json))
- [Điều kiện phản ứng và sản phẩm có thể tái sử dụng](chemistry/reaction-condition-engine.md)
- [Bản chiếu 3D tương tác của ma trận hợp chất](chemistry/compound-matrix-3d.html)

### Cách chơi và thiết kế phòng lab

- [Nâng cấp đồ họa phòng lab, hiệu ứng và ảnh chụp Unity](gameplay/modern-lab-visual-upgrade.md)
- [Hướng dẫn người chơi và bảng điều khiển Việt–Anh](gameplay/player-guide-vi-en.md)
- [Cấu trúc cảnh, tỷ lệ, vật lý và tương tác](gameplay/lab-scene-production-plan.md)
- [Quy trình đặt mẫu và góc nhìn cận cảnh phản ứng](gameplay/staged-sample-reaction-presentation.md)
- [Đánh giá mô hình 3D và yêu cầu tích hợp](gameplay/model-asset-review-2026-07-30.md)
- [Mô hình dụng cụ được tạo bằng mã và quy tắc va chạm](gameplay/procedural-reference-props.md)

### Nhiệm vụ và tiến trình

- [Chiến dịch, hợp đồng, vật tư, giao dịch và khôi phục trạm](design/economy-and-progression.md) ([JSON](design/economy-and-progression.json))
- [Vật liệu khởi đầu và cây tổng hợp vô cơ](design/inorganic-synthesis-tree.md)

### Đóng gói

- [Cấu trúc gói Windows và cách xác minh bản phát hành](release/windows-portable-layout.md)

Các tệp JSON đi kèm dùng cùng tên với tài liệu Markdown. Báo cáo kiểm tra bản
build và tích hợp mô hình nằm trong [`BuildReports`](../BuildReports/).

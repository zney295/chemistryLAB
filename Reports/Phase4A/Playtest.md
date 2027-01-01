# Chơi thử Phase 4A

Mở bản **Development** từ `UnrealProject/ChemistryLabUE5.uproject`. Các tệp Shipping đã phát hành trước đó không chứa màn chơi này. Đây là mô phỏng giáo dục. Mọi thao tác và thông số dưới đây chỉ áp dụng trong game.

## Một vòng chơi

1. Trong **Sự nghiệp**, chọn một chương, đọc mục tiêu và trang bị bảo hộ. Các hợp đồng cũ giữ nguyên ID và quyền tiếp cận. Nhiệm vụ mới ở chương 2–5 mở sau khi hoàn thành lần lượt 3, 6, 9 và 12 hợp đồng khác nhau.
2. Trong **Cửa hàng**, mở thẻ để xem loại thuốc thử và thể tích dùng chung của mỗi gói. Khi chơi tự do, có thể thử các chai mà không tiêu kho nghề nghiệp.
3. Tìm **khay cạnh bếp gia nhiệt**. Nhắm vào mép khay, nhấn `E`, tìm công thức, rồi chọn chai. Khay có ba chỗ cho chai trong, chai hổ phách và hũ bột. 19 thuốc thử ban đầu vẫn ở các vị trí cũ. Nếu muốn đổi chỗ đang dùng, đóng nắp và đặt chai xuống trước.
4. Nhấn `E` để cầm, `Q` để mở hoặc đóng nắp. Nhắm vào bình rồi dùng chuột trái. Hũ có thể cấp bột vào dụng cụ cân. Khi đang kiểm tra cân bằng `V`, dùng con lăn để chỉnh từng 0,001 g. Các phím này là cấu hình mặc định.
5. Để nạp burette, mở chai, nhắm vào burette rồi nhấn `E`. Đặt chai xuống và cầm burette. Kho chỉ trừ lượng thuốc đã nhỏ thành công. Một lần bấm cho một giọt 0,05 mL.
6. Nhấn `E` ở **trạm phân tích**. Đổi bình bằng hai mũi tên và đối chiếu số hiệu mẫu. Trong **Chuẩn độ**, chọn **Bắt đầu ghi** trước khi nhỏ. Đồ thị nhỏ trên HUD cập nhật khi hướng dụng cụ về bình. Trở lại trạm để xem số điểm, độ dốc và vùng chuyển màu. **Xóa đồ thị** chỉ xóa lần ghi của bình đang chọn.
7. Nếu đã sở hữu **máy đo màu**, cầm máy và nhấn `Q` khi nhắm vào bình để quét nhanh tại bàn. Trong **UV–Vis**, đọc đường cong, đỉnh và bảng tham chiếu. Trục đứng kết thúc ở 2,5 AU. Khi quá thang, số Amax vẫn hiển thị giá trị tính được. **Hồ sơ mẫu** dẫn về màn nộp kết quả đang thực hiện.
8. Với mẫu đa ion, hoàn thành các phép thử trên thẻ nhiệm vụ. Chọn bình nguồn bằng phễu, dùng giá lọc và tiếp tục với dịch lọc. Thu dọn phần cặn cũ trước lần thu mới.

## Giám định vô tận

Chọn độ khó và nhận ca trong **Sự nghiệp → Giám định vô tận**. Dựa vào quan sát, chọn tối đa ba ký hiệu hoặc nhập danh sách cách nhau bằng dấu phẩy. Thứ tự không ảnh hưởng kết quả. Mỗi hóa chất khác nhau dùng để thử mẫu được tính một lần. Nộp một lần cho mỗi ca.

| Thành phần | Cách chấm |
|---|---|
| Nhận diện | Tối đa 70 điểm. Số ion đúng chia cho số lớn hơn giữa số đã chọn và số phải tìm. |
| Tiết kiệm | Có nhận diện đúng thì được tối đa 15 điểm. Trừ 5 mỗi loại vượt ngân sách, tối thiểu 0. |
| An toàn | 15 điểm nếu nhận diện được ít nhất một ion và không xảy ra sự cố. |
| Thưởng | Đúng đủ tập ion mới nhận XP và tín dụng. XP bằng điểm nhân độ khó, tín dụng bằng nửa số XP làm tròn xuống. |
| Cấp bậc | Bắt đầu ở cấp 1, mỗi 500 XP tăng một cấp. Nộp sai cắt chuỗi thắng. |

## Giới hạn mô hình

Phổ dùng nồng độ hiện tại, các dải Gaussian và quang lộ quy ước 1 cm theo nguyên tắc [cộng độ hấp thụ](https://chem.libretexts.org/Courses/Providence_College/CHM_331_Advanced_Analytical_Chemistry_1/08%3A_An_Introduction_to_Ultraviolet-Visible_Absorption_Spectrometry/8.02%3A_Beer%27s_Law). Các hệ số và dải được xấp xỉ cho game. Đỉnh nằm ngoài cửa sổ có thể cho cực đại quan sát ở rìa 380 hoặc 750 nm. Điểm tương đương được ước tính từ [độ dốc giữa các lần đo](https://chem.libretexts.org/Bookshelves/Analytical_Chemistry/Analytical_Chemistry_2.1_by_David_Harvey/Analytical_Chemistry_2.1_%28Harvey%29/09%3A_Titrimetric_Methods/9.02%3A_AcidBase_Titrations). Dấu mốc cần số đo ở cả hai phía. Độ phân giải phụ thuộc thể tích từng lần nhỏ.

Các mô hình [phức sắt–thiocyanat](https://faculty.uca.edu/kdooley/equilibrium_constant_spectrophotometry_with_fescn2__v010816.pdf), [cân bằng coban](https://chem.libretexts.org/Ancillary_Materials/Demos_Techniques_and_Experiments/Lecture_Demonstrations/Additional_Demos/The_Effect_of_Temperature_on_the_Co%28HO%29_CoCl_Equilibrium) và [phân bố giữa hai pha](https://chem.libretexts.org/Courses/Sewanee%253A_The_University_of_the_South/Organic_Chemistry_Lab_Textbook/08%253A_Extraction/8.05%253A_Extraction_Theory) được giản lược. Mô phỏng xem xanh Phổ ở dạng huyền phù có [dải hấp thụ khoảng 700 nm](https://pstorage-acs-6854636.s3.amazonaws.com/26879967/ic0c03660_si_001.pdf#page=13) cho đến khi lọc. Độ tan trong danh mục mô tả theo nhóm. Chỉ những cân bằng và phản ứng có trong lõi mới được giải. Không sử dụng mô hình hay nhãn trên đạo cụ để quyết định thao tác hoặc an toàn ngoài đời.

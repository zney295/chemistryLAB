# Tiến trình và kinh tế phòng thí nghiệm

Bản Unity desktop lưu chiến dịch, hợp đồng, EXP, tín dụng, tồn kho, lô điều chế,
nâng cấp, phiếu giao dịch và nhật ký sự cố trong `Application.persistentDataPath/lab-progression.json`.
Save đầu tiên nhập các lô còn khối lượng từ `chemistry-inventory.json`. Mỗi lần ghi
dùng tệp tạm, thay thế nguyên tử và giữ bản gần nhất ở `.bak`.

## Điều hành trong phòng lab

- **Tab / Q** mở Nhiệm vụ & hợp đồng. Tại Bàn phân tích, ngắm kẹp hồ sơ hoặc
  khay phiếu rồi nhấn **E** để mở giấy tờ tương ứng. **B** mở Mua & bán từ bàn phím.
  **Esc** đóng bảng và trả điều khiển cho người chơi. Bảng giữ trạng thái tạm dừng.
- Cửa hàng nhập mẫu theo công thức và bán lô theo gram. Nút **Lấy mẫu** chọn nguyên
  liệu đã mua. Phím **I** chọn lô tự điều chế có nguồn gốc. Cả hai đều phải đặt
  lên khay trước khi nạp. Khối lượng chỉ được trừ khi bình nhận mẫu hợp lệ.
- Sổ tay có chế độ xem hợp chất và **Bảng phương trình**. Chọn một phản ứng
  đã ghi để đọc nguyên phương trình trên bảng phấn. Tìm kiếm chấp nhận công thức có
  chỉ số Unicode hoặc dạng gõ bằng chữ số. Lô điều chế lưu cả chuỗi phương trình
  và ID nguồn. Tín dụng, tiến trình và nhật ký dùng chung ở cả hai ngôn ngữ.

## Chiến dịch và hợp đồng

| Chương | Nhiệm vụ | Điều kiện hoàn thành |
| --- | ---: | --- |
| Khởi đầu và kết tủa | 4 | Quan sát Cu(OH)₂, BaSO₄, AgCl và trung hòa |
| Khí, tủ hút và PPE | 5 | Thu và giao đúng lô CO₂, H₂, H₂S, SO₂, NH₃. Xác nhận PPE, quạt và bình rửa khí |
| Động học và điều kiện | 4 | Quan sát vai trò xúc tác, phản ứng cần nhiệt và hai nhánh nồng độ |
| Chuỗi điều chế | 3 | Giữ lô trung gian và tái nạp lô thật để nối Cu(OH)₂ → CuO → CuSO₄ |
| Tinh khiết và ma trận | 3 | Giao lô ma trận theo ngưỡng 1 g và 85%, có bằng chứng thực hiện an toàn |

Ba tờ hợp đồng Dễ, Trung bình và Nâng cao ghi công thức, tiêu chí giao lô,
mức thưởng và thao tác ngay trên giấy. Hệ thống tiếp tục tạo đề
nghị sau khi chiến dịch kết thúc. Mẫu đề nghị lấy từ 38 phản ứng chuẩn, 8 redox,
155 cặp giải được bằng bộ suy diễn và 2 chuỗi. Khi một cặp suy diễn trùng phản
ứng đã duyệt, hợp đồng nhận sản phẩm theo kết quả ưu tiên trong trò chơi.
Nhận đề nghị để ghim mục tiêu, chọn một lô đủ khối lượng, độ tinh khiết,
điều kiện an toàn và nguồn gốc. Giao lô chỉ trừ lượng được yêu cầu. Đổi đề
nghị tốn 25 tín dụng. Nộp xong tự bổ sung đề nghị vào cùng ô.

Sổ tay tính các công thức đã thu trên tổng 541 công thức duy nhất, 38 phản ứng
chuẩn và 8 phản ứng redox. Các mốc 5, 15, 30 và 50 hợp chất ma trận thưởng tín
dụng và EXP. EXP tích lũy tăng cấp, sau cấp 10 hiển thị danh hiệu Nhà nghiên cứu
và cấp Uy tín.

## Mua, bán và nâng cấp

- Phòng lab khởi tạo 1.200 tín dụng và 180–350 g mỗi nguyên liệu có định lượng.
  Nước cất miễn phí. Cửa hàng có gói 25, 100 và 250 g, gồm nguyên liệu mua lại
  sau khám phá. Gói lớn của nhóm hiếm mở bằng nâng cấp.
- Giá bán lấy đơn giá nhân khối lượng, hệ số tinh khiết, độ hiếm và bậc điều chế.
  Phần lẻ tín dụng được cộng dồn qua các lần bán. Hợp đồng áp dụng hệ số thưởng
  +35%, +55% hoặc +80% và trao thêm EXP.
- Phiếu giấy lấy trực tiếp từ giao dịch thành công, với số phiếu, thời điểm,
  mặt hàng, lượng, tín dụng thay đổi và số dư. Phiếu xuất ghi thêm độ tinh khiết
  và mã lô. Mục Mua & bán cho xem lại 50 phiếu gần nhất. Khay 3D trên bàn
  hiện phiếu mới nhất. Phiếu dùng chung bản lưu với giao dịch.
- Kho lô có 28 chỗ và tăng lên 44 bằng nâng cấp. Các cấp thu hồi cộng 2, 4 hoặc
  6 điểm phần trăm tinh khiết và có thể thu thêm khối lượng trong giới hạn lý
  thuyết của phản ứng. Cửa hàng cũng bán PPE, bình dự phòng, kính chắn tủ hút
  và nâng cấp chiết khấu 15%.
- Khi dưới 100 tín dụng và thiếu nguyên liệu cho nhiệm vụ chiến dịch đã ghim,
  trợ cấp bù phần thiếu và cộng 150 tín dụng lần đầu của nhiệm vụ đó. Các hợp
  đồng nghiên cứu dùng chung một lần trợ cấp mỗi chương và một lần sau chiến
  dịch. Đổi hợp đồng trong cùng chương không cấp thêm trợ cấp. Nếu nhiệm vụ
  yêu cầu PPE, bạn có thể nhận mặt nạ khi chưa đủ tiền mua.

### Xây dựng phòng lab

Mở **Cửa hàng & Xây dựng** từ sảnh hoặc nhấn **B** khi chơi. Chọn **Xây dựng Lab**
để xem thiết bị, cấp mở khóa và chi phí. Thiết bị vừa mua xuất hiện trong phòng
và có phiếu giao dịch. Mỗi thiết bị chỉ mua một lần cho mỗi hồ sơ.

| Thiết bị | Cấp | Tín dụng | Tác dụng trong game |
| --- | ---: | ---: | --- |
| Bếp gia nhiệt chính xác | 1 | 180 | Nhấn E hoặc R tại bếp để gia nhiệt bình ở bàn trung tâm. Quá tải nhiệt tích lũy chậm hơn 20%. |
| Hệ lọc khí tự động | 1 | 240 | Tự bật quạt khi nạp mẫu nguy hại trong tủ hút, tăng 25% tốc độ hút khí. |
| Giá xoay thuốc thử nhanh | 1 | 160 | Ngắm một trong sáu lọ và nhấn E để lấy mẫu. Vẫn phải đặt lên khay và nạp vào bình mới trừ tồn kho. |
| Đèn còi cảnh báo | 1 | 150 | Thêm 1,2 giây vào thời gian cảnh báo cơ sở và bật hai đèn báo trên tường. |
| Trạm hồi sức | 2 | 220 | Nhấn E để hồi đầy sức khỏe. Mất 40 tín dụng từ 50 đến dưới 95 HP, miễn phí khi dưới 50 hoặc từ 95 HP. |
| Màn hình phổ kế | 2 | 280 | Tăng 10% EXP từ khám phá, nhiệm vụ và hợp đồng. |
| Bộ chưng cất hữu cơ | 2 | 340 | Nhận ngay 1 Lab Token và thêm 3 điểm phần trăm vào mức thưởng thu hồi. |
| Tủ dụng cụ mở rộng | 3 | 300 | Thêm 8 chỗ trữ lô và tăng giới hạn bình dự phòng từ 8 lên 10. |

## Điều chế và truy xuất nguồn

### Lab tự do

Nhấn **O** hoặc chọn thẻ **Lab tự do** trong bảng điều hành. Mỗi hồ sơ có một
lượt đầu miễn phí và nhận lượt tiếp theo sau đúng 24 giờ kể từ lần mở miễn phí
gần nhất, theo giờ UTC của máy. Đổi **100 tín dụng trong game** lấy **1 Lab Token**.
Mở bằng token tốn một token và giữ nguyên mốc lượt miễn phí. Phiên mở kéo dài
đến khi thoát game. Số token và mốc lượt miễn phí lưu trong hồ sơ cục bộ.

Kho có 64 hợp chất hữu cơ thường gặp và 6 thuốc thử hoặc xúc tác. Tìm theo tên,
công thức, họ chất hoặc nguồn gặp. Lấy lại mẫu bao nhiêu lần tùy ý trong phiên.
Dùng **E** để đặt mẫu lên khay, rồi **E** tại bình để nạp. Dọn bình qua bồn rửa
khi chuyển kho hoặc sau khi phản ứng. Mô hình dùng chung hiệu ứng và hậu quả
an toàn. Kết quả dùng để quan sát, không tạo lô bán hay thưởng chiến dịch.

Engine hỗ trợ 16 tổ hợp trung hòa của tám axit cacboxylic với bicarbonate
hoặc carbonate, cùng ba phản ứng thủy phân saccarose, lactose và maltose cần
đúng enzyme. Phương trình trung hòa biểu diễn sản phẩm khi phản ứng hoàn toàn.
Hỗn hợp ngoài phạm vi luật sẽ hiện trạng thái chưa có mô hình. pH của kho hữu
cơ chưa được mô phỏng. [Phản ứng axit cacboxylic với carbonat và bicarbonat](https://chem.libretexts.org/Courses/Taft_College/Introduction_to_Organic_and_Biochemistry/05%3A_Carboxylic_Acids_and_their_Derivatives/5.06%3A_Acidity_of_Carboxylic_Acids)
[OpenStax, carbohydrate](https://openstax.org/books/biology-2e/pages/3-2-carbohydrates)

### Phản ứng chiến dịch

Thứ tự phân giải vẫn ưu tiên curated, redox và dynamic. Các quy tắc mở rộng
chỉ thử sau những tầng hiện có. Mẫu từ ma trận giữ ion, họ hợp chất, độ tan,
pha, cờ nguy hiểm và mức độ tin cậy từ dữ liệu chính thức. Bước tái nạp dựa
trên lô, ghi phương trình của các bước cha và giữ bậc tổng hợp trong save.

Các tuyến mở rộng gồm nhiệt phân hiđroxit và cacbonat đại diện, phản ứng axit
với chất rắn và tạo phức tan từ hiđroxit lưỡng tính đã thu. Công thức cacbonat
đồng là đại diện hình thức trong dữ liệu trò chơi. Nhiệt độ và thời gian trong
giao diện là điều kiện mô phỏng cho khâu kiểm chứng. [Nghiên cứu nhiệt phân
hiđroxit đồng](https://pubs.acs.org/jpccck/article/122/24/12869/1470491/Kinetics-and-Mechanisms-of-the-Thermal)
[Nghiên cứu cacbonat đồng bazơ](https://www.sciencedirect.com/science/article/pii/0040603184850030)
[Đại học Ghent, cân bằng ion](https://chemint.ugent.be/basics/ionic_equilibriums/Ionic_Equilibriums.pdf)

## Sự cố và phục hồi

Chỉ số sự cố là trạng thái học thuật của thiết bị trong trò chơi. Ba nhóm gồm
mất ổn định lớp nguy cơ, quá tải nhiệt, và cảnh báo khí dễ cháy trùng yêu cầu
gia nhiệt. Những mục loại trừ thành phần của ma trận là dữ liệu mô tả độ bền
công thức. Bộ cảnh báo dùng nhóm rủi ro và đánh giá vận hành của trạm.

Hai giai đoạn cảnh báo kéo dài tổng cộng 2,1 giây ở cấu hình ban đầu. Khi
cảnh báo bắt đầu, game ghi nhận mức nâng cấp đèn báo và bếp gia nhiệt để
đồng hồ giữ đúng thời gian ngay cả khi người chơi mua thêm thiết bị trong
lúc tạm dừng. Người chơi có thể dừng
gia nhiệt trong trạng thái cảnh báo hoặc khôi phục thông gió khi phù hợp.
Cảnh báo và thất bại được ghi theo trạm. Bình nguyên vẹn được thay bằng mảnh
vỡ, cặn và bụi. Reduced Motion dùng ánh sáng dịu, vị trí mảnh vỡ tĩnh và giữ
camera ổn định. Tạm dừng giữ nguyên thời gian hiệu ứng và âm thanh sự cố.

Sự cố làm mất mẫu đang ở bình hỏng, giảm sức khỏe và trừ phí từ cùng ví tín
dụng. Tủ hút có kính chắn cường lực và quạt bật giảm thiệt hại. Nếu sức khỏe
cạn, nhân vật được sơ tán và quay lại với 35 sức khỏe. Dùng bình dự phòng để
thay ngay, hoặc chờ 8 giây trong trò chơi rồi dọn và thay miễn phí tại bồn rửa
hay trang An toàn.

## Kiểm chứng

`DesktopLabBuild.ValidateOnly` chạy chiến dịch 19 bước và kiểm tra luật,
tồn kho, giao dịch, phục hồi, lưu và đọc lại. `BuildSmokePlayer` tạo Windows
player thử nghiệm dưới `output/operations/smoke-player`. Chạy player với
`-smokeTest -reportPath output/operations/desktop-smoke-report.json`.
`LabVisualReview.Capture` kiểm tra bàn giấy tờ, mua, bán, phiếu đã in, nộp hợp
đồng, bảng phương trình, chuỗi điều chế, sự cố, Pause, Reduced Motion và phục
hồi trạm. Báo cáo Play Mode ghi số xác nhận, đo GC và các lớp trong suốt.
[Báo cáo dữ liệu](../../BuildReports/desktop-validation-report.json)
[Báo cáo Windows smoke](../../BuildReports/desktop-smoke-report.json)
[Báo cáo Play Mode](../../BuildReports/lab-operations-review.json)

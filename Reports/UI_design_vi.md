# Chemistry Lab 3D · Thiết kế giao diện và không gian

[So sánh cửa hàng](UI_review.html#20) · [Bảng màu và chữ](../DESIGN.md) · [Quy cách dự án](../ROADMAP_AND_SPEC.md)

Chọn [Sảnh](UI_review.html#07), [Đồ họa](UI_review.html#06), [Sự nghiệp](UI_review.html#11), [Hóa chất](UI_review.html#10), [Thiết bị](UI_review.html#20), [Bảo hộ](UI_review.html#48), [Gợi ý phím](UI_review.html#18), [Toàn cảnh](UI_review.html#01) hoặc [Khí và lửa](UI_review.html#03). Kéo đường chia để so hai ảnh, bấm **Mới** để xem toàn màn hình mới. Ảnh so sánh dùng cùng độ phân giải 1920 × 1080. Vị trí máy quay thay đổi khi mở rộng phòng.

## Mở đầu và sảnh ngày 28/12/2026

[Mở đầu](UI_review.html#43) và [sảnh](UI_review.html#07) dùng cột than chì có đường cắt chéo màu ngà sát trái. Phần bên phải hiển thị cảnh 3D với màu gốc. Trước đây lớp kem phủ qua nhiều chai và mặt bàn. Dòng CHEMISTRY dùng giãn ký tự của font thay cho dấu cách và đã tắt tự xuống dòng. Nút bắt đầu dùng nền kem. Hai thao tác Cài đặt và Thoát nằm dưới đường phân cách.

[Cài đặt](UI_review.html#06), [bài học](UI_review.html#44) và [cửa hàng](UI_review.html#20) chia thành các vùng giấy riêng trên nền phòng được làm dịu. Phơi sáng lúc chơi được giữ nguyên. Đối chiếu theo tài liệu Apple trong awesome-design-md và các nguyên tắc cỡ chữ, tương phản, tiêu điểm trong game-ui-design.

## Trắng kem và phân cấp thông tin

Với [lưới thiết bị trước đây](VisualReview/BeforeCream/20_Equipment_Shop.png), dòng hướng dẫn trên mỗi thẻ chiếm chỗ của ảnh và giá. [Lưới mới](UI_review.html#20) đặt hình trên nền cát nhạt. Tên và giá dùng chữ than. Kính lúp chỉ xuất hiện khi trỏ hoặc chọn bằng phím. Viền tím mận giữ vị trí bàn phím khi con trỏ nằm ở món khác.

Bảng màu lấy cảm hứng từ hai hồ sơ Oura và Anthropic trong awesome-design-md. Nền kem cho phép giữ sắc xanh trên chính dụng cụ. Nút đang chọn có nền than, nút phụ có nền sáng. Cảnh báo có cả chữ và màu đỏ. Công thức, màu phản ứng và thang pH giữ nguyên.

Trang đối chiếu mặc định mở ảnh mới. Tám cảnh có ảnh trước khi tách nền và bảy cảnh có ảnh trước khi đổi sang trắng kem. Toàn cảnh dùng ảnh trước khi mở rộng phòng. Cảnh phản ứng dùng ảnh trước khi đổi vật liệu hiệu ứng.

## Vấn đề nhìn thấy trong ảnh cũ

Trên [màn hình Sự nghiệp](VisualReview/BeforeUI/11_Career.png), nút điều hướng, loại nhiệm vụ, trang bị và hành động có cùng độ nổi bật. Để nhận việc đầu tiên người chơi phải đọc qua các nút không liên quan. Trong [cảnh bếp](VisualReview/BeforeUI/18_Magnetic_Hotplate.png), mắt phải đi từ tâm ngắm xuống mép dưới rồi quay lên đúng nút trên bếp. [Sảnh cũ](VisualReview/BeforeUI/07_Lobby.png) còn hiển thị hướng dẫn cầm chai trước khi người chơi chọn chế độ.

Trong [danh sách thiết bị cũ](VisualReview/BeforeGrid/20_Equipment_Shop.png), chỉ một thiết bị có ảnh lớn. Người chơi phải bấm từng dòng để so sánh. [Lưới mới](UI_review.html#20) đặt tên phía trên hình, giá và trạng thái ở dưới. Người chơi có thể bấm vào bất kỳ vị trí nào trên thẻ. Số dư luôn nằm ở góc trên bên phải khi cuộn. Cả ba nhóm dùng cùng nền cát nhạt cho ảnh. Biểu tượng và tên ở cột trái giúp phân biệt từng nhóm.

Trong [Sự nghiệp](UI_review.html#11), chọn tên nhiệm vụ để xem yêu cầu và hành động. Chọn lại để thu gọn. Khi chuyển nhiệm vụ, phần chi tiết trước đó tự đóng. Phím Tab bỏ qua các nút đang ẩn. Trong [bài thực hành](UI_review.html#53), mục tiêu nằm ở trên, phím cần bấm hiện cạnh dụng cụ.

## Nguồn và quyết định

| Nhu cầu | Đối chiếu | Áp dụng trong game |
| --- | --- | --- |
| Mở đầu và sảnh | [Start screen](https://interfaceingame.com/screenshots/?elements=start-screen) và [Lobby](https://interfaceingame.com/screenshots/?elements=lobby) | Khởi động với ba lựa chọn. Sảnh mở ra chế độ chơi, hướng dẫn, cửa hàng và tiến trình. Giữ góc nhìn thật của phòng phía sau. |
| Cài đặt | [Settings](https://interfaceingame.com/screenshots/page/7/?elements=settings) và [Carbon Tabs](https://www.carbondesignsystem.com/building-blocks/core/components/tabs/guidelines) | Chỉ giữ các trang cùng nhóm ở cột trái. Nền than đánh dấu lựa chọn. Thanh chỉnh có số phần trăm. |
| Bảng phím và hợp đồng | [Carbon Data Table](https://carbondesignsystem.com/components/data-table/usage/) | Căn tác vụ và phím thành hai cột. Tách tên, điểm và điều kiện của mỗi hợp đồng. |
| Cửa hàng | [Store](https://interfaceingame.com/screenshots/?elements=store) | Xem ảnh và giá của từng món trên lưới. Nhấn vào thẻ để xem chi tiết trước khi mua. Tách hóa chất, thiết bị và bảo hộ. |
| Hướng dẫn | [Tutorial](https://interfaceingame.com/screenshots/?elements=tutorial) | 20 bài theo bốn nhóm. Nhãn cạnh tâm ngắm hiển thị phím hiện hành. Bài thực hành ghi nhận từng bước qua thao tác thật trong phòng. |
| Biểu tượng | [Lucide](https://lucide.dev/icons/) · [Giấy phép](https://lucide.dev/license) | Nét đồng nhất với hình dụng cụ. Mỗi biểu tượng điều hướng kèm nhãn đã dịch. Phím tương tác lấy từ cấu hình hiện hành. |

Các đường dẫn Game UI Database của người chơi gồm [HUD](https://www.gameuidatabase.com/index.php?&set=1&scrn=906), [cửa hàng](https://www.gameuidatabase.com/index.php?set=1&tag=22&text=shop&autoload=48665), [chi tiết](https://www.gameuidatabase.com/index.php?set=1&scrn=904&tag=22,40,68&autoload=65237), [hướng dẫn](https://www.gameuidatabase.com/index.php?set=1&scrn=903&tag=22,40,68&autoload=22724) và [mở đầu](https://www.gameuidatabase.com/index.php?set=1&scrn=2&tag=22,40,68&autoload=8202). Trang chặn công cụ web nên phần đối chiếu này dựa trên ảnh người chơi gửi. Chỉ dùng bố cục tham khảo, không đưa ảnh của game khác vào bản phát hành.

### Những màn hình cụ thể đáng xem

| Nguồn | Khi đối chiếu, nên chú ý |
| --- | --- |
| [Alan Wake II · Graphics](https://interfaceingame.com/screenshots/alan-wake-ii-graphics/) | Phân cấp giữa nhóm cài đặt, tên tùy chọn và giá trị. Trong lab, phần trăm bên cạnh mỗi cấu hình cho biết độ phân giải mặc định. |
| [Sifu · Keyboard Map](https://interfaceingame.com/screenshots/sifu-keyboard-map/) | Tìm thao tác khi chưa nhớ phím. Lab lặp lại đúng phím người chơi đã gán ở bài học và cạnh dụng cụ. |
| [Valorant · Buy](https://interfaceingame.com/screenshots/valorant-buy/) | Kiểm tra giá và trạng thái sở hữu khi so sánh nhiều món cùng lúc. |
| [Breath of the Wild · Buy items](https://interfaceingame.com/screenshots/the-legend-of-zelda-breath-of-the-wild-buy-items/) | Phân biệt việc di chuyển lựa chọn, đọc chi tiết vật phẩm và xác nhận mua. |
| [Interface In Game · Main menu](https://interfaceingame.com/screenshots/?elements=main-menu) | Đặt hành động bắt đầu và tiếp tục ở vùng dễ thấy. Trong lab, tên game và danh sách nằm bên trái để dành vùng bên phải cho cảnh 3D. |
| [Game Accessibility Guidelines · Interactive tutorials](https://gameaccessibilityguidelines.com/include-interactive-tutorials/) | Dạy một thao tác ngay khi người chơi dùng đến nó. Trong bài H₂O, rót vào bình và xem thành phần chính bình đó mới được ghi nhận. |
| [Kenney · Input Prompts](https://kenney.nl/assets/input-prompts) | Bộ phím và ký hiệu điều khiển CC0 đáng xem nếu hỗ trợ tay cầm. Hiện tại game vẽ nhãn phím trong Slate để cập nhật ngay theo phím gán lại. Gói Kenney chưa được nhập. |

## Mở hướng dẫn ngay khi cần

| Vị trí | Thao tác | Kết quả |
| --- | --- | --- |
| Trong phòng | Nhắm vào máy đo màu, nhấn H | Mở bài 18. H hoặc Esc trở lại mẫu đang xem. Nếu đổi phím, dùng phím hiện trên HUD. |
| Đang thực hành H₂O | Nhấn H khi cần gợi ý | Ưu tiên bước đang làm, kể cả khi nhìn nhầm dụng cụ. |
| Cửa hàng | Chọn thẻ thiết bị rồi chọn Hướng dẫn | Đọc bài liên quan rồi nhấn Esc để trở về ảnh. Việc xem không trừ tín dụng. |
| Trong bài học | Dùng ← hoặc →, hoặc chọn bài ở cột trái | Vạch màu tím mận cho biết vị trí trong bốn nhóm. Hai đầu danh sách dừng ở bài 1 và 20. |

Năm bài cuối minh họa [giá ống](VisualReview/74_Lesson_16.png), [đầu dò pH](VisualReview/75_Lesson_17.png), [máy đo màu](VisualReview/76_Lesson_18.png), [nhiệt kế và đũa khuấy](VisualReview/77_Lesson_19.png), [đèn Bunsen](VisualReview/78_Lesson_20.png). Các bài này là trang tra cứu. Bài H₂O là bài tương tác có kiểm tra thao tác.

## Tài sản

- [Script Blender](../ArtPipeline/render_catalog.py) dựng ảnh PNG nền trong suốt 512 × 512 từ model có sẵn cho sáu thiết bị, chai và hũ. Nhãn lấy từ thư mục Exports/Labels. Có thêm mô hình ngăn kéo, burette và phễu cho phần hướng dẫn. Kính hiển vi, màn hình máy tính và năm món bảo hộ dùng hình minh họa 3D riêng. Ảnh xem trước là ảnh tĩnh.
- [Script icon](../ArtPipeline/render_ui_icons.cjs) dùng lucide-static 1.96.0 và @resvg/resvg-js 2.6.2 để kết xuất PNG 96 × 96 trước khi nhập Unreal. [Giấy phép ISC và MIT](../UnrealProject/Content/Data/Lucide-LICENSE.txt) được đóng gói cùng dữ liệu ngôn ngữ.
- Cả hai bộ ảnh vào /Game/Art/Catalog. Bản chạy độc lập không cần Node, Blender hoặc mạng.

## Cách tổ chức từng màn hình

- **Mở đầu** có Bắt đầu, Cài đặt và Thoát. Người mới thấy Hướng dẫn được tô sáng trong sảnh. Khi đã có tiến trình, Tiếp tục lên đầu.
- **Phòng thí nghiệm** dùng điểm ngắm làm vị trí phím chính. Chỉ báo pH và thành phần ở góc trái. Khi ngắm bình, hành động chính là xem thành phần. Rửa bình xóa mẫu nên được đặt ở hàng phụ. Nút giữ chuột phải để nhìn gần có trong bài học đầu tiên.
- **Cài đặt** có ba trang. Đồ họa hiển thị thiết bị, API, FPS tức thời, bốn mức hình ảnh, tỷ lệ dựng và Giảm chuyển động. Âm thanh và ngôn ngữ cùng một trang. Gán phím dùng bảng hai cột.
- **Sự nghiệp** tách màn hình chọn nhánh, bảng hợp đồng và trang mua đồ. Nút có túi mua hàng mở đúng thiết bị còn thiếu. Nhiệm vụ đang làm được ghim ở đầu trang và ẩn khỏi danh sách bên dưới. Trong Giám định, câu trả lời và nút chấm điểm ở cùng một hàng.
- **Cửa hàng** có 6 mặt hàng hóa chất, 7 thiết bị và 5 món bảo hộ. Mỗi nhóm có lưới ba cột. Cột trái ghi tổng số món. Dùng **PgUp / PgDn** để đổi nhóm hoặc bấm vào tên nhóm. Dùng mũi tên và **Enter** để mở thẻ. Phím **End** đưa người chơi đến [món cuối](UI_review.html#79). Ở màn hình cận cảnh, **←** và **→** chuyển món trong cùng nhóm. Chọn ảnh hoặc nhấn **Esc** để trở về thẻ đang xem. Hành động mua có nút riêng. Trong chế độ tự do, người chơi xem được giá và tình trạng sở hữu, rồi chuyển sang Sự nghiệp nếu muốn mua.
- **Bảng nhiệm vụ** hiện tên và kỷ lục. Chọn tên để mở điều kiện và hành động, chọn lại để thu gọn. Ngưỡng độ tinh khiết lấy từ ChemSimCore và giữ phần thập phân. Bài thu nước phân biệt thể tích H₂O đã thu với lượng NaCl còn lại.
- **Màn hình nhỏ** dùng hệ số giao diện 0,875 ở 720p và 0,925 ở 800p. Thay đổi tỉ lệ dựng cảnh 3D trong Cài đặt giữ nguyên kích thước chữ. So sánh [màn hình 720p](VisualReview/dx11_1280x720_vi/11_Career.png) và [màn hình 1080p](VisualReview/11_Career.png).

## Phòng và tương tác

Sàn tăng từ 168 lên 204 m². Đảo chính tăng từ 2,4 lên 4,464 m² và bàn bếp từ 1,152 lên 2,7 m². Mỗi bình và dụng cụ có bóng tiếp xúc. Khi đặt đồ, game dò tâm và bốn phía đáy, kiểm tra mặt phẳng và khoảng trống. Nắp đã tháo xoay lên rồi ẩn. Trong chế độ Giảm chuyển động, việc ẩn và hiện diễn ra ngay.

## Cửa hàng trong bản đóng gói

Xem [Thiết bị](VisualReview/Shipping/DX12/20_Equipment_Shop.png), [Hóa chất](VisualReview/Shipping/DX12/10_Shop.png) và [Đồ bảo hộ](VisualReview/Shipping/DX12/48_Protection.png). Ba ảnh này lấy từ cửa sổ game Win64. Khi xem [cối và chày](VisualReview/Shipping/DX12/80_Mortar.png), số dư vẫn là 200. Sau khi bấm [Mua](VisualReview/Shipping/DX12/81_Transaction.png), số dư còn 165 và nút đổi thành Đã mua. Nhấn Esc để xem [vị trí sau khi quay lại](VisualReview/Shipping/DX12/79_Equipment_Last.png).

## Kiểm tra bằng tay

1. Mở game, bấm Bắt đầu, vào Hướng dẫn. Từ chế độ tự do chọn Thực hành với H₂O. Giữ chuột phải để zoom. Đổi phím cầm ở Cài đặt rồi đối chiếu với phím hiện sát tâm ngắm.
2. Cầm chai, thử rót khi chưa mở nắp. Kiểm tra bài chưa ghi nhận rót. Mở nắp và rót vào bình trống trên bàn. Xem thành phần và đặt chai xuống. Để dừng sớm, mở Hướng dẫn và chọn Dừng thực hành.
3. Xem trước một thiết bị từ chế độ tự do. Đổi sang một nhánh Sự nghiệp, mở Đồ bảo hộ, mua và mặc từng món. Quay lại nhận việc. Không dùng hồ sơ chính khi thử tình huống mất tiến trình.
4. Thử đặt dụng cụ ở mép bàn. Nếu chân đế không có chỗ tựa, dụng cụ phải trở về vị trí cầm ban đầu. Mở ngăn kéo gần các góc đảo và đi vòng sang bàn bếp.

Đây là hướng dẫn cho trò chơi mô phỏng giáo dục.

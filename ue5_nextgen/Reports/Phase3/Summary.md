# Chemistry Lab 3D · Phase 3

5/5 góc đạt ≥ 60 FPS · trung bình 69.73 → 99.04 FPS

RTX 3050 Laptop 6 GB · Development -game · High DX12 · 1920 × 1080 · 85%. Mỗi góc bỏ 120 khung đầu rồi đo 300 khoảng thời gian giữa hai Tick, tắt tiếng. P95 là thời gian khung hình, càng thấp càng tốt. Trung bình cộng của năm góc. Hai lần đo diễn ra khác thời điểm nên chênh lệch còn phụ thuộc tải nền, xung và nhiệt độ GPU.

| Góc máy | FPS 2 | FPS 3 | Δ FPS | P95 2 (ms) | P95 3 (ms) |
| --- | --- | --- | --- | --- | --- |
| 01_Lab_Overview | 79.74 | 106.18 | +26.44 | 16.45 | 11.17 |
| 02_Bench_Glassware_Labels | 62.65 | 97.71 | +35.06 | 19.38 | 12.20 |
| 03_Reaction_Color_Plume_Flame | 62.32 | 100.16 | +37.84 | 18.72 | 11.82 |
| 04_FPS_Hands_View | 78.11 | 95.76 | +17.65 | 16.53 | 12.16 |
| 05_HUD_And_Menu | 65.81 | 95.40 | +29.59 | 19.22 | 12.22 |

GPU bận 9% ngay trước lượt đo trong bảng. Với tải nền đo trước khi mở Unreal trung bình 39.2%, bản cuối đạt 57.58 FPS, 2/5 góc đạt mốc 60. Hai lượt trước khi hoàn thiện bóng và độ rộng nhãn được lưu riêng. Năm mẫu ngay trước khi chạy cho thấy tải GPU trung bình 44.2% ở lượt bận và 7.2% ở lượt trong bảng. Cả hai lượt trên bản cuối dùng cùng tệp thực thi, cấu hình và số khung hình. Các số đo khác thời điểm không đủ để kết luận nguyên nhân.

## Nội dung

- Cửa hàng có 6 hóa chất, 7 thiết bị và 5 món bảo hộ. Tìm theo tên, mã hoặc công thức. Giá và tồn kho được lưu trước khi hiện biên nhận.
- 12 hợp đồng dùng kết quả từ ChemSimCore. Có thể thu gọn bảng theo dõi trong chi tiết hợp đồng đang làm. Mẫu giám định tiếp tục được ẩn khi lọc sang bình khác.
- Sổ tay lưu lần đo gần nhất và bộ đếm theo phương trình gốc. Hồ sơ cũ chỉ hiện số đo sau khi quan sát lại. 38 thành tựu dùng ID cũ.
- 20 bài chia 4 nhóm. H mở hướng dẫn theo phím mặc định. Khi làm lại, bỏ qua hoặc hoàn thành bài, game phục hồi mẫu từ bản sao ChemSimCore. Thông báo thành tựu hiện 3,6 giây, tối đa hai mục cùng lúc.
- Mô phỏng phục vụ học tập. Không dùng làm hướng dẫn thao tác hoặc an toàn phòng thí nghiệm thực tế.

## Kiểm thử đã đạt

- [ChemSimCore · Release](PracticeCore.log) · 52/52 · 1800 kiểm tra · ABI C99
- [Blender 5.2](Assets.log) · Khung xương, bàn tay và hoạt ảnh
- [Ảnh & WAV](AgXMedia.log) · 28 ảnh · 29 biểu tượng · 19 âm thanh
- [Mức âm thanh](AudioCheck.json) · 7 hiệu ứng UI và còi cảnh báo · PCM 44,1 kHz
- [Mã nguồn](SourceCheck.json) · 46 tệp · kiểm tra trực tiếp do thư mục chưa được Git theo dõi
- [Scaffold & git](AudioStatic.log) · Kiểm tra tĩnh, 224 trường hợp âm thanh và giới hạn nhấn liên tục
- [UE 5.9 Editor](M7practice.log) · Win64 Development
- [Nhập bản đồ](AgXMap.json) · UE5_PLAYABLE_LAB_PASS
- [Smoke & gameplay](AgXGameplay.log) · Bản đồ, tương tác và thiết bị
- [Thực hành](AgXRegression.log) · 20/20 bài · khôi phục mẫu và hồ sơ
- [Settings](SettingsRestart.json) · Ghi và mở lại
- [Hồi quy Phase 3](Phase3Regression.json) · 9 nhóm · hồ sơ v1/v2 → v3
- [Bản địa hóa](Phase3Regression.json) · 337 × 12 · 0 thiếu
- [Bộ chữ](FontCoverage.json) · 172 khóa gọi trực tiếp · đủ ký tự cho 12 ngôn ngữ
- [Ảnh Blender](CatalogCheck.json) · 28 ảnh · nền #101824 · vật thể chiếm 70.9–78.32% khung

## Quan sát 80 ảnh GPU

- 01, 02, 04, 43 · Vân tay áo nhỏ hơn, vách tủ hút giữ chuyển sắc, mép bóng trên bàn liền hơn. Phóng to vẫn thấy nhiễu nhẹ ở đường nắng. Bóng DX11 bớt xanh so với Phase 2, kính rỗng mảnh và lạnh hơn High.
- Ảnh 01 · Trong cùng vùng vách tủ hút, tỉ lệ điểm ảnh có độ sáng từ 250/255 giảm từ 51.06% xuống 26.06% trên DX12 và từ 34.25% xuống 13.45% trên DX11. Đây là so sánh ảnh, không phải phép đo quang học.
- 81–84 · Lưới có ba cột ở High, hai ở 720p. Ảnh sản phẩm giữ trọn nắp và đáy. CaCl2 trả về một thẻ CaCl₂, hai gói thành 10 g. Sau khi mua cân, số dư 20 và nút mua bộ sinh hàn bị khóa.
- 85–88, 96 · Dòng đang chọn nằm trong vùng cuộn ở 720p. Hai nút xác nhận hủy nằm ngay dưới tên hợp đồng. Bảng kết quả tách mục tiêu, sai số và kết quả. Tracker ở trên phải, tâm ngắm nằm trên bình.
- Ảnh 85–87 · Hợp đồng PbI₂ lần đầu có mức cơ bản 100. Lần nộp đạt 25 điểm an toàn và được cộng 25 vì độ tinh khiết 98,22% vượt mốc 95%. Tổng thưởng hợp đồng là 150. Sổ tay ghi nhận phản ứng mới và cộng riêng 10 tín dụng.
- 89–92 · Màu dung dịch và kết tủa, pH, nhiệt độ và lượt quan sát xuất hiện cạnh phương trình. Lọc PbI2 kèm yêu thích vẫn giữ chỉ số dưới. Lưới thành tựu chuyển từ ba cột xuống hai. Hai thông báo nằm ngoài tâm ngắm.
- 93–95 · Cân và chai nước dùng ảnh dựng Blender. Phím tương tác đổi từ E sang F, phím tủ hút đổi về E. Bước 2/5 hiển thị yêu cầu mở nắp, Q nằm trong thanh ngữ cảnh.
- Trên bốn cấu hình đã xem, không thấy nền be, ô vuông thay chữ, chữ hoặc biểu tượng bị cắt ngoài vùng cuộn. Nhãn Schutzausrüstung hiển thị đủ chữ bên cạnh số đếm ở kích thước gốc. Các dòng sát biên danh sách tiếp tục khi cuộn.

## Cấu trúc

Character giữ vòng đời nhân vật. Automation chỉ biên dịch với WITH_EDITOR. Input, Camera và Interaction dùng chung ALabChemistCharacter. Dấu — chỉ tệp mới trong phạm vi Before.json.

| Tệp | Trước (byte) | Sau (byte) |
| --- | --- | --- |
| localization.json | 151738 | 189816 |
| LabCareerView.cpp | 23487 | 29359 |
| LabChemistAutomation.cpp | — | 92490 |
| LabChemistCamera.cpp | — | 3743 |
| LabChemistCharacter.cpp | 100640 | 5843 |
| LabChemistInput.cpp | — | 10424 |
| LabChemistInteraction.cpp | — | 15087 |
| LabDirectToolActor.cpp | 15795 | 15934 |
| LabHudOverlay.cpp | 32958 | 35116 |
| LabJournalView.cpp | 3794 | 11897 |
| LabLocalizationSubsystem.cpp | 5871 | 6607 |
| LabMenuOverlay.cpp | 12440 | 13738 |
| LabNotificationOverlay.cpp | — | 3072 |
| LabProfile.cpp | 4843 | 5816 |
| LabProgress.cpp | 22276 | 31854 |
| LabScalabilitySubsystem.cpp | 3914 | 4152 |
| LabShopView.cpp | 17883 | 20081 |
| LabSimSubsystem.cpp | 15161 | 16019 |
| LabStationActor.cpp | 20883 | 20743 |
| LabTitleScreen.cpp | 8552 | 8564 |
| LabTutorialView.cpp | 11782 | 12340 |
| LabUiComponents.cpp | — | 4254 |
| LabUiStyles.cpp | 11659 | 14190 |

## Giới hạn

- CuSO₄ không nằm trong 18 món bán. Tìm CuSO4 kiểm tra chuẩn hóa và danh sách rỗng. CaCl2 kiểm tra mua hàng.
- Giữ cơ chế mua chịu đồ bảo hộ bắt buộc. Cửa hàng yêu cầu xác nhận khoản nợ và giữ số dư ở mức không âm.
- Bài thực hành dùng hình dựng Blender. Các bài về nước dùng chung chuỗi cầm, mở, rót, xem và đặt.
- Kiểm thử thực hành gọi thao tác trên dụng cụ và trạm trong bản đồ, đặt vận tốc cho bài di chuyển và kiểm tra cờ hoàn thành sau khi khởi động lại. Chưa chơi thủ công trọn 20 bài.
- Đã nghe riêng từng WAV. Kiểm thử hàm phát âm thanh C++ dùng đồng hồ và thiết bị phát giả lập. Chưa nghe cân bằng âm lượng trong game.
- Chưa chạy 36 tổ hợp ngôn ngữ và tỉ lệ. Chưa đóng gói Shipping.

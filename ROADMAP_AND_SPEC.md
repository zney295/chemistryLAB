# Chemistry Lab 3D — Master Plan, Technical Spec & Verification Targets

> **Định hướng chính thức (2026-12-27):** Dự án phát triển trên **Unreal Engine 5.9** (Windows PC ưu tiên trước, hỗ trợ cả **Ultra DX12 Lumen** lẫn **Potato DX11** cho máy cấu hình yếu) với lõi mô phỏng tách biệt hoàn toàn bằng **C++20 + C99 ABI (`ChemSimCore`)** để sẵn sàng mở rộng lên **Mobile (Android/iOS)** ở giai đoạn sau mà không viết lại logic hóa học.
>
> Sản phẩm là game mô phỏng giáo dục & giải trí khoa học, **không** phải tài liệu hướng dẫn vận hành hay an toàn phòng thí nghiệm ngoài đời thực.

---

## 1. Tầm Nhìn & Lộ Trình Phát Triển (Gần → Xa)

### Kiểm chứng bản `62f79e6` · 02/01/2027

- **ChemSimCore** đạt 92/92 bài thử C++ và 15.820/15.820 phép kiểm trên MSVC 14.38 Release `/MD`. Chương trình C99 thoát mã 0.
- **Nội dung** có đủ 12 ngôn ngữ. [Full](Reports/Waves/Shipping/FullVerify.json) có 102 chất, 30 hợp đồng và 551 khóa mỗi ngôn ngữ. [Demo](Reports/Waves/Shipping/DemoVerify.json) có 47 chất, 12 hợp đồng và 514 khóa mỗi ngôn ngữ.
- **Âm thanh** gồm [23 tệp WAV 44,1 kHz](ArtPipeline/Exports/Audio/). Ba bản nhạc nền stereo `BGM_Lobby`, `BGM_LabCalm` và `BGM_LabTension` chuyển theo trạng thái trò chơi. 20 tệp còn lại gồm 12 hiệu ứng, 7 âm thanh giao diện và 1 âm thanh môi trường.
- **Phát hành Win64 Shipping.** [Demo 615,27 MiB và Full 619,64 MiB](Reports/Waves/Shipping/Delivery.json) đều có đủ [23 tài sản âm thanh](Reports/Waves/Shipping/AudioAssets.json). Cả [4 lượt chạy](Reports/shipping_smoke.json) trên Potato DX11 và Ultra DX12 đều phản hồi và thoát mã 0. Đã đối chiếu [SHA-256 của 60 tệp](Reports/SHA256.txt) từ thư mục `Builds/`.
- **Bố cục.** Hai bản đạt 96/96 tổ hợp ngôn ngữ và độ phân giải. Mỗi bản có một cảnh báo ở Phòng Đặc Biệt tiếng Việt, 1920×1200. [Đo trực tiếp trên ảnh](Reports/Waves/Shipping/LayoutReview.json) xác nhận đoạn văn hiển thị đủ trên hai dòng. Xem [phạm vi kiểm tra và giới hạn](Reports/global_release_checklist.md).

#### Hiệu năng Development · High DX12

[Lượt đo trên RTX 3050 Laptop 6 GB](Reports/benchmark_high.json) đạt **5/5 góc ≥ 60 FPS và P95 ≤ 16,67 ms** ở 1920×1080, tỉ lệ dựng hình 85%. GPU ở mức 0% trước khi mở và sau khi thoát. Mỗi góc chạy 120 khung hình khởi động rồi đo 300 khung hình, tắt âm thanh và VSync. Góc 03 dùng hiệu ứng dàn sẵn.

| Góc đo | FPS trung bình | P95 (ms) |
|---|---:|---:|
| 01 · Toàn cảnh | 107,83 | 10,45 |
| 02 · Dụng cụ thủy tinh trên bàn | 101,52 | 11,37 |
| 03 · Màu dung dịch, luồng khí và ngọn lửa | 110,14 | 10,45 |
| 04 · Tay cầm chai | 92,90 | 12,08 |
| 05 · Giao diện trong phòng lab | 94,85 | 11,97 |

#### Hiệu năng Win64 Shipping

Cả bốn lượt đo đều bắt đầu khi GPU ở mức 0% và đạt hai ngưỡng trên ở cả năm góc. Bảng ghi khoảng giá trị từ thấp nhất đến cao nhất. Potato chạy trên cùng RTX 3050 Laptop 6 GB. Chưa đo trên iGPU.

| Bản | Đồ họa | FPS theo góc | P95 theo góc (ms) |
|---|---|---:|---:|
| [Demo](Reports/Waves/Shipping/Phase5C_Demo_benchmark_dx12_1920x1080_vi_Final.json) | High DX12 · 1920×1080 · 85% | 100,25–122,00 | 9,26–11,42 |
| [Full](Reports/Waves/Shipping/Phase5C_Full_benchmark_dx12_1920x1080_vi_Final.json) | High DX12 · 1920×1080 · 85% | 100,29–121,36 | 9,44–11,10 |
| [Demo](Reports/Waves/Shipping/Phase5C_Demo_benchmark_dx11_1280x720_vi_Final.json) | Potato DX11 · 1280×720 · 60% | 343,65–416,19 | 2,76–3,26 |
| [Full](Reports/Waves/Shipping/Phase5C_Full_benchmark_dx11_1280x720_vi_Final.json) | Potato DX11 · 1280×720 · 60% | 340,53–418,31 | 2,67–3,52 |

### Tủ hóa chất và bàn thực hành · 02/01/2027

- Bàn chính khởi động với dụng cụ và bình rỗng. Tủ giữ 102 chất trong bản Full và 47 chất trong Demo. Phím `C` có thể gán lại. Khay cạnh tủ có tám vị trí cho ba hũ bột, hai chai trong, hai chai hổ phách và một hũ ngâm dầu. Chọn để lấy hoặc đổi, trả từng chai hoặc thu tất cả. Tủ chỉ trừ kho khi cấp mẫu.
- Danh mục Full dùng 83 chất rắn tính bằng gam, gồm 81 hũ bột hoặc tinh thể và hai hũ kim loại kiềm. Còn lại 19 chất lỏng và dung dịch. ChemSimCore hòa tan chất rắn theo lượng nước sẵn có. Buret và pipet có thể chuyển dung dịch đã pha giữa hai bình. Đường chuẩn độ lấy số liệu từ các lần chuyển thành công.
- Khi ngắm bình để thao tác hoặc xem thành phần, góc nhìn chuyển về 62°. Giữ chuột phải để xem ở 50°. Giảm chuyển động bỏ dịch chuyển mắt. Bài Di chuyển kiểm tra khoảng đi, hướng ngắm nhãn H₂O và thời gian giữ chuột phải. Lời nhắc đặt chai dùng cùng phép kiểm tra mặt đỡ với thao tác đặt.
- [Kiểm tra bản đồ](Reports/ue5_smoke_report.json) ghi nhận bàn chính có 0 chai thuốc thử, tủ có 102 nhãn và [dữ liệu phản chiếu vẫn còn sau khi mở lại](Reports/Cabinet/PIE_dx11.json). [Số đo camera](Reports/Cabinet/) bao phủ 1024×576, 1280×720, 1680×720 và 1920×1080. Xem [hướng dẫn chơi](docs/GAMEPLAY_GUIDE.md).

### Wave 1–5 · Bản PC 0.2.1 · 01/01/2027

- **Mô phỏng.** ChemSimCore giữ ABI C99 chỉ bổ sung với 50 hàm và 22 trường trong `ChemVesselVisualSnapshot`. Bản Full có 102 chất và 30 hợp đồng. [Kiểm thử nội dung Wave 1–5](Reports/Waves/Regression.json) · [Cửa hàng và hồ sơ](Reports/Waves/Phase3Regression.json).
- **Chơi và giao diện.** Sảnh mở bốn thẻ có ảnh GPU mới và một nút riêng để thử nghiệm tự do. Sự nghiệp mở ở Chương 1. Thanh ngữ cảnh hiện tên chỉ thị theo ngôn ngữ. Trục UV–Vis từ 380 đến 750 nm gồm dải Cu²⁺ tại 660 nm. Nếu tín hiệu còn tăng ở mép phải, giao diện ghi `λmax ≥ 750 nm` và giá trị đo tại 750 nm. [Lưu và nạp cài đặt](Reports/Waves/SettingsRestart.json).
- **Kính và tay.** UE từng tính lại pháp tuyến LOD1 ở vai và miệng chai. Trình nhập nay giữ pháp tuyến FBX. [Đối chiếu bảy vùng trên bàn](Reports/Waves/GlassReview.json) cho thấy số điểm ảnh có cả ba kênh từ 245 trở lên giảm từ 4.448 xuống 0 khi cầm chai và từ 2.258 xuống 0 khi mở nắp trên DX12. Cả hai ảnh DX11 cũng đạt 0. Sáu tư thế mỗi API có khoảng cách tại các điểm cầm từ 0,627 đến 0,732 mm. [DX12](Reports/Waves/ContactDX12.json) · [DX11](Reports/Waves/ContactDX11.json).
- **Chi phí mỗi khung hình.** Mỗi bình dùng `chemsim_clone` từ mô phỏng mẫu. Bảng màu hàng trong kho được đọc một lần. Bình rỗng ổn định bỏ qua các lần ghi tham số vật liệu. Bình thuốc thử cập nhật mức dung dịch và ánh sáng khi giá trị thay đổi. Tụ quang chỉ xuất hiện trên mặt đỡ hợp lệ. Đã tắt CommonUI, NiagaraFluids, ray tracing phần cứng và biên dịch skin cache. [Smoke bản đồ](Reports/ue5_smoke_report.json) xác nhận 10 mesh có LOD1, trong đó 7 loại đang dùng. Ba mesh dự phòng có cặp kính và chất lỏng Fab tương ứng trong cảnh.
- **Hiệu năng.** Hai lần đo [High DX12 trong Wave 1–5](Reports/Waves/Performance.json) với tải GPU ban đầu 0% đều đạt 5/5 góc. Đo riêng luồng dựng hình và GPU xác định Windows giảm tốc tiến trình đo ẩn trên CPU lai. Chỉ tiến trình đo được miễn giảm tốc. Giữ nguyên mức ưu tiên, các nhân CPU được phép dùng, cấu hình nguồn và chất lượng đồ họa.

### Các mốc giữa Phase 5 và Wave 1

[Phase 6.2](Reports/Phase6_2_Playability/Summary.md) cập nhật điều khiển, dòng chất lỏng và dụng cụ Fab. [Phase 6.3](Reports/Phase6_3_PourVFX/Summary.md) bổ sung tia rót bốn lớp và chế độ giảm chuyển động. [Phase 7 DX12](Reports/Phase7_RealismKit/dx12.json) và [DX11](Reports/Phase7_RealismKit/dx11.json) ghi lại sự lắng cặn, phễu, đèn cồn, kẹp ống nghiệm, thu khí, nồng độ CuSO₄ và sự phân tán NO₂. Các đợt hoàn thiện tiếp theo kiểm tra [mặt thoáng trong chai](Reports/Polish31/stock-profile.json) và [giao diện Slate](Reports/PolishQA/slate.json). Những báo cáo này phản ánh thời điểm thử từng tính năng.

### Lịch sử Phase 5 · Hai bản Win64 Shipping · 29/12/2026

[Nghiệm thu trên GPU](Reports/Overnight_Phase5/index.html) · [Tóm tắt và giới hạn](Reports/Overnight_Phase5/MorningReview.md) · [Kiểm tra SHA-256](Reports/Overnight_Phase5/Delivery.json)

- **5A** đã có Sảnh, bốn chế độ, điểm danh bảy ngày, đơn đối tác, Phòng Đặc Biệt với vé 30 phút hoặc quyền vĩnh viễn. Hồ sơ v5 đã thử nâng từ v1–4. Full gồm 102 chất, trong đó có 11 vật liệu tự nhiên, 30 hợp đồng, 5 chương, Giám định Vô tận, UV–Vis, chuẩn độ pH và 20 bài huấn luyện.
- **5B** đưa vị trí viên kim loại và trạng thái bình vào ChemSimCore. ABI giữ 44 hàm 4B và thêm `chemsim_vessel_get_surface_state`, `chemsim_vessel_set_shape`. Release /MD đạt 70/70 bài và 13.708 phép kiểm. Đã thử chậu, tấm chắn, hiệu ứng trên mặt nước, hậu quả sự cố theo chế độ, giảm chuyển động và tiếp xúc tay khi mở nắp.
- **5C** tách dữ liệu trước cook. Demo còn 47 chất, 12 hợp đồng, chương 1–2 và Giám định Tập sự. Mỗi ngôn ngữ có 448 khóa Demo, 485 khóa Full. Hai gói dùng khóa AES riêng và nạp danh mục bằng UFS. Không có JSON rời. Demo 634,76 MiB, Full 636,33 MiB. Các liên kết Steam chính thức còn chờ địa chỉ phát hành.
- **Hiệu năng** trên RTX 3050 Laptop 6 GB, trung bình năm góc High DX12 1080p ở 85% đạt 96,46 FPS Development, 103,38 FPS Demo và 103,28 FPS Full. Cả ba lượt đạt 5/5 góc từ 60 FPS. Potato DX11 720p ở 60% đạt 314,11 FPS Demo và 318,99 FPS Full trên cùng GPU. Chưa đo trên iGPU.
- **Giao diện Shipping** đã qua 36/36 tổ hợp DX12 và 12/12 ngôn ngữ Potato 720p cho từng bản. Có 864 ảnh Full và 912 ảnh Demo, gồm màn kết thúc Demo. Đã xem trực tiếp ảnh đại diện và đo 46.056 nhãn Slate, không có cảnh báo kích thước. [Ma trận và ảnh gốc](Reports/Overnight_Phase5/index.html#matrix).

### Lịch sử Phase 4B · Win64 Shipping RC

- ChemSimCore có 91 thuốc thử, 30 hợp đồng trong 5 chương, Endless Forensic Dispatch, UV–Vis và chuẩn độ pH. ABI C99 giữ nguyên 42 hàm và bổ sung `chemsim_create_from_memory` cùng `chemsim_vessel_take_flashes`. Hàm thứ hai cho phép phát lại tia lửa ở lần phản ứng tiếp theo trong cùng bình mà vẫn giữ cờ thành tựu.
- Ba hệ Niagara dùng thông số của lõi. Tay chuyển pose trong 180 ms bằng C++ và mở nắp bằng tay trái. Danh mục Shipping và 407 khóa cho mỗi ngôn ngữ nằm trong `.pak`.
- Nghiệm thu 28/12/2026 trên RTX 3050 Laptop 6 GB. High DX12 1920 × 1080, TAAU 85%, đạt 5/5 góc từ 60 FPS ở cả Development và Shipping. Shipping đạt 100,61–118,69 FPS, góc phản ứng 108,91 FPS. Đã kiểm tra 36 tổ hợp DX12 và 12 ngôn ngữ Potato DX11 720p. RC 862,8 MiB, 32 tệp đã đối chiếu SHA-256, không còn JSON danh mục rời.
- [Đối chiếu ảnh](Reports/Phase4B/index.html) · [Kiểm thử và giới hạn](Reports/Phase4B/Summary.md) · [Hướng dẫn chạy](README.md)

### Đối chiếu lịch sử trước Phase 4B

[Tiến độ tương tác](Reports/progress_vi.html) · [Đánh giá từng đầu việc, sai lệch và cách tính](Reports/roadmap_audit_vi.md) · [Kiểm thử bản chơi](Reports/global_release_checklist.md) · [So sánh mở đầu](Reports/UI_review.html#43)

Ước tính **51% phạm vi PC M1–M5** khi chia đều trọng số, khoảng **76% cho M1–M3**. Chưa chứng nhận Early Access. [Kiểm tra ảnh](Reports/ui_review_checks.json) đã đủ 36 tổ hợp ngôn ngữ và tỉ lệ, thêm 1080p tiếng Việt. Cần duyệt bản dịch và kiểm tra nhập liệu. RTX 3050 Laptop 6 GB đạt [62,36–76,58 FPS trung bình theo góc](Reports/Phase2/index.html) qua hai lượt High DX12 1080p Development 85% ở Phase 2. Cả hai lượt đều đạt 60 FPS trung bình ở 5/5 góc. P95 vẫn có lúc vượt 16,67 ms. [Số đo lịch sử](Reports/Phase2/Historical.json) là 42,73–57,25 FPS. Còn thiếu 33 thuốc thử và 18 hợp đồng so với mức tối thiểu M4. Kết quả này không thay đổi chỉ tiêu gốc.

### 1.1 Đã hoàn thành — Nền tảng & Vertical Slice v0.2 (UE 5.9)
- **`ChemSimCore` (C++20 / C99 ABI):** 47 thuốc thử, 6 hợp đồng Career (`3 forensic` + `3 synthesis`), 15 hàm C ABI, cân bằng điện tích pH, nhiệt lượng kế tỏa/thu nhiệt, quang học Beer–Lambert, 4 chỉ thị pH, 7 màu thử lửa, 29/29 unit test (781/781 assertions) PASS, build Release `/MD` `ChemSimCore.lib`.
- **`ArtPipeline` (Blender 5.2):** Tay 43 xương (`72,384` tris, 0 UV overlap), 4 animation đơn take bất đối xứng, 19+ mesh dụng cụ thủy tinh + `UCX_` collision + 21 socket, mesh kết tủa nón `SM_Flask250_PrecipitateLayer`, 16 nhãn `512×512` PNG có biểu tượng GHS, 10 clip WAV 44.1 kHz loop mượt.
- **`UnrealProject` (UE 5.9 C++20 + Slate):** Bản đồ `L_ChemistryLab` với 49 vật liệu (nối đủ 22 PBR/screen texture + 16 nhãn), 3 bình phản ứng (2 Erlenmeyer + 1 Griffin Beaker), 16 chai/hũ đúng loại, 5 dụng cụ, 4 trạm tương tác, Slate Vector HUD + Menu 4 tab, 12 ngôn ngữ × 61 khóa, Key Rebinding, lưu hồ sơ JSON.
- **Đóng gói & Kiểm chứng:** Win64 Shipping Standalone (`~886 MB`), `Play_Ultra_DX12.cmd` & `Play_Potato_DX11.cmd`, 6 ảnh GPU D3D12 `1920×1080` đã duyệt bằng mắt.

### Lịch sử M1–M3 sau mốc v0.2

Số liệu ở mục 1.1 và bảng dưới ghi lại các giai đoạn trước Phase 4B. Xem phần đầu mục 1 để biết kết quả của bản 0.2.1.

| Phạm vi | Đã triển khai trong mã nguồn | Còn cần kiểm chứng hoặc mở rộng |
|---|---|---|
| M1 | Tiêu đề, sảnh trên cảnh 3D, camera đứng yên khi giảm chuyển động. Cài đặt chia ba trang. 20 bài có hình và phím hiện hành. H mở bài theo ngữ cảnh, ← và → đổi bài. Thực hành H₂O kiểm tra năm thao tác trong chế độ tự do. Gợi ý chính gần tâm ngắm. Cửa hàng ba cột, 18 thẻ có ảnh và giá. Xem gần và giao dịch trên trang riêng. 12 ngôn ngữ × 229 khóa. Âm lượng UI, nạp trước tay và âm thanh, biên dịch PSO khi tải bản đồ | Đo khởi động nguội và giật khung hình, thử bàn phím và chuột trên mọi ngôn ngữ |
| M2 | Cửa hàng có lưới ba cột theo nhóm. Mỗi món có ảnh, giá và trang chi tiết riêng. Tách thao tác mua và đeo bảo hộ. Bảng nhiệm vụ tách mục tiêu, kỷ lục và thao tác. Hồ sơ v2, sổ tay dùng chung, 38 mốc nội bộ gồm gương bạc và bộ bảy màu lửa, thưởng và phạt, trợ cấp, 6 mặt hàng tiêu hao, 7 thiết bị trả phí và 5 món bảo hộ. Phí chưa thanh toán được khấu trừ vào thu nhập. Thông gió theo vị trí bình | Thêm thiết bị và nhóm hóa chất. Tiếp tục hiện khôi phục hồ sơ và chế độ, chưa khôi phục trạng thái vật lý của từng bình |
| Lõi | 26 hàm C99, snapshot 160 byte. Truy xuất phương trình, thành phần, độ tinh khiết, mốc phản ứng và màu lửa. Hai hàm bổ sung kiểm soát dung tích, nhiệt độ và khuấy. Hợp đồng Mưa vàng cho phép thiếu tối đa 0,5% hiệu suất do cân bằng, vẫn yêu cầu độ tinh khiết ≥ 95% | 47 thuốc thử và 12 hợp đồng. Mục tiêu 80/30 thuộc M4 |
| Phòng lab trên núi | Sàn 17 × 12 m, đảo chính 1,44 × 3,10 m, đảo bếp 1,08 × 2,50 m, 126 ngăn kéo, bóng tiếp xúc và kiểm tra điểm tựa khi đặt đồ, cửa trượt ra sân có lan can, tranh hóa học, máy tính, chu kỳ ngày đêm, bảo hộ năm món, mất sự nghiệp khi tử vong, phí duy trì và ước tính mẫu theo g và mol/L | Lưu bố trí đồ đạc giữa các phiên, mở rộng khu vực ngoài sân và thêm thí nghiệm |
| M3, một phần | Van burette đi từ 0° đến 90°, cấp từng giọt 0,05 mL. Cân phân tích 0,001 g có trừ bì và khay chuyển mẫu. Bếp khuấy từ điều nhiệt 30–80 °C và tăng tốc hòa tan glucose trong lõi. Bốn ống nghiệm 20 mL giữ mẫu độc lập. Phễu lọc chuyển pha nước, ống đong 100 mL và đo màu RGB. Nhiệt kế và đũa khuấy thủ công. Cửa hàng mở khóa cân, bếp, pipet bầu, máy đo màu, kính hiển vi, bộ sinh hàn và cối. Thu hồi nước từ NaCl dùng mô hình tách lý tưởng. Nghiền bột chỉ áp dụng với glucose | Đo phổ theo bước sóng, AnimBlueprint, tay trái mở nắp và bộ Niagara riêng |

### 1.2 Tầm nhìn gần — Từ Vertical Slice đến PC Early Access & PC 1.0 (3–6 tháng)

| Giai đoạn | Mục tiêu chính | Đầu ra bắt buộc |
|---|---|---|
| **M1 — Core Game Shell & UX Polish** | Biến bản Vertical Slice thành game hoàn chỉnh có vòng đời chơi rõ ràng | Loading Screen async + PSO pre-warm; Main Menu / Lobby 3D; sửa nốt lỗi nhỏ HUD (`·` thay `?`); onboarding hướng dẫn 3 phút đầu; âm thanh UI + biến thiên SFX. |
| **M2 — Economy, Shop, Achievements & Journal** | Hoàn thiện động lực chơi dài hạn cho chế độ Career | Hệ thống tiền tệ `Lab Credits`; Cửa hàng hóa chất & nâng cấp thiết bị (`Shop`); Sổ tay Phản ứng (`Lab Journal`); 25+ thành tựu nội bộ; chế độ phạt/an toàn sức khỏe & sơ tán. |
| **M3 — Lab Equipment & Realism Expansion** | Mở rộng dụng cụ, máy hỗ trợ và độ chân thực hình ảnh/VFX | Thêm Cân phân tích, Bếp khuấy từ hoạt động thật, Phễu lọc + giấy lọc, Ống nghiệm + giá đỡ, Ống đong; nâng cấp Niagara khói/bọt/lửa riêng (thay hẳn template); AnimBlueprint crossfade + tay trái mở nắp. |
| **M4 — Nội dung và tối ưu Potato DX11** | Đã đo RTX 3050 Laptop 6 GB | Full đạt 102 chất và 30 hợp đồng trong 5 chương. Đã mở rộng nhận diện Intel Arc tích hợp, Adreno và GeForce MX. Còn đo trên máy iGPU thật. |
| **M5 — Phát hành Steam PC** | Cần đầu vào của chủ dự án | Steam AppID và tích hợp Steamworks, URL Store và Forum cho `[Lab.PublicLinks]`, chứng chỉ Authenticode OV/EV và xác nhận iGPU trước khi công bố Early Access. |

### 1.3 Tầm nhìn xa — Mở rộng Toàn cầu & Đa nền tảng (6–18 tháng+)

| Hướng mở rộng | Chiến lược triển khai | Lợi thế kiến trúc |
|---|---|---|
| **Mobile Port (Android & iOS)** | Biên dịch `ChemSimCore` sang ARM64 (`NDK` / `XCFramework`). Xây giao diện cảm ứng riêng (chạm-giữ rót mẫu, nút gạt lưu lượng, góc nhìn cố định theo trạm, ánh sáng baked nhẹ). | **100% logic hóa học dùng chung 1 nguồn sự thật**, chỉ tách lớp hiển thị & điều khiển cho mobile. |
| **Steam Workshop & Modding** | Cho phép cộng đồng tạo gói `reagents.json`, `contracts.json` và kịch bản thí nghiệm mới qua schema JSON có kiểm định. | Kiến trúc data-driven sẵn có (`ChemSimData/*.json`). |
| **EdTech B2B (Trường học / Đại học)** | Phiên bản Classroom Mode: tắt hiệu ứng cháy nổ quá đà nếu giáo viên chọn, bộ đề thi nhận diện mẫu ẩn, xuất phiếu chấm điểm CSV/JSON, chạy offline không cần Steam. | Tách biệt rõ lớp mô phỏng giáo dục và tài khoản Steam. |
| **DLC / Bản mở rộng** | Hóa Hữu cơ chuyên sâu (chưng cất, tách chiết phễu chiết), Điện hóa (pin điện, điện phân dung dịch), Co-op 2 người trong phòng lab. | Mở rộng trực tiếp trong `ChemSimCore` qua ABI bổ sung (additive-only). |

---

## 2. Kiến Trúc Cốt Lõi & Logic Game

### 2.1 Kiến trúc 3 tầng tách biệt

```text
+-----------------------------------------------------------------------+
|  Tầng 3: Frontend / Engine (Độc lập từng nền tảng)                    |
|  - PC Active: UnrealProject/ (UE 5.9, C++20, Slate, UMG)  |
|  - Mobile Future: Touch Frontend (UE Mobile / Unity / Native)         |
+-----------------------------------+-----------------------------------+
                                    | C99 ABI (chemsim_c_api.h — additive-only)
+-----------------------------------v-----------------------------------+
|  Tầng 2: Lõi mô phỏng thuần C++20 (ChemSimCore/)          |
|  - Không phụ thuộc engine, build static/shared lib Win64 & ARM64      |
|  - Động học liên tục, cân bằng pH, nhiệt học, quang học Beer–Lambert  |
|  - Dữ liệu JSON: data/reagents.json, data/contracts.json              |
+-----------------------------------------------------------------------+
|  Tầng 1: Nguồn Art & Audio (ArtPipeline/)                 |
|  - Blender 5.2 script tái tạo 100% (FBX, UCX_, Sockets, 1K PBR)       |
|  - 102 nhãn GHS 1024×1024, 23 tệp WAV 44,1 kHz gồm 3 bản nhạc stereo  |
+-----------------------------------------------------------------------+
```

### 2.2 Ba vòng lặp chơi cốt lõi

Sảnh có bốn thẻ Quản lý phòng lab, Phòng Đặc Biệt, Giám định vô tận và Huấn luyện. Nút Thử nghiệm tự do nằm dưới các thẻ. Giám định và tổng hợp là hai nhóm nhiệm vụ trong Sự nghiệp.

1. **Chaos Sandbox (Phòng thí nghiệm tự do):**
   - Mở khóa toàn bộ hóa chất và dụng cụ, không giới hạn tiền tệ, cho phép thử các phản ứng nổi bật (`Na`/`K` + nước, mưa vàng `PbI₂`, phun bọt `H₂O₂ + KI`, lạnh sâu `NH₄NO₃`, thử lửa 7 ion, gương bạc Tollens, khí nâu `NO₂`).
2. **Forensic Mystery (Điều tra hóa học):**
   - Nhận bình mẫu ẩn không nhãn (`chemsim_contract_setup_vessel`). Người chơi phải dùng tư duy thực nghiệm (đo pH, thử chất chỉ thị, nhỏ thuốc thử tạo kết tủa đặc trưng, đốt thử màu ngọn lửa, quan sát khí) để xác định chính xác chất/ion rồi nộp kết quả (`chemsim_contract_evaluate`).
3. **Synthesis Career (Tổng hợp & Sự nghiệp):**
   - Nhận đơn đặt hàng tổng hợp sản phẩm đạt yêu cầu định lượng (**số mol mục tiêu**, **độ tinh khiết tối thiểu**, **khoảng pH** và **an toàn không sự cố**). Hoàn thành nhận `Lab Credits`, mở khóa hợp đồng khó hơn, nâng cấp máy móc trong Shop và lưu vào Sổ tay Phản ứng.

### 2.3 Quy tắc thiết kế bất biến
- **Ký hiệu hóa học chuẩn quốc tế:** Công thức (`H₂O`, `Cu²⁺`, `Pb(NO₃)₂`, `⇌`, `→`) không bao giờ bị dịch; chỉ dịch UI, hướng dẫn, tên chế độ và quan sát (12 ngôn ngữ).
- **Tương tác vật lý rõ ràng:** Không xảy ra phản ứng trong tay người chơi; phải mở nắp, đưa vào đúng miệng bình, điều chỉnh lưu lượng hoặc dùng dụng cụ phù hợp.
- **Hóa học có cơ sở dữ liệu:** Không hardcode chuỗi kết quả giả; phản ứng đi qua lõi động học, bảo toàn mol, dung môi thương mại thực (`HCl 37%`, `NH₃ 25%`, `HNO₃ 68%`, `H₂O₂ 30%`, `H₂SO₄ 98%`).
- **Hậu quả an toàn dễ hiểu:** Cho phép xảy ra phản ứng nguy hiểm nhưng phải cảnh báo rõ (`Toxic`, `Flammable`, `Oxidizer`, `Hot`, `Corrosive`) và áp dụng hậu quả (bật tủ hút, giảm điểm an toàn/tiền, cần xử lý khẩn cấp).
- **Reduced Motion đầy đủ:** Phải có lựa chọn tắt lắc camera, giảm nghiêng rót, chuyển trạng thái tức thì mà không làm hỏng bất kỳ thao tác nào.

---

## 3. Tiêu Chuẩn Kỹ Thuật Chi Tiết & Mục Tiêu Kiểm Tra

Mọi hạng mục dưới đây đều gắn với **mục tiêu đo kiểm cụ thể (Pass/Fail)**. Không đánh dấu hoàn thành nếu chưa vượt qua tiêu chí kiểm tra tương ứng.

### 3.1 Hoạt ảnh & Khung xương (Rigging & Animation)

| Hạng mục | Yêu cầu kỹ thuật | Mục tiêu kiểm tra (Acceptance Criteria) | Trạng thái |
|---|---|---|---|
| **Khung xương & Mesh tay FPS** | 43 xương (`SK_ChemistArms_UE5`), 2 khối áo/găng liền mạch, không gãy khớp khi co ngón 75°. | `verify_ue5_assets.py` báo `0` degenerate, `0` UV overlap, `weight_error < 1e-5`, `index_75deg_minor_axis_ratio > 0.75`. | Đạt |
| **Tư thế cầm nắm bất đối xứng** | Tay phải nắm chắc chai/dụng cụ không tự xòe ra; tay trái giữ tư thế sẵn sàng hỗ trợ/mở nắp. | Trong `Anim_Grip_ReagentBottle` (frame 1–49), độ lệch góc tay phải `< 5°` 3D; duyệt ảnh `04_FPS_Hands_View.png` thấy rõ ngón tay ôm thân chai. | Có tư thế cầm. Cần đo góc và cải thiện độ rõ ngón tay |
| **Gắn dụng cụ & Rót không lỗi trục** | Dụng cụ bám socket `tool_grip_r`; nghiêng rót dùng **Quaternion Slerp** (cấm Euler Pitch vượt `±90°`); có walk-bob & look-sway (tắt khi `ReducedMotion`). | Không lật trục/giật chai khi giữ `LMB` rót liên tục 5 giây; dưới `ReducedMotion`, biên độ bob/sway = `0` và góc nghiêng giới hạn `≤ 15°`. | Đạt |
| **Chuyển trạng thái tay** | `ULabArmsAnimInstance` pha trộn pose trong 0,18 giây giữa Idle, Grip, Pinch và Stopcock. Giảm chuyển động đặt pose tức thì. | Theo dõi hệ số chuyển pose và socket `tool_grip_r` qua các khung hình. | C++ · Phase 4B |
| **Hoạt ảnh mở nắp & van Burette** | Khi bấm `Q` mở nắp, tay trái đưa lên vặn/nhấc nắp đồng bộ âm thanh `SFX_CapUnscrew`; khi nhỏ Burette, `SM_Burette_StopcockValve` xoay góc 0°–90°. | Quan sát trực quan tay trái chạm nắp đúng nhịp và khóa vòi Burette xoay theo lưu lượng. | Tay trái theo vị trí nắp, âm thanh bắt đầu khi chạm. Van quay theo thao tác. |

### 3.2 Độ Chân Thực, Chi Tiết & Vật Liệu

| Hạng mục | Yêu cầu kỹ thuật | Mục tiêu kiểm tra (Acceptance Criteria) | Trạng thái |
|---|---|---|---|
| **Thủy tinh & Quang học Beer–Lambert** | Borosilicate & Amber IOR `1.47`, viền Fresnel, lớp tráng gương bạc Tollens; dung dịch dùng `FillFraction` cắt theo chiều cao nón + đường khum (meniscus) + pha hữu cơ tách lớp. | Ở mọi thể tích `10 mL → 250 mL`, dung dịch ôm sát thành nón bình không hở khe; chuyển `FastPath` tắt refraction sạch ở tier thấp. | Có shader và FastPath. Cần kiểm tra dải thể tích đầy đủ |
| **Kết tủa & 4 hình thái** | Dùng mesh nón `SM_Flask250_PrecipitateLayer` vừa khít đáy bình; chuẩn hóa `PrecipitateMorphology / 4.0` phân biệt rõ keo, bông, bột mịn, tinh thể lấp lánh. | Không xuyên thủng thành kính ở độ dày tối đa; duyệt ảnh `03_Reaction_Color_Plume_Flame.png` thấy kết tủa `PbI₂` vàng rõ nét. | Đạt |
| **Nhãn hóa chất & Đúng loại vật chứa** | Nhãn `512×512` PNG công thức Unicode + vạch màu nguy hiểm + biểu tượng GHS kim cương đỏ, UV đúng chiều không ngược gương; chất rắn dùng hũ bột, `Na`/`K` dùng lọ ngâm dầu, chất nhạy sáng dùng chai hổ phách. | Kiểm tra 100% nhãn đọc rõ từ khoảng cách `0.6–1.0 m` trong ảnh `02_Bench_Glassware_Labels.png`; 0 chai bị ngược chữ hoặc nhầm loại bình. | Đạt (16 chất đầu) |
| **Vật liệu PBR & Mật độ điểm ảnh** | Nối đủ map Albedo/Normal/Roughness/Metallic; UV tiling cho sàn `(8×8)`, tường `(6×2)`, mặt bàn `(3×2)`; 5 màn hình/bảng hiệu phát sáng sắc nét. | `ue5_import_report.json` xác nhận đủ 49 vật liệu & 27 slot `ModernLabKit`; không còn bề mặt kéo giãn mờ hoặc khối hộp Cube thô ở trạm. | Đạt |
| **Hiệu ứng Khói, Bọt & Ngọn lửa** | `Plume` không tự bật khi bình rỗng; khói khí ăn theo `GasPlumeRGB/Opacity`, lửa Bunsen đổi màu theo 7 ion thử lửa; nâng cấp Niagara từ mẫu lên emitter riêng (khói cuộn FBM, bọt khí nổi trong lòng chất lỏng, tia lửa `Na`/`K`). | Bình rỗng có `0` hạt bay ra; khi có `NO₂` khói nâu cuộn mềm phía trên cổ bình; khi đốt `Cu²⁺`/`Sr²⁺`/`Na⁺` ngọn lửa đổi đúng màu đặc trưng. | Niagara · Phase 4B |

### 3.3 Ánh Sáng & Hiệu Năng (Ultra DX12 & Potato DX11)

| Hạng mục | Yêu cầu kỹ thuật | Mục tiêu kiểm tra (Acceptance Criteria) | Trạng thái |
|---|---|---|---|
| **Cân bằng phơi sáng & Tương phản** | Exposure chuẩn điện ảnh, không cháy trắng mặt bàn/tủ hút, không đen kịt trần nhà hay tay áo blouse trắng & găng xanh nitrile. | Duyệt 6 ảnh D3D12 `1920×1080`: độ sáng trung bình `85–135/255`, nhìn rõ vân gạch, mặt bàn epoxy `#1A1E21`, áo trắng, găng xanh, màn hình sắc ký. | Đạt (DX12) |
| **4 mức đồ họa** | `Ultra DX12 Lumen` (100%), `High` (85%), `Balanced` (67%), `Potato DX11` (60%, tắt Lumen/VSM, dùng SkyLight và kính Unlit). Thanh `r.ScreenPercentage` cho phép chỉnh từ 50 đến 100%. | Đổi mức trong menu và lưu vào `LabUserProfile.json`. | Đạt |
| **Ánh sáng Potato DX11** | Giữ chu kỳ ngày đêm. SkyLight bù sáng khi tắt Lumen (`r.DynamicGlobalIlluminationMethod=0`). Đèn khu vực bồn rửa giữ vòi, mép bồn và tủ dễ nhận ra lúc chiều tối. | Đã đối chiếu [High 1080p](Reports/Waves/dx12.json) và [Potato 720p](Reports/Waves/dx11.json). Mục tiêu trên iGPU thật là 30–45 FPS ở 720p. | Đạt trên RTX 3050. Chưa chứng nhận iGPU. |

### 3.4 Vật Lý & Lõi Hóa Học (`ChemSimCore`)

| Hạng mục | Yêu cầu kỹ thuật | Mục tiêu kiểm tra (Acceptance Criteria) | Trạng thái |
|---|---|---|---|
| **Độ chính xác hóa học lõi** | Bình khô `0.0 L`; nồng độ thương mại thật; nhỏ giọt liên tục (`0.05 mL` Burette); giải cân bằng pH không hardcode; nhiệt lượng kế tỏa/thu nhiệt (`NH₄NO₃ < 10°C`, `Na+H₂O` nóng + `H₂` dễ cháy). | `chemsim_tests.exe` **100% PASS** (92/92 test, 15.820/15.820 assertions), `chemsim_abi.exe` exit `0`, static lib `/MD` không chứa `MSVCRTD`. | Đạt |
| **Va chạm & Đặt vật thể** | Mọi bình/chai/dụng cụ có `UCX_` convex hull; khi thả vật (`E`), kiểm tra mặt phẳng đỡ (`Normal.Z > 0.95`) và chống đè (`OverlapBlockingTest`), không xuyên bàn/lơ lửng. | Đặt 10 lần liên tiếp lên mặt bàn & kệ không rơi xuyên sàn, không chồng lên chai khác; dụng cụ nằm ngang (`Pipette`, `Tongs`) chạm đúng mặt bàn `95–96.5 cm`. | Đạt |
| **Cơ chế sự cố & An toàn** | Rót quá nhanh, trộn acid/base mạnh không bật tủ hút, hay quá nhiệt gây cảnh báo + âm báo `SFX_HazardAlarm` + trừ điểm/máu hoặc bắt buộc kích hoạt `EmergencyShower`. | Kiểm thử đủ 5 cờ nguy hiểm (`Toxic`, `Flammable`, `Oxidizer`, `Hot`, `Corrosive`) kích hoạt cảnh báo HUD + âm thanh + hậu quả Career. | Có phạt, sức khỏe và sơ tán. Cần kiểm tra xuyên suốt cả 5 cờ |

### 3.5 Danh Mục Dụng Cụ & Máy Hỗ Trợ Phòng Lab

| Nhóm | Dụng cụ / Thiết bị | Vai trò gameplay | Mục tiêu kiểm tra | Trạng thái |
|---|---|---|---|---|
| **Bình phản ứng** | Bình Erlenmeyer 250 mL (bàn chính & tủ hút) | Pha trộn, chuẩn độ, đun nóng, quan sát màu/kết tủa/khói | Chứa 0–250 mL, đọc pH/nhiệt, kết tủa nón khớp đáy | Đã có |
| **Bình phản ứng** | Cốc Griffin Beaker 250 mL | Pha loãng, hòa tan chất rắn, phản ứng tỏa nhiệt | Có vạch chia sắc nét, tương tác đầy đủ như vessel | Đã có |
| **Bình phản ứng** | Ống nghiệm (Test Tubes) + Giá đỡ | Thử mẫu nhỏ song song với thuốc thử, chỉ thị và đầu dò pH | Bốn ống 20 mL trên giá, từ chối nạp tràn và giữ từng mẫu riêng | Đã triển khai |
| **Chứa hóa chất** | Chai trong GL45 / Chai hổ phách nút mài / Hũ bột / Lọ ngâm dầu kiềm | Phân biệt rõ dung dịch, chất nhạy sáng, muối rắn, kim loại kiềm | 4 kiểu chai/hũ riêng, nắp tháo rời được, nhãn 1024×1024 GHS | Đã có |
| **Định lượng** | Burette 50 mL + Giá đỡ + Van xoay | Chuẩn độ nhỏ từng giọt `0.05 mL` hoặc dòng liên tục | Click `LMB` nhỏ 1 giọt, giữ `LMB` chảy đều, van xoay theo trạng thái | Đã có |
| **Định lượng** | Pipette chia vạch 10 mL | Hút/nhỏ chính xác lượng nhỏ dung dịch & chất chỉ thị | Nằm ngang trên bàn, cầm kiểu `Pinch`, nhỏ từng giọt có âm thanh | Đã có |
| **Thao tác** | Thìa lấy bột & Kẹp gắp kim loại | Gắp mảnh kim loại (`Cu`, `Zn`, `Na`, `K`) và xúc bột | Cân/gắp đúng khối lượng `Grams`, thả vào bình phát tiếng va kính | Đã có |
| **Tách chất** | Phễu lọc + Giấy lọc + Bình hứng | Tách kết tủa (`PbI₂`, `Cu(OH)₂`, `AgCl`) lấy sản phẩm tinh khiết | Phễu định lượng giữ cặn ở nguồn. Trên giá kẹp, dịch vào cốc nhận và cặn được cân trên kính đồng hồ | Thêm nhiệm vụ CaCO₃ và kính hiển vi minh họa 10×, 40×, 100×. Chưa mô phỏng động học sấy cặn |
| **Gia nhiệt** | Đèn Bunsen + Vòng chỉnh gió | Đun sôi và thử màu ngọn lửa 7 ion kim loại | Lửa xanh mặc định, đổi đúng 7 màu ion khi đun mẫu, âm thanh gas hiss | Đã có |
| **Gia nhiệt/Khuấy** | Bếp khuấy từ gia nhiệt (Hotplate Magnetic Stirrer) | Giữ nhiệt độ đặt với giới hạn công suất và tăng tốc hòa tan glucose | Chỉnh 30–80 °C, bật khuấy độc lập và dừng chuyển động của thanh khuấy trong chế độ Giảm chuyển động | Đã triển khai |
| **Đo lường** | Máy đo pH kỹ thuật số + Que điện cực | Đọc pH chính xác 2 chữ số thập phân | Đưa vào bình kêu `SFX_PhBeep`, hiện trị số trên HUD & màn hình máy | Đã có |
| **Đo lường** | Cân phân tích điện tử (`0.001 g`) | Cân một phần bột trong khay có thể nhấc ra để chuyển mẫu | Trừ bì về `0.000 g`, nạp và chuyển đúng lượng mẫu, chỉ trừ kho một lần | Đã triển khai |
| **Phân tích** | Bàn máy phân tích sắc ký / Quang phổ (`AnalysisStation`) | Nhận diện đỉnh hấp thụ quang học & mở bảng hợp đồng Career | Tương tác `E` mở giao diện hợp đồng/phân tích, màn hình phát sáng rõ | Đã có (cần thêm đồ thị phổ thật M3) |
| **An toàn & Vệ sinh** | Tủ hút (`Fume Hood`) + Công tắc quạt | Hút khí độc (`NO₂`, `Cl₂`, `NH₃`), giảm tích tụ nguy hiểm | Bấm `F` hoặc gạt công tắc tủ hút bật/tắt quạt, cập nhật `Sim->bHoodOn` | Đã có |
| **An toàn & Vệ sinh** | Bồn rửa (`Sink`) & Vòi sen khẩn cấp (`EmergencyShower`) | Rửa sạch bình về rỗng; dập sự cố khẩn cấp toàn phòng | Nhấn `E` rửa bình có âm nước + kính; vòi sen reset khẩn cấp + bật tủ hút | Đã có |

---

## 4. Các Yêu Cầu Cơ Bản Của Một Game Hoàn Chỉnh

Đây là các hệ thống nền tảng bắt buộc phải hoàn thiện trong giai đoạn M1–M2 (PC Alpha → Early Access) để sản phẩm đạt chuẩn game thương mại thay vì chỉ là cảnh demo phòng lab:

### 4.1 Game Loading Screen (Màn hình tải game)
- **Yêu cầu:** Hiển thị khi khởi động game và khi chuyển giữa Lobby ↔ Phòng thí nghiệm. Tải tài nguyên bất đồng bộ, kích hoạt **PSO / Shader Pre-warming** tránh giật khung 5 giây đầu khi vào phòng, thanh tiến trình thực, hiển thị 1 mẹo hóa học/phím tắt ngẫu nhiên theo đúng ngôn ngữ đã chọn.
- **Mục tiêu kiểm tra:** Thời gian màn hình đen tuyệt đối `< 2 giây`; thanh tiến trình không kẹt; chữ hiển thị sắc nét không lỗi font ở cả 12 ngôn ngữ.

### 4.2 Main Menu / Lobby (Sảnh chính)

Xem [giao diện theo từng màn hình](Reports/UI_review.html) và [nguồn tham khảo](Reports/UI_design_vi.md). Màn mở đầu và sảnh tách cột than chì có đường cắt chéo màu ngà bên trái khỏi phòng thật. Tiêu đề không tự ngắt dòng. Trang chức năng dùng bảng kem trên cảnh được làm dịu. Bản hiện tại mở màn tiêu đề với **Bắt đầu**, **Cài đặt** và **Thoát**. Sảnh dùng cảnh thật. Ở lần chơi đầu, **Hướng dẫn** là lựa chọn được nhấn mạnh.

- **Yêu cầu:** Mở game vào **Main Menu** (nền phòng lab 3D quay chậm có chiều sâu, đứng yên khi bật `Reduced Motion`), gồm:
  - `Tiếp tục (Continue)` — chỉ sáng khi có `LabUserProfile.json` hợp lệ.
  - `Chơi Tự Do (Chaos Sandbox)` — vào thẳng phòng lab mở khóa hết.
  - `Sự Nghiệp & Điều Tra (Career)` — chọn chương/hợp đồng Forensic & Synthesis.
  - `Sổ Tay & Thành Tựu (Journal & Achievements)`.
  - `Cài Đặt (Settings)` — Đồ họa/Potato Mod, Âm thanh, 12 Ngôn ngữ, Đổi phím (Key Rebinding).
  - `Thoát Game (Quit)` — lưu hồ sơ sạch trước khi đóng.
- **Mục tiêu kiểm tra:** Điều khiển được 100% bằng chuột & bàn phím (`Esc` quay lại đúng cấp cha); chuyển đổi giữa Menu ↔ Gameplay ↔ Pause không bị kẹt con trỏ chuột hay kẹt trạng thái Pause.

### 4.3 Shop / Supply Catalog (Cửa hàng & Kho hóa chất)
- **Bố cục** gồm tiêu đề ở giữa, nút quay lại ở trái, số dư bên phải và ba danh mục kèm số món. Mỗi hàng hiển thị tối đa ba thẻ. Cuộn để xem các hàng tiếp theo. Ảnh lớn dùng hình kết xuất sẵn để cả DX11 và DX12 có cùng nội dung.
- **[Hóa chất](Reports/UI_review.html#10)** có sáu mặt hàng. Ghi tên theo ngôn ngữ, giữ công thức phổ quát và ghi lượng cấp trên thẻ. Khi mở chi tiết, hiển thị tồn kho Sự nghiệp và thông tin cảnh báo nếu có.
- **[Thiết bị](Reports/UI_review.html#20)** có cân phân tích, bếp khuấy từ, máy đo màu, pipet bầu, kính hiển vi, bộ sinh hàn và [cối và chày](Reports/UI_review.html#79). Mỗi thiết bị mở đúng bài hướng dẫn và ngăn mua trùng.
- **[Đồ bảo hộ](Reports/UI_review.html#48)** có năm món. Phân biệt trạng thái đã mua và đã trang bị. Mua và đeo là hai thao tác. Hiển thị khoản nợ phát sinh nếu thiếu tiền mua đồ bảo hộ.
- **Kiểm tra** yêu cầu xem trước không trừ tiền, chọn mua trừ đúng giá, hóa chất tăng đúng lượng và hồ sơ giữ kho cùng thiết bị sau khi tải lại. Không cho mua thiết bị hoặc hóa chất nếu không đủ tín dụng. Kiểm tra chuột, mũi tên, PgUp / PgDn, Home / End và Esc về đúng thẻ. Đối chiếu ảnh, giá và tên từng món ở cả ba tỉ lệ màn hình.
- **Mở rộng sau** gồm nhóm kim loại kiềm, muối thử lửa, hữu cơ cơ bản và các dụng cụ như phễu lọc, giá ống nghiệm, máy quang phổ.

### 4.4 Tiền Tệ & Kinh Tế (Currency & Economy)
- **Yêu cầu:** Đơn vị chính `Lab Credits` (lưu trong `LabUserProfile.json` với cơ chế kiểm tra tính hợp lệ cơ bản):
  - **Nguồn thu:** Hoàn thành hợp đồng Forensic/Synthesis (thưởng cơ bản + thưởng độ tinh khiết ≥ 95% + thưởng an toàn 0 sự cố), khám phá phản ứng mới lần đầu trong `Lab Journal`.
  - **Chi tiêu & Phạt:** Mua hóa chất/nâng cấp ở Shop; phạt chi phí khắc phục sự cố khi tạo khí độc ngoài tủ hút, quá nhiệt nguy hiểm hoặc phải kích hoạt `EmergencyShower`.
  - **Chống kẹt (Anti-Softlock):** Luôn có hợp đồng trợ cấp cấp cơ bản miễn phí nguyên liệu khi `Credits` xuống thấp; chế độ `Chaos Sandbox` tách riêng hoàn toàn không tiêu tốn `Credits`.
- **Mục tiêu kiểm tra:** Chơi thử kịch bản cạn tiền vẫn nhận được hợp đồng cơ bản để hồi phục; mọi giao dịch cộng/trừ hiển thị thông báo rõ và lưu bền sau khởi động lại.

### 4.5 Thành Tựu & Sổ Tay Phản Ứng (Achievements & Lab Journal)
- **Yêu cầu:**
  - **Thành tựu (25+ mốc ban đầu, lưu JSON + sẵn sàng nối Steamworks `ISteamUserStats`):**
    - Nhóm Phản ứng nổi bật: *Mưa Vàng (`PbI₂`)*, *Phản Ứng Gương Bạc (Tollens)*, *Ngọn Lửa Cầu Vồng (thử đủ 7 ion)*, *Bọt Tuyết Xúc Tác (`H₂O₂ + KI`)*, *Băng Giá Thu Nhiệt (`NH₄NO₃ < 10°C`)*, *Kim Loại Kiềm Bùng Nổ (`Na`/`K` + `H₂O`)*.
    - Nhóm Kỹ năng & Career: *Chuẩn Độ Chuẩn Xác (pH 6.9–7.1)*, *Thám Tử Hóa Học (đạt 100 điểm 3 vụ Forensic)*, *Bậc Thầy Tổng Hợp*, *Phòng Lab Không Sự Cố (10 hợp đồng liên tiếp)*, *Nhà Sưu Tập Dụng Cụ*.
  - **Toast thông báo thành tựu:** Hiện gọn góc trên trong 3 giây (tắt animation trượt khi bật `Reduced Motion`), không che tầm nhìn thao tác.
  - **Sổ Tay Phản Ứng (`Lab Journal`):** Tự động ghi lại mọi phương trình đã thực hiện thành công (định dạng chuẩn `H₂O`, `Cu²⁺`, `⇌`, `→`), đếm tiến độ khám phá (vd `14 / 60 phản ứng`).
- **Mục tiêu kiểm tra:** Đạt điều kiện thành tựu bật toast đúng 1 lần duy nhất, không lặp lại sau khi reload save; Sổ tay lưu đúng công thức đã làm và hiển thị sạch trên cả 12 ngôn ngữ.

### 4.6 Lưu Trữ, Âm Thanh, Ngôn Ngữ & Khả Năng Tiếp Cận
- **Lưu trữ.** Hồ sơ phiên bản 5 đọc được các phiên bản 1–5. Full dùng `Saved/LabUserProfile.json`, Demo dùng `Saved/Demo/LabUserProfile.json`. Tiến trình gồm Sự nghiệp, số dư, kho, thành tựu và Sổ tay. `EquippedKit` lưu riêng đồ bảo hộ đang đeo và được đối chiếu với kho khi nạp lại. Hồ sơ còn lưu đồ họa, âm lượng năm kênh (`Master`, `SFX`, `Ambience`, `UI`, `Music`), ngôn ngữ và phím tùy chỉnh.
- **Đa ngôn ngữ (12 ngôn ngữ):** `en`, `vi`, `zh-Hans`, `ja`, `ko`, `de`, `fr`, `es`, `pt-BR`, `ru`, `pl`, `tr` — 100% chuỗi UI đi qua `ULabLocalizationSubsystem` + `Content/Data/localization.json`, kiểm tra tự động cùng số lượng khóa và không có ký tự `?` lỗi mã hóa.
- **Tương thích bàn phím & màn hình:** Key Rebinding đầy đủ (hỗ trợ AZERTY/QWERTZ); UI không đè chữ ở `16:9` (1920×1080), `16:10` (1920×1200 / Steam Deck 1280×800), và `21:9` (2560×1080).

---

## 5. Quy Trình Xây Dựng, Kiểm Thử & Cổng Nghiệm Thu (QA Gates)

Mỗi đợt phát triển đều phải đi qua 6 cổng kiểm tra sau (theo đúng thứ tự, không nhảy cóc):

1. **Cổng 1 — Lõi `ChemSimCore`:** Build Release `/MD` (MSVC 14.38) → chạy `chemsim_tests.exe` & `chemsim_abi.exe` trong thư mục `ChemSimCore` → yêu cầu **100% PASS, 0 lỗi ABI**.
2. **Cổng 2 — Nguồn Art & Audio (`ArtPipeline`):** Chạy `verify_ue5_assets.py` → yêu cầu `errors: []`, kiểm tra kích thước & header PNG nhãn / WAV audio.
3. **Cổng 3 — Code & Scaffold UE 5.9:** Chạy `python UnrealProject/validate_ue5_scaffold.py` → PASS; đóng hết `UnrealEditor*`; chạy `Build.bat ChemistryLabUE5Editor Win64 Development` (giữ `<bAllowUBALocalExecutor>false</bAllowUBALocalExecutor>` và `<MaxParallelActions>4</MaxParallelActions>`) → **0 errors**.
4. **Cổng 4 — Import, Map & Headless Smoke:** Chạy `Run_UE5_ImportAndBuildMap.ps1` → `UE5_PLAYABLE_LAB_PASS` (0 cảnh báo); chạy `ue5_smoke_test.py` (`-NullRHI`) → `Reports/ue5_smoke_report.json` `status: "passed"`.
5. **Cổng 5 — Duyệt Ảnh GPU Thực Tế Bằng Mắt:** Chạy `ue5_capture_visual_review.py` trên GPU thật (D3D12 và kiểm tra định kỳ DX11 Potato) → **mở xem trực tiếp toàn bộ PNG trong `Reports/VisualReview/`** để soi phơi sáng, tay FPS, nhãn, bình, chất lỏng, kết tủa, khói/lửa, HUD & Menu.
6. **Cổng 6 — Win64 Shipping**. Theo [quy trình Phase 5](docs/BUILD_AND_RELEASE.md#6-đóng-gói-win64-shipping-demo_win64--full_win64), dựng Demo và Full lần lượt, sửa bootstrap, kiểm tra chỉ mục AES, đối chiếu dữ liệu UFS với danh mục tương ứng và kiểm tra không có JSON rời. Chạy launcher, chụp GPU và đo năm góc DX12 High cùng DX11 Potato. Đối chiếu từng tệp với `SHA256.txt` của từng bản sau khi thử và tạo [bảng mã băm chung](Reports/SHA256.txt) tính từ thư mục `Builds/`.

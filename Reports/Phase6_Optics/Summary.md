# Phase 6 · Kính và dung dịch · UE 5.9 Development

[Mở bộ so sánh offline](index.html) · [Số đo gốc và chênh lệch](BenchmarkComparison.json) · [Mực nước và trạng thái](Geometry.json)

**Chọn Sorted theo cụm bình cho cả ba cấu hình.** Trên RTX 3050 Laptop 6 GB, High DX12 đạt 5/5 góc trên 60 FPS. Trong ảnh [Sorted](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Overlap_Close.png), nhãn và màu dung dịch của chai CuSO₄ vẫn thấy được sau bình. Cùng góc [AVBOIT](../VisualReview/Phase6_Optics_dx12_1920x1080_vi_AVB/Optics_Overlap_Close.png) có mảng vuông ở đáy và mất màu ở thân chai. Đối chiếu thêm [hai pha trên AVBOIT](../VisualReview/Phase6_Optics_dx12_1920x1080_vi_AVB/Optics_TwoPhase_Extraction.png). Giữ AVBOIT dưới cờ thử nghiệm `-LabAVB`.

Hai bản Shipping Demo và Full giữ nguyên Phase 5. Cần duyệt hình trước khi cook. Mô phỏng dùng trong giáo dục.

## Hiệu năng

Windows Development `-game`, D3D12, High, 1920 × 1080, render scale 85%, VSync và âm thanh tắt. Mỗi góc có 120 khung hình làm nóng, sau đó đo 300 khoảng thời gian giữa các lần cập nhật game. Loại thời gian ghi PNG. P95 tính bằng ms. Mốc chính là [Phase 5 Development](../Overnight_Phase5/Phase5B_benchmark_dx12_1920x1080_vi_Final.json) cùng camera, GPU, cấu hình và cách đo.

| Góc | FPS cũ | P95 cũ | FPS Sorted | Δ FPS | P95 Sorted | Δ ms | FPS AVBOIT | P95 AVBOIT |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Toàn phòng | 105,85 | 10,61 | 107,50 | +1,65 | 10,99 | +0,38 | 105,15 | 11,32 |
| Bàn kính | 93,86 | 11,76 | 90,96 | −2,90 | 12,93 | +1,17 | 89,77 | 13,12 |
| Phản ứng | 97,61 | 11,33 | 94,11 | −3,50 | 12,66 | +1,33 | 94,42 | 12,18 |
| Tay FPS | 92,09 | 11,87 | 92,29 | +0,20 | 12,66 | +0,79 | 91,20 | 12,70 |
| HUD và menu | 92,91 | 12,02 | 93,61 | +0,70 | 12,43 | +0,41 | 92,75 | 12,66 |

Trung bình cộng 5 góc từ 96,46 xuống 95,69 FPS, thay đổi −0,77 FPS. AVBOIT đạt 94,66 FPS. Khung hình dài nhất của Sorted là 15,28 ms, của AVBOIT là 33,91 ms. Không suy ra chi phí riêng của từng shader từ các con số này. Ultra 100% và Potato 60% được kiểm tra hình ảnh trên cùng GPU, chưa đo trên iGPU.

Hai lượt trước tích hợp trong phiên này đạt 52,25 và 62,71 FPS. Lượt thứ nhất được phục hồi từ [TSV gốc](Phase6_Bench_dx12_1920x1080_vi_Before.tsv) sau gián đoạn. Lượt đối chứng ghi nhận tải GPU 49% trước khi mở game, so với 0% ở mốc Phase 5 và 11% trước lượt Sorted cuối. Menu mốc so sánh trong HTML cho phép xem cả ba. Không quy chênh lệch của các lượt có tải nền khác nhau cho riêng quang học.

## Duyệt ảnh

| Nội dung | Kết quả quan sát và số đo |
|---|---|
| [50 mL](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Water_50mL.png) · [125 mL](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Water_Clear.png) | Nền bàn thấy qua nước. Tỷ lệ chiều cao lần lượt 12,422% và 34,904% của thân chứa. Hai mức được chụp riêng, cùng góc. |
| [CuSO₄](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_BeerLambert_Depth.png) · [KMnO₄](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Permanganate.png) · [Fe–SCN](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Thiocyanate.png) | Độ đậm thay đổi theo chiều dài tia. KMnO₄ và phức thiocyanat hấp thụ mạnh nên giữa bình rất tối. Vệt màu rõ nhất sát mép đáy. |
| [Chiết hai pha](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_TwoPhase_Extraction.png) | Pha hữu cơ tím ở trên chiếm 37,143% của 175 mL. Ranh giới lấy từ thể tích còn lại của pha dưới. |
| [Gương bạc](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_SilverMirror.png) · [Kết tủa](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Precipitate.png) | Độ phủ bạc 99,326%, lớp kim loại riêng. Kết tủa có mặt lắng ở đáy và phần tán xạ trong nước. |
| [Na trên chậu](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_SparkNa_WideDish.png) | Một viên Na, bọt tại tiếp điểm. 23 mẫu đều ghi sai số cao độ và độ lệch nguồn bọt bằng 0,00000 cm ở độ chính xác của log. |
| [Khay chai](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_ColoredBottles_Caustics.png) · [Bình rỗng](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Empty.png) · [Đêm](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Night.png) | Ánh vàng và tím trên khay. Bình rỗng không có tụ quang riêng. Vệt tắt khi cường độ nguồn trực tiếp xuống thấp. |
| [Viền cyan](../VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Focus.png) · [DX11](../VisualReview/Phase6_Optics_dx11_1280x720_vi/Optics_Potato_DX11.png) · [Ultra](../VisualReview/Phase6_Optics_dx12_1920x1080_vi_Ultra/Optics_Water_Clear.png) | CustomDepth chỉ dành cho vật đang ngắm. DX11 dùng Unlit, cubemap và pháp tuyến mặt khum. Tụ quang tắt trên Potato. |

## Thiết kế và giới hạn

- [Blender](../../ArtPipeline/build_ue5_lab_glassware_tools.py) tạo thành trong, thân nón cụt cao 8,115 cm, bán kính 4,10 và 2,05 cm. Biên lỏng chồng nhẹ vào kính khoảng 0,1 mm. [Meniscus](../../ArtPipeline/build_ue5_bench_instruments.py) là đĩa cong 96 cạnh, co theo bán kính tại mặt thoáng.
- [Bộ điều khiển quang học](../../UnrealProject/Source/ChemistryLabUE5/Private/LabLiquidOpticalComponent.cpp) đảo thể tích. Với 10, 25, 50, 75 và 100% thể tích, thân nón đạt 6,012, 15,798, 34,904, 59,898 và 100% chiều cao. Bình trụ dùng tỷ lệ tuyến tính. Bình cầu giữ phép đảo chỏm cầu.
- [Trình tạo vật liệu](../../UnrealProject/Scripts/ue5_build_playable_lab.py) đọc 5 HLSL từ [Optics59](../Optics59/README.md). Slab dùng Simple Volume, độ nhám 0,045, MFP nhận truyền sáng pháp tuyến. Góc tới do BSDF xử lý. Lớp bạc Masked phản xạ theo renderer. Nhánh nhanh dùng Fresnel và cubemap. Cả hai tắt khúc xạ màn hình để tránh nhân đôi vật rắn.
- Đường tia thẳng được chặn bởi vật đục và hai mặt phẳng pha. Tính `exp(-(A*d_aq+B*d_org)/RefCm)` với độ dài theo cm, RefCm = 1 cho snapshot. Đường kính trong là đường chuẩn riêng của màu chai catalog. Không thay ChemSimCore ABI, phổ UV–Vis hay hằng số phản ứng.
- [Sắp xếp và tụ quang](../../UnrealProject/Source/ChemistryLabUE5/Private/LabOpticsWorld.cpp) dùng độ sâu tâm cụm theo trục camera, bước priority 8. Thứ tự trong cụm là lỏng, kết tủa, ranh giới pha, kính, mặt khum, bọt, lửa, khói. Hai strip không đổ bóng, tách kênh chiếu sáng khỏi mặt bàn. Các quad instanced dùng màu truyền qua, vị trí chân bình, hướng và cường độ nguồn sáng. Reduced Motion khóa dao động.
- Giới hạn của mô hình gồm đường tia chưa uốn qua nhiều môi trường, quy trụ cho đáy cong ống nghiệm và thân chai, xấp xỉ mặt khum khi nghiêng. Vệt tụ quang là phép chiếu nghệ thuật trên các vùng bàn, kệ và khay đã định. Không truy vết photon hoặc tính che khuất từng tia. Sắp xếp theo tâm không bảo đảm mọi trường hợp lưới xuyên nhau ngoài các góc đã chụp.

## Bằng chứng

[Kiểm thử core](CoreTests.log) · [Build](Editor.log) · [Import](Map.log) · [Smoke](Smoke.json) · [Gameplay](ue5_progress_report.json) · [Phase 3](Phase3Regression.json) · [Phase 4A](Regression.json) · [Nhật ký chạy tuần tự](Gates.jsonl)

70 ca core, 13.708 assertion, C99 ABI, kiểm tra asset Blender, scaffold và whitespace đã qua. Editor Win64 Development, map, smoke, gameplay, Phase 3 và Phase 4A đã qua. Cả 12 ngôn ngữ có 485 khóa. Các lượt thử chỉnh material trước khi chốt nằm trong thư mục Draft và Volume. Chỉ dùng ảnh ở các đường dẫn được liên kết để duyệt bản cuối.

## Kiểm tra cuối trên Development

- [Hồi quy Phase 5B](Effects.json) đạt 21/21 tiêu chí trên mỗi cấu hình DX12 và DX11, tổng cộng 70 ảnh. Các cảnh gồm vỡ bình, sốc nhiệt, kim loại nổi và Reduced Motion.
- Đã sửa [THOÁT trong Cài đặt](../VisualReview/Phase6_Shell_dx12_1920x1080_vi/Settings_GoldFrame.png) và cập nhật banner DemoEnd ở [1080p](../VisualReview/Phase6_Shell_dx12_1920x1080_vi/DemoEnd.png) và [720p](../VisualReview/Phase6_Shell_dx11_1280x720_vi/DemoEnd.png). Đây là màn hình xem trước trong Development.
- [Kiểm tra bố cục](Layout.json) ghi nhận 0 cảnh báo trên 612 lượt kiểm tra, gồm 17 màn hình × 12 ngôn ngữ × 3 độ phân giải. Đã kiểm tra kích thước và độ tương phản của 684 ảnh, đồng thời xem trực tiếp một số màn hình. Kết quả tự động không xác nhận từng ký tự. Bộ [1920×1080](Phase6_Shell_dx12_1920x1080_vi_Matrix.json) dùng lại ảnh và TSV đã ghi đủ trước khi bước tổng hợp bị gián đoạn. Hai bộ [1920×1200](Phase6_Shell_dx12_1920x1200_vi_Matrix.json) và [2560×1080](Phase6_Shell_dx12_2560x1080_vi_Matrix.json) chạy tiếp tuần tự.
- [Kiểm tra báo cáo offline](Browser.json) trên Edge đã mở đủ 90 cặp ảnh, kiểm tra thanh trượt, chuyển cảnh, 3 mốc benchmark và liên kết. Để xem offline, giữ nguyên vị trí tương đối giữa thư mục Phase6_Optics và VisualReview.

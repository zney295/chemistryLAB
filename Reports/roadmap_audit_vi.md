# Chemistry Lab 3D · Kiểm toán tiến độ PC ngày 28/12/2026

[Bảng tiến độ tương tác](progress_vi.html) · [Roadmap](../ROADMAP_AND_SPEC.md) · [Bản Windows và QA](global_release_checklist.md) · [So sánh mở đầu](UI_review.html#43) · [Thiết bị](UI_review.html#20)

**Ước tính khoảng 51% kế hoạch PC M1–M5.** Đã chơi được một vòng từ menu, học thao tác, làm hợp đồng, nhận tín dụng, mua đồ đến lưu hồ sơ. Chưa đủ nội dung và bằng chứng hiệu năng để xác nhận Early Access. Chưa sẵn sàng phát hành Steam.

## Cách tính

Roadmap không phân bổ công sức hay trọng số. Tôi tính trung bình đều năm mốc, mỗi mốc 20%. Trong một mốc, các đầu việc được liệt kê có trọng số bằng nhau. Cho 1 điểm khi chức năng chính có bằng chứng hoạt động, 0,5 khi mới đáp ứng một phần và 0 nếu chưa có hoặc chưa qua ngưỡng bắt buộc. Hai chỉ tiêu số lượng dùng tỷ lệ thực tế, tối đa 1. Điểm là ước lượng mức bao phủ chức năng, không dự báo ngày hoàn thành, công sức còn lại hay tỷ lệ lỗi. Không cộng lại v0.2 và không đưa Mobile, Workshop, Classroom, DLC hoặc co-op vào mẫu số PC.

| Mốc | Điểm | Ước lượng | Cách đối chiếu |
|---|---:|---:|---|
| M1 · Vào game và thao tác | 6 / 8 | 75% | 4 mục hoạt động và 4 mục một phần |
| M2 · Kinh tế, sổ tay và an toàn | 7 / 8 | 87,5% | 6 mục hoạt động và 2 mục một phần |
| M3 · Dụng cụ và độ chân thực | 6 / 9 | 66,7% | 5 nhóm dụng cụ, 2 phần dở dang, 2 phần thiếu |
| M4 · Nội dung và hiệu năng | (47/80 + 12/30) / 6 | 16,5% | Hai chỉ tiêu số lượng, chương, lightmap và hai cấu hình hiệu năng |
| M5 · Sẵn sàng phát hành | 0,5 / 5 | 10% | Có kiểm tra giao diện đa ngôn ngữ, chưa chứng nhận hết |

Nếu chỉ xét M1–M3 thì trung bình là **76,4%**. Nếu cho phần đã làm dở từ 0,25 đến 0,75 điểm thay vì 0,5, kết quả toàn PC dao động khoảng **45–57%**. Khoảng này thể hiện độ nhạy với cách tính, không phải khoảng tin cậy thống kê.

## Chênh lệch ảnh hưởng trực tiếp đến người chơi

| Yêu cầu trong kế hoạch | Bằng chứng trong bản hiện tại | Cách nghiệm thu tiếp |
|---|---|---|
| 2.2 · Tự do mở toàn bộ hóa chất | [Bản đồ](ue5_smoke_report.json) có 19 chai và hũ. [Danh mục lõi](../ChemSimCore/data/reagents.json) có 47 mã, bao gồm cả các dạng dung dịch. Không thể suy ra 47 vật phẩm có thể cầm từ số mã. | Lập danh sách từng mã với cách tiếp cận trong phòng, đánh dấu nguyên liệu chỉ dùng cho mẫu và trạm. |
| 2.2 · Hoàn thành việc dễ để mở việc khó | [Menu](../UnrealProject/Source/ChemistryLabUE5/Private/LabMenuOverlay.cpp) chia nhánh, kiểm tra thiết bị. [StartContractOnVessel](../UnrealProject/Source/ChemistryLabUE5/Private/LabSimSubsystem.cpp) chưa kiểm tra chương hoặc hợp đồng tiên quyết. | Thử với hồ sơ trống và sau khi hoàn thành chương đầu. M2 đã tính phần thưởng, M4 chưa tính điểm chương. |
| 4.4 · Thu nhập, trợ cấp, phạt | [AwardContract](../UnrealProject/Source/ChemistryLabUE5/Private/LabProgress.cpp) cho 100 lần đầu, cộng 25 nếu an toàn và 25 khi đạt 95% độ tinh khiết. Làm lại được 45 hoặc 50 cho vụ axit khi dưới 50 tín dụng. Mỗi ba việc trừ 15, khám phá mới cộng 10. | Phân biệt thưởng gộp và tiền thực nhận sau trả nợ. Kiểm thử bằng hồ sơ đang nợ khi nhận trợ cấp. |
| 4.5 · Khám phá và thành tựu bền vững | [EvacuateIfNeeded](../UnrealProject/Source/ChemistryLabUE5/Private/LabProgress.cpp) xóa khám phá, thành tựu, đồ đã mua, kỷ lục và lưu ngay khi sức khỏe về 0 trong Sự nghiệp. Sổ tay dùng chung giữa các chế độ. | Ưu tiên quyết định phần tiến trình được giữ lại và báo rõ trước thao tác gây mất dữ liệu. |
| 4.6 · Đa ngôn ngữ | [Hợp đồng](../ChemSimCore/data/contracts.json) cho phép nhập Fe³⁺. Tên viết bằng chữ cho vụ sắt chỉ có tiếng Anh và Việt. Cùng số khóa giao diện chưa bảo đảm người chơi gõ được mọi tên địa phương. | Thử đáp án đúng, sai, dấu và kiểu gõ ở cả 12 ngôn ngữ. |
| 4.6 · Đổi phím đầy đủ | [Nhân vật](../UnrealProject/Source/ChemistryLabUE5/Private/LabChemistCharacter.cpp) dành riêng Esc, Tab, L và F1, từ chối gán phím chuột và tay cầm. | Kiểm tra cả AZERTY và QWERTZ cùng thao tác nhập đáp án, mất tiêu điểm và quay lại. |

### Cách tự kiểm tra số liệu

Chạy `python UnrealProject/Scripts/audit_roadmap.py` trong `ue5_nextgen` sau khi duyệt ảnh. [Kết quả tính lại](roadmap_metrics.json) đối chiếu mã duy nhất, đồng bộ hai bản JSON, thứ tự 12 hợp đồng, tên dịch, các báo cáo gameplay, tỉ lệ ảnh và số đo FPS. Điểm cho các mục định tính dùng đánh giá thủ công bên dưới. Nếu chia đều từng đầu việc thay vì chia đều năm mốc, kết quả là 20,49/36, khoảng 57%. Mốc phát hành khi đó chỉ chiếm 5/36, nên bảng chính duy trì cách chia 20% mỗi mốc.

## M1 · Luồng chơi

- **4 mục hoạt động** gồm tiêu đề và sảnh 3D có Giảm chuyển động, điều hướng menu và quay lại, HUD ngữ cảnh và công thức, cụm cài đặt và lưu hồ sơ. [Luồng menu](../UnrealProject/Source/ChemistryLabUE5/Private/LabMenuOverlay.cpp) · [Hồ sơ](../UnrealProject/Source/ChemistryLabUE5/Private/LabProfile.cpp) · [Kiểm thử trong game](ue5_progress_report.json).
- **4 mục một phần** gồm màn tải, làm nóng shader, hướng dẫn ban đầu và âm thanh. [BeginLoading](../UnrealProject/Source/ChemistryLabUE5/Private/LabLocalizationSubsystem.cpp) theo dõi việc nạp tay và bảy âm thanh, chưa đo phần trăm toàn bản đồ. Thanh tiến trình chuyển sang trạng thái chạy vô định ở 0 và 100%. Chuyển sảnh sang chơi diễn ra trong cùng bản đồ, không chạy lại màn tải. [Phép đo cửa sổ](shipping_title.json) chỉ thấy hình đầu tiên sau 2,01–2,40 giây tính từ lệnh mở, không đủ để kết luận thời gian đen tuyệt đối. Có bật PSO, chưa có kiểm chứng hết giật trong 5 giây đầu. Có 20 bài minh họa, một chuỗi H₂O kiểm tra 5 bước, chưa có thử nghiệm người mới tự hoàn thành trong 3 phút. Có bốn kênh âm lượng và biến thiên cao độ tiếng bấm. Chưa đánh giá bằng tai khi nhiều hiệu ứng cùng phát.
- **Giới hạn** trong [nhân vật](../UnrealProject/Source/ChemistryLabUE5/Private/LabChemistCharacter.cpp) có 11 thao tác đổi phím. Tab, Esc, L, F1, chuột và con lăn vẫn cố định. “Tiếp tục” lưu chế độ, thiết bị, kho và tiến trình. Mẫu trong bình, đồ trong ngăn và vị trí từng vật chưa được khôi phục sau thoát. Lưu cảnh đầy đủ là phần mở rộng đã nêu, không tính thành một lỗi hồ sơ v2.

## M2 · Vòng lặp sự nghiệp

- **6 mục hoạt động** gồm thưởng và phí, trợ cấp lúc cạn tiền, cửa hàng, lưu kho và quyền sở hữu, thành tựu, sức khỏe và sơ tán. Có **18 món** chia 6 hóa chất, 7 thiết bị và 5 bảo hộ. Hình là ảnh render tĩnh. [LabProgress](../UnrealProject/Source/ChemistryLabUE5/Private/LabProgress.cpp) có 38 mốc gồm cả 12 hợp đồng và nhiều nấc tiến độ. Đây không phải 38 thí nghiệm. Kiểm thử có giao dịch bị chặn khi mua trùng, nạp lại hồ sơ, nhận trợ cấp, trả nợ và kiểm tra không lặp thông báo.
- **2 mục một phần** gồm sổ tay và hậu quả của từng loại nguy hiểm. Sổ tay lưu và đánh số phương trình, chưa có mẫu số tổng số phản ứng khám phá được. [Lõi](../ChemSimCore/tests/tests.cpp) kiểm tra đủ 5 cờ. [HUD](../UnrealProject/Source/ChemistryLabUE5/Private/LabHudOverlay.cpp) có 5 nhãn và [bình](../UnrealProject/Source/ChemistryLabUE5/Private/LabVesselActor.cpp) bật âm báo khi có cờ. TrackRisks tính độc ngoài tủ hút và nóng, bắt lửa có đường xử lý riêng. Chưa có bằng chứng kiểm thử xuyên suốt hậu quả riêng với chất oxy hóa và ăn mòn.
- **Rủi ro trải nghiệm** khi thao tác thiếu bảo hộ trong Sự nghiệp, ProtectedAction có thể đặt sức khỏe về 0 ngay. EvacuateIfNeeded xóa cả sổ tay và thành tựu cùng tiến trình. Đây là quy tắc hiện hành của game. Cần chốt rõ quyền giữ khám phá dài hạn trước khi kết nối Steam. Đợt giao diện này giữ nguyên luật chơi.

## M3 · Thiết bị và hình ảnh

- **5 nhóm hoạt động** gồm cân 0,001 g, bếp khuấy, phễu có lớp lọc và bình hứng, giá 4 ống 20 mL, ống đong 100 mL. [Thử gameplay](ue5_progress_report.json) · [Bàn lọc](VisualReview/34_Gravity_Filter.png) · [Máy đo màu](VisualReview/33_FilterStation.png). Lọc đã thu cặn trong nhiệm vụ CaCO₃, chưa mô phỏng thời gian sấy hay thay giấy riêng. Ống đong và bình vẫn gắn tại trạm.
- **2 mục một phần** gồm van và mở nắp, phân tích quang học. Van xoay 0–90°, nắp xoay rồi ẩn nhưng thiếu tay trái vặn nắp. Đã có số đo RGB, chưa có đồ thị theo bước sóng. Kính hiển vi vẽ minh họa, chưng cất dùng tách lý tưởng và nghiền mới hỗ trợ glucose.
- **2 mục thiếu** gồm AnimBlueprint chuyển tư thế trong 0,15–0,2 giây và emitter Niagara riêng. [Tay FPS](../UnrealProject/Source/ChemistryLabUE5/Private/LabHandIKSolverComponent.cpp) vẫn gọi PlayAnimation. [Script dựng map](../UnrealProject/Scripts/ue5_build_playable_lab.py) sao chép mẫu Niagara. Ảnh 03 của ReviewFrame gán tham số vật liệu để so hình ảnh lặp lại trong Editor. Nó không kiểm tra chuỗi từ liều lượng tới màu phản ứng. Không thấy nhánh tạo ảnh này trong Shipping vì được giới hạn bằng WITH_EDITOR.

## M4 · Khoảng thiếu để đạt Early Access

- [47 thuốc thử](../ChemSimCore/data/reagents.json) còn thiếu **33**. Trong phòng có 19 chai hoặc hũ. Sáu món hóa chất trong shop là phần bán theo gói, không đại diện cho toàn bộ cơ sở dữ liệu. [12 hợp đồng](../ChemSimCore/data/contracts.json) gồm 3 điều tra và 9 tổng hợp, còn thiếu **18**. Chưa có cấu trúc 5 chương. Danh sách mã hợp đồng trong LabProgress được liệt kê cố định và dựa vào thứ tự 3 vụ đầu để phân nhóm. Cần đồng bộ khi thêm nội dung.
- Cấu hình cho phép static lighting, đèn chính được tạo kiểu Movable. Chưa tìm thấy dữ liệu bake cho bản đồ. DX11 trên RTX không chứng minh đạt 30–45 FPS trên iGPU ở 720p. [Đo High](benchmark_high.json) dùng cửa sổ 1920 × 1080 với tỷ lệ dựng hình 85% theo preset, DX12. Năm góc máy cố định, bỏ 120 khung đầu mỗi góc, đo 300 khoảng thời gian giữa các tick. Đây là phép đo Development tắt âm thanh, không phải kiểm thử toàn bộ hành trình Shipping.

### Kết quả RTX 3050 Laptop 6 GB

**Không góc nào đạt 60 FPS.** [Lượt đầu](benchmark_high_diagonal_first.json) đạt 42,97–57,25 FPS. [Lượt lặp lại](benchmark_high.json) đạt 42,73–57,25 FPS. [Bộ đo cũ](benchmark_high_before_diagonal.json) thấp hơn, 30,17–36,70 FPS. Chưa kiểm soát được tải nền, nhiệt độ và nguồn điện giữa các phiên nên chưa xác định nguyên nhân chênh lệch. Cận cảnh dụng cụ chậm nhất. Ưu tiên đo chi phí kính trong suốt, bóng và Lumen riêng rẽ trước khi sửa. Số liệu hiện tại chưa xác định được nguyên nhân.

| Cảnh | FPS trung bình | P95 thời gian khung, ms |
|---|---:|---:|
| [Toàn phòng](VisualReview/HighBenchmark/01_Lab_Overview.png) | 57.25 | 18.43 |
| [Bình trên bàn](VisualReview/HighBenchmark/02_Bench_Glassware_Labels.png) | 42.73 | 24.88 |
| [Hiệu ứng dựng sẵn](VisualReview/HighBenchmark/03_Reaction_Color_Plume_Flame.png) | 48.49 | 21.92 |
| [Góc nhìn cầm chai](VisualReview/HighBenchmark/04_FPS_Hands_View.png) | 51.92 | 20.34 |
| [Góc nhìn có HUD](VisualReview/HighBenchmark/05_HUD_And_Menu.png) | 52.53 | 20.57 |

## Soát lại các mục từng ghi “Đạt”

| Yêu cầu | Bằng chứng và phần cần kiểm tra tiếp |
|---|---|
| Mục 3.1 · Tay FPS | [FBX](../ArtPipeline/ue5_art_audit_report.json) 43 xương, 72.384 tam giác, không trùng UV, sai số trọng số 1,04 × 10⁻⁷, tỷ lệ biến dạng 0,793 vượt 0,75. [Ảnh cầm chai](VisualReview/04_FPS_Hands_View.png) cho thấy găng khá phẳng, các ngón thiếu phân tách. Chưa có chuỗi đo góc tay dưới 5° trong 49 khung. Không xác nhận chất lượng cầm nắm chỉ nhờ số xương. |
| Mục 3.1 · Giảm chuyển động | Có Slerp, tắt bob và sway, giới hạn rót 12° dưới ngưỡng 15°. Chưa có video hoặc log đo liên tục 5 giây ở mọi dụng cụ. |
| Mục 3.2 · Nhãn và quang học | [Ảnh bàn](VisualReview/02_Bench_Glassware_Labels.png) có một số nhãn bị vật phía trước che. 19 PNG hợp lệ không chứng minh đọc đủ 19 nhãn từ mọi góc. Chưa có loạt ảnh ôm thành bình ở toàn dải 10–250 mL. |
| Mục 3.2 · Vật liệu | [Bản đồ](ue5_import_report.json) có 64 vật liệu, 24 texture nhập trong danh sách chính, 4 hoạt ảnh. Con số 49 vật liệu thuộc bản nền. |
| Mục 3.3 · Độ sáng | [Ảnh cài đặt cũ](VisualReview/BeforeSplit/06_Menu_Open.png) đạt 235,03/255, vượt khoảng 85–135 của bộ sáu ảnh. [Kết quả sau khi tách nền](global_release_checklist.md) đo lại từng ảnh. Đây là trung bình ảnh số, không phải độ sáng vật lý của màn hình. |
| Mục 3.4 · Vật lý | [Map smoke](ue5_smoke_report.json) có 16 bình và 32 dụng cụ gồm 19 chai, 138 trạm gồm 126 ngăn kéo. 192 điểm quanh đáy 48 vật nằm trong sai số 0,05 cm. Tâm giá bình cầu có lỗ nên tia đi qua. Đã kiểm tra chống đặt hụt cạnh, chưa có bằng chứng lặp 10 lần cho từng vật trên mọi mặt đỡ. |
| Mục 4.6 · Ngôn ngữ | 12 bộ có đúng 229 khóa, đủ tên 12 hợp đồng và không có ký tự thay thế Unicode. Các dấu hỏi ở ba vụ điều tra là dấu câu thật. Cần đọc bản dịch và thử nhập đáp án từng ngôn ngữ. |
| Mục 5 · QA | [49/49 bài lõi](chemsim_tests.txt) và chương trình ABI thành công. Báo cáo nhập bản đồ có danh sách cảnh báo rỗng. Log công cụ vẫn có cảnh báo plugin Fab và API cũ. Số liệu v0.2 trong README gốc và phần 1.1 là mốc lịch sử. |

## M5 · Phát hành

- **Một phần** ở mục đa ngôn ngữ. [Kiểm thử ảnh](ui_review_checks.json) đã mở rộng từ 15 lên 37 cấu hình. Có đủ 36 tổ hợp ngôn ngữ × tỉ lệ và một bộ 1080p tiếng Việt. Bài thử 16:10 dùng 1280 × 800, chưa thử riêng 1920 × 1200. Cùng số khóa và không có lỗi glyph trong log chưa chứng minh mọi câu đều vừa khung hoặc được dịch đúng.
- **Bốn mục chưa đạt** gồm Steamworks (thành tựu, Cloud, Rich Presence), ký số bản game, phát hành Demo và phát hành Early Access. Không thấy tích hợp Steamworks trong mã dự án hay cấu hình hoạt động. Hai EXE đều trả NotSigned khi kiểm tra Authenticode. Không có bằng chứng phát hành trong kho. [SHA-256](SHA256.txt) kiểm tra tính toàn vẹn tệp, không thay thế chữ ký nhà phát hành.

## Thứ tự đề xuất

1. Chốt hiệu năng trên laptop trước khi tăng chi phí Niagara. Đo thêm bản Shipping có âm thanh, cả khi người chơi di chuyển và có nhiều bình hoạt động. Thử máy iGPU thật, đối chiếu từng góc với High.
2. Làm thử một chương trọn vẹn. Bổ sung nhiệm vụ hướng dẫn có chấm bước và làm rõ hậu quả mất tiến trình. Sau đó mở rộng danh mục lên 80/30, kiểm tra từng nhiệm vụ từ hồ sơ mới.
3. Hoàn thiện tay trái, chuyển tư thế, hiệu ứng, đo phổ. Kiểm chứng phản ứng thực thay cho việc chỉ đánh giá ảnh dàn dựng. Duyệt bản dịch và kiểm tra bàn phím, chuột trên 36 tổ hợp giao diện trước khi xác nhận M5.

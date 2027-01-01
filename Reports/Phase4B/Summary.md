# Phase 4B · Chemistry Lab 3D · Win64 Shipping RC

**28/12/2026 · Đạt các mốc RC trên máy kiểm thử.** Shipping đạt 5/5 góc High DX12 1080p từ 60 FPS. Hai chế độ đồ họa nạp đủ 91 thuốc thử, 30 hợp đồng và 12 ngôn ngữ. Không phát hiện lỗi chữ nghiêm trọng trong 36 tổ hợp DX12 và 12 tổ hợp bổ sung ở Potato 720p.

[Ảnh và số đo offline](index.html) · [Thư mục Windows](../../Builds/Windows-x64/Windows/) · [SHA-256](../SHA256.txt) · [Kiểm tra gói](ShippingVerify.json)

## Gói phát hành

- 904.686.357 byte (862,8 MiB), 32 tệp, gồm cả PDB phục vụ gỡ lỗi. Dùng [Ultra DX12](../../Builds/Windows-x64/Windows/Play_Ultra_DX12.cmd) hoặc [Potato DX11](../../Builds/Windows-x64/Windows/Play_Potato_DX11.cmd). Giữ nguyên cấu trúc thư mục.
- [BuildCookRun](Package.log) dùng Shipping Win64, pak nén và IoStore. Còn 101,03 GiB trước khi cook. Cook báo 0 lỗi, 0 cảnh báo. UBT có thông báo về cấu hình UBA cũ và phụ thuộc ToolsetRegistry của Fab. Đã sửa bootstrap, đối chiếu 60 ảnh danh mục và băm lại toàn bộ tệp sau khi chạy thử.
- UnrealPak trích xuất `reagents.json`, `contracts.json` và `localization.json` khớp từng byte với nguồn. Không có bản rời trong thư mục phát hành. Shipping đọc UFS từ `Content/Data` rồi gọi `chemsim_create_from_memory`. Editor ưu tiên danh mục phát triển. Pak không mã hóa nên người có công cụ phù hợp vẫn trích xuất được dữ liệu.
- [Launcher](Bootstrap.json) mở ở chế độ cửa sổ, chạy 62,25 giây trên Potato và 24,37 giây trên Ultra rồi nhận WM_CLOSE và thoát mã 0. Kiểm tra bổ sung trong lượt ma trận trả lời 43/43 tín hiệu ở [DX11](Heartbeat_1280x720.json) và 43/43 ở [DX12](Heartbeat_1920x1080.json). Không ghi nhận crash hay lỗi nghiêm trọng. Shipping tắt nhật ký UE thông thường, phép kiểm dùng mã thoát, CrashContext, trạng thái cửa sổ và dữ liệu đo của game.
- Hai lượt chạy trực tiếp tệp Shipping [DX12](dx12_1920x1080_vi.json) và [DX11](dx11_1280x720_vi.json) dùng hồ sơ tạm, 42 ảnh mỗi lượt. Kịch bản gọi giao diện thật qua Title, Sandbox, Shop, Settings, năm chương, Endless Forensic Dispatch, UV–Vis (371 điểm) và chuẩn độ (401 điểm). Không mô phỏng thao tác chuột trên mọi nút.

## Hiệu năng

RTX 3050 Laptop 6 GB, High DX12, đầu ra 1920 × 1080, TAAU 85%, tắt VSync và âm thanh. Mỗi góc bỏ 120 khung khởi động rồi đo 300 khoảng thời gian giữa các Tick trước khi chụp PNG. Các giá trị dưới đây là FPS theo góc, p95 và thời gian dài nhất của một khung Shipping. Trung bình năm góc là **96,09 FPS Development** và **108,39 FPS Shipping**.

| Góc | Dev 4A | Dev 4B | Shipping 4B | p95 (ms) | Max (ms) |
|---|---:|---:|---:|---:|---:|
| Toàn cảnh | 107,21 | 106,01 | 118,69 | 9,51 | 11,82 |
| Bàn và nhãn | 95,92 | 94,54 | 108,00 | 10,49 | 12,63 |
| Phản ứng và lửa | 98,88 | 95,70 | 108,91 | 10,34 | 12,08 |
| Tay cầm chai | 93,73 | 91,72 | 105,76 | 10,84 | 12,55 |
| HUD | 93,48 | 92,47 | 100,61 | 11,04 | 12,50 |

[Kết quả](BenchmarkAfter.json) · [So sánh](Comparison.json) · [Tải trước Shipping](ShippingPreflight.json) · [Tải trước Development](DevelopmentPreflight.json)

Góc 03 dùng mẫu quang học cố định với Niagara hoạt động. Development giảm 3,18 FPS tại góc này so với 4A. Các lượt chạy khác thời điểm nên không thể quy toàn bộ chênh lệch cho VFX. Ảnh cận cảnh phản ứng bên dưới dùng dữ liệu ChemSimCore.

Đã lưu [lượt đầu](DevelopmentWarmRun.json) và [lượt GPU chia tải](DevelopmentSharedGPU.json). Khi tải nền trước khi mở game là 62%, Development chỉ đạt 45,48–71,66 FPS. Lượt đối chiếu chính bắt đầu sau năm mẫu liên tiếp có tải ≤20% hoặc xung ≤600 MHz và công suất dưới 12 W. Đây là phép đo theo tuyến cố định trên một máy, không bảo đảm FPS với các ứng dụng khác chạy nặng hoặc trên iGPU.

## Hiệu ứng, thao tác và âm thanh

- [Niagara và tay](VfxAnimCheck.json) ghi nhận cả thông số emitter và mẫu màu trên ảnh. Khi bật hút, phần trên luồng NO₂ lệch thêm 75,26 px về trái ở DX12 và 70,82 px ở DX11 so với chân luồng. Đo trọng tâm sắc nâu ở hai dải cao trong ảnh. Bình rỗng tắt emitter, tốc độ phát bằng 0. Khói giảm từ 26 xuống 8 hạt/giây ở Potato.
- Bọt O₂ trong mẫu xúc tác giảm từ 21,70 xuống 8,68 hạt/giây. Tia Na vàng cam và K tím hồng có xung 480 ms. Giảm chuyển động thu hẹp tia và ổn định lửa. Bảy màu viền lửa phân biệt được trong cả hai chế độ. Bọt và sương nhạt hơn ở Potato.
- Hơi nước trong ảnh là sương ở 97,792 °C. Lõi kiểm tra riêng sủi bọt ở 100 °C, không thay đổi khối lượng nước. Ngưỡng kiểm tra sương theo lõi là trên 92 °C. Cũng có ảnh Cl₂ và NH₃.
- Bốn pose dùng crossfade C++ 180 ms, tức thì khi giảm chuyển động. Tay trái tiếp cận nắp trong 200 ms, phát SFX_CapUnscrew khi chạm rồi nhấc và thu tay. Kiểm tra socket tool_grip_r, chai, hũ và van burette bằng ảnh theo pha. Ảnh tĩnh không chứng minh tiếp xúc ở mọi khung hình.
- Nhãn AU và pH dịch lên 5 px. Hạt BenchSlate mịn hơn và giảm tương phản. Xem nhóm Đồ thị và khay trong báo cáo.
- [19 WAV](Audio.json) và [thử lưu rồi khởi động lại](SettingsRestart.json) cho bốn thanh Master, Lab SFX, Ambience, UI và bốn nút tắt tiếng. Cảnh báo dùng kênh SFX và chịu Master/Mute. Khi có nguy hiểm, tín hiệu cảnh báo cao hơn tiếng rót 9,81 dB RMS theo gain mặc định từng nguồn. Chưa đo bản trộn đầu ra hay độ trễ loa.

## Giao diện và kiểm thử

- [Ma trận](LocaleMatrix36.json) gồm 432 ảnh DX12 và 144 ảnh DX11. Mỗi tổ hợp có 12 màn hình. Đã kiểm tra 4.884 bản dịch, [bảng mã phông](Glyphs.json) và 21.396 lượt đo nhãn Slate trong menu. HUD được xem trên ảnh. Cả 6 cảnh báo kích thước đều là xuống dòng hợp lệ ở chương 1. Danh sách dài dùng thanh cuộn.
- [Đối chiếu trực quan](ReviewNotes.json) bao gồm ảnh đại diện mỗi tổ hợp, ảnh gốc các vùng cảnh báo và 738 vùng chữ khác nhau sau khi lọc 1.297 kết quả [dò hình chữ nhật](GlyphScreen.json). Không phát hiện tofu hay cắt chữ nghiêm trọng. Không đọc thủ công từng ký tự trong mọi ảnh. [Edge offline](Dashboard.json) kiểm tra 576 liên kết, 18 cách chọn nhóm ảnh và ba chiều rộng.
- [ChemSimCore](Core.log) Release MSVC 14.38 /MD đạt 66/66 bài, 12.918 phép kiểm. [C99](Abi.json) giữ 42 hàm cũ, thêm hàm nạp bộ nhớ và hàm lấy xung phản ứng độc lập với thành tựu. [Hồi quy 4A](Regression.json) đã chạy 30 hợp đồng trước khi bổ sung bài thứ 66 về sương.
- [Blender 5.2](Assets.json), [scaffold](Scaffold.log), [Editor](EditorResume.log), [map](MapDiagnostics.json), [smoke](Smoke.json), [gameplay](Gameplay.json) và [hồi quy Phase 3](Phase3Regression.json) đều đạt. Map ghi UE5_PLAYABLE_LAB_PASS. Nhật ký Editor có cảnh báo FBX dùng pose khung 0 và glyph chỉ số dưới trong lúc nhập. Đã kiểm tra riêng rig 43 xương và ảnh giao diện Shipping.

Đây là mô phỏng giáo dục và giải trí. Không dùng làm hướng dẫn thực hành hay an toàn phòng thí nghiệm.

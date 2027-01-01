# Chemistry Lab • Unreal Engine 5.9

Dự án chạy bản đồ `L_ChemistryLab` với Slate Vector UI, 12 ngôn ngữ và lõi `ChemSimCore` (C++20 / C99 ABI).

- **Tổng quan & Quick Start:** [../README.md](../README.md)
- **Hướng dẫn chơi chi tiết:** [../docs/GAMEPLAY_GUIDE.md](../docs/GAMEPLAY_GUIDE.md)
- **Quy trình Build, QA & Đóng gói Shipping:** [../docs/BUILD_AND_RELEASE.md](../docs/BUILD_AND_RELEASE.md)
- **Lộ trình & Tiêu chuẩn nghiệm thu:** [../ROADMAP_AND_SPEC.md](../ROADMAP_AND_SPEC.md)

`Potato.cmd` khởi chạy bản Editor ở chế độ game DX11. Để chơi bản đóng gói độc lập, chạy `Play_Ultra_DX12.cmd` hoặc `Play_Potato_DX11.cmd` trong `../Builds/Demo_Win64/Windows` hoặc `../Builds/Full_Win64/Windows`.

<details>
<summary>Ghi chú dựng khung UE 5.5 trước đây, chỉ để tham khảo</summary>


Đây là khung dự án C++. Bản đồ Entry trống để kiểm tra khởi động. Chưa có bản đồ phòng thí nghiệm, tài sản .uasset, phông chữ hay bản dịch. Tên nhà phát hành tạm thời là Chemistry Lab Studio.

## 1. Mở dự án

1. Cài UE 5.5 và Visual Studio 2022 với Game development with C++, MSVC v143 và Windows SDK.
2. Để chạy mô phỏng, đặt thư viện tĩnh x64 MSVC Release /MD tại `../ChemSimCore/lib/Win64/ChemSimCore.lib`. Giữ `../ChemSimCore/include/chemsim/chemsim_c_api.h` và `../ChemSimCore/data/` cùng phiên bản. UBT sao chép dữ liệu sang ChemSimData dưới dạng NonUFS. Khi thiếu .lib, dự án biên dịch với LAB_NATIVE=0 và các bình báo INDEX_NONE. Tạo lại project files và build lại sau khi bổ sung thư viện.
3. Chạy `python.exe validate_ue5_scaffold.py`. Nhấp phải ChemistryLabUE5.uproject → Generate Visual Studio project files. Mở .sln, build Development Editor / Win64 rồi mở .uproject. Chờ biên dịch shader lần đầu.
4. Tạo Basic Level có sàn, PlayerStart và đèn. Lưu /Game/Maps/Lab. Chọn bản đồ này cho Editor Startup Map và Game Default Map trong Maps & Modes. Tắt World Partition cho bản đồ dùng lightmap.

## 2. Tay, dụng cụ và thao tác

- Import `../ArtPipeline/Exports/SK_ChemistArms_UE5.fbx` dưới dạng Skeletal Mesh. Import `SM_LabGlasswareAndTools_UE5.fbx` cùng thư mục dưới dạng Static Mesh, bỏ Combine Meshes. Kiểm tra 1 UU = 1 cm, scale 1 và collision đơn giản cho vật cầm, nắp và bình.
- Tạo Blueprint con LabChemistCharacter, gán mesh Arms và Anim Blueprint. Đặt Blueprint này làm Default Pawn trong Blueprint con LabGameMode rồi chọn GameMode cho level.
- Tạo Input Mapping Context và gán 7 Input Action vào pawn. Move và Look dùng Axis2D, Flow dùng Axis1D cho con lăn, Grab/Uncap/Dose/Inspect dùng Bool. Đặt tên Player Mappable riêng cho từng phím, đăng ký context với Enhanced Input User Settings và dùng MapPlayerKey/SaveSettings cho menu đổi phím. Inspect chỉ hoạt động khi giữ. Bật ReducedMotion để chuyển tức thì.
- Tạo Blueprint con LabDirectToolActor, chọn Kind, Chemical theo ID của core và gán Body. Thêm socket tool_grip_r và cap trên Body, gán SM_Cap_* cho Cap nếu có. Trên Glass của LabVesselActor thêm vessel_cradle_l và mouth. Cho Glass và Body chặn Visibility. AnimGraph đọc Hands.Right/Left trong Component Space cho hai nút Two Bone IK, dùng bGrip/bCradle làm alpha và đặt hướng khuỷu tay theo rig.
- Nhắm ở khoảng cách tối đa 110 cm, Grab, Uncap rồi nhắm bình. Bấm Dose trên burette cho 0,05 mL, giữ quá 0,25 giây để chảy liên tục. Flow điều chỉnh mL/s. Đèn dùng W, chất rắn dùng g. Mỗi bình có một simulator riêng dùng chỉ số 0. Bool của thao tác cho biết đã gửi lệnh, chưa diễn giải mã trả về của core.
- ChaosSandbox mở sẵn. Gọi BeginContract với Forensic và ID cần nhận diện hoặc Synthesis và phương trình UTF-8 cần đạt. Submit so khớp chính xác, tính điểm một lần. Nối HazardChanged với phản hồi HUD, thông gió và hậu quả trong game.

## 3. Vật liệu và hiệu ứng

1. Gán mesh chất lỏng cho Fluid, material slot 0. Tạo tham số trùng tên trong LabLiquidOpticalComponent.cpp. Không chuẩn hóa AbsorbanceRGB. Đổi tọa độ local cm sang m, trục Z hướng lên, gốc ở tâm đáy. Tính chiều cao từ LiquidVolumeLitres và hình học bình.
2. Trong Include File Paths của Custom node thêm `/Lab/LabBeerLambertRefraction.ush`. Dùng `return LabExit(P,D,R0,R1,H);` với P nằm trong chất lỏng và D chuẩn hóa. Trụ có R0 = R1. Với SM6, nối LabLayers, LabSnellOffset, LabTyndall và LabSilverWall vào vật liệu Substrate trong suốt. Meniscus dùng xấp xỉ chiều cao cục bộ. Dùng FeatureLevelSwitch cho ES3_1 và QualitySwitch cho Low để chỉ chạy LabFast một lượt. Chuẩn bị biến thể Thin Translucent cho SM5. Substrate là thiết lập biên dịch shader toàn dự án.
3. Gán Niagara System cho Plume. Tạo User.GasPlumeRGB, GasPlumeOpacity, BubbleRateHz, TemperatureC và FastPath theo kiểu trong C++. Dùng màu khí từ core tại miệng bình cho NO → NO₂. Chỉ bật mô phỏng Niagara Fluids ở Ultra, dùng sprite ở cấu hình thấp.

## 4. Kiểm tra đồ họa

- RTX 3050 6 GB dùng pool texture 1500 MB, Lumen phần mềm. Dùng Balanced khi chỉnh cảnh nặng. Kiểm tra bằng `stat streaming`, `stat unit` và `stat gpu` trong Standalone.
- Để bake, chạy Editor DX12 với ray tracing bật, đặt GI None, đèn Static hoặc Stationary, kiểm tra UV lightmap, bỏ Force No Precomputed Lighting. Mở Build → GPU Lightmass, bake và lưu dữ liệu ánh sáng. Bật lại Lumen cho High. DX11 chỉ đọc kết quả bake.
- Nhấp đúp Potato.cmd sau khi build Editor. Sửa đường dẫn UE nếu cài ở ổ khác. So sánh với `UnrealEditor.exe ChemistryLabUE5.uproject -game -dx12 -LabUltra` từ thư mục dự án với UnrealEditor.exe trong PATH. Bản đóng gói dùng các cờ tương tự với file .exe của game.
- ApplyTier thay đổi chất lượng trực tiếp. Khi bRestartForRHI bật, khởi động lại với -dx11 hoặc -dx12. SetResolutionPercent giới hạn 50–100%. Thử 55, 60, 67 với TSR, kiểm tra kích thước render thật bằng GPU Visualizer. 60 FPS là mục tiêu 16,67 ms mỗi khung hình, cần đo trên máy thật.

## 5. UMG và phát hành

Import các họ Noto liệt kê ở [LabTypography] trong DefaultGame.ini cùng giấy phép. Tạo Composite Font F_LabSDF với fallback theo văn tự, bật rasterization MSDF và tạo bảng RichTextBlockRow DT_Equation với Default và phase nhỏ hơn. Gán trực tiếp trong widget theo đường dẫn cấu hình. Xếp Left và Right hai bên Vertical Box gồm Above, Arrow, Below. Nhập điện tích theo dạng Fe^3+ hoặc SO4^{2-}, tách dấu cộng giữa các chất bằng khoảng trắng.

Tạo Localization Target Game cho 12 culture trong CulturesToStage, dịch FText, giữ nguyên công thức. Kiểm tra ⇌, chỉ số, tiếng Việt và CJK ở 16:9, 16:10 và 21:9. Trước khi phát hành Steam, thay tên studio nếu cần, kiểm tra cook font, dữ liệu ChemSimData, bản dịch và cấu hình depot/App ID riêng.

</details>

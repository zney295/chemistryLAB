# Chemistry Lab 3D

[![Deploy docs to GitHub Pages](https://github.com/psy-zney/chemistryLAB/actions/workflows/deploy-docs-pages.yml/badge.svg)](https://github.com/psy-zney/chemistryLAB/actions/workflows/deploy-docs-pages.yml)

**Chemistry Lab 3D** là game mô phỏng phòng thí nghiệm hóa học góc nhìn thứ nhất (First-Person 3D) ưu tiên **Windows PC** trên **Unreal Engine 5.9**, sử dụng lõi mô phỏng hóa học độc lập nền tảng **C++20 / C99 ABI (`ChemSimCore`)**, hỗ trợ cả đồ họa cao cấp **Ultra DX12 Lumen** lẫn chế độ máy yếu **Potato DX11**, và sẵn sàng kiến trúc để mở rộng lên **Mobile** ở giai đoạn sau.

> Sản phẩm được xây dựng cho mục đích giáo dục và giải trí mô phỏng khoa học, **không** phải tài liệu hướng dẫn vận hành hay an toàn phòng thí nghiệm ngoài đời thực.

![Chemistry Lab 3D — UE 5.9 First-Person View](ue5_nextgen/Reports/VisualReview/05_HUD_And_Menu.png)

## Tài liệu đọc trước

- **Kế hoạch tầm nhìn gần/xa, đặc tả kỹ thuật & tiêu chí kiểm tra:** [ue5_nextgen/ROADMAP_AND_SPEC.md](ue5_nextgen/ROADMAP_AND_SPEC.md)
- **Hướng dẫn nhanh nhánh UE 5.9:** [ue5_nextgen/README.md](ue5_nextgen/README.md)
- **Quy tắc vận hành cho Coding Agents:** [AGENTS.md](AGENTS.md)
- **Báo cáo đóng gói & kiểm thử mới nhất:** [ue5_nextgen/Reports/global_release_checklist.md](ue5_nextgen/Reports/global_release_checklist.md)

## Tính năng đã triển khai (UE 5.9 Vertical Slice v0.2)

- **Lõi mô phỏng `ChemSimCore` (C++20 + C99 ABI):**
  - 47 thuốc thử với nồng độ dung dịch thương mại thực (`HCl 37%`, `NH₃ 25%`, `HNO₃ 68%`, `H₂O₂ 30%`, `H₂SO₄ 98%`).
  - Động học phản ứng liên tục & chuẩn độ từng giọt (`0.05 mL`), giải cân bằng điện tích pH, nhiệt lượng kế tỏa/thu nhiệt (`Na`/`K` + `H₂O`, `NH₄NO₃` lạnh `< 10°C`), mưa vàng `PbI₂`, xúc tác phun bọt `H₂O₂ + KI`, gương bạc Tollens, khí nâu `NO₂`, 4 chất chỉ thị pH và 7 màu thử lửa ion kim loại.
  - 6 hợp đồng Career (`3 Forensic` mẫu ẩn + `3 Synthesis` tổng hợp định lượng), **15 hàm C99 ABI**, **29/29 unit test (781/781 assertions) PASS**.
- **Đồ họa, Dựng hình & Hoạt ảnh (Blender 5.2 → UE 5.9):**
  - Tay nhà hóa học 43 xương (`72,384` tris) với 4 animation đơn take bất đối xứng, cầm chắc chai qua socket `tool_grip_r`, nghiêng rót bằng Quaternion, walk-bob/look-sway (tắt khi bật `Reduced Motion`).
  - Đủ loại bình & dụng cụ: 2 bình Erlenmeyer 250 mL, 1 cốc Griffin Beaker 250 mL, chai trong nắp cobalt GL45, chai hổ phách nút mài, hũ bột miệng rộng, lọ kim loại kiềm ngâm dầu (`Na`, `K`), pipette 10 mL, burette 50 mL, thìa/kẹp gắp, đèn Bunsen có vòng chỉnh gió, đầu dò pH kỹ thuật số.
  - 16 nhãn hóa chất `512×512` PNG có công thức Unicode & biểu tượng **GHS kim cương đỏ**; 49 vật liệu PBR nối đủ 22 texture phòng lab + 5 màn hình/bảng hiệu phát sáng (`AnalysisScreen`, `SkyWindow`, `ExitSign`, `HoodPanel`, `HotplateScreen`).
  - Shader quang học Beer–Lambert (`FillFraction` ôm sát thành nón), mesh kết tủa hình nón `SM_Flask250_PrecipitateLayer`, khói khí `PlumeMesh` & lửa Bunsen `FlameMesh` ăn theo màu phản ứng.
- **Giao diện, Âm thanh & Đa ngôn ngữ:**
  - **Slate Vector HUD** sắc nét (font TTF `Roboto + DroidSansFallback`), thanh phổ pH 0–14, công thức Unicode (`H₂O`, `Cu²⁺`, `⇌`, `→`), tự ẩn khi mở Menu.
  - **Slate Menu 4 tab**: `Play · Career` (Chaos Sandbox / Forensic / Synthesis), `Graphics` (4 tier `Ultra DX12 Lumen → Potato DX11` + slider `r.ScreenPercentage 50–100%` + `Reduced Motion`), `Audio · Language` (3 thanh âm lượng + **12 ngôn ngữ × 61 khóa**), `Key bindings` (đổi phím trực tiếp, hỗ trợ AZERTY/QWERTZ).
  - 10 clip WAV 44.1 kHz 16-bit mono loop mượt (rót nước, nhỏ giọt, sủi bọt, sôi, va kính, mở nắp, lửa Bunsen, pH beep, báo động, tiếng phòng lab).
- **Ảnh chụp GPU D3D12 thực tế (`1920×1080`):** xem trong [ue5_nextgen/Reports/VisualReview/](ue5_nextgen/Reports/VisualReview/) (`01_Lab_Overview.png` → `06_Menu_Open.png`).

## Cấu trúc thư mục

```text
chemistryLAB/
|-- ue5_nextgen/                     # NHÁNH PHÁT TRIỂN CHÍNH (UE 5.9 + ChemSimCore)
|   |-- ChemSimCore/                 # Lõi hóa học thuần C++20 + C99 ABI & unit tests
|   |-- ArtPipeline/                 # Script Blender 5.2, FBX, nhãn 512x512 GHS, audio WAV
|   |-- UnrealProject/               # Dự án UE 5.9 (C++20, Slate UI, Scripts, L_ChemistryLab)
|   |-- Builds/Windows-x64/Windows/  # Bản chạy độc lập Win64 Shipping (~886 MB)
|   |-- Reports/                     # 6 ảnh GPU D3D12, smoke report, SHA-256, release checklist
|   |-- ROADMAP_AND_SPEC.md          # Kế hoạch tầm nhìn gần/xa & tiêu chí kiểm tra
|   `-- README.md                    # Hướng dẫn nhanh nhánh UE 5.9
|-- Assets/                          # Bản Unity 6 cũ được giữ nguyên (ModernLabKit.fbx vẫn được tham chiếu)
|-- docs/                            # Tài liệu thiết kế cũ & bộ xem ma trận hóa học 2D/3D (GitHub Pages)
|-- AGENTS.md                        # Hướng dẫn vận hành cho Coding Agents (định hướng UE 5.9)
`-- README.md
```

## Chơi thử & Mở dự án

- **Chơi ngay bản đóng gói độc lập (Win64 Shipping):**
  - Máy có GPU rời (DX12): `ue5_nextgen/Builds/Windows-x64/Windows/Play_Ultra_DX12.cmd`
  - Máy cấu hình yếu / iGPU (DX11 Potato): `ue5_nextgen/Builds/Windows-x64/Windows/Play_Potato_DX11.cmd`
- **Mở chỉnh sửa trong Unreal Engine 5.9:** mở [ue5_nextgen/UnrealProject/ChemistryLabUE5.uproject](ue5_nextgen/UnrealProject/ChemistryLabUE5.uproject).

## Điều khiển mặc định (có thể đổi phím trong Menu)

```text
WASD          Di chuyển
Chuột         Nhìn xung quanh
E             Nhặt / đặt dụng cụ, tương tác trạm (Bồn rửa, Tủ hút, Bàn hợp đồng, Vòi sen)
Q             Mở / đậy nắp chai, hũ
LMB (Chuột trái)  Rót dung dịch / nhỏ giọt / xúc rắn / đốt đèn Bunsen
Cuộn chuột    Điều chỉnh lưu lượng rót (mL/s)
RMB (Chuột phải)  Giữ để phóng to quan sát cận cảnh
R             Rửa sạch bình đang nhìn
I             Chuyển chất chỉ thị pH (0–4)
V             Bật / tắt bảng thành phần chất trong bình
F             Bật / tắt quạt tủ hút (Fume Hood)
F1            Chuyển nhanh tier đồ họa
L             Chuyển nhanh ngôn ngữ VI / EN
Tab / Esc     Mở / đóng Menu (Chế độ chơi, Đồ họa, Âm thanh, 12 Ngôn ngữ, Đổi phím)
```

## Kiểm thử & Đóng gói (UE 5.9)

```powershell
# 1. Test lõi ChemSimCore (chạy từ ue5_nextgen/ChemSimCore)
Push-Location ue5_nextgen\ChemSimCore
.\build\msvc_win64\chemsim_tests.exe
.\build\msvc_win64\chemsim_abi.exe
Pop-Location

# 2. Kiểm tra Art & Scaffold UE 5.9
python ue5_nextgen\ArtPipeline\verify_ue5_assets.py
$env:PYTHONIOENCODING="utf-8"; python ue5_nextgen\UnrealProject\validate_ue5_scaffold.py

# 3. Biên dịch Editor, lắp map & chụp ảnh duyệt GPU (đóng UnrealEditor trước khi chạy)
& "C:\Users\admin\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" ChemistryLabUE5Editor Win64 Development -Project="$PWD\ue5_nextgen\UnrealProject\ChemistryLabUE5.uproject" -WaitMutex -FromMsBuild
powershell -ExecutionPolicy Bypass -File ue5_nextgen\UnrealProject\Scripts\Run_UE5_ImportAndBuildMap.ps1

# 4. Đóng gói Win64 Shipping Standalone
& "C:\Users\admin\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="$PWD\ue5_nextgen\UnrealProject\ChemistryLabUE5.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -cook -allmaps -build -stage -pak -archive -archivedirectory="$PWD\ue5_nextgen\Builds\Windows-x64"
python ue5_nextgen\UnrealProject\Scripts\repair_win64_bootstrap.py "ue5_nextgen\Builds\Windows-x64\Windows"
```

## Tài liệu tham chiếu & Bản Unity cũ (Archived)

- Trình khám phá ma trận ion 2D/3D trên GitHub Pages vẫn hoạt động tại [docs/chemistry/compound-matrix-2d.html](https://zney295.id.vn/chemistryLAB/docs/chemistry/compound-matrix-2d.html) và [docs/chemistry/compound-matrix-3d.html](https://zney295.id.vn/chemistryLAB/docs/chemistry/compound-matrix-3d.html).
- Dự án Unity `6000.5.3f1` cũ trong `Assets/ChemistryLab/` được giữ nguyên chỉ để tham chiếu và cung cấp nguồn `ModernLabKit.fbx` + texture môi trường; không tiếp tục phát triển tính năng mới trên nhánh Unity trừ khi được yêu cầu rõ.

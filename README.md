# Chemistry Lab 3D

**Mô phỏng phòng thí nghiệm hóa học 3D góc nhìn thứ nhất trên Unreal Engine 5.9 (C++20) với lõi tính toán hóa học độc lập `ChemSimCore` (C++20 / C99 ABI).**

> [!NOTE]
> **Miễn trừ giáo dục:** Đây là phần mềm mô phỏng hóa học phục vụ học tập và trải nghiệm tương tác — **không** phải hướng dẫn vận hành hay quy chuẩn an toàn cho phòng thí nghiệm thực tế.

---

## Cấu trúc nhánh GitHub

| Nhánh | Nội dung | Trạng thái |
|---|---|---|
| **`main`** | Dự án **Unreal Engine 5.9** độc lập ở thư mục gốc (`ChemSimCore`, `ArtPipeline`, `UnrealProject`, `docs`, `Reports`) | **Nhánh chính (Active)** |
| **`ue5`** | Đồng bộ trực tiếp với `main` (chỉ chứa UE 5.9, không phụ thuộc Unity) | **Active** |
| **`unity-mobile`** | Lưu trữ nguyên vẹn bản **Unity 6 (`Assets/ChemistryLab`)** cũ, tham chiếu ngược về `main` / `ue5` | Legacy / Tham chiếu |

---

## Tính năng chính

- **Lõi mô phỏng `ChemSimCore` thuần C++20 (50 hàm C99 ABI):**
  - Động học phản ứng liên tục, cân bằng điện tích pH, nhiệt lượng kế & sôi nước ổn định 100 °C, kết tủa tuần tự, thoát khí (kèm chuyển hóa `NO → NO₂` tại miệng bình), quang học **Beer–Lambert** 3 kênh RGB, phổ **UV–Vis** (`380–750 nm`), đường chuẩn độ pH, 7 màu thử lửa đèn Bunsen.
  - Danh mục **102 hóa chất** & **30 hợp đồng** chia làm 5 chương (Full) / **47 hóa chất** & **12 hợp đồng** Ch 1–2 (Demo).
  - Tách biệt hoàn toàn khỏi Unreal Engine để sẵn sàng chia sẻ cùng bản Mobile trong tương lai.
- **Tương tác vật lý phòng thí nghiệm 3D:**
  - Tay hóa học 43 xương (`tool_grip_r`), tháo/đóng nắp bằng tay trái (`Q`), nghiêng rót theo Quaternion, kiểm soát lưu lượng lỏng (`mL/s`) & định lượng bột (`0,05 g` / `0,001 g` trên cân phân tích).
  - Đầy đủ thiết bị: bình tam giác, cốc mỏ, ống đong, 4 ống nghiệm, burette có van xoay, pipet bầu, phễu lọc & kính hiển vi (`10×/40×/100×`), bộ sinh hàn chưng cất, cân phân tích, bếp khuấy từ, bộ thu khí trên chậu nước, tủ hút, bồn rửa, vòi sen khẩn cấp.
- **Chế độ chơi & Vòng lặp tiến trình:**
  - **Sự nghiệp (Quản lý phòng lab):** 30 hợp đồng 5 chương, quản lý tồn kho, tín dụng, phí duy trì, đồ bảo hộ 5 món, Sổ tay phương trình, 59 thành tựu (Full) / 38 (Demo).
  - **Giám định Vô tận (Endless Dispatch):** sinh mẫu ẩn theo seed, chấm điểm theo độ chính xác, tiết kiệm và an toàn.
  - **Phòng Đặc Biệt & Thử nghiệm Tự do:** mở sẵn thiết bị, dùng khoáng chất tự nhiên / vật tư không giới hạn, cùng **20 bài huấn luyện** tương tác.
  - **An toàn & Hậu quả:** cảnh báo `Toxic`, `Flammable`, `Oxidizer`, `Hot`, `Corrosive`, hỗ trợ chế độ **Lớp học** (tắt phạt) và **Khắc nghiệt (Hardcore)**.
- **Giao diện, Đa ngôn ngữ & Hiệu năng:**
  - Giao diện **Slate FreeType Vector** (Be Vietnam Pro + fallback đa chữ viết), hỗ trợ **12 ngôn ngữ** (`en`, `vi`, `zh-Hans`, `ja`, `ko`, `de`, `fr`, `es`, `pt-BR`, `ru`, `pl`, `tr`) × **551 khóa** (Full) / **514 khóa** (Demo), giữ nguyên ký hiệu hóa học phổ quát (`H₂O`, `Cu²⁺`, `⇌`, `→`).
  - Nhạc nền chuyển giữa sảnh, phòng lab yên tĩnh và tình huống căng thẳng. Có thể chỉnh riêng âm lượng **Nhạc nền** trong phần cài đặt âm thanh.
  - **4 mức đồ họa** từ **Ultra DX12 Lumen** xuống **Potato DX11** (`r.DynamicGlobalIlluminationMethod=0`, tùy chỉnh `r.ScreenPercentage`) và chế độ **Giảm chuyển động (Reduced Motion)**.

---

## Số liệu kiểm chứng · Mã nguồn `62f79e6` · 02/01/2027

| Hạng mục | Kết quả kiểm chứng | Nguồn |
|---|---|---|
| **Lõi `ChemSimCore` (MSVC 14.38 Release `/MD`)** | **92/92** test cases · **15,820** assertions PASS · C99 ABI PASS | [Bộ kiểm thử](ChemSimCore/tests/) |
| **Scaffold, ABI & Bản địa hóa** | **50** hàm ABI · **12** ngôn ngữ × **551** khóa Full / **514** khóa Demo · Font Việt PASS | [Scaffold](UnrealProject/validate_ue5_scaffold.py) · [Full](Reports/Waves/Shipping/FullVerify.json) · [Demo](Reports/Waves/Shipping/DemoVerify.json) |
| **Âm thanh Demo và Full** | Cả hai gói có đủ tài sản của **23 tệp WAV**, gồm **3 bản BGM stereo** và 20 âm thanh hiệu ứng, giao diện và môi trường | [Đối chiếu UFS](Reports/Waves/Shipping/AudioAssets.json) |
| **Development · High DX12 1080p, 85% (RTX 3050 Laptop 6 GB)** | **5/5 góc đạt ≥ 60 FPS và P95 ≤ 16,67 ms** · 92,90–110,14 FPS · P95 10,45–12,08 ms · Tắt âm thanh khi đo | [Số đo từng góc](Reports/benchmark_high.json) |
| **Shipping · High DX12 1080p, 85%** | Demo 100,25–122,00 FPS · Full 100,29–121,36 FPS · P95 cao nhất 11,42 ms trên cùng GPU | [Demo](Reports/Waves/Shipping/Phase5C_Demo_benchmark_dx12_1920x1080_vi_Final.json) · [Full](Reports/Waves/Shipping/Phase5C_Full_benchmark_dx12_1920x1080_vi_Final.json) |
| **Win64 Shipping** | Demo 615,27 MiB · Full 619,64 MiB · Mỗi gói có 30 tệp, chỉ mục và 5.302 mục trong `.pak` được mã hóa AES, không có JSON rời | [Kiểm tra Demo](Reports/Waves/Shipping/DemoVerify.json) · [Kiểm tra Full](Reports/Waves/Shipping/FullVerify.json) |
| **Kiểm tra tại thư mục phát hành** | Demo và Full đạt **4/4** lượt chạy Potato DX11 và Ultra DX12 · **60/60** tệp khớp SHA-256 | [Khởi chạy](Reports/shipping_smoke.json) · [Nghiệm thu](Reports/Waves/Shipping/Delivery.json) · [SHA-256](Reports/SHA256.txt) |

---

## Cấu trúc thư mục

| Thư mục / Tệp | Vai trò |
|---|---|
| [`ChemSimCore/`](ChemSimCore/) | Lõi mô phỏng hóa học thuần C++20 + C99 ABI (`include/`, `src/`, `data/`, `tests/`). |
| [`ArtPipeline/`](ArtPipeline/) | Script Blender 5.2, tài sản FBX/LOD1, nguồn môi trường `External/ModernLab/`, 102 nhãn GHS `1024×1024`, 107 ảnh danh mục và [23 tệp WAV](ArtPipeline/Exports/Audio/) gồm 3 bản nhạc nền stereo, 12 hiệu ứng, 7 âm thanh giao diện và 1 âm thanh môi trường. |
| [`UnrealProject/`](UnrealProject/) | Dự án Unreal Engine 5.9 (C++20, Slate UI, bản đồ `L_ChemistryLab`, script kiểm thử & đóng gói). |
| [`docs/`](docs/) | Tài liệu hướng dẫn chơi ([GAMEPLAY_GUIDE.md](docs/GAMEPLAY_GUIDE.md)) và quy trình build/đóng gói ([BUILD_AND_RELEASE.md](docs/BUILD_AND_RELEASE.md)). |
| [`Reports/`](Reports/) | Báo cáo benchmark, kiểm thử gameplay, kiểm tra gói Shipping và mã băm [SHA256.txt](Reports/SHA256.txt). |
| `Builds/` *(bị gitignore)* | Bản đóng gói độc lập cục bộ (`Demo_Win64/Windows`, `Full_Win64/Windows`). |
| [`ROADMAP_AND_SPEC.md`](ROADMAP_AND_SPEC.md) | Lộ trình phát triển chi tiết, đặc tả kỹ thuật và 6 cổng nghiệm thu. |
| [`DESIGN.md`](DESIGN.md) | Hệ thống màu sắc, typography và nguyên tắc thiết kế giao diện. |

---

## Chạy nhanh (Quick Start)

### 1. Chơi bản Win64 Shipping (khi đã đóng gói trong `Builds/`)

- **Demo:** chạy `Builds/Demo_Win64/Windows/Play_Ultra_DX12.cmd` hoặc `Play_Potato_DX11.cmd`
- **Full:** chạy `Builds/Full_Win64/Windows/Play_Ultra_DX12.cmd` hoặc `Play_Potato_DX11.cmd`

### 2. Dựng từ mã nguồn trên Windows (MSVC 14.38 + Unreal Engine 5.9)

```bat
:: 1) Dựng lõi ChemSimCore (Release /MD) trong cmd.exe
cd ChemSimCore
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.38
cmake -S . -B build/msvc_win64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
cmake --build build/msvc_win64 -j 4
ctest --test-dir build/msvc_win64 --output-on-failure
if not exist lib\Win64 mkdir lib\Win64
copy /Y build\msvc_win64\ChemSimCore.lib lib\Win64\ChemSimCore.lib
```

```powershell
# 2) Biên dịch UE 5.9 Editor trong PowerShell (đóng hết UnrealEditor trước khi build)
& "$HOME/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" ChemistryLabUE5Editor Win64 Development -Project="$PWD/UnrealProject/ChemistryLabUE5.uproject" -WaitMutex -FromMsBuild
```

Sau đó mở `UnrealProject/ChemistryLabUE5.uproject` bằng Unreal Engine 5.9. Xem quy trình đầy đủ (tái tạo art Blender, 6 cổng QA, đóng gói Shipping Demo/Full) tại [docs/BUILD_AND_RELEASE.md](docs/BUILD_AND_RELEASE.md).

---

## Bàn thí nghiệm và tủ hóa chất

Bàn chính chỉ bày bình và dụng cụ. Nhấn `C` để mở tủ hoặc nhấn `E` vào khay cạnh tủ. Tìm theo công thức, chẳng hạn `CuSO4`. Tủ đưa hũ vào tay trống hoặc đổi chai đang cầm. Khi tay đang cầm dụng cụ, lấy hóa chất ở khay bên. Có thể trả một chai hoặc thu lại toàn bộ chai lọ từ giao diện tủ.

Bản Full có 81 hũ chất rắn, hai hũ Na và K, 16 chai trong và ba chai hổ phách. CuSO₄, NaOH, FeCl₃, KMnO₄, I₂ và C₆H₅OH mang nhãn `(s)` và được định lượng theo gam. Trong mô phỏng, thêm nước vào bình trước hoặc sau chất rắn để theo dõi quá trình hòa tan. Buret, pipet chia độ và kẹp gắp mẫu đều bắt đầu trống.

## Điều khiển cốt lõi

| Phím / Thao tác | Chức năng |
|---|---|
| `W A S D` + Chuột | Di chuyển và quan sát trong phòng thí nghiệm |
| `C` | Mở tủ hóa chất, lấy, đổi hoặc trả chai lọ |
| `E` | Cầm / đặt dụng cụ, mở ngăn kéo, cửa sân, máy tính, bật/tắt thiết bị |
| `Shift + E` | Nhấc cốc rỗng |
| `Q` | Mở / đóng nắp chai, bỏ mẫu đang cầm trên thìa/khay, đóng ngăn kéo |
| `Chuột trái` | Rót / cấp chất / đo mẫu / giữ để nhỏ giọt liên tục trên burette hoặc khuấy |
| `Chuột phải` | Giữ để nhìn gần ở 50°. Máy tự chuyển về 62° khi thao tác với bình (`Chuột phải + Cuộn` để chỉnh 0,001 g trên cân) |
| `Con lăn` | Chỉnh lưu lượng (`mL/s`) hoặc khối lượng bột (`0,05 g`) |
| `V` / `I` / `R` | Xem thành phần bình / đổi chỉ thị màu / rửa bình (khi tay trống) |
| `H` | Mở nhanh bài hướng dẫn ứng với dụng cụ đang ngắm |
| `Tab` / `Esc` | Mở / đóng menu hoặc quay lại cấp trước |

> Đổi sang tiếng Việt trong game: **Settings → General → VI Tiếng Việt** (mọi phím đều có thể gán lại trong **Cài đặt → Điều khiển**).

---

## Tài liệu liên quan

- [Hướng dẫn chơi & thao tác chi tiết](docs/GAMEPLAY_GUIDE.md)
- [Quy trình Build, Kiểm thử QA & Đóng gói Shipping](docs/BUILD_AND_RELEASE.md)
- [Đặc tả lõi `ChemSimCore` & C99 ABI](ChemSimCore/README.md)
- [Quy trình Art Pipeline Blender 5.2](ArtPipeline/README.md)
- [Lộ trình & Tiêu chuẩn nghiệm thu (`ROADMAP_AND_SPEC.md`)](ROADMAP_AND_SPEC.md)
- [Hệ thống thiết kế UI (`DESIGN.md`)](DESIGN.md)
- [Thiết lập UE 5.9 (`UnrealProject/README_UE5_SETUP_VI.md`)](UnrealProject/README_UE5_SETUP_VI.md)

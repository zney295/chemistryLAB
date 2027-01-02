# Quy trình Build, Kiểm thử QA & Đóng gói Shipping (Windows)

Tài liệu này mô tả đầy đủ quy trình kỹ thuật để dựng từ mã nguồn, tái tạo tài sản 3D/âm thanh, kiểm thử 6 cổng chất lượng và đóng gói hai bản **Win64 Shipping** (`Demo_Win64` & `Full_Win64`) trên Windows.

---

## 1. Yêu cầu môi trường

- **OS:** Windows 10/11 64-bit, ổ `C:` còn trống **> 25 GB** trước mỗi lần cook/đóng gói.
- **Unreal Engine:** `5.9` (mặc định `C:\Users\admin\Epic Games\UE_5.9`).
- **Trình biên dịch C++:** Visual Studio với **MSVC 14.38**, Windows SDK, CMake `3.20+`, Ninja.
- **Python:** `3.11+` kèm `Pillow` và `psutil` (luôn đặt `$env:PYTHONIOENCODING = 'utf-8'` khi chạy kiểm tra trên Windows).
- **Blender:** `5.2` (chỉ cần khi dựng lại FBX/nhãn/ảnh danh mục trong `ArtPipeline/`).
- **Cấu hình UBT bắt buộc** tại `%APPDATA%\Unreal Engine\UnrealBuildTool\BuildConfiguration.xml` để tránh lỗi ICE `UbaDetours.dll` và giữ RAM an toàn:

```xml
<?xml version="1.0" encoding="utf-8" ?>
<Configuration xmlns="https://www.unrealengine.com/BuildConfiguration">
  <BuildConfiguration>
    <bAllowUBALocalExecutor>false</bAllowUBALocalExecutor>
    <MaxParallelActions>4</MaxParallelActions>
  </BuildConfiguration>
</Configuration>
```

> **Quy tắc chạy tiến trình:** Không chạy đồng thời nhiều tiến trình `Build.bat`, `UnrealEditor-Cmd.exe` hoặc `RunUAT.bat`. Luôn đóng `UnrealEditor.exe` trước khi biên dịch hoặc đóng gói.

---

## 2. Dựng lõi `ChemSimCore` (MSVC 14.38 Release `/MD`)

Chạy trong `cmd.exe` từ **thư mục gốc repo**:

```bat
cd ChemSimCore
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.38
cmake -S . -B build/msvc_win64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
cmake --build build/msvc_win64 -j 4
ctest --test-dir build/msvc_win64 --output-on-failure
if not exist lib\Win64 mkdir lib\Win64
copy /Y build\msvc_win64\ChemSimCore.lib lib\Win64\ChemSimCore.lib
```

- Không dùng `/MDd` để bảo đảm cả `Development` và `Shipping` đều link sạch.
- Khi sửa `ChemSimCore/data/reagents.json` hoặc `contracts.json`, chép nguyên byte sang cả `UnrealProject/ChemSimData/` và `UnrealProject/Content/Data/`. Khi đổi trạng thái hoặc bao bì, chạy `python ArtPipeline/generate_bottle_labels.py` trước khi nhập tài sản.

---

## 3. Biên dịch UE 5.9 Editor

Chạy trong PowerShell từ **thư mục gốc repo**:

```powershell
& "$HOME/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" ChemistryLabUE5Editor Win64 Development -Project="$PWD/UnrealProject/ChemistryLabUE5.uproject" -WaitMutex -FromMsBuild
```

---

## 4. Tái tạo tài sản Art & Audio (chỉ khi sửa nguồn)

Nguồn môi trường dùng chung (`ModernLabKit.fbx` và 16 texture PBR/màn hình) nằm trực tiếp trong `ArtPipeline/External/ModernLab/` — không cần dự án Unity.

```powershell
# Tái tạo cảnh, tranh treo tường, âm thanh và kiểm tra đủ nguồn
& "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python-exit-code 1 --python ArtPipeline/build_alpine_lab.py
python ArtPipeline/alpine_prints.py
python ArtPipeline/generate_lab_audio.py
python UnrealProject/Scripts/ue5_build_playable_lab.py --check-sources

# Tái tạo ảnh danh mục cửa hàng & biểu tượng UI (tùy chọn)
& "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python-exit-code 1 --python ArtPipeline/render_catalog.py
npm.cmd install --prefix UnrealProject/Saved/UIAssets --ignore-scripts lucide-static@1.96.0 @resvg/resvg-js@2.6.2
node ArtPipeline/render_ui_icons.cjs
```

---

## 5. Sáu cổng kiểm chứng chất lượng (QA Gates)

Chạy tuần tự từ **thư mục gốc repo** (đóng Editor trước khi chạy):

```powershell
$env:PYTHONIOENCODING = 'utf-8'

# Cổng 1: Lõi ChemSimCore (đã chạy qua ctest hoặc trực tiếp chemsim_tests.exe & chemsim_abi.exe)
# Cổng 2: Kiểm tra Art & Media
& "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python-exit-code 1 --python ArtPipeline/verify_ue5_assets.py
python ArtPipeline/verify_media.py

# Cổng 3: Scaffold, ABI, Localization & Font tiếng Việt
python UnrealProject/validate_ue5_scaffold.py
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Verify_FontCoverage.ps1

# Cổng 4: Nhập tài sản, dựng map & kiểm thử Gameplay / Smoke
powershell -NoProfile -ExecutionPolicy Bypass -File UnrealProject/Scripts/Run_UE5_ImportAndBuildMap.ps1
python UnrealProject/Scripts/ue5_verify_pie.py
python UnrealProject/Scripts/ue5_check_gameplay.py
python UnrealProject/Scripts/ue5_check_phase3.py --waves
python UnrealProject/Scripts/ue5_check_phase4a.py --waves

# Cổng 5: Chụp ảnh GPU thực tế (DX12 1080p + Potato DX11 720p) & Benchmark sạch
python UnrealProject/Scripts/ue5_capture_visual_review.py --cabinet --compact --lang=en
python UnrealProject/Scripts/ue5_capture_visual_review.py --cabinet --potato --dx12 --lang=vi
python UnrealProject/Scripts/ue5_capture_visual_review.py --playability --waves
python UnrealProject/Scripts/ue5_contact_audit.py
python UnrealProject/Scripts/ue5_benchmark_high.py --require-idle
```

Khi chỉ điều chỉnh bố cục, có thể thêm `-ReuseMaterials` để dùng lại 193 vật liệu đã tạo. Chạy lại lệnh đầy đủ nếu có sửa đồ thị vật liệu. Trình nhập kiểm tra dữ liệu phản chiếu sau khi kết xuất, còn `ue5_verify_pie.py` mở lại bản đồ và kiểm tra lần nữa trong PIE. Cả hai đều yêu cầu một khối phản chiếu đã dựng và không còn khối nào chờ dựng.

Các ảnh `Reports/VisualReview/Cabinet_*` dùng camera chơi thật, gồm cả ảnh ngắm nhãn, rót, nhìn cận cảnh, quay nhanh, ngăn kéo và tinh thể trước và sau khi thêm H₂O. Xem số đo góc nhìn và độ dịch camera trong `Reports/Cabinet/`.

> **Nguyên tắc nghiệm thu hình ảnh:** Không kết luận hoàn thành thay đổi giao diện, ánh sáng, vật liệu kính hay hoạt ảnh tay chỉ từ kiểm tra tĩnh — luôn mở và soi trực tiếp ảnh PNG vừa chụp trong `Reports/VisualReview/`.

---

## 6. Đóng gói Win64 Shipping (`Demo_Win64` & `Full_Win64`)

Đóng Editor, bảo đảm ổ `C:` trống `> 25 GB` và GPU rảnh trước khi đo:

```powershell
$env:PYTHONIOENCODING = 'utf-8'
$env:LAB_WAVE_RELEASE = 'candidate'
$env:LAB_BENCH_IDLE = '1'
```

1. **Đóng gói và kiểm tra từng phiên bản** (chạy trong `UnrealProject/Scripts`):
   - **Demo:**
     ```powershell
     python phase5_package.py Demo prepare
     python phase5_demo_tests.py
     python phase5_package.py Demo package
     python phase5_verify.py Demo
     python phase5_symbols.py Demo
     ```
   - **Full:**
     ```powershell
     python phase5_package.py Full prepare
     python phase5_package.py Full package
     python phase5_verify.py Full
     python phase5_symbols.py Full
     ```
2. **Chạy kiểm thử launcher, benchmark và ma trận ảnh Shipping:**
   ```powershell
   python phase5_launch.py Demo Full
   python phase5_shipping.py Demo benchmark effects matrix --final
   python phase5_matrix.py Demo _Final
   python phase5_shipping.py Full benchmark effects matrix --final
   python phase5_matrix.py Full _Final
   python phase5_private_check.py
   python phase5_final_check.py
   ```
   - Mỗi độ phân giải dùng một hồ sơ tạm cho 12 ngôn ngữ. Riêng lượt `matrix` bật Lớp học qua trang Trợ năng của game để mẫu chuẩn độ còn lại ở lượt trước không làm mất máu khi chuyển ngôn ngữ. Mỗi lượt vẫn phải đổi được vé 1.800 giây, lấy được calcit và ghi đủ 371 điểm UV–Vis cùng 401 điểm chuẩn độ.
   - Lượt `effects` chạy ở chế độ Thử nghiệm tự do. Khi bật hút, độ đục của luồng khí phải giảm. Bộ đếm phơi nhiễm và độ mờ màn hình phải bằng 0 cả khi thử tự do lẫn trong Lớp học. Hình phạt Sự nghiệp được kiểm tra riêng.
   - Báo cáo giữ nguyên cảnh báo kích thước của Slate. Đoạn mô tả Phòng Đặc Biệt tiếng Việt ở 1920×1200 được đối chiếu với [ảnh đã duyệt](../Reports/Waves/Shipping/LayoutReview.json). Bước kiểm tra cuối so sánh cả mã băm của game và ảnh, nội dung cảnh báo, vị trí hai dòng chữ và lề phải. Khi ảnh hay bản game thay đổi, cần mở ảnh mới để kiểm tra lại trước khi cập nhật biên bản. Các cảnh báo khác vẫn làm kiểm tra thất bại.
3. **Phát hành sang `Builds/` & kiểm tra Smoke cuối** (từ thư mục gốc repo):
   - Chuyển `Builds/WaveCandidates/Demo_Win64` và `Full_Win64` sang `Builds/Demo_Win64` và `Builds/Full_Win64`.
   - Giữ `Builds/P5D` và `Builds/P5F` cho đến khi kiểm tra xong hai bản tại đường dẫn phát hành. Bước kiểm tra cuối cần đối chiếu với dữ liệu đầu vào của từng bản cook.
   ```powershell
   $env:LAB_WAVE_RELEASE = 'published'
   & "UnrealProject/Scripts/Smoke_Win64.ps1" -Archive @('Builds/Demo_Win64/Windows','Builds/Full_Win64/Windows')
   python UnrealProject/Scripts/phase5_final_check.py
   ```
   - Ở chế độ `published`, `phase5_final_check.py` đối chiếu mã băm của game và trình khởi chạy trong cả bốn lượt smoke. Sau đó script ghi [Delivery.json](../Reports/Waves/Shipping/Delivery.json) và [SHA256.txt](../Reports/SHA256.txt). Các đường dẫn trong bảng mã băm chung tính từ `Builds/`.
   - Khi cả hai bản đã đạt, dọn `Builds/P5D`, `Builds/P5F` và `Builds/WaveCandidates`. Giữ bản đóng gói, khóa, ký hiệu gỡ lỗi và ảnh GPU ngoài Git.

---

## 7. Kết nối Editor tùy chọn (`ConnectUE.cmd`)

Khi cần điều khiển Unreal Editor tại máy qua cầu nối cục bộ (cổng MCP 8059), đóng các phiên Unreal khác rồi chạy `UnrealProject\ConnectUE.cmd` (kiểm tra trạng thái bằng `UnrealProject\ConnectUE.cmd --status`). Dự án mở và chạy độc lập bình thường ngay cả khi không cài đặt ConnectUE.

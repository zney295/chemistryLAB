# Phase 6.3 · Báo cáo nghiệm thu Tia rót 4 lớp & Quang học thủy tinh (UE 5.9 Development)

> **Trạng thái:** **ĐẠT ĐIỀU KIỆN NGHIỆM THU PIE.** Toàn bộ Gate 1–5 (`ChemSimCore`, `ABI`, `Blender 5.2`, `scaffold`, `Editor Development`, `Map Import 32 FabProps`, `Map smoke`, `LAB_PROGRESS_PASS`, `LAB_SETTINGS_PASS`, bộ ảnh GPU DX12 1920×1080 & Potato DX11 1280×720, và benchmark High DX12 1080p Render Scale 85% **5/5 góc ≥ 60 FPS**) đều PASS. **Chưa cook Win64 Shipping — dừng chờ người dùng test thực tế trong PIE.**

---

## 1. So sánh Trước (Phase 6.2) → Sau (Phase 6.3)

| Hạng mục | Phase 6.2 | Phase 6.3 (đã kiểm chứng trên ảnh GPU DX12 & DX11) |
|---|---|---|
| **Hình học dòng chảy** | 12 đoạn trụ rời | 1 lưới `UProceduralMeshComponent` liên tục **27 vòng × 12 cạnh** (`LabPourStream.cpp`), UV dọc theo cm, thu mảnh theo phương trình liên tục ($r \propto v^{-0.45}$), 2 sóng phình–thắt Plateau–Rayleigh. Đã sửa lỗi lật ngược winding tam giác để hiển thị mặt ngoài chuẩn UE5 (`two_sided = False`). |
| **Mở dòng, ngắt dòng & giọt** | Hiện/ẩn tức thì | Đầu dòng rơi `110 ms`, đuôi dòng ngắt rơi nốt `140 ms` kèm **2 giọt dư** tách rời (`04_Pour_Tail_Cutoff.png`); pipet & buret tách giọt hình giọt nước rơi rời (`03_Pour_Drip_Pipette.png`); hũ bột dùng hạt rắn (`11_Powder.png`, `stream=1`). |
| **Shader quang học tia rót** | Màu phẳng đồng nhất | `M_LabPourStream` (`TLM_SURFACE_PER_PIXEL_LIGHTING`): 2 lớp normal chảy lệch tốc độ (`-2.6` / `-4.1`), Fresnel bậc 3, khúc xạ `IOR 1.0 → 1.33`, làm mềm tại mặt thoáng `SurfaceZ` + `DepthFade`. Đã hiệu chỉnh lại `EMISSIVE`/`OPACITY` (hết cháy trắng đục như sữa): `H₂O` lõi trong `0.11` thấy rõ nền phía sau, `CuSO₄` xanh lam trong `0.38`. `M_LabPourStream_Fast` (DX11 Unlit không khúc xạ) sáng trong rõ nét. |
| **Điểm chạm & hạt bắn** | Gợn sóng tại bình | Vòng bọt trắng sủi tại điểm chạm tan mềm `350 ms`, gợn sóng đồng tâm + xung loang màu theo dung dịch, cùng Niagara `NS_LabPourDroplets` bắn `3–8` giọt mảnh vồng trong lòng bình. |
| **Quang học thủy tinh & Fab** | Kính mỏng ít nổi viền | Tăng ánh xanh borosilicate ở mép thành dày & phản chiếu phòng trên bộ bình `botellas.blend` mới (`06_Glassware_CloseUp.png`), giữ `RM_NONE` bảo toàn Cluster-Sorted Optics; phục hồi đầy đủ **32 mesh Fab** (`0` cảnh báo, kiểm chứng `FileMD5`). |
| **Reduced Motion** | Tắt rung nhẹ | Tắt sóng phình–thắt, WPO ngang, cuộn normal, xoay vòng bọt và phun giọt Niagara; giữ tia rót liền mạch mượt mà (`05_Pour_ReducedMotion.png`). |

---

## 2. Kết quả kiểm thử (Gate 1–5)

| Hạng mục | Kết quả | Ghi chú |
|---|---|---|
| `chemsim_tests.exe` | **PASS** | `70/70` test cases, `13,708/13,708` assertions (`exit 0`) |
| `chemsim_abi.exe` | **PASS** | Đã xác minh trực tiếp `ABI_EXIT=0` |
| `verify_ue5_assets.py` (Blender 5.2) | **PASS** | `PASS []` |
| `validate_ue5_scaffold.py` & `git diff --check` | **PASS** | `exit 0` |
| `ChemistryLabUE5Editor Win64 Development` | **PASS** | `0 errors` (sau sửa winding `LabPourStream.cpp`) |
| `Run_UE5_ImportAndBuildMap.ps1` | **PASS** | `UE5_PLAYABLE_LAB_PASS`, `0` cảnh báo, `32 FabProps`, `182` materials, `17` vessels, `35` tools |
| `ue5_smoke_test.py` | **PASS** | `Map smoke passed` |
| `ue5_check_gameplay.py` | **PASS** | `LAB_PROGRESS_PASS` |
| `ue5_check_settings.py` | **PASS** | `LAB_SETTINGS_PASS Write` & `Read` (`MouseSensitivity` mặc định `1.0f` bảo toàn) |
| Ảnh GPU DX12 & Potato DX11 | **PASS** | Đã chụp và mở kiểm tra trực tiếp `Phase6_3_PourVFX_dx12_1920x1080_vi/` (6 ảnh), `Phase6_3_PourVFX_dx11_1280x720_vi/` (7 ảnh), và `Phase6_3_Playability_dx12/dx11` (25 ảnh, `11_Powder stream=1`) |

---

## 3. Benchmark hiệu năng — High DX12 · 1920×1080 · Render Scale 85%

Cấu hình đo: Windows Development `-game`, D3D12, Tier `High_Lumen`, `1920×1080`, Render Scale `85%`, `-NoVSync`, GPU **NVIDIA GeForce RTX 3050 6GB Laptop GPU** (`120` khung làm nóng + `300` khung đo/góc).  
*(Ghi chú trung thực: trong lúc đo có `RobloxPlayerBeta.exe` chạy nền chiếm `23%` GPU / `2,020 MiB` VRAM, nhưng cả 5/5 góc vẫn vượt xa mốc `60 FPS`.)*

| Góc đo | Phase 6.2 (FPS) | Phase 6.3 (FPS) | Phase 6.3 P95 (ms) | Phase 6.3 Max (ms) | Đạt ≥ 60 FPS |
|---|---:|---:|---:|---:|:---:|
| `01_Lab_Overview` | 92.42 | **83.86** | 13.89 | 16.23 | PASS |
| `02_Bench_Glassware_Labels` | 80.49 | **70.88** | 16.23 | 17.67 | PASS |
| `03_Reaction_Color_Plume_Flame` | 83.58 | **75.52** | 15.19 | 17.26 | PASS |
| `04_FPS_Hands_View` | 86.77 | **76.54** | 15.84 | 19.13 | PASS |
| `05_HUD_And_Menu` | 86.00 | **78.31** | 14.93 | 18.37 | PASS |
| **Trung bình 5 góc** | **85.85** | **77.02** | **15.22** | **17.73** | **5/5 PASS** |

---

## 4. Bộ ảnh GPU thực tế đã kiểm chứng
- `../VisualReview/Phase6_3_PourVFX_dx12_1920x1080_vi/01_Pour_H2O_CloseUp.png`
- `../VisualReview/Phase6_3_PourVFX_dx12_1920x1080_vi/02_Pour_CuSO4_MidStream.png`
- `../VisualReview/Phase6_3_PourVFX_dx12_1920x1080_vi/03_Pour_Drip_Pipette.png`
- `../VisualReview/Phase6_3_PourVFX_dx12_1920x1080_vi/04_Pour_Tail_Cutoff.png`
- `../VisualReview/Phase6_3_PourVFX_dx12_1920x1080_vi/05_Pour_ReducedMotion.png`
- `../VisualReview/Phase6_3_PourVFX_dx12_1920x1080_vi/06_Glassware_CloseUp.png`
- `../VisualReview/Phase6_3_PourVFX_dx11_1280x720_vi/07_Potato_DX11_Pour.png`
- `../VisualReview/Phase6_3_Playability_dx12_1920x1080_vi/06_Pour_Stream_Liquid.png`

**Bước tiếp theo:** Dừng chờ bạn mở PIE kiểm tra thực tế cảm giác rót nước, ngắt dòng, giọt pipet và quang học thủy tinh trước khi cook bản **Win64 Shipping**.

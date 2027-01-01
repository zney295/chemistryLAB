# Kính, dung dịch và ánh sáng cho Chemistry Lab 3D

[Mở đồ thị tương tác offline](Optics.html) để thử mức đầy, độ thuôn, hai pha và hai quy ước hấp thụ. Mở tệp HTML bằng trình duyệt nếu trình xem Markdown chỉ hiển thị mã.

**Đặc tả triển khai • 29/12/2026 • UE 5.9.0 CL 61469031 • Blender 5.2 • Windows PC**

[Quyết định](#decision) · [Số đo](#perf) · [Mesh](#mesh) · [Graph kính](#glass) · [Dung dịch](#liquid) · [Tụ quang](#caustic) · [Thứ tự vẽ](#sort) · [Ánh sáng](#light) · [CVar](#cvars) · [Nghiệm thu](#qa) · [Nguồn](#links)

Đây là đề xuất kỹ thuật kèm shader thử độc lập. Chưa thay material, asset, mã game hoặc cấu hình. Các kích thước, giá trị roughness, ngưỡng LOD và ngân sách dưới đây là điểm khởi đầu để duyệt ảnh, trừ nơi có ghi nguồn hoặc phép đo.

<a id="decision"></a>
## 1. Quyết định kiến trúc

**High DX12 SM6** — giữ renderer deferred, Substrate đã bật, Lumen phần mềm, TAAU 85%. Dùng **một Slab điện môi cho vỏ nhìn thấy**, tạo màu hổ phách bằng hấp thụ. **Một proxy lồi kín cho chất lỏng**, chỉ vẽ mặt trước, Substrate Unlit có truyền RGB, tích phân tia qua các đoạn trụ/nón cụt. Thêm mặt thoáng phản xạ và viền mao dẫn. Mẩu kim loại, nhãn, kết tủa đặc và màng bạc đủ dày ghi depth trước. Vẽ vệt tụ quang trên bàn bằng một nhóm quad instanced. Mặc định tắt méo nền, OIT và phản xạ Lumen lớp đầu chất lượng cao. Dùng highlight của môi trường và nguồn sáng có hình dạng rõ.

**Ultra DX12** — dùng cùng vật liệu. Thử Front Layer nếu ảnh mặt bàn cải thiện và p95 đạt. Preset Ultra hiện là 100%, cần đo riêng ở 85% khi so ngang với High. Không suy rộng số đo High sang Ultra.

**Potato DX11 SM5** — giữ cùng profile hình học và dữ liệu quang học. Cook riêng material đơn giản, một mặt, không distortion, không Lumen/VSM/OIT. Dùng cubemap tĩnh có dải sáng, Fresnel giải tích, thân chất lỏng một đoạn ở xa, cap uốn normal. Ưu tiên đường truyền màu Unlit khi RHI hỗ trợ. Có phương án alpha dự phòng ở §5. Không đổi r.Substrate lúc runtime. FastPath là tham số MID để điều khiển cường độ, việc bỏ pass phải làm bằng biến thể material đã cook.

**Thứ tự triển khai có lợi nhất** — sửa độ dài tia và quan hệ thể tích–chiều cao trước, sau đó bỏ phản xạ tiếp giáp thừa, sửa thứ tự theo bình, dựng dải sáng và cuối cùng bật tụ quang. Không cần chuyển toàn bộ dự án qua một renderer mới.

### Những chỗ phải sửa khi tích hợp

| Vị trí hiện tại | Rủi ro | Thay đổi đề nghị |
|---|---|---|
| [Generator vật liệu](../../UnrealProject/Scripts/ue5_build_playable_lab.py#L559) | pathCm từ 1 đến 3 theo Z, hai pha chọn một màu tại pixel, màu cộng vào emissive. Fast dùng WorldPosition với bounds local. | Đổi cả hai nhánh sang tọa độ local cm sau biến dạng. Bỏ nền xám và tự phát sáng của dung dịch trong. Sửa generator trước để import lại không ghi đè. |
| [Kính và StockLiquid](../../UnrealProject/Scripts/ue5_build_playable_lab.py#L630) | Kính có đầu vào khúc xạ 1,075/1,09. Chai dùng StockRGB từ stock_rgb. | Giữ tên asset cũ bằng instance hoặc cập nhật mọi chỗ fit/kit. StockRGB là màu tham chiếu, không được dùng trực tiếp làm hệ số hấp thụ. |
| [LabLiquidOpticalComponent.cpp](../../UnrealProject/Source/ChemistryLabUE5/Private/LabLiquidOpticalComponent.cpp#L62) | Đảo thể tích cho bình cầu, còn bình nón lấy tỉ lệ thể tích làm chiều cao và có sàn 0,005. | Tách FillVolume01, FillFraction chiều cao, PhaseZ và cờ Wet. Giữ xử lý cầu hoặc bổ sung giao cầu riêng. |
| [LabVesselSurface.cpp](../../UnrealProject/Source/ChemistryLabUE5/Private/LabVesselSurface.cpp#L42) | WaterLine dựa vào world AABB, bán kính có hệ số 0,327. | Dùng cùng profile và mặt phẳng với proxy cho viền, bọt, hạt kim loại và lửa. Không tự tô màu nước lần hai trên WaterLine. |
| [LabVesselActor](../../UnrealProject/Source/ChemistryLabUE5/Private/LabVesselActor.cpp#L76) và [LabDirectToolActor](../../UnrealProject/Source/ChemistryLabUE5/Private/LabDirectToolActor.cpp#L56) | Mọi kính 14, chai 15/16, khói 19/20. Bình xa có thể vẽ sau chất lỏng gần. | Đổi cả bình thao tác lẫn chai trên kệ sang cùng hệ thống nhóm theo độ sâu (§7). |
| [DefaultEngine.ini](../../UnrealProject/Config/DefaultEngine.ini#L11) và [LabScalabilitySubsystem](../../UnrealProject/Source/ChemistryLabUE5/Private/LabScalabilitySubsystem.cpp#L41) | SM6/SM5, Substrate, CustomDepth=1, Lumen.AsyncCompute=0 đã thiết lập. | Giữ xử lý tránh treo GPU hiện có. Áp dụng giá trị tier sau Scalability, hoàn tác override khi đổi tier. |

**Chặn sai màu trước khi chỉnh đèn.** [README ChemSimCore](../../ChemSimCore/README.md#L17) quy định absorbance thập phân trên 1 cm. [chemsim_liquid_rgb](../../ChemSimCore/src/core.cpp#L1512), WaterLine và generator đang dùng exp(−A). [Test hiện có](../../ChemSimCore/tests/tests.cpp#L241) kiểm tra pha loãng, chưa phân biệt hai cơ số. Với A=1, d=1 cm và turbidity=0, hai kết quả là 0,10 và 0,367879. Chọn **exp(−A)** để giữ tương thích bản hiện hành. Trước khi chứng nhận vật lý, chốt đơn vị catalog bằng mẫu chuẩn trong core, thêm test tuyệt đối và đồng bộ cả API, tài liệu, shader lẫn máy đo. Nếu xác nhận A₁₀, đổi sang τ₁cm=ln(10)·A₁₀ đúng một lần ở nguồn chung. Không tự nhân 2,302585 ở riêng shader. Không có phản ứng hoặc bảng màu theo tên hóa chất trong Unreal.

<a id="perf"></a>
## 2. Số đo, phạm vi và ngân sách

**Mốc game đã có** — [BenchmarkAfter.json](../Overnight_Phase5/BenchmarkAfter.json), Full Shipping, RTX 3050 Laptop 6 GB, High 1920×1080 TAAU 85%, 120 frame làm nóng và 300 khoảng thời gian frame game thread mỗi góc, VSync và audio tắt. Không phải GPU timestamp từng pass.

| Góc | FPS | p95 ms |
|---|---:|---:|
| Tổng quan | 113,53 | 9,68 |
| Bàn kính và nhãn | 98,76 | 11,19 |
| Phản ứng, khói, lửa | 103,65 | 10,90 |
| Tay FPS | 99,65 | 11,11 |
| HUD và menu | 100,81 | 10,92 |

Trung bình năm góc 103,28 FPS. Potato Full 1280×720 ở 60% đạt trung bình 318,99 FPS trên chính GPU này, chưa chứng minh hiệu năng iGPU. Mốc 60 FPS tương ứng 16,67 ms. Khoảng 5,48 ms từ p95 bàn tới mốc chỉ là chênh lệch thời gian frame, không thể cấp toàn bộ cho shader.

**Phép đo mới** — [log ba lượt](GPU.txt), [D3D11](Probe.cpp), [shader thử](Probe.hlsl). NVIDIA RTX 3050 6GB Laptop GPU. Mỗi lượt 12 vòng làm nóng, 61 mẫu luân phiên, mỗi mẫu đo GPU timestamp 16 draw rồi chia 16, loại disjoint. Một tam giác phủ 1.498.176 pixel RGBA16F, không depth/blend, ngoại trừ dòng cuối dùng ONE+ONE. Đã xác nhận số mẫu bằng occlusion query. Bảng lấy trung vị của ba trung vị và p95 lớn nhất của ba lượt, đơn vị ms/draw.

| Mã chạy | Trung vị | p95 cao nhất |
|---|---:|---:|
| Đối chứng UV | 0,04813 | 0,19648 |
| Glass | 0,06144 | 0,21331 |
| Path + Liquid, 1 nón cụt, 2 pha | 0,06874 | 0,20128 |
| Caustic toàn màn hình | 0,06426 | 0,19597 |
| Meniscus | 0,04787 | 0,21190 |
| 20 quad 128² instanced, cộng màu, 327.680 mẫu | 0,01075 | 0,01146 |

Đây là chi phí vẽ shader độc lập gồm cả ghi render target. Chênh lệch giữa các hàng nhỏ so với độ dao động. Không trừ dòng UV rồi coi kết quả là chi phí ALU. Không bao gồm lighting Slab, Lumen, depth UE, slot material, Niagara, CPU, driver DX12 hoặc hậu kỳ. Quad thử dùng cùng tham số, không chồng nhau. 14 ca đọc ngược GPU kiểm tra tia ngang, tiếp tuyến, nhìn hai hướng dọc trục, chắn tia, rỗng, trụ, nón loe, tia song song đường sinh, hai pha, truyền màu, viền và gate. FXC ps_5_0, DXC ps_6_0 biên dịch MODE 0–5. Chỉ chạy GPU trên D3D11.

**Ngân sách đề xuất, delta GPU so với cùng cảnh tắt nhóm tương ứng** — kính toàn bàn ≤0,80 ms, volume + cap ≤0,65 ms, tụ quang <0,30 ms, Front Layer tùy chọn ≤0,80 ms, thử OIT ≤1,00 ms. Không cộng các ngân sách để dự đoán FPS. Chưa có A/B riêng UE cho các shading model, OIT hoặc CVar. [Epic đặt mục tiêu Lumen](https://dev.epicgames.com/documentation/unreal-engine/lumen-performance-guide-for-unreal-engine) khoảng 4 ms ở 60 FPS nội bộ 1080p trên console cho một nhóm tác vụ, không phải giá của riêng kính trên laptop.

Chạy lại từ x64 Native Tools Command Prompt, cwd thư mục này, có Windows SDK và MSVC. Probe chọn adapter NVIDIA đầu tiên, chạy ngoài UE, không tạo cửa sổ.

```bat
cl /O2 /EHsc /std:c++17 Probe.cpp /Fo"%TEMP%\OpticsProbe.obj" /Fe"%TEMP%\OpticsProbe.exe"
"%TEMP%\OpticsProbe.exe"
for %i in (0 1 2 3 4 5) do dxc -T ps_6_0 -E ps -D MODE=%i -Fo "%TEMP%\Optics%i.dxil" Probe.hlsl
for %i in (0 1 2 3 4 5) do fxc /T ps_5_0 /E ps /D MODE=%i /Fo "%TEMP%\Optics%i.dxbc" Probe.hlsl
```

<a id="mesh"></a>
## 3. Hình học và đường khum

Theo [PBRT, Dielectric BSDF](https://www.pbr-book.org/4ed/Reflection_Models/Dielectric_BSDF), dùng n₁ sin θ₁ = n₂ sin θ₂ và F₀ = ((n₁−n₂)/(n₁+n₂))². Với các IOR giả định, không khí–kính 1→1,47 phản xạ 3,62%, kính–nước 1,47→1,333 khoảng 0,24%, không khí–nước 1→1,333 khoảng 2,04% ở pháp tuyến. Kính–không khí–nước thêm khoảng 5,6% phản xạ gộp bậc đầu ở tiếp giáp ướt thay vì 0,24%. Tại góc xiên còn có thể xảy ra phản xạ toàn phần. Raster có thể nhân lỗi bởi hai lần blend và hai lần distortion, ngay cả khi khe thật rất nhỏ.

```text
      Erlenmeyer            Beaker             GL45 / Amber       Chậu
         ||  ||            ||     ||              |==|         ||        ||
         ||  ||            ||     ||             /    \        ||\______/||
        //    \\           ||\___/||            /      \       |==========|
       //\____/\\          ||~~~~~||           ||\____/||
      //~~~~~~~~\\         ||-----||           ||~~~~~~||   ~ pha trên
     //----------\\        ||.....||           ||------||   - phân pha
    //............\\       ||.....||           ||......||   . pha dưới
    |==============|       |=======|           |========|

    Cắt phóng đại thành trái, bán kính giảm sang phải
    ngoài    kính          lòng khô
      →    |<-- t -->|      không khí
           |         |\          ← tiếp tuyến hướng lên ở kính
           |         | \_______  ← z = h, giữa mặt thoáng phẳng
           |       [δ|~~~~~~~~~  ← phần chồng của mép mesh hiển thị
           |         |~~~~~~~~~  ← bán kính quang học vẫn là R_in
           |=========|=========
```

* Blender 5.2, Z lên, pivot trên trục tại mặt ngoài đáy. Apply Rotation & Scale, kiểm tra chuẩn 10 cm thành 10 uu sau FBX. Ghi z đáy trong, z mốc dung tích, z miệng và các cặp (zᵢ,rᵢ) lòng trong theo cm. Tách mốc dung tích danh định và dung tích đầy miệng. Không dùng bounding box ngoài làm lòng bình.
* Bắt đầu với thành 1,2–2 mm, đáy 3–5 mm, bo môi 0,4–0,9 mm, thay bằng số đo asset thật. Tối thiểu 64–96 cạnh quanh thân gần, 32–48 xa. Dùng cùng góc lấy mẫu trên kính, mép nước và cap. Smooth normals dọc thành, tách normal tại góc gãy, bevel thật ở môi/đáy. Normal ngoài hướng ra, mặt trong hướng vào khoang, mặt thoáng hướng lên phía khí. Không bật Two Sided đại trà.
* UV0 trụ, U chạy quanh, seam sau, V theo chiều cao. Cap planar XY. UV1 riêng không chồng nếu bake, giữ PaperLabel_UV đúng chiều. Dữ liệu bán kính dùng local position hoặc UV2 độ chính xác đầy đủ, không lấy từ atlas nhãn. Có thể gán vertex R vùng môi, G vùng màng bạc, B vùng đáy, A biên cap. Kiểm tra importer giữ vertex color.
* Giữ mesh tác giả kín có thành trong. Runtime phân section Outer, Lip/Base, DryInner, FluidProxy, Cap, PhaseCap. Chỉ vẽ DryInner phần khô cần thấy từ miệng. Đoạn ướt không vẽ thêm mặt kính–khí và mặt nước–khí dọc thành. Muốn thêm phản xạ ướt, dùng riêng F₀≈0,0024 đúng một lần. Slab mỏng vẫn xấp xỉ hai biên, không mô phỏng mọi lần đổi môi trường.
* Chồng mép hiển thị δ≈0,05–0,15 mm, giới hạn dưới 15% t, không vượt thành ngoài. Chỉ để che sai số tessellation và rung TAA. Không cộng δ vào profile hấp thụ. [Nested Dielectrics](https://blog.yiningkarlli.com/2019/05/nested-dielectrics.html) dùng ưu tiên môi trường khi ray tracing. UE raster không tự loại biên giả nhờ penetration. Nếu mép vẫn lóe hãy chia sẻ vertex/vòng biên và tắt lớp tiếp giáp trùng.
* Erlenmeyer dùng chân trụ ngắn + nón cụt + cổ trụ. GL45 dùng trụ + vai nón cụt + cổ, bỏ ren khỏi thể tích. Beaker/chậu dùng trụ hoặc nón loe. Mỏ rót, vai cong, lõm đáy cần thêm đoạn hoặc chấp nhận sai số. Bình cầu dùng giao cầu riêng. Proxy **bao lồi kín** có nắp trên và dưới, một lần vào mỗi tia, kể cả khi profile thật không lồi. Cấm vẽ đồng thời tất cả mặt trước từng đoạn và cộng toàn bộ độ dày tại mỗi mặt. Camera FPS phải ở ngoài proxy. Fallback khi camera chạm vật là đẩy vật khỏi near plane.

### Từ thể tích tới mặt thoáng

Với mỗi đoạn dài H, r(z)=r₀+kz, k=(r₁−r₀)/H, z tính từ đáy đoạn, V(h)=π(r₀²h+r₀kh²+k²h³/3). Đơn vị cm³ = mL. Tích lũy V theo profile. Đảo bằng tìm đoạn và chia đôi 16 vòng trên CPU khi thể tích đổi. Nếu mesh nghệ thuật lệch dung tích, chuẩn hóa V theo V tại vạch danh định. Áp dụng dịch chỗ của chất rắn đúng một lần khi core cung cấp thể tích chiếm chỗ phù hợp.

```text
Wet = Vliquid > epsilon  (nếu false, ẩn proxy, cap, PhaseCap và vệt sáng)
f = clamp(Vliquid / Capacity, 0, 1)
h = inverseVolume(f * Vmark)
b = inverseVolume(f * (1 - clamp(OrganicLayerFraction,0,1)) * Vmark)
FillFraction = (h - zInnerFloor) / (zProfileTop - zInnerFloor)
Levels = (h,b)   Up = (0,0,1)   Rcap = profile(h)
```

Ví dụ nón cụt R=4→2 cm, H=10 cm. 50% thể tích ở h≈3,49 cm, thay vì 5 cm. Dùng chính h cho Liquid, WaterLine và bọt. Khi không có hữu cơ đặt b=h. Khi toàn hữu cơ b=đáy. Ẩn PhaseCap nếu một lớp mỏng hơn ngưỡng phân giải. Không Scale.Z thân nón, không clip mỗi vỏ rồi để hở mặt trên. Nắp proxy quang học trong suốt hoàn toàn khi tia không chạm nước. Mặt đáy thật có bevel và độ dày, không thêm đĩa đen.

**Meniscus** — bắt đầu w=0,15–0,30 cm, a=0,05–0,12 cm, giới hạn theo R và khoảng trống trên. x=saturate((r−R+w)/w), z=h+a·x². Với bình nghiêng thành, tìm R tiếp xúc tại h+a bằng profile, nội suy vòng mép khớp thành và δ. Dùng 4–6 vòng tập trung tại mép gần, tính normal theo đạo hàm hoặc mesh. Xa dùng [Meniscus.hlsl](Meniscus.hlsl) trên cap phẳng. Không áp cả hai lần. Chiều cao theo góc thấm ướt và chất lỏng, thông số trên là xấp xỉ thị giác. Tích phân thể tích phần vành rồi hạ h nếu cần khớp ml. Path dùng mặt phẳng, bỏ qua phần cong nhỏ này.

<a id="glass"></a>
## 4. Graph kính

[Lit Translucency](https://dev.epicgames.com/documentation/en-us/unreal-engine/lit-translucency-in-unreal-engine) · [Substrate](https://dev.epicgames.com/documentation/unreal-engine/overview-of-substrate-materials-in-unreal-engine) · [Release 5.5](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-5-release-notes). Substrate ở Beta trong 5.5, mặc định cho dự án mới từ 5.7. Dự án nâng cấp cần đọc cấu hình thực. Bản này có r.Substrate=True. SM5 đi theo Blendable GBuffer và có thể đơn giản hóa, không suy ra rằng SM5 có toàn bộ khả năng Adaptive GBuffer của SM6.

| Phương án | Ưu, nhược và chi phí cần đo | DX12 SM6 / DX11 SM5 |
|---|---|---|
| Thin Translucent | Translucent + Thin Translucent + Surface ForwardShading. Output Transmittance Color cho truyền màu và specular trắng. Dễ dựng tấm kính. Có sẵn Fresnel hai biên và hiệu chỉnh chiều dài theo NoV trong đường legacy. Không đủ thông tin để phân biệt nước và khí ở mặt sau. | Đối chứng trên desktop cả hai khi cook được permutation. Forward lighting theo pixel và số đèn, không phải lựa chọn rẻ mặc định cho SM5. |
| Substrate Slab đơn | F0 RGB, MFP, roughness độc lập. Điều khiển amber tốt, có thể phối lớp kim loại. Colored Transmittance có thể cần modulate buffer sau DOF. Slab nhiều lớp và nhiều đèn làm chi phí tăng. | Chọn cho High. Giới hạn một Slab trên vật chính. SM5 dùng biến thể đơn giản. |
| Default Lit Translucent | Opacity vô hướng gây pha xám. Surface TranslucencyVolume rẻ hơn khi giảm ánh sáng theo pixel nhưng highlight yếu. Surface ForwardShading cho specular tốt hơn, vẫn tốn chi phí đèn. | Dùng so sánh hoặc dự phòng. Với Potato ưu tiên Unlit + lookup cubemap hơn là ép đèn forward trên toàn kệ. |

### M_LabGlass_Borosilicate và M_LabGlass_Amber

Một parent và hai instance. Domain Surface, Translucent – Colored Transmittance, Is Thin Surface, Surface ForwardShading, Before DOF, Refraction None, one-sided. Dán [Glass.hlsl](Glass.hlsl) vào Custom CMOT Float4, đặt input đúng tên, RGB dùng ComponentMask RGB khi tham số vector trả float4.

```text
Tint1mm, WallMm, IOR=1.47, NoV=1, FastPath, Noise01, SilverMirrorCoverage
   → Glass.rgb → Substrate Transmittance-To-MeanFreePath (Thickness=0.01 cm)
               → Slab.SSS MFP (Scale=1)
   → Glass.a   → Slab.Roughness
F0=(0.0362,0.0362,0.0362), F90=1, Diffuse Albedo=0, Normal=mesh
   → Substrate Slab BSDF → Front Material
```

Glass.rgb là T qua bề dày vật lý ở pháp tuyến. **Đặt NoV=1 ở graph Slab** để BSDF tự xử lý góc. 0,01 cm là chiều dày quy ước lớp đáy UE, xem Shaders/Shared/SubstrateDefinitions.h, không phải 0,01 cm kính thật. Trong Unlit mới cấp NoV=abs(dot(N,V)) thực. Tint1mm tuyến tính, mẫu bắt đầu clear=(1,1,1), amber=(0,88; 0,51; 0,18), thay bằng mẫu đo. Tránh nhập màu sRGB trực tiếp. Nếu gộp mặt sau vào vỏ trước thì WallMm là tổng chiều dày đại diện của các thành đã đi qua. Tia nhìn qua miệng, nhãn hoặc vật rắn chỉ đi qua số thành tương ứng. Không nhân đôi nếu đã render cả hai phía.

**Bạc Tollens** — Noise01 là noise bám UV trong [0,1), phân bố xấp xỉ đều. Mask M=1−step(saturate(SilverMirrorCoverage),min(Noise01,0.99999)), nhân vùng được phủ ở thành trong. Mesh con Masked, clip 0,5, Metallic=1, BaseColor tuyến tính khoảng (0,95;0,94;0,91) để duyệt, roughness 0,09–0,18. Dùng cùng UV, M và coverage với Glass. Mặt bạc hướng đúng phía nhìn, tránh đồng phẳng. Không tạo mirror bằng opacity trắng hoặc Fresnel cộng. Nếu có màng dày, depth của bạc cắt tia trước dung dịch. Bản gần có thể thử Vertical Layering đặt kính lên Slab kim loại và Horizontal Blend theo M, đo thêm trước khi thay masked. Coverage là diện tích, không phải chiều dày kim loại.

### Khúc xạ

Đối chiếu [ERefractionMode](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/ERefractionMode), [Pixel Normal Offset](https://dev.epicgames.com/documentation/en-us/unreal-engine/refraction-using-pixel-normal-offset-in-unreal-engine) và Engine/Shaders/Private/DistortionCommon.ush dòng 17–82.

| Chế độ | UE 5.9 và quyết định |
|---|---|
| None | Mặc định. Không lấy lại SceneColor. Ưu tiên cho tiêu bản, mẩu kim loại, nhãn, hai pha, nhiều bình. |
| Pixel Normal Offset | (Nvertex.xy−Npixel.xy)·(strength−1) trong view. 1 trung tính. Không chênh normal thì không méo. Nếu thử chỉ đặt trên một cap có normal perturbation thật, bắt đầu 1,01, hiệu chỉnh bằng ảnh lưới. |
| IOR / From F0 | Giả định camera trong không khí. Độ lệch tỉ lệ Nview.xy·(IOR−1). Một mẫu screen-space không giải bốn lần khúc xạ xuyên hai thành. Không nối 1,47 hoặc 1,333 vào nhiều lớp chồng. |
| 2D Offset | Float2 có dấu, (0,0) trung tính. UE còn biến đổi theo viewport, FOV, aspect và hệ số nội bộ. Không giả định đầu vào là pixel hay UV cuối. Dùng pattern kiểm chuẩn để giới hạn khoảng 1–2 px ở 1080p. |

Shader có thể loại offset dưới một pixel khi TryToClip. Không dùng offset 0 để kỳ vọng bỏ chi phí permutation. Mọi thử nghiệm méo chỉ trên một lớp, tắt khi AVBOIT, khi cầm gần camera hoặc thấy vật rắn. Giữ bản None để so sánh.

<a id="liquid"></a>
## 5. M_LabLiquid_AnalyticalBeerLambert

Surface → Translucent – Colored Transmittance → Substrate Unlit BSDF → Front Material. Before DOF, one-sided, depth test bật, không ghi SceneDepth, không SceneColor, không refraction. Tách cap phản xạ để thân không có highlight nước–khí trên thành ướt. Các file là **thân Custom Expression**, không phải hàm global. Sao chép nội dung từng file, tạo đúng pin bên dưới. [Probe.hlsl](Probe.hlsl) là ví dụ kiểu đối số, không dán cả harness vào graph.

```text
Absolute World Position → TransformPosition World→Local → P (float3)
-CameraVectorWS → TransformVector World→Local → Normalize → D (float3)
SceneDepth, PixelDepth, CameraForwardWS → LimitCm
P,D,Shape,LimitCm,Up,Levels → Path.hlsl Float2 → Sum segments → PathCm
PathCm,A,B,Turbidity,RefCm → Liquid.hlsl Float4
   RGB → Unlit.Transmittance Color
   A   → ScatterWeight × ScatterTintRGB × IncidentRGB × Tfront → Unlit.Emissive Color
```

**Tọa độ và chặn tia**. Đặt gốc proxy trùng profile, component scale 1 và không scale cha. Nếu buộc scale khác 1, đưa cả P, D, profile và depth về hệ trục trực chuẩn cùng đơn vị cm, không normalize vector sau inverse scale không đều rồi coi tham số là cm thế giới. Tính local qua TransformPosition trước Custom để tránh mất chính xác LWC. CameraVectorWS hướng từ pixel về camera. Với camera phối cảnh, SceneDepth và PixelDepth đều tuyến tính theo trục nhìn tại cùng UV trước upscale, dùng:

```hlsl
// RayWS = -CameraVectorWS, ViewForwardWS is unit and points into scene.
float cosView = max(dot(RayWS,ViewForwardWS),1e-4);
return min(ProxyDiagonalCm,max(0.0,SceneDepthCm-PixelDepthCm)/cosView);
```

Dùng SceneDepth node tuyến tính, không trừ device Z đảo. Nếu đã có world position của điểm opaque thì dùng dot(OpaqueWS−EntryWS,RayWS) thay phép chia. Nền trời không có hit dùng đường chéo proxy. PixelDepth tại mặt trước proxy, không phải tại cap khác. Viên kim loại ghi depth cắt độ dài trước khi tới mặt sau, ngăn hấp thụ xuyên vật. Với vật trong suốt khác, SceneDepth không cung cấp điểm cắt, phải kiểm soát thứ tự ở §7.

**[Path.hlsl](Path.hlsl) → CMOT Float2.** P, D float3. Shape float4=(z₀,z₁,r₀,r₁) cm, z₁>z₀, r≥0. LimitCm scalar. Up float3 unit hướng về khí trong local. Levels float2=(s,b) với Up·X≤s là chất lỏng, Up·X≤b là pha dưới, b≤s. Đầu ra là (d_aq,d_org) cm. Với Vector Parameter UE dùng Append(RGB,A) để đủ bốn kênh. Mỗi đoạn không trùng khoảng Z, dùng chung P,D,Up,Levels. Tắt proxy khi không Wet. Tia ngang đúng biên đoạn được tính ở đoạn phía trên.

Tia X=P+tD. Cắt t∈[0,LimitCm] theo hai nắp và mặt phẳng chất lỏng. Đặt X₀ tại đầu khoảng, W là vector tới cuối khoảng, R=r₀+k(X₀.z−z₀), Δr=kW.z. Giải |X₀.xy+uW.xy|²≤(R+uΔr)² trên [0,1]. Code xử lý hệ số bậc hai âm, gần tuyến tính, trục đứng, nghiệm kép và tránh triệt tiêu số khi tính nghiệm. Chia khoảng còn lại theo b. Cộng độ dài các đoạn **trước** khi tính exp. Tránh nhánh động theo số đoạn trên kệ, dùng static switch 1/2/3 đoạn. Đây là giao chính xác về hình học cho tia thẳng trên profile lý tưởng trong giới hạn float. Tia chưa đổi hướng theo Snell, không tính đa phản xạ, vai cong, bọt rỗng hay mặt khum trong tích phân.

| Cách tính d | Điểm mạnh | Trường hợp sai |
|---|---|---|
| Giải tích | Không thêm depth pass, không tranh stencil, dùng được SM5. | Sai nếu profile sai, vật không tròn xoay, nhiều khoang hoặc tia bị bẻ cong mạnh. |
| CustomDepth mặt sau | Proxy riêng cull mặt trước, ghi exit depth, đo d=(Zexit−Zentry)/cosView sau khi giới hạn bởi Zopaque. Hợp với một vật lồi bất quy tắc. | CustomDepth thông thường chỉ có điểm gần nhất. Bật Allow Custom Depth Writes không tự cho mặt sau. Hai bình cùng pixel có thể lấy nhầm exit. Stencil ID chỉ phát hiện nhầm, không khôi phục lớp bị mất. |
| RT riêng / depth peeling | Chủ động quản lý ID và nhiều giao điểm cho hero phi chuẩn. | Thêm draw, bộ nhớ, đồng bộ camera, TAA và resolve. Không chọn cho dãy 20 bình. |

**[Liquid.hlsl](Liquid.hlsl) → CMOT Float4.** PathCm float2, A và B float3 là độ sâu quang học tự nhiên của từng pha tại RefCm=1, Turbidity scalar [0,1]. Với d tính bằng cm, σₐ=A/RefCm, T=exp(−σₐ,aq·d_aq−σₐ,org·d_org). Alpha đầu ra là phần tán xạ xấp xỉ, **không nối vào Opacity lần nữa**.

* Nước và NaOH khi snapshot trong, A=B=0, Turbidity=0 cho T=(1,1,1), scatter=0. Không màu nền giả, không white emissive. Trong suốt vẫn phải thấy màu thật của bàn. Cap phản xạ môi trường theo F=F₀+(1−F₀)(1−|N·V|)⁵, F₀ từ RefractiveIndex. Dùng Tcap=1−F, Lcap=F·Env(reflect(−V,N)). Với graph lit đã có Fresnel thì bỏ phép cộng tay.
* CuSO₄, KMnO₄, [Fe(SCN)]²⁺ nhận A từ AbsorbanceRGB. Kênh hấp thụ mạnh suy giảm nhanh hơn khi d tăng. Trụ bán kính 3 cm nhìn ngang có d=6 cm ở tâm và d≈1,54 cm ở độ lệch 2,9 cm. Thử σ=0,3 cm⁻¹ cho T≈0,165 và 0,631. Không đảo RGB, không lerp sang đen theo Z, không áp gamma vào τ. Với stock chỉ có màu minh họa, cần mẫu truyền tuyến tính qua chiều dài biết trước để tính −ln(Tref)/dref. Khi chưa có mẫu, giữ StockRGB như quy ước mỹ thuật riêng.
* [Turbidity trong core](../../ChemSimCore/src/core.cpp#L645) đã là hệ số 0–1. Mẫu giả sử đó là phần tán xạ tại 1 cm, dùng Ts=(1−turbidity)^(d_aq/RefCm). Tdirect=T·Ts. Thêm (1−Ts)·ScatterTintRGB·IncidentRGB·Tfront với Tfront≈sqrt(T) cho xấp xỉ giữa đường, IncidentRGB là độ sáng tán xạ tại bình đã hiệu chỉnh theo cảnh, bằng 0 khi không có sáng. Đây là mô hình một lần tán xạ, chưa hiệu chuẩn hệ số thể tích. Không cộng thêm SSS và một alpha sữa. Kết tủa lắng vẽ mesh riêng theo PrecipitateHeightM×100, màu từ core, morphology/4, tránh nhân đôi phần đục.
* [Pha hữu cơ](../../ChemSimCore/src/core.cpp#L594) hiện có OrganicLayerFraction theo thể tích và OrganicAbsorbanceRGB. Với kịch bản hữu cơ nổi, b từ §3. Vẽ PhaseCap tại b, F₀=((n₁−n₂)/(n₁+n₂))², một viền cong mảnh, không khe khí, không Fresnel nước–khí lần hai. Nếu core chưa có IOR từng pha, dùng tương phản truyền màu và viền mỹ thuật có ghi chú. Không suy diễn mọi dung môi hữu cơ đều nổi. Một proxy gộp không thể sắp chính xác scatter/ánh phản xạ nội bộ theo khoảng cách. Nếu cần, tính contribution của PhaseCap trong cùng shader tại giao tia với b và nhân T chỉ trên đoạn từ giao điểm tới mắt.
* **SM5**. Nếu GPU xác nhận RGB truyền đúng dùng lại Unlit với một đoạn gần đúng ở LOD xa. Nếu chỉ còn Grey Transmittance, dựng riêng Unlit alpha, a=1−min(T.r,T.g,T.b), Csrc=(T−(1−a))·B_ref/max(a,0.0001), cộng scatter đã chia a khi a>0. Csrc là màu chưa premultiply cho blend SrcAlpha. B_ref là màu nền tham chiếu tuyến tính ở bàn. Kết quả chỉ khớp trên nền đó. Giữ a=0 khi trong tuyệt đối, viền vẽ riêng. Không lấy SceneColor để sửa sai trong đám chai.

### Cầm, nghiêng và rót

Lấy cảm hứng từ [phỏng vấn về shader của Valve](https://www.uploadvr.com/alyx-liquid-shaders/). Đây là thuật toán đề xuất độc lập. Lọc gia tốc tay từ sai phân vận tốc, reset khi teleport. Trong world space lấy upTarget=normalize(a_hand−g), lọc thành nghiêng q bằng q″+2ζωq′+ω²q=ω²q_target, thử ζ=0,7 và f=1,7 Hz, ω=2πf, bước con ≤1/120 s. Giới hạn dao động phụ khoảng 4° khi đi. Đổi Up về local bằng inverse quaternion của chai. Chuyển động rót thực dùng FQuat::Slerp sẵn có.

Ở góc nghiêng, giữ thể tích bằng tìm s sao cho thể tích dưới Up·X=s bằng V. Với profile tròn xoay có thể tiền tính LUT theo dot(Up,Z) và f cả hai hướng, hoặc chia lát z. Mỗi lát R có c=(s−Up.z·z)/length(Up.xy). Diện tích bằng 0 khi c≤−R, πR² khi c≥R, còn lại R²·acos(c/R)+c·sqrt(R²−c²). Nếu Up.xy gần 0 dùng cả đĩa hoặc 0 theo dấu. Tích phân theo z rồi chia đôi s trong cực trị chiếu của proxy. Làm tương tự cho b. Cắt các tam giác lòng bình bằng mặt phẳng, nối cạnh thành contour, triangulate cap theo contour, dùng cùng mặt phẳng cho highlight và bọt. Không xoay một đĩa tròn xuyên thành. Khi qua miệng chỉ render dòng theo trạng thái rót được game xác nhận. Shader không sửa thể tích hay kích hoạt phản ứng.

**Reduced Motion** — đặt q,q′=0 ngay, Up theo trọng lực, không bob/sway, không rung UV, không nội suy dư, giới hạn nghiêng rót ≤15°. Giữ mực nước thật và tín hiệu nguy hiểm.

<a id="caustic"></a>
## 6. M_LabCaustic_Projected

Chọn **quad bám mặt bàn**, một ISM cho cùng material, Per Instance Custom Data cho màu, hướng, mức đầy và gain. Cảm hứng từ [GPU Gems 1, chương 2](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-2-rendering-water-caustics). Đây là xấp xỉ hội tụ ánh sáng, không giải đường tia hội tụ thật.

| Cách | Khi dùng | Giới hạn |
|---|---|---|
| Light Function | Nguồn sáng chung qua cửa hoặc chậu lớn. | Điều biến ánh sáng của đèn. Atlas RGB phải cấu hình đúng để truyền màu, có ràng buộc graph. Không thêm 20 đèn chỉ để vẽ 20 vệt. [Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-light-functions-in-unreal-engine) |
| Deferred decal | Bề mặt không phẳng hoặc cần dính nhiều tam giác. | Cần kiểm soát receiver, hộp chiếu và pass. DBuffer đổi albedo không tự cộng ánh sáng HDR. Tránh chiếu lên tay và nhãn. |
| Quad additive | Bàn phẳng, có mặt nhận xác định. | Không tự che sáng, không bám địa hình. Cần kiểm tra mặt nhận, mép bàn và nguồn. |

1. D là hướng tia từ nguồn tới bàn, chuẩn hóa. Với DirectionalLight dùng forward phát sáng, kiểm tra bằng bóng cọc. N là pháp tuyến mặt bàn, Q bất kỳ trên bàn, C tâm quang học trong phần ướt. μ=−N·D. Tắt khi μ≤0,1. t=dot(Q−C,N)/dot(D,N), X=C+tD. Chỉ nhận t≥0 và hit đúng mặt bàn. Không dùng hướng ngược từ điểm tới mặt trời để chiếu.
2. Đặt tâm quad tại X+N·0,02 cm, trục U theo hình chiếu D trên bàn, gần thẳng đứng dùng trục bàn. Bán trục thử 1,25R/max(μ,0,45) và 1,25R. Kiểm tra bốn góc, clip trong tọa độ mặt bàn hoặc fade tại biên. Độ sáng chia theo độ giãn diện tích. Tắt khi nhấc khỏi bàn, vỡ, không còn hit hoặc camera xa. Đừng trace CPU mỗi pixel. Cập nhật khi transform, ánh sáng hoặc trạng thái đổi.
3. Tính d_light của tia đại diện **theo D**, từ ngoài proxy về bàn, tái dùng phép giao của §5 trên CPU, không dùng d_camera. TransmissionRGB=Tglass·exp(−σaq d_aq−σorg d_org)·Ts. Giảm theo M bạc che đường sáng. KeyRGB=keyLinear·visibility·μ·receiverLinear, hiệu chỉnh gain theo exposure dự án. Kiểm tra vùng bóng bằng trace từ bình tới nguồn hay cờ vùng có nắng, bỏ qua chính proxy và kính. KeyRGB=0 khi đèn tắt. Với ánh sáng trời khuếch tán không có tia định hướng, không tạo vành sáng mạnh.
4. [Caustic.hlsl](Caustic.hlsl) → CMOT Float3 → Emissive Color, Unlit Additive, Opacity=1, depth test bật, không shadow, Before DOF. UV float2, TransmissionRGB và KeyRGB float3. Motion, PhaseRad, Contact, FillFraction, Gain scalar. Dùng f thể tích cho FillFraction của vệt. Contact=0..1 theo khoảng cách và mặt nhận. PhaseRad gói 0..2π, Motion theo độ rung thực, về 0 khi yên hoặc Reduced Motion. Gain đặt sau khi chuyển đơn vị ánh sáng sang scene linear. Không nhân pre-exposure hai lần.
5. Tách bóng tiếp xúc khỏi vệt sáng. Vẽ bóng rồi vệt rồi transmission. Bàn #161B22 sRGB ≈ (0,0080; 0,0110; 0,0160) linear nếu dùng làm albedo. Tránh áp màu này hai lần khi KeyRGB đã gồm phản hồi bàn. Nước trong cho vành hẹp trung tính, CuSO₄ chỉ còn phổ truyền thiên xanh, [Fe(SCN)]²⁺ thiên đỏ. Khi T rất nhỏ vệt phải tối, không normalize màu lên cực đại. Dưới bình rỗng tắt hoàn toàn hiệu ứng chất lỏng.

<a id="sort"></a>
## 7. Thứ tự vẽ và OIT

[UE 5.9 AVBOIT](https://dev.epicgames.com/documentation/unreal-engine/adaptive-voxelbased-order-independent-transparency-in-unreal-engine) và [Drobot, SIGGRAPH 2025](https://advances.realtimerendering.com/s2025/index.html). **Đặt Method rõ ràng**. Trang Epic ghi mặc định 0, tài liệu đi kèm Engine/Source/Runtime/Renderer/Private/OIT/AVBOIT.md ghi 1. Không suy ra trạng thái runtime từ một trong hai. Method chọn kỹ thuật, cờ hỗ trợ và khả năng nền tảng quyết định nó thực chạy hay fallback.

| Chế độ | Điều kiện và phạm vi | Quyết định |
|---|---|---|
| 0, sorted | Depth test với opaque, sort primitive rồi blend xa tới gần. Không tự sắp từng tam giác. | Baseline cả hai tier. |
| 1, AVBOIT | Desktop SM6, không MSAA. r.AVBOIT.Support=1 khi cook, r.AVBOIT.NonNanite=1 cho bình thường và hạt. RGB=1 để giữ màu. Froxel 8 px, 128 physical slices là cấu hình thử. | Thử nếu hai bình đổi thứ tự gây pop. Mất thứ tự trong cùng lát, viền có thể bậc thang. Không dùng refraction, distortion hay tự composite bằng SceneColor. |
| 2, MLAB sorted pixels | Project Enable Order Independent Transparency (Experimental), r.OIT.SortedPixels=1, RHI hỗ trợ raster ordered views. Kiểm tra sau restart/cook. Dữ liệu mỗi pixel hữu hạn, chi phí bộ nhớ và thao tác tăng theo mẫu. | Chỉ thử DX12 khi shader, ROV và ngân sách được xác nhận. Không bật chỉ vì GPU mang tên RTX. Không dựa vào nó trên SM5. |
| SortedTriangles / hai lượt | SortedTriangles chỉ sắp trong mesh. Hai lượt dùng hai component hoặc mesh section đảo winding, cull mặt trước để vẽ mặt xa rồi cull mặt sau để vẽ gần. | Chỉ dùng với vỏ hero lồi. Two Sided một draw không đảm bảo thứ tự. Không chạy Beer–Lambert trên cả hai lượt. |

AVBOIT có đường xử lý Thin Translucent chung trong ThinTranslucentTransmittance.ush. Điều này không bảo đảm mọi tổ hợp Slab, Thin, Niagara, Before/After DOF và Lumen cho ảnh đúng. Lumen HQ chỉ giải lớp đầu. OIT không tạo phản xạ nhiều lớp hay giải Snell. Với MLAB cũng không kỳ vọng distortion tách được từng vật. Kiểm tra permutation thật, không chỉ nhìn CVar. Dùng r.AVBOIT.Visualize 1 và GPU capture để xác nhận pass, trả 0 trước khi đo. Thay Method tạo lại render state, không bật tắt theo từng frame. Xem thêm [GDC Adaptive OIT](https://gdcvault.com/play/1014547/Adaptive-Order-Independent-Transparency-A) và [Weighted Blended OIT, JCGT](https://jcgt.org/published/0002/02/09/) để phân biệt các họ thuật toán.

### TranslucencySortPriority khi Method=0

Chỉ so sánh trong cùng translucency pass. Giá trị lớn vẽ muộn. Xếp **toàn bộ bình**, gồm cả stock bottle, xa đến gần theo dot(Center−Camera,Forward), rank xa nhất 0, B=16·rank. Dùng bounds thực của nhóm. Hai vật có khoảng depth rời nhau thì theo thứ tự tuyệt đối. Khi khoảng giao nhau, giữ thứ tự cũ nếu chênh tâm dưới 0,5–1 cm và silhouette giao nhau. Tạo danh sách từ thứ tự frame trước, đổi cặp kề khi vượt ngưỡng, tie ban đầu bằng ID ổn định. Không dùng comparator có hysteresis vi phạm tính bắc cầu. Chỉ cập nhật component khi rank đổi, ưu tiên nhóm thật sự chồng trên màn hình.

| Thành phần | High / Ultra DX12 | Potato DX11 |
|---|---:|---:|
| Nhãn, kim loại, bạc masked, cặn đặc | opaque depth | opaque depth |
| Bóng tiếp xúc / tụ quang | −32 / −31 | −32 / tắt |
| Vỏ sau riêng nếu có | B+0 | bỏ |
| Cặn bán trong, bọt chìm | B+1 | B+1 hoặc masked |
| Giao pha nếu tách mesh | B+2 | gộp |
| Thân tích phân một lần | B+3 | B+3 |
| Cap và meniscus | B+4 | B+4 |
| Kính gần, môi | B+5 | B+5 |
| Hơi ngay miệng, lửa và bọt nổi | B+6 | B+6 |

Ưu tiên này gần đúng cho view FPS từ trên xuống. Không thể phân đoạn chính xác hạt nằm giữa hai phần chất lỏng chỉ nhờ sort priority. Bọt chìm bị lọc quá mức nếu vẽ trước toàn bộ volume. Khói rời khỏi miệng phải tách bounds và sắp cùng không gian, không gắn priority 20 toàn cảnh. Khi không thể xác định thứ tự cho hai vật giao nhau, ưu tiên bỏ mặt dư hoặc tích hợp trong cùng shader trước khi thử OIT. Không tắt depth test.

**Highlight**. Dành CustomDepth cho vật đang ngắm. Hiện r.CustomDepth=1 đủ cho một mask depth, dùng 3 nếu cần CustomStencil ID. Proxy kín đơn giản chỉ ghi CustomDepth, tắt Render in Main Pass và Render in Depth Pass, không shadow. So sánh với SceneDepth rồi vẽ viền theo chênh lệch lân cận để không xuyên tường. Nếu trực tiếp dùng translucent bật Allow Custom Depth Writes và thử ngưỡng opacity. Proxy riêng đáng tin hơn ở vùng trong suốt. Kiểm tra không có outline trên chất lỏng, caustic hay mặt trong.

<a id="light"></a>
## 8. Ánh sáng chụp kính

[Dark-field và bright-field](https://www.bieberphoto.com/2014/01/20-shooting-glass/) · [Reflection Captures](https://dev.epicgames.com/documentation/unreal-engine/reflections-captures-in-unreal-engine) · [Rect Lights](https://dev.epicgames.com/documentation/unreal-engine/rectangular-area-lights-in-unreal-engine).

```text
                    hậu cảnh tối, mờ
             strip A |          | strip B
                       \      /
                         (O)       bình
                cờ tối         cờ tối
                          ↑
                       camera
```

1. Khóa EV100, white balance và bloom khi duyệt. Bàn có normal vi mô, roughness khởi điểm 0,42–0,58. Tách ánh sáng đọc nhãn khỏi ánh sáng tạo hình kính. Tắt lần lượt từng nguồn để biết vệt nào đến từ đâu.
2. Dark-field dùng nền tối sau vùng thao tác, hai dải đứng ở hai bên hơi lùi sau bình, góc phương vị khoảng ±110–135° đo từ hướng bình→camera. Thử panel rộng 4–8 cm, cao 45–75 cm, cách tâm nhóm 40–80 cm, sáng trái/phải khoảng 1:0,5. Dịch dải tới khi thấy hai vệt tách nhau chạy theo thân và gãy đúng tại vai. Giữ 1–3 pixel ở vệt hẹp khi nhìn gần. Phóng rộng nguồn nếu TAA làm mất vệt.
3. Bright-field dùng tấm sáng khuếch tán phía sau và cờ đen đứng ngoài hai mép để tạo biên tối trên nền cửa sáng. Không tăng skylight toàn phòng để cứu một bình. Duyệt cả nền trắng lẫn đen để phát hiện lớp xám.
4. Một SkyLight dùng HDRI trung tính, tránh bake hai lần dải đèn. Với High kiểm tra Lumen, reflection environment và đường forward thật. Nếu thiếu dải, thử một cặp Rect Light chung ở bàn, tắt Cast Shadows, giới hạn attenuation radius, giảm cường độ, kiểm tra Affect Translucent Lighting. Rect Light vẫn có diffuse và chi phí theo pixel. Không coi nó là đèn specular-only. Nếu bàn bị cháy, ưu tiên dải trong cubemap riêng của kính hoặc thẻ sáng trong môi trường phản chiếu, không tăng exposure. Thẻ emissive trong thế giới có thể làm GI nhiễu.
5. Potato dùng Box Capture cho phòng và thử một Sphere Capture trên khu thao tác, build lại sau khi dịch nguồn tĩnh. Một số đường translucent chỉ chọn một capture, tránh biên chuyển nằm trên bàn. Unlit không tự đọc capture. Dùng TextureCube HDR được cấp rõ ràng, độ phân giải 128–256, mip theo roughness, lookup bằng reflection vector world, neo theo phòng. Tách Fresnel khỏi truyền màu, T_out=(1−F)·Tglass và L_out=F·Lenv. Tắt analytic strip nếu cubemap đã có cùng vệt. Duyệt ở 60% thực, không sharpen bù viền bị mất.

<a id="cvars"></a>
## 9. Ma trận CVar đề xuất

Đây là **đích cấu hình**, không phải dump runtime. Dấu / chỉ High rồi Ultra. Xác nhận trong Development sau khi áp tier và Post Process Volume. [Epic CVar reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-console-variables-reference) và [Lumen](https://dev.epicgames.com/documentation/unreal-engine/lumen-global-illumination-and-reflections-in-unreal-engine). Các cờ cook dùng chung cho hai RHI của cùng executable.

| CVar hoặc tùy chọn | High / Ultra DX12 | Potato DX11 |
|---|---|---|
| RHI, shader | -dx12 SM6 | -dx11 SM5 |
| r.ScreenPercentage | 85 / 100, so ngang 85 | 60 tại 1280×720 |
| r.AntiAliasingMethod | 2 / 4 theo dự án | 4 hiện tại, A/B 2 nếu nghẽn |
| r.DynamicGlobalIlluminationMethod | 1 | 0 |
| r.ReflectionMethod | 1 | 2 hiện tại, thử 0 nếu dùng cube riêng |
| r.SSR.Quality | theo scalability | 0 nếu tắt SSR, kiểm tra vật opaque |
| r.Shadow.Virtual.Enable | 1 | 0 |
| r.Substrate | 1 project | cùng project, shader giản lược |
| r.Lumen.HardwareRayTracing | 0 | 0 |
| r.Lumen.AsyncCompute | 0 theo workaround của dự án | không áp dụng |
| r.Lumen.Reflections.Allow | 1 | 0 |
| r.Lumen.Reflections.DownsampleFactor | 2 / 1 nếu đạt | không áp dụng |
| r.Lumen.Reflections.MaxRoughnessToTrace | 0,24 High / trả scalability | không áp dụng |
| r.Lumen.TranslucencyReflections.FrontLayer.Allow | 0 / 1 | 0 |
| r.Lumen.TranslucencyReflections.FrontLayer.Enable | 0 / 1 khi thử | 0 |
| r.Lumen.TranslucencyReflections.FrontLayer.EnableForProject | 0, không ép toàn project | cùng project |
| r.Lumen.TranslucencyReflections.FrontLayer.DepthThreshold | giữ 1024 ULP, không phải cm | không áp dụng |
| r.TranslucentLightingVolume | 1 | 1 nếu khói lit, thử 0 khi đã kiểm tra mọi VFX |
| r.TranslucencyLightingVolumeDim | 32 / 64 | 16–32 nếu bật |
| r.OIT.Method | 0, thử 1 rồi 2 riêng | 0 |
| r.AVBOIT.Support | 1 nếu cần thử, read-only | cùng project, SM5 không chạy |
| r.AVBOIT.NonNanite | 0, đặt 1 khi thử AVBOIT | 0 |
| r.AVBOIT.RGB | 1 khi thử | không áp dụng |
| r.OIT.SortedPixels | 0 project, chỉ bật bản thử MLAB | cùng project, Method=0 |
| r.OIT.SortedTriangles | 0 | 0 |
| r.CustomDepth | 1, hoặc 3 khi cần stencil | 1, hoặc 3 khi cần stencil |
| FastPath (MID, không phải CVar) | 0 | 1 + shader riêng |

Allow là cổng chất lượng, Enable là override bật lớp đầu. Khi Allow=1, Enable=0 vẫn cần xem PPV và EnableForProject. Trong Engine/Config/BaseScalability.ini, ReflectionQuality@2, @3, @Cine lần lượt 0/0, 1/0, 1/1. Front Layer chỉ tăng độ sắc phản xạ trên lớp đầu, lớp sâu vẫn dùng radiance cache. Không sửa được thứ tự hoặc khúc xạ lặp. Tăng cạnh volume từ 32 lên 64 làm số voxel tăng tám lần, không đồng nghĩa thời gian frame tăng tám lần. Không nhầm r.TranslucentLightingVolume với r.TranslucencyLightingVolumeDim.

<a id="qa"></a>
## 10. Nghiệm thu tích hợp

* **Đơn vị**. 1 cm, A=1, turbidity=0 phải khớp chemsim_liquid_rgb theo hợp đồng đã chọn. Thử T(d₁+d₂)=T(d₁)·T(d₂), T(0)=1, đổi thứ tự hai pha thuần hấp thụ không đổi T. So ảnh EXR tuyến tính trước tonemap, cô lập truyền qua bằng nền trắng, tắt phản xạ khi test. Kiểm tra cap và thân không cùng hấp thụ.
* **Hình học**. 0/1/10/50/90/100%, đảo thể tích sai số <0,1% dung tích danh định. Nhìn ngang, trên xuống, sát đáy, qua cổ, nghiêng và rót. Kiểm tra bình cầu dùng giải riêng. Miệng không hở, không đĩa đen, không xuất hiện nước giả ở 0. Đặt vạch lưới và một viên opaque, nghiệm thu một silhouette, không ghost khi camera dịch ngang.
* **Màu**. H₂O, NaOH, CuSO₄, KMnO₄, [Fe(SCN)]²⁺, huyền phù, hai pha, bạc 0/0,5/1. Kiểm tra nhãn đúng chiều, lớp hữu cơ mỏng, mép sáng hơn lõi trên nền đều, không tự phát quang khi tắt đèn. Caustic mất khi rỗng, nhấc bình, tắt nguồn, vào bóng hoặc ra mép bàn. So với [ảnh và mốc sẵn có](../Overnight_Phase5/Comparison.json).
* **A/B**. Dùng Development có GPU timestamp, cùng driver, cắm nguồn, mức TGP, nhiệt độ, camera, ánh sáng, exposure, cùng cấu hình TAAU, tắt VSync và dynamic resolution. Chạy lại năm pose, thêm cận cảnh 20 bình, quay ngang cắt trục, khói xuyên nền và tay cầm. Làm nóng PSO, tối thiểu 120 frame rồi 5 lượt × 300 frame cho mỗi biến thể, xen kẽ AB/BA. Không chụp ảnh trong cửa sổ đo. Thu GPU track trong Unreal Insights, stat gpu và ProfileGPU nếu khả dụng. Ghi CPU frame, GPU frame, VRAM đỉnh, draw, overdraw, p50/p95, p99 và FPS=1000/mean(frame_ms). So delta theo cặp. Không cộng các pass chồng lấp.
* **Thứ tự thử**. Baseline hiện tại → Default Lit → Thin → Slab đơn cùng mesh → thêm Path → cap → caustic 1/5/20 → Front Layer 0/1 → AVBOIT/MLAB với None → tách riêng thử PNO khi Method=0. Ghi Translucency, Distortion, FrontLayer, Reflections, OIT resolve và frame tổng. Nếu vệt quá đắt giảm diện tích quad, cull theo màn hình, giảm số vệt trước khi hạ độ chính xác màu.
* **Cổng**. High 85% p95 ≤16,67 ms, ≥60 FPS từng pose, caustic delta GPU <0,30 ms ở 20 bình. Xác nhận không vượt ngân sách bộ nhớ cục bộ mà DXGI báo. Kiểm tra SM5 cook thật, không missing permutation, không fallback checkerboard. Test cả Reduced Motion và iGPU đích. Sau khi tích hợp thực hiện quy trình build, import, smoke và chụp GPU của dự án. Lưu và duyệt trực tiếp ảnh DX12 và DX11 ở Reports/VisualReview. Chưa có ảnh hoặc số đo UE cho thiết kế mới.

<a id="links"></a>
## 11. Nguồn đối chiếu

* **Epic** — [Lit Translucency](https://dev.epicgames.com/documentation/en-us/unreal-engine/lit-translucency-in-unreal-engine), [Substrate](https://dev.epicgames.com/documentation/unreal-engine/overview-of-substrate-materials-in-unreal-engine), [Refraction modes](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/ERefractionMode), [Lumen Performance Guide](https://dev.epicgames.com/documentation/unreal-engine/lumen-performance-guide-for-unreal-engine), [AVBOIT 5.9](https://dev.epicgames.com/documentation/unreal-engine/adaptive-voxelbased-order-independent-transparency-in-unreal-engine), [Light Functions](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-light-functions-in-unreal-engine).
* **Engine cài trên máy**, từ Engine/ — Build/Build.version, Config/BaseScalability.ini, Shaders/Private/DistortionCommon.ush, Shaders/Private/ThinTranslucentTransmittance.ush, Shaders/Shared/SubstrateDefinitions.h, Source/Runtime/Engine/Public/Materials/MaterialExpressionSubstrate.h, Source/Runtime/Renderer/Private/OIT/AVBOIT.md. Dùng để xác nhận pin, đơn vị, điều kiện hỗ trợ và mặc định khác tài liệu web.
* **Đồ họa thời gian thực** — [Michał Drobot, Adaptive Voxel-Based Order-Independent Transparency, SIGGRAPH 2025](https://advances.realtimerendering.com/s2025/index.html), [Adaptive Order Independent Transparency, GDC](https://gdcvault.com/play/1014547/Adaptive-Order-Independent-Transparency-A), [McGuire và Bavoil, JCGT 2013](https://jcgt.org/published/0002/02/09/), [Juan Guardado và Daniel Sánchez-Crespo, Rendering Water Caustics, GPU Gems](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-2-rendering-water-caustics).
* **Quang học và kỹ thuật mỹ thuật** — [PBRT 4e](https://www.pbr-book.org/4ed/Reflection_Models/Dielectric_BSDF), [Yining Karl Li, Nested Dielectrics](https://blog.yiningkarlli.com/2019/05/nested-dielectrics.html), [Tom Looman, Custom Depth](https://tomlooman.com/unreal-engine-custom-depth/), [Bieber Photographic, Shooting Glass](https://www.bieberphoto.com/2014/01/20-shooting-glass/), [UploadVR dẫn video phỏng vấn Matthew Wilde](https://www.uploadvr.com/alyx-liquid-shaders/). Nguồn cuối là tường thuật về hiệu ứng, không công bố mã Valve.

# Ma trận thành phần anion × cation 2D

[Mở bảng tương tác](compound-matrix-2d.html) · [Hợp đồng JSON](compound-generation-matrix.json) · [Dữ liệu xuất](compound-matrix-2d.json)

Mỗi hàng là `anionId`, mỗi cột là `cationId`. Chọn một ô không điều chế hóa chất. Công thức trung hòa điện không chứng minh chất tồn tại bền hoặc phản ứng khả thi.

## Nguồn và định danh

Nguồn duy nhất: `Assets/ChemistryLab/Resources/Chemistry/compound-generation-matrix.json`. `CompoundGenerationMatrix` và `CompoundMatrix2D` đọc cùng tài liệu. `scripts/export-matrix.mjs` xuất bảng Pages cùng SHA-256 dữ liệu nguồn.

```text
Ion ID + công thức + điện tích
       ↓
Hàng anion × cột cation
       ↓
GCD → tỉ lệ tối giản → công thức hình thức
       ↓
Ngoại lệ → ghi đè tính chất → bối cảnh và bằng chứng

Thành phần bình + điều kiện (luồng riêng)
       ↓
Phản ứng mẫu → redox → luật động có giới hạn
       ↓
Kiểm tra điều kiện → kết quả trong game
```

API: `TryGetCell(anionId, cationId, out cell)`. `Cells` duyệt theo hàng anion rồi cột cation. Khóa cũ vẫn là `cationId|anionId`; dùng `ToLegacyCoordinate(cationId, anionId)` để chuyển đổi. Không lưu hóa chất bằng vị trí hàng/cột. `iron-two` và `iron-three` là hai ID riêng.

| Thành phần | Số lượng |
| --- | ---: |
| Ion | 46: 21 anion, 25 cation |
| Ô 2D | 525 |
| Bị loại | 8 |
| Có bằng chứng theo phạm vi hẹp | 4 |
| Thành phần hình thức | 513 |
| Ghi đè tính chất cũ, gồm oxit | 45 |
| Tọa độ oxit riêng được generator cũ chấp nhận | 48 |
| Tổng tọa độ cũ / công thức khác nhau | 565 / 541 |

Đây là độ phủ dữ liệu, không chứng nhận khoa học cho toàn bộ chất. Danh mục `oxide:element:oxidationState` nằm riêng; không tạo cation giả trong nước cho oxit phi kim. Bảng 2D cũng không giả định mọi ion, đặc biệt oxide, tồn tại tự do trong nước.

## Tỉ lệ và ví dụ khớp code

Với `qc > 0`, `qa < 0`, `g = gcd(qc, abs(qa))`:

```text
cationCount = abs(qa) / g
anionCount = qc / g
cationCount * qc + anionCount * qa = 0
```

| Hàng anion | Cột cation | Cation : anion | Công thức |
| --- | --- | --- | --- |
| sulfate (−2) | sodium (+1) | 2 : 1 | Na2SO4 |
| phosphate (−3) | calcium (+2) | 3 : 2 | Ca3(PO4)2 |
| hydroxide (−1) | copper-two (+2) | 1 : 2 | Cu(OH)2 |
| acetate (−1) | hydrogen (+1) | 1 : 1 | CH3COOH |

Ion đa nguyên tử lặp lại cần ngoặc. Ghi đè CH3COOH giữ cách viết thông dụng nhưng không thay số nguyên tử; không có nghĩa axit yếu phân li hoàn toàn. C# dùng Unicode chỉ số dưới; bản xuất dùng ASCII. `AtomCounts` được suy ra từ công thức và kiểm tra thành phần qua ghi đè.

## Trạng thái, điều kiện và bằng chứng

| Trường | Ý nghĩa |
| --- | --- |
| formalComposition | Tỉ lệ trung hòa điện; chưa xác lập tính bền hoặc phản ứng |
| literatureSupported | Chỉ khẳng định đúng nội dung notes trong phạm vi nguồn |
| excluded | Có lý do loại; formula=null, vẫn giữ tỉ lệ hình thức |
| unsupported | Phạm vi chưa mô hình hóa; chưa có ô hiện tại |
| propertyReviewed | Ghi đè tính chất nội bộ cũ, không phải chứng nhận độc lập |
| heuristic | Phân loại bằng luật cũ, không phải phép đo |

`conditionIds` dẫn tới bối cảnh của khẳng định, **không phải predicate được engine thực thi**. `ReactionConditionEngine` kiểm tra riêng những điều kiện đã triển khai. `evidenceIds` dẫn tới nguồn có tiêu đề, URL, phạm vi và ngày truy cập. Không bịa Ksp hoặc ngưỡng thực nghiệm. `AuthorizesReaction` luôn false trên ô ma trận. Điểm `.98/.72` của API cũ là hằng số phần mềm, không phải xác suất khoa học.

Bốn ô có nguồn: sodium|chloride, barium|sulfate, hydrogen|hydroxide, hydrogen|acetate. Đọc notes và scope trước khi sử dụng. Nguồn cho một ví dụ không chứng nhận những ô còn lại.

Ngoại lệ ưu tiên hơn ghi đè: ammonium|hydroxide không tạo chai NH4OH tinh khiết; silver|hydroxide không đại diện hydroxide độc lập bền. Ngoại lệ ngăn tạo công thức tại ô đó, không tự sinh phương trình chuyển hóa.

## Đọc ma trận 3D

[Bản 3D tương tác](compound-matrix-3d.html) và trình xuất bảng 2D dùng chung
[mô hình thành phần ion](compound-matrix-model.js). Đổi danh mục **Ion** hoặc
**Oxit** ngay trên thanh công cụ.

| Danh mục | Trục X | Trục Y | Tầng Z | Hiện mặc định | Bị loại |
| --- | --- | --- | --- | ---: | ---: |
| Ion | Nguyên tố hoặc nhóm cation | Anion kèm điện tích | Điện tích cation | 493 | 7 |
| Oxit | Nguyên tố | Số nguyên tử O trong công thức thực nghiệm | Số oxi hóa dương | 48 | 1 |
| Oxit → Bộ lọc → Đối chiếu cặp ion với O²⁻ | Nguyên tố hoặc nhóm cation | O²⁻ | Điện tích cation | 24 | 1 |

Hai danh mục chính cho 541 công thức khác nhau. Chế độ đối chiếu giữ nguyên
25 ô của hàng O²⁻ trong bảng 2D. Trong đó, 23 công thức cũng có trong danh mục
oxit, H₂O còn xuất hiện ở H⁺ và OH⁻, còn cặp NH₄⁺ và O²⁻ bị loại. Chọn **Cùng
công thức** để so sánh hai bản ghi và nguồn tính chất. Số oxi hóa trong oxit
không biểu thị điện tích của một ion tự do.

Các cation cùng công thức dùng chung cột X. Ví dụ, FeCl₂ và FeCl₃ nằm cùng
cột Fe, hàng Cl⁻ ở hai tầng +2 và +3. NH₄ là một nhóm nguyên vẹn. Chỉ những
điện tích và số oxi hóa có trong dữ liệu nguồn mới có điểm. Cột trong **Bộ lọc**
đếm số điểm khớp trước khi lọc Z. Số nguyên tử O vẫn lọc được độc lập ở ma trận ion.
Bật **Tọa độ bị loại** trong **Bộ lọc nâng cao** để xem dấu ×, tỉ lệ hình thức
và lý do loại.

**Trên** chiếu XY, **Trước** chiếu XZ và **Bên** chiếu YZ. Trong mỗi ô, các
điểm xếp theo trục còn lại, từ trái sang phải rồi từ trên xuống dưới. Ô bị lọc
giữ chỗ để các điểm khác không đổi thứ tự. Khi xoay, di chuyển hoặc thu phóng
trong không gian 3D, các hạt giữ nguyên vị trí và kích thước trong lưới. Nếu các
điểm thẳng hàng theo hướng nhìn, xoay nhẹ hoặc lọc theo tầng Z để tách chúng.
Bảng chi tiết luôn dùng tọa độ gốc.

Dùng ô chọn ở đầu chú giải để đổi ý nghĩa của màu và hình. Cách phân nhóm
chỉ thay ký hiệu và bỏ lựa chọn trong chú giải cũ. Góc nhìn, tọa độ, tầng Z
và các bộ lọc bên cạnh vẫn giữ nguyên. Chọn một mục trong chú giải để lọc,
chọn lại để xem tất cả các nhóm. Số bên cạnh mỗi mục đếm các điểm khớp với
các bộ lọc còn lại. Tọa độ bị loại không thuộc nhóm nào.

- **Độ tan trong nước** là cách phân nhóm mặc định, theo bảng dưới đây.
- **Trạng thái** chia thành rắn, lỏng và khí theo dữ liệu mô phỏng. Nhóm lỏng
  gồm cả dung dịch. Chi tiết từng chất vẫn ghi rõ khi đó là dung dịch.
- **Họ hợp chất** dùng cùng phân loại với **Bộ lọc**. Chú giải chỉ hiện các
  họ có mặt trong danh mục đang xem.

| Ký hiệu độ tan | Ý nghĩa |
| --- | --- |
| Tròn xanh dương | Tan |
| Tam giác xanh lục | Ít tan |
| Vuông cam | Không tan |
| Thoi tím | Phản ứng với nước |
| Gạch ngang xanh ngọc | H₂O là dung môi |
| Vòng rỗng xám | Chưa rõ |

Bản ghi tính chất riêng được ưu tiên. Với oxit thiếu bản ghi, đồ thị dùng
ước tính từ cặp O²⁻ có cùng công thức nếu có. Nếu chỉ biết nhóm kim loại
hoặc phi kim, đồ thị ghi **Chưa rõ**. Chỉ dùng các nhóm này để đọc mô phỏng.
Chúng không xác nhận độ tan thực nghiệm hay cho phép một phản ứng. Họ hợp
chất vẫn chọn được trong **Bộ lọc**. Xem màu mô phỏng của chất ở bảng chi tiết.

## Kiểm tra và mở rộng

```powershell
node scripts/export-matrix.mjs
node scripts/validate-project.mjs
node scripts/export-matrix.mjs --check
```

Unity: chạy `ChemistryLab.Desktop.Editor.DesktopLabBuild.ValidateOnly`. Đối chiếu C# với Pages bằng `ChemistryLab.Desktop.Editor.MatrixParityExport.Export`, rồi:

```powershell
node scripts/validate-project.mjs --unity-parity Logs/matrix-unity-parity.json
```

Kiểm tra ID duy nhất, dấu điện tích, tham chiếu, tỉ lệ tối giản trung hòa, số nguyên tử qua ghi đè, ngoại lệ và tương thích generator. Actions kiểm tra tĩnh trước Pages; không thay thế kiểm thử Unity hoặc chứng minh tính khả thi của mọi phản ứng.

Mở rộng bằng ion có ID ổn định và nguồn rõ; thêm ghi đè/ngoại lệ theo bằng chứng, thêm **luật phản ứng riêng** khi cần chuyển hóa. Không tăng mức bằng chứng chỉ để tăng độ phủ.

## Giới hạn và nguồn

Chưa giải đầy đủ nhiệt động, hoạt độ, phức chất, hydrate, cơ chế hữu cơ hoặc kết tủa định lượng theo Ksp. Quy tắc độ tan/màu/nguy hại cũ được giữ để tương thích, chưa rà nguồn toàn bộ. Oxit như P2O5 có thể là công thức thực nghiệm thay vì công thức phân tử đầy đủ.

- [OpenStax: Ionic and Molecular Compounds](https://openstax.org/books/chemistry-2e/pages/2-6-ionic-and-molecular-compounds): điện tích, ion đa nguyên tử, thành phần hợp chất.
- [OpenStax: Classifying Chemical Reactions](https://openstax.org/books/chemistry-2e/pages/4-2-classifying-chemical-reactions): ví dụ ion, axit–bazơ và kết tủa trong phạm vi của nguồn.

Trạng thái kiểm thử lấy từ báo cáo tương ứng mã hiện tại; báo cáo cũ không chứng nhận bản thay đổi mới.

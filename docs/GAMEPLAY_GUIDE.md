# Hướng dẫn chơi Chemistry Lab 3D

> **Lưu ý giáo dục:** Đây là mô phỏng hóa học giáo dục. Các mức thưởng, phạt, quy tắc thiết bị và tương tác đều là luật mô phỏng trong game, không thay thế quy chuẩn an toàn phòng thí nghiệm thực tế.

---

## 1. Sảnh, chế độ chơi và cài đặt

Từ **Sảnh (HomeHub)**, chọn **Chơi** để mở 4 chế độ:

1. **Quản lý phòng lab (Sự nghiệp):** Nhận 30 hợp đồng theo 5 chương (Demo có 12 hợp đồng chương 1–2), quản lý tín dụng, mua hóa chất/thiết bị/đồ bảo hộ và trả phí duy trì phòng lab.
2. **Phòng Đặc Biệt:** Khám phá khoáng chất tự nhiên và vật tư không giới hạn, tách biệt hoàn toàn tiền và chỉ số an toàn khỏi Sự nghiệp. Dùng vé 30 phút (nhận ở ngày 3 & 7 khi điểm danh) hoặc mở khóa vĩnh viễn trong Cửa hàng.
3. **Giám định Vô tận (Endless Dispatch):** Nhận mẫu ẩn theo độ khó 1–3 với số lượt đo/ngân sách giới hạn, nộp danh sách ion nhận diện để ghi điểm & chuỗi thắng.
4. **Huấn luyện (20 bài):** Chia thành 4 nhóm (**Cơ bản**, **Thiết bị**, **Trong phòng**, **Đo và quan sát**), kèm chế độ thực hành trực tiếp với `H₂O`.

Ngoài ra có nút **Thử nghiệm tự do (Sandbox)** mở sẵn toàn bộ thiết bị và bỏ qua chi phí/hình phạt.

### Cài đặt (5 trang)
- **Đồ họa:** Chế độ cửa sổ, độ phân giải (`1280×720` đến `4K`), giới hạn FPS, VSync, 4 mức chất lượng (**Ultra DX12 → Potato DX11**) và tỷ lệ dựng hình (`r.ScreenPercentage`). Đổi API DX11/DX12 yêu cầu khởi động lại.
- **Âm thanh:** Lưu riêng âm lượng và trạng thái tắt tiếng cho từng nhóm kênh.
- **Điều khiển:** Độ nhạy chuột, đảo trục Y và gán lại 3 nhóm phím (gán trùng phím sẽ tự hoán đổi).
- **Tổng quát:** Chọn 1 trong **12 ngôn ngữ** (`Settings → General → VI Tiếng Việt`).
- **Lối chơi & Trợ năng:** Bật/tắt **Giảm chuyển động (Reduced Motion)**, **Giảm chớp sáng**, chế độ **Lớp học** (tắt phạt) và **Khắc nghiệt (Hardcore)** (hai chế độ này loại trừ nhau).

---

## 2. Thao tác cơ bản trong phòng

1. Nhấn `C` hoặc nhấn `E` vào khay bên tủ hóa chất. Tìm `H2O` hoặc `CuSO4`. Chọn một chất để lấy vào tay. Khi đang cầm chai hoặc hũ, chọn chất khác để đổi. Khi cầm dụng cụ, tủ đặt hóa chất trên khay.
2. Nhấn `Q` để mở nắp. Nhắm vào bình trên bàn rồi dùng chuột trái. Giữ để rót chất lỏng, nhấp một lần cho mỗi phần chất rắn. Cuộn để thay đổi lưu lượng hoặc khối lượng theo bước 0,05 g. Có thể dùng cân để chọn tới 0,001 g.
3. Để xem CuSO₄ hòa tan trong game, cấp H₂O và một phần CuSO₄ (s) vào cùng bình theo thứ tự bất kỳ. Theo dõi màu và nhấn `V` để xem thành phần. Lượng chất rắn chưa tan có thể còn ở đáy.
4. Đặt chai bằng `E` khi ngắm vào chỗ trống đủ rộng trên bàn. Nhấn `E` vào khay tủ để trả chai đang cầm. Trong tủ, chọn **Trả vào tủ** hoặc **Trả tất cả**. Tủ tự đóng nắp và giải phóng khe. Việc trả chai không hoàn lại lượng đã cấp.

- **Cốc & Bồn rửa:** Nhấn `Shift + E` để nhấc cốc rỗng. Tại bồn rửa, `E` ưu tiên rửa cốc đang cầm, sau đó đến bình gần nhất trong phạm vi `1,8 m`.
- Khi cầm dụng cụ và ngắm vào bình, hoặc khi xem thành phần bằng `V`, máy tự thu góc nhìn về 62°. Giữ chuột phải để nhìn gần hơn ở 50°. Rời mục tiêu để trở về góc nhìn đã chọn. Chế độ giảm chuyển động đổi góc nhìn tức thì và giữ nguyên vị trí mắt.
- Bài **Di chuyển** đặt sẵn H₂O. Đi đến bàn giữa, nhắm vào nhãn H₂O và giữ chuột phải đến khi hoàn thành. Bài rót yêu cầu cầm đúng chai, mở nắp, rót thành công, nhấn `V` trên đúng bình và đặt chai xuống chỗ trống.
- **Hướng dẫn nhanh:** Nhắm vào bất kỳ dụng cụ nào rồi nhấn `H` để mở thẳng bài hướng dẫn tương ứng.
- **Menu & Khẩn cấp:** Nhấn `Tab` hoặc `Esc` để mở/đóng menu. Kể cả khi đang yêu cầu tắm vòi sen khẩn cấp, `Esc` vẫn mở được menu để chỉnh cài đặt hoặc thoát game.

---

## 3. Đồ bảo hộ, Cửa hàng và Điểm danh

- **Điểm danh 7 ngày:** Nhận tín dụng và vật tư mỗi ngày; ngày 3 và ngày 7 tặng thêm vé Phòng Đặc Biệt. Tiền thưởng ưu tiên trừ nợ trước nếu đang ghi nợ.
- **Đồ bảo hộ trong Sự nghiệp (5/5 món):** Mở **Cửa hàng → Đồ bảo hộ** hoặc nhấn `E` tại tủ bảo hộ. Mua áo, găng, kính, ủng (`10` tín dụng/món) và mặt nạ lọc khí (`150` tín dụng; tổng `190/200` vốn ban đầu), sau đó chọn **Đeo** từng món để đạt `5/5` trên góc phải HUD trước khi thao tác mẫu. Nếu thiếu tiền mua đồ bảo hộ, hệ thống cho phép ghi nợ và trừ dần vào thu nhập sau.
- **Cửa hàng (7 mục):** Tách rõ hóa chất/khoáng chất, thiết bị, đồ bảo hộ và vé mở khóa. Dải xanh lá báo đã sở hữu, dải xanh lam ghi giá; nhấp thẻ để xem công dụng, tồn kho hoặc chỉnh số lượng mua.
- Tủ chứa đủ 102 hóa chất trong bản Full, gồm 81 hũ bột hoặc tinh thể, hai hũ kim loại kiềm, 16 chai trong và ba chai hổ phách. Khay có tám khe tương ứng với ba hũ bột, một hũ kim loại kiềm, hai chai trong và hai chai hổ phách. Vạch màu đánh dấu những chất đã lấy. Khi hết chỗ, hãy trả chai lọ trước khi chọn thêm.
- Trong Sự nghiệp, NaOH, bộ oxi hóa khử và bộ tạo phức được tính bằng gam. Bộ hữu cơ có hai phần riêng, 5 g chất rắn và 150 mL dung môi. Hồ sơ cũ giữ nguyên tỉ lệ vật tư còn lại trong gói.

---

## 4. Dụng cụ và trạm thí nghiệm

Buret và pipet chia độ được cấp từ một bình nguồn. Cầm dụng cụ, nhấp vào bình dung dịch đã chuẩn bị, rồi nhấp vào bình nhận khác. Một nhấp buret chuyển 0,05 mL. Giữ để nhỏ liên tục. Lượng đã chuyển được trừ khỏi bình nguồn. Nhấn `Q` để bỏ chọn nguồn. Với hóa chất lỏng, có thể cầm chai đã mở và nhấn `E` lên dụng cụ để nối trực tiếp. Muốn gắp Cu, mở hũ Cu, đặt lên bàn rồi dùng kẹp nhấp vào hũ và bình nhận.

| Trạm / Dụng cụ | Cách dùng trong game |
|---|---|
| **Máy tính phân tích (`E`)** | Xem giờ (chu kỳ ngày/đêm 12 phút), số dư, phí duy trì, phổ **UV–Vis** (`380–750 nm`), đường **Chuẩn độ pH**, hồ sơ mẫu và nhận/nộp hợp đồng. |
| **Cân phân tích** (`60` tín dụng) | Nhấn `E` vào thân cân để trừ bì với khay trống. Cầm hũ bột mở nắp, nhấn **Chuột trái** vào cân để nạp bột (`Chuột phải + Cuộn` chỉnh từng `0,001 g`). Nhấn `E` lấy khay rồi nhấn **Chuột trái** vào bình để đổ (`Q` bỏ mẫu). |
| **Bếp khuấy từ** (`90` tín dụng) | `E` bật/tắt gia nhiệt, cuộn chuột chọn `30–80 °C` (nấc `5 °C`), **Chuột trái** bật/tắt khuấy từ (tăng tốc độ tan glucose). |
| **Phễu lọc & Kính hiển vi** (`65` tín dụng) | Cầm phễu rời (`E`), nhấp **Chuột trái** vào bình mẫu rồi `E` vào giá lọc để tách dịch lọc vào cốc và giữ cặn trên kính đồng hồ (tối đa `5 g`). Mở kính hiển vi cạnh máy tính (`E`) để soi hạt cặn ở `10× / 40× / 100×`. |
| **Bộ sinh hàn** (`115` tín dụng) | Thu nước cất từ mẫu nước muối: cuộn chọn mức thu (nấc `5 mL`), nhấn `E` để chạy/tạm dừng. |
| **Thìa bột & Cối chày** (`35` tín dụng) | Mở nắp hũ bột (`Q`), dùng thìa chọn `0,05–2 g` rồi lấy mẫu. Mang thìa/khay chứa glucose đến cối (`E`) để nghiền mịn giúp tan nhanh hơn. |
| **Bộ thu khí (chậu nước)** | Nối ống dẫn với bình nguồn trong phạm vi tối đa `1,8 m`. Khi đầy, tấm kính đậy đầu thu và đường thoát ở nguồn tự mở. |
| **Giá 4 ống nghiệm & Chổi rửa** | Mỗi ống chứa tối đa `20 mL` với pH, chỉ thị và thành phần độc lập; rửa bằng `R` hoặc chổi ống nghiệm. |
| **Ngăn kéo & Cửa ra sân** | `E` hoặc con lăn mở ngăn kéo (từ 60% để cất/lấy đồ, `Q` đóng). Cửa kính cạnh bàn sinh hàn mở ra sân ngắm cảnh bằng `E`. |

---

## 5. Gợi ý ca làm việc đầu tiên

1. Vào **Sự nghiệp**, mua và đeo đủ **5/5 món đồ bảo hộ** (hoặc vào **Thử nghiệm tự do** để làm quen trước).
2. Mở **Sự nghiệp → Tổng hợp**, nhận bài **Pha loãng · C₆H₁₂O₆** và nạp vào một bình trống.
3. Dùng phễu/ống đong bổ sung nước vào bình nhiệm vụ, kiểm tra bằng `V` và đối chiếu nồng độ/khối lượng trên máy tính trước khi bấm **Nộp**.
4. Dành lại ít nhất `15` tín dụng cho phí duy trì (thu sau mỗi 3 hợp đồng thành công).

---

## 6. An toàn, hậu quả và tiến trình

- **Thưởng hợp đồng:** Đạt 100 điểm lần đầu thưởng `100` tín dụng, `+25` nếu không có sự cố và `+25` cho mẫu tổng hợp đạt độ tinh khiết `≥ 95%`.
- **Hậu quả sự cố (trong Sự nghiệp thường):**
  - Phơi nhiễm khí độc ngoài tủ hút: `-15` sức khỏe, `-10` tín dụng.
  - Quá nhiệt: `-20` sức khỏe, `-15` tín dụng.
  - Đốt nổ mẫu dễ cháy: `-75` sức khỏe, `-80` tín dụng.
  - Ăn mòn (khi thiếu bảo hộ): `-15` sức khỏe, `-10` tín dụng.
  - Oxy hóa gặp chất dễ cháy / đun nóng: `-10` sức khỏe (`-25` nếu thiếu bảo hộ), `-15` tín dụng.
- **Phục hồi:** Hết sức khỏe hoặc vỡ bình sẽ khóa thao tác và yêu cầu dùng **vòi sen khẩn cấp** (phí `20` tín dụng, thiếu sẽ ghi nợ). Ở chế độ **Khắc nghiệt (Hardcore)**, tử vong sẽ đặt lại toàn bộ tiến trình sự nghiệp (giữ nguyên Cài đặt).
- **Sổ tay & Thành tựu:** Tự động ghi nhận mọi phương trình hóa học duy nhất (lần đầu trong Sự nghiệp cộng `10` tín dụng), theo dõi bộ 7 màu lửa Bunsen, gương bạc và 59 mốc thành tựu (Full) / 38 mốc (Demo).
- **Hồ sơ lưu trữ:** Schema v5 tự động nâng cấp hồ sơ cũ v1–v4 mà vẫn giữ thành tựu cũ.

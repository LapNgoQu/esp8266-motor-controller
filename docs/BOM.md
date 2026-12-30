# BOM — danh sách linh kiện

Phiên bản v1.1.0, hai motor rung chổi than 5V. Số lượng cho **một bộ**. Chưa xác định dòng định mức/khởi động của motor thật, vì vậy công suất nguồn và giới hạn dòng driver phải xác nhận trước khi mua.

| Ref | Linh kiện | SL | Thông số / lựa chọn | Bắt buộc |
|---|---|---:|---|---|
| U1 | NodeMCU ESP8266 | 1 | NodeMCU 1.0 ESP-12E/ESP-12F, GPIO logic 3.3V | Có |
| U2 | Module Mini dual H-bridge | 1 | Module IN1–IN4, MOTOR-A/B, nguồn +/−; dạng MX1508, không ENA/ENB | Có |
| M1, M2 | Motor rung DC | 2 | Motor DC chổi than 5V, xác nhận dòng chạy và khởi động | Có |
| SW1 | Nút nhấn nhả | 1 | Thường hở (NO), bấm nối D5 xuống GND | Có |
| R1, R2 | Điện trở | 2 | 10 kΩ, 1/4 W hoặc SMD tương đương; kéo IN1/IN3 xuống GND | Có / khuyến nghị an toàn |
| PS1 | Nguồn DC motor | 1 | 5V ổn áp; dòng đáp ứng dòng khởi động và biên dự phòng, có giới hạn dòng/bảo vệ | Có |
| USB1 | Cáp USB dữ liệu + nguồn | 1 | Phù hợp cổng NodeMCU, dùng nạp và cấp nguồn ESP | Có |
| C1, C2 | Tụ gốm chống nhiễu | 2 | 100 nF, ≥10V, đặt sát 2 cực từng motor DC chổi than nếu cần/chưa có | Tùy chọn |
| C3 | Tụ lọc nguồn | 1 | 100–470 µF, ≥10V (đúng cực), đặt gần nguồn driver nếu nguồn bị sụt/ nhiễu | Tùy chọn |
| J1… | Dây nối / header / terminal | 1 bộ | Dây nguồn đủ tiết diện; hàn chắc hoặc đầu nối phù hợp | Có |
| ENC1 | Vỏ, đệm, vít | 1 bộ | Cố định motor và mạch, tránh chạm chập / căng dây; thông thoáng | Tùy chọn |

## Chọn nguồn và driver

- Xác nhận dòng chạy và dòng khởi động của mỗi motor theo thông số thật. Không dựa vào tên thương mại “L298N Mini” để suy ra dòng chịu tải.
- Hai kênh được cấp PWM luân phiên trong firmware, nhưng dòng ở thời điểm khởi động vẫn có thể cao. Chọn nguồn 5V đủ cho motor có dòng cao nhất cộng dự phòng; không dùng chân 3V3 của ESP làm nguồn motor.
- Nếu nguồn chung toàn bộ thiết bị được thiết kế lại, tính thêm dòng đỉnh Wi-Fi của ESP và bộ ổn áp phù hợp. Thiết kế mặc định dùng USB riêng cho NodeMCU và nguồn 5V riêng cho motor, nối GND chung.
- Nếu đúng IC MX1508, datasheet nêu mức logic HIGH tối thiểu 2V trong điều kiện thử; do đó 3.3V có thể điều khiển trực tiếp. Giới hạn nhiệt/dòng của board thực tế có thể thấp hơn thông số IC.
- Không tăng điện áp motor trên 5V để bù sụt áp khi chưa có thông số xác nhận.

Không đưa giá linh kiện vì chưa có yêu cầu báo giá hoặc nhà cung cấp cụ thể.

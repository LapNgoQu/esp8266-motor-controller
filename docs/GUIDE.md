# Hướng dẫn firmware

## 1. Cài và nạp Arduino IDE

1. Cài Arduino IDE 2.x.
2. File → Preferences → Additional Boards Manager URLs: `https://arduino.esp8266.com/stable/package_esp8266com_index.json`.
3. Mở Boards Manager, tìm **esp8266 by ESP8266 Community**, chọn phiên bản **3.1.2** và Install.
4. Mở thư mục `firmware/ESP8266_Vibration` và file `ESP8266_Vibration.ino`. Tên thư mục trùng tên sketch, giữ nguyên khi giải nén.
5. Tools → Board: NodeMCU 1.0 (ESP-12E Module). CPU 80 MHz, tốc độ upload 115200, flash size theo board thực (thường 4 MB).
6. Đổi `AP_PASSWORD` (8–63 ký tự ASCII) và `WEB_PASSWORD` trong mã nguồn. Chỉ thay trong bản local, không commit thông tin thật.
7. Cắm cáp USB dữ liệu, chọn COM. Chưa cấp nguồn motor trong lúc nạp.
8. Nhấn Verify rồi Upload. Mở Serial Monitor 115200 baud để xem tên AP/IP.
9. Không cần thư viện ngoài: ESP8266WiFi, ESP8266WebServer và EEPROM nằm trong Core.

### Lỗi collectHeaders trên Core 3.1.2

Bản v1.0 dùng kiểu gọi mảng + số lượng dẫn đến lỗi template đã báo:

```cpp
const char *headers[]={"X-Motor-Control"};
server.collectHeaders(headers,1);
```

Trong v1.1.0 đã sửa thành `server.collectHeaders("X-Motor-Control");`. Không sửa thư viện hệ thống, không cần hạ Core.

## 2. Vào trang điều khiển

- Kết nối AP `ESP8266-MOTOR-xxxxxx`, mật khẩu thử mặc định `12345678` nếu chưa đổi.
- Mở **http://192.168.4.1** (không dùng https), đăng nhập `admin` / `12345678` nếu chưa đổi.
- Chọn mode, PWM và nhịp; START chạy, STOP dừng. Nút Lưu cấu hình ghi EEPROM; các thay đổi chưa lưu sẽ mất khi reset.
- Trong mục **Kết nối Wi-Fi nhà**, nhập SSID/mật khẩu mạng 2.4 GHz, nhấn lưu. Thao tác này dừng motor. AP vẫn bật nhưng có thể bị ngắt ngắn khi thay đổi kênh Wi-Fi; kết nối lại AP để đọc IP mạng nội bộ.
- Điện thoại/máy tính cùng mạng gia đình có thể dùng địa chỉ IP mà trang hiển thị. Nếu router đổi IP DHCP, truy cập AP để kiểm tra lại.
- Bấm Xóa cấu hình Wi-Fi nhà để bỏ thông tin đã lưu (AP vẫn hoạt động).
- Báo “Mất kết nối” không có nghĩa motor đã dừng. Giữ MODE khoảng 1 giây hoặc ngắt nguồn motor.

## 3. Mười chế độ

Gọi T là nhịp cơ sở 100–2000 ms. Thời gian xung được tính số nguyên ms, ít nhất 60 ms; mặc định T=500 ms. Khoảng nghỉ sau mỗi xung tối thiểu 30 ms, mode 4/5 nghỉ max(30 ms, 0.35T). Các thời gian dưới đây là lệnh phần mềm, không phải phản hồi cơ khí motor.

| Mode | Tên | Chuỗi xung lặp | Thời lượng xung (khi T=500 ms) |
|---:|---|---|---|
| 1 | Luân phiên đều | A B | 500, 500 ms |
| 2 | Nhịp nhanh | A B | 250, 250 ms |
| 3 | Nhịp chậm | A B | 1000, 1000 ms |
| 4 | Nhịp đôi | A A B B | 300 ms / xung, nghỉ 175 ms |
| 5 | Nhịp ba | A A A B B B | 300 ms / xung, nghỉ 175 ms |
| 6 | Ngắn – dài | A B | 250, 750 ms |
| 7 | Dài – ngắn | A B | 750, 250 ms |
| 8 | Tăng dần nhịp | (A B) × 5 | Mỗi cặp: 800 → 650 → 500 → 375 → 250 ms/xung |
| 9 | Giảm dần nhịp | (A B) × 5 | Mỗi cặp: 250 → 375 → 500 → 650 → 800 ms/xung |
| 10 | Ngẫu nhiên | A B | Mỗi xung ngẫu nhiên 250–1000 ms |

PWM 0% không cấp điện dù trạng thái chạy vẫn bật. Đổi nhịp hoặc mode khi chạy khởi động lại chuỗi từ đầu với đoạn nghỉ. Trình duyệt truy vấn trạng thái mỗi 250 ms; xung nhanh có thể không hiện đủ trên giao diện. Tần số PWM 500 Hz, range 0–1023.

## 4. Nút vật lý

- Bấm ngắn: chuyển mode 1 → 2 … → 10 → 1. Khi đang dừng, đổi mode không tự chạy.
- Giữ khoảng 1 giây: START/STOP. Không lặp lại trong cùng một lần giữ.
- Nút được kéo lên nội bộ và chống dội 35 ms. Giữ nút lúc boot bị bỏ qua đến khi nhả.
- Muốn lưu mode vừa chọn, dùng nút Lưu trên web.

## 5. API nội bộ (dành cho phát triển)

Tất cả endpoint cần HTTP Basic Authentication. POST cần header `X-Motor-Control: 1` và body form-urlencoded. Không mở Internet; không gửi Wi-Fi thật qua mạng không tin cậy.

| Method / route | Tham số | Kết quả |
|---|---|---|
| GET / | — | Giao diện HTML |
| GET /api/status | — | JSON trạng thái: running, active, mode, power, beat, ap, ap_ip, sta_connected, sta_configured, sta_ip |
| POST /api/control | run=0/1, mode=1..10, power=0..100, beat=100..2000 (có thể gửi riêng từng trường) | JSON trạng thái |
| POST /api/save | — | Lưu cấu hình, JSON trạng thái |
| POST /api/wifi | ssid, pass; cả hai rỗng để xóa | Dừng motor, lưu Wi-Fi, áp dụng sau phản hồi |

Ví dụ thử đọc trạng thái (chỉ với password mặc định thử nghiệm):

```sh
curl -u admin:12345678 http://192.168.4.1/api/status
```

Dừng motor:

```sh
curl -u admin:12345678 -H "X-Motor-Control: 1" -d "run=0" http://192.168.4.1/api/control
```

HTTP 400 nếu tham số không hợp lệ, 401 nếu chưa xác thực, 403 nếu thiếu header POST, 500 nếu lưu EEPROM thất bại.

## 6. Duy trì

EEPROM lưu mật khẩu Wi-Fi dạng rõ; trước khi bán/tặng thiết bị cần xóa cấu hình hoặc xóa flash, kiểm tra không còn thông tin cá nhân. Web server đồng bộ có thể làm lệch khoảng thời gian xung khi mạng chậm; firmware không phải hệ thống thời gian thực cứng. Không dùng nó như thiết bị an toàn hoặc điều trị y tế.

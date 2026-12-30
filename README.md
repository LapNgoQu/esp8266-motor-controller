# ESP8266 Vibration Controller

Firmware điều khiển hai motor rung DC 5V chạy luân phiên theo nhịp, dùng **NodeMCU ESP8266 + module Mini dual H-bridge (loại thường được bán dưới tên Mini L298N / MX1508)**. Không cần ENA/ENB. Điều khiển bằng trình duyệt và nút MODE vật lý.

**Phiên bản:** v1.1.0 · **Mục tiêu biên dịch:** ESP8266 Arduino Core 3.1.2 · **Trạng thái:** đã kiểm tra mô phỏng thuật toán; cần xác nhận biên dịch và kiểm thử mạch thật.

> Module theo ảnh người dùng có IN1–IN4, MOTOR-A/B, nguồn +/−. IC nhiều khả năng là MX1508; hãy kiểm tra ký hiệu chip thật và thông số module trước khi cấp điện. Không áp dụng sơ đồ jumper/ENA/ENB của L298N kích thước lớn.

## Tính năng

- 10 chế độ nhịp với 2 motor chạy luân phiên; chỉ một kênh được cấp PWM tại mỗi thời điểm.
- PWM 0–100%, tần số 500 Hz; nhịp cơ sở 100–2000 ms.
- Web tiếng Việt, responsive, START/STOP, trạng thái lệnh PWM, chọn mode và cấu hình Wi-Fi.
- AP độc lập + Wi-Fi nhà 2.4 GHz đồng thời; mạng nội bộ, không cần Internet.
- Nút MODE: bấm ngắn đổi chế độ 1→10→1, giữ khoảng 1 giây để START/STOP; chống dội 35 ms.
- Lưu mode/PWM/nhịp và Wi-Fi vào EEPROM theo lệnh lưu. Reset luôn dừng cả hai motor.
- Khoảng nghỉ tối thiểu 30 ms giữa các xung; bộ lập lịch millis() không dùng delay().

## Bắt đầu nhanh

1. Mua linh kiện theo [BOM](docs/BOM.md).
2. Tắt nguồn và đấu dây theo [hướng dẫn phần cứng](docs/HARDWARE.md).
3. Cài Arduino IDE, ESP8266 Core **3.1.2**, chọn NodeMCU 1.0 (ESP-12E Module).
4. Mở [firmware/ESP8266_Vibration/ESP8266_Vibration.ino](firmware/ESP8266_Vibration/ESP8266_Vibration.ino), đổi mật khẩu AP/web trong mã nguồn và nạp.
5. Kết nối AP `ESP8266-MOTOR-xxxxxx` (đuôi là mã chip), mở http://192.168.4.1.
6. Đăng nhập, thử một motor ở mode 1, PWM phù hợp rồi kiểm tra motor thứ hai.
7. Nếu muốn, cấu hình Wi-Fi gia đình từ trang điều khiển.

| Mặc định khi chưa thay mật khẩu | Giá trị |
|---|---|
| Wi-Fi AP | ESP8266-MOTOR-xxxxxx |
| Mật khẩu AP | 12345678 |
| Web | http://192.168.4.1 |
| Tài khoản web | admin |
| Mật khẩu web | 12345678 |
| Mode / PWM / nhịp | 1 / 80% / 500 ms |

**Bảo mật:** mật khẩu trên chỉ là giá trị thử nghiệm công khai. Đổi `AP_PASSWORD`, `WEB_PASSWORD` trước khi sử dụng. Không commit mật khẩu đã đổi, SSID/mật khẩu Wi-Fi thật hoặc file flash dump lên GitHub. HTTP Basic Auth và mật khẩu Wi-Fi lưu EEPROM không cung cấp mã hóa đầu-cuối; chỉ dùng trong mạng tin cậy, không mở port ra Internet.

## Đấu nối tóm tắt

| NodeMCU | Mini driver / thiết bị |
|---|---|
| D1 / GPIO5 | IN1 (PWM motor A) |
| D2 / GPIO4 | IN3 (PWM motor B) |
| GND | IN2, IN4, driver −, nguồn − |
| D5 / GPIO14 | Nút MODE, chân còn lại GND |
| USB | Nguồn NodeMCU riêng |

Nguồn động cơ 5V → module +/−. MOTOR-A → motor 1; MOTOR-B → motor 2. Mắc **hai điện trở 10 kΩ**, mỗi IN1/IN3 kéo xuống GND. Không nối 5V vào GPIO/3V3. Xem [sơ đồ và kiểm tra nguồn](docs/HARDWARE.md).

## Cấu trúc repo

```text
esp8266-vibration-controller/
├── README.md
├── CHANGELOG.md
├── .gitignore
├── .github/workflows/firmware.yml
├── firmware/ESP8266_Vibration/
│   └── ESP8266_Vibration.ino
├── docs/
│   ├── BOM.md
│   ├── HARDWARE.md
│   ├── GUIDE.md
│   └── TESTING.md
└── tests/
    └── test_firmware.py
```

- [Hướng dẫn nạp, sử dụng, 10 chế độ và API](docs/GUIDE.md)
- [Checklist kiểm thử và cách xử lý lỗi](docs/TESTING.md)
- [Lịch sử phiên bản](CHANGELOG.md)

## Biên dịch bằng Arduino CLI (tùy chọn)

```sh
arduino-cli core update-index --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core install esp8266:esp8266@3.1.2 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2 firmware/ESP8266_Vibration
```

Workflow GitHub Actions có sẵn để chạy kiểm thử host và biên dịch với core 3.1.2 trên push/pull request. Chưa chạy workflow từ môi trường tạo gói này.

## Đưa lên GitHub

Giải nén ZIP. Tạo repository mới (khuyên chọn Private trước), tên gợi ý `esp8266-vibration-controller`. Không cần tạo README hoặc .gitignore trên GitHub nếu đã có gói này. Từ thư mục gốc vừa giải nén, mở Git Bash/Terminal:

```sh
git init
git add .
git commit -m "Initial release v1.1.0"
git branch -M main
git remote add origin https://github.com/YOUR-USERNAME/esp8266-vibration-controller.git
git push -u origin main
```

Thay YOUR-USERNAME bằng tên tài khoản. Nếu chưa cài Git, có thể tải các tệp lên bằng **Add file → Upload files**, hoặc dùng GitHub Desktop để giữ cả thư mục ẩn `.github`. Kiểm tra tab Actions sau khi push; muốn phát hành ZIP/firmware đã kiểm chứng thì tạo Release sau khi test thực tế.

Chưa đặt giấy phép mã nguồn; chủ repository quyết định quyền sử dụng trước khi công khai.

## Tham khảo

- [ESP8266 Arduino Core 3.1.2 — cài đặt](https://arduino-esp8266.readthedocs.io/en/stable/installing.html)
- [ESP8266 Arduino Core — PWM](https://arduino-esp8266.readthedocs.io/en/stable/reference.html)
- [MX1508 datasheet](https://uelectronics.com/wp-content/uploads/2018/04/MX1508_Datasheet.pdf) (áp dụng nếu đúng IC)
- [MX1508 pinout / PWM](https://hoani.net/guides/engineering/electronics/mx1508)
# esp8266-motor-controller
# esp8266-motor-controller

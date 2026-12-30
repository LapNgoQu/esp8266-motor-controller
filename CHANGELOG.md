# Changelog

## v1.1.0 — 2026-12-30

- Mục tiêu module Mini dual H-bridge dạng MX1508, không có ENA/ENB.
- PWM_A ở GPIO5 → IN1, PWM_B ở GPIO4 → IN3; IN2/IN4 nối GND. Điều chỉnh tần số PWM mặc định từ 1000 Hz xuống 500 Hz.
- Sửa lỗi biên dịch ESP8266WebServer Core 3.1.2: dùng `server.collectHeaders("X-Motor-Control")`.
- Cập nhật chú thích firmware và giao diện web, giữ nguyên 10 chế độ, AP+STA, EEPROM và nút MODE.
- Thêm BOM, sơ đồ, hướng dẫn, checklist, kiểm thử host và GitHub Actions biên dịch.
- Chưa xác nhận build trên toolchain Xtensa/ESP8266 hoặc mạch thật.

## v1.0.0

- Firmware ban đầu điều khiển 2 motor qua PWM với 10 mode, AP + Wi-Fi nhà, web, EEPROM và nút MODE.
- Sơ đồ ban đầu dùng driver L298N lớn với ENA/ENB; không áp dụng cho module Mini.

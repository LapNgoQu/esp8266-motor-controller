# Kiểm thử và khắc phục lỗi

## Kiểm tra tự động

Chạy từ thư mục gốc (Python 3 + g++ ; Node.js tùy chọn cho JavaScript):

```sh
python3 tests/test_firmware.py
```

Script trích bộ lập lịch và nút từ firmware thật, biên dịch/kiểm thử C++ trên host với GPIO/thời gian/EEPROM giả lập; kiểm tra thứ tự và thời lượng 10 mode, không đồng thời cấp PWM, duty 0/100%, checksum, đổi mode, tràn millis(), bấm nút và giữ nút. Node.js kiểm tra cú pháp JS nhúng. Test không thay thế việc build flash hay chạy trên ESP8266.

Workflow Actions thực hiện test trên host và biên dịch core 3.1.2. Môi trường tạo gói không có Arduino CLI hoặc Xtensa toolchain; kết quả build thật chưa xác nhận.

## Checklist nghiệm thu thực tế

Đánh dấu sau khi tự kiểm tra, không phải tuyên bố đã qua kiểm thử:

- [ ] Arduino IDE Verify thành công với ESP8266 Core 3.1.2.
- [ ] Upload thành công và Serial Monitor 115200 thấy tên AP/IP.
- [ ] Trước khi START, cả hai motor không chạy khi cấp nguồn hoặc reset.
- [ ] AP kết nối được, đăng nhập web đúng; mật khẩu sai bị từ chối.
- [ ] Thử riêng motor A, B; không có xung PWM đồng thời trên IN1/IN3 (đo logic analyzer nếu có).
- [ ] Đủ 10 chế độ, kiểm tra nhịp ngắn/dài, tăng/giảm và random.
- [ ] PWM 0% không chạy; PWM 100% không vượt thông số dòng/nhiệt thực tế.
- [ ] Bấm ngắn chuyển mode, mode 10 quay về 1; giữ một giây START/STOP.
- [ ] STOP, mode change, reset hoạt động như mô tả.
- [ ] Lưu cấu hình, tắt/bật nguồn: mode/PWM/beat được khôi phục, trạng thái chạy không được khôi phục.
- [ ] Wi-Fi nhà 2.4 GHz kết nối; AP vẫn khả dụng; xóa cấu hình Wi-Fi hoạt động.
- [ ] Mất kết nối web: motor vẫn chạy theo thiết kế; nút MODE và công tắc nguồn dừng được thiết bị.
- [ ] Đo kiểm sụt nguồn, nhiệt driver, cơ cấu cố định motor ở tải thực tế.

## Xử lý lỗi thường gặp

| Triệu chứng | Cách kiểm tra |
|---|---|
| Lỗi collectHeaders args | Dùng v1.1.0; dòng gọi đúng là `server.collectHeaders("X-Motor-Control");` |
| Không có COM | Cáp USB có dữ liệu; driver USB-UART phù hợp chip NodeMCU, chọn đúng board/cổng |
| Motor không chạy | Kiểm tra START, PWM >0, 5V tại driver, GND chung, IN1/IN3, IN2/IN4 LOW, MOTOR-A/B; không giữ motor kẹt |
| Hai motor nhầm thứ tự | Kiểm tra ngõ MOTOR-A/B đúng cặp IN1/2 và IN3/4; đối chiếu nhãn module |
| ESP reset lúc motor bật | Kiểm tra dòng khởi động và sụt áp; tách nguồn motor/USB, nối GND chung, thêm tụ lọc thích hợp |
| Web không mở | Kết nối AP; truy cập HTTP 192.168.4.1, kiểm tra VPN/dữ liệu di động; xem Serial Monitor |
| Wi-Fi nhà không kết nối | Kiểm tra SSID/mật khẩu, 2.4 GHz, WPA2/khả năng tương thích; reconnect AP để thử lại |
| Motor rung yếu ở PWM thấp | Motor DC thường cần duty đủ cao để khởi động; thử hợp lý, kiểm tra dòng và nhiệt; không tăng nguồn quá định mức |
| Trạng thái giao diện không bắt kịp | Poll 250 ms có thể bỏ qua xung ngắn; dùng máy đo logic hoặc quan sát motor, không coi UI là cảm biến |

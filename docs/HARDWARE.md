# Phần cứng & sơ đồ đấu dây

## Nhận diện module

Bo mạch đỏ nhỏ, hai tụ lọc, có bốn input IN1/IN2/IN3/IN4, hai cặp output MOTOR-A/MOTOR-B và nguồn CN1 ký hiệu +/−. Dạng thương mại Mini L298N, thường dùng MX1508 hoặc IC tương tự. Không có ENA/ENB. Ký hiệu IC trong ảnh tham khảo chưa đọc chắc chắn; đối chiếu module trên tay với datasheet và nhãn trước khi cấp nguồn. Không dùng sơ đồ chân của L298N lớn.

## Sơ đồ

```mermaid
flowchart LR
  subgraph USB["NodeMCU ESP8266 (USB riêng)"]
    D1["D1 / GPIO5"]
    D2["D2 / GPIO4"]
    D5["D5 / GPIO14"]
    G["GND"]
  end
  subgraph DR["Mini H-bridge"]
    I1["IN1"]
    I2["IN2"]
    I3["IN3"]
    I4["IN4"]
    P["+"]
    N["−"]
    A["MOTOR-A (2 chân)"]
    B["MOTOR-B (2 chân)"]
  end
  D1 --> I1
  D2 --> I3
  I1 --- R1["10 kΩ"] --- G
  I3 --- R2["10 kΩ"] --- G
  I2 --- G
  I4 --- G
  D5 --- SW["MODE (NO)"] --- G
  V5["Nguồn ổn áp +5V"] --- P
  V0["Nguồn âm / 0V"] --- N
  N --- G
  A --- M1["Motor rung 1 - 5V"]
  B --- M2["Motor rung 2 - 5V"]
```

| Tín hiệu | NodeMCU | Module / thiết bị |
|---|---|---|
| PWM A | D1 (GPIO5) | IN1 |
| PWM B | D2 (GPIO4) | IN3 |
| A hướng cố định | GND | IN2 |
| B hướng cố định | GND | IN4 |
| Mass | GND | CN1 −, nguồn − |
| Nguồn driver | Không nối GPIO | CN1 + → +5V |
| MODE | D5 (GPIO14) | Nút NO đến GND |
| Pull-down | GND | IN1 và IN3, mỗi chân qua 10 kΩ |
| Motor 1 | — | Hai chân MOTOR-A |
| Motor 2 | — | Hai chân MOTOR-B |

Theo ảnh mặt trước khi chữ MOTOR-A/B ở dưới và hướng đọc bình thường, hàng input từ trái sang phải là IN4, IN3, IN2, IN1; cặp nguồn bên trên bên phải ghi − và +. **Luôn ưu tiên nhãn thực tế trên board, không dựa vào vị trí nếu board đã xoay**.

## Nguyên lý

| IN1 | IN2 | IN3 | IN4 | Lệnh |
|---|---|---|---|---|
| PWM | LOW | LOW | LOW | Motor A |
| LOW | LOW | PWM | LOW | Motor B |
| LOW | LOW | LOW | LOW | Dừng cấp điện cho cả hai |

Motor có quán tính nên có thể vẫn rung ngắn trong đoạn nghỉ; "chỉ một motor" là chỉ một kênh được kích PWM. Với MX1508, trạng thái hai input LOW không cấp điện cho motor; kiểu dừng phụ thuộc IC thực tế. Firmware không đảo chiều, không có cảm biến tốc độ/dòng.

## Trình tự lắp và thử

1. Rút USB và nguồn motor. Kiểm tra cực +/−, xác định đúng input và output.
2. Hàn/mắc pulldown 10 kΩ, IN2/IN4 xuống GND, nối GND chung; đấu hai PWM và nút.
3. Chưa gắn motor; cấp USB cho ESP trước, vào web và xác nhận trạng thái dừng. Nguồn motor chưa bật.
4. Tắt nguồn, gắn một motor vào A. Cấp nguồn đúng 5V; chọn mode 1, thử vài giây ở PWM phù hợp dòng/tải rồi STOP. Nếu motor không khởi động hoặc nóng, dừng và kiểm tra dòng/nguồn; không giữ motor ở trạng thái kẹt.
5. Tắt nguồn, gắn motor B. Thử luân phiên chậm trước. Kiểm tra nguồn sụt, ESP reset hoặc module quá nóng.
6. Cố định mạch và motor chắc chắn để tránh rung làm tuột đầu nối, dây chạm nhau.
7. Nếu cần dừng khẩn cấp, ngắt nguồn motor bằng công tắc/nguồn có thể tiếp cận. Nút MODE/web là điều khiển phần mềm, không phải chức năng an toàn độc lập.

Không đấu GPIO vào điện áp 5V, không đấu motor vào GPIO, không cấp nguồn cao hơn điện áp định mức motor. Nguồn motor riêng vẫn phải có GND chung với ESP. Khi thay đổi dây, ngắt nguồn cả hai phía trước.

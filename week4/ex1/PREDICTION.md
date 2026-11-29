# W4.1 – PREDICTION (điền TRƯỚC khi nộp design doc cho mentor duyệt)

- **MSSV**: `2452882` | **MCU**: `STM32F103C8T6` (Cortex-M3 @ 72 MHz, 20 KiB SRAM) | **Ngày nộp**: `19/11/2026`
- **Nguồn tham số**: `include/params.h`, `PARAMS.md` *(sinh bằng `py tools/gen_params.py 2452882`, bị `.gitignore`)* và SSOT [include/mixed_criticality_design.h](include/mixed_criticality_design.h).
- **Nhãn nguồn**: **Đo** = số đo thật ở tuần trước; **Suy luận** = tính từ số đo/ngân sách tuần trước; **Ước lượng** = chưa đo, W4.2 phải đo bằng DWT (sai số cho phép `W4E3_WCRT_TOLERANCE_PERCENT = 12%`).

**Nhật ký sửa đổi trước khi mentor duyệt** *(mọi chỉnh sửa thực hiện trước khi duyệt và trước khi có số đo W4.2)*:

| Ngày | Thay đổi chính | Lý do kỹ thuật |
|---|---|---|
| 18/11/2026 | Bản đầu; hiệu chỉnh C_HI(`control`) 90 → 97 µs | Cộng đúng các khoản phân rã (70 + 11 + 16 = 97 µs) |
| 19/11/2026 | Nâng `I2C1` lên 400 kHz đọc burst 14 B (`imu`: 165/332 µs); giảm vòng DMA RX 256 → 128 B (RAM 11.776 B); nền ISR 2,10%, ngưỡng stale > 3 tick | Đủ accel + gyro trong chu kỳ 2 ms; giữ ISR UART RX ≤ 16 µs; loại báo stale giả |
| 19/11/2026 | Vá `UART_FLOOD` mask thêm `DMA1_Ch5 HTIE/TCIE`; chuẩn hóa bảng nguồn kế thừa theo từng Week | Dập bão ngắt 1.562,5 Hz khi flood liên tục 1 Mbps; minh bạch nguồn W1–W3 |
| 29/11/2026 | **Errata sau kiểm toán (đã có số đo W4.2; KHÔNG đổi bất kỳ con số nào trong bảng RTA)**: đổi nhãn nguồn dòng SPSC (Đo → Suy luận) và dòng ISR I2C (Suy luận → Ước lượng); định nghĩa lại cột "Jitter margin" là cận trên độ trễ; thêm phép thử độ nhạy R(control) có ISR | Số đo 24 cycle của W2.2 là phần tử 4 B, không phải slot 28 B; 3,18 µs không có trong báo cáo W2.1; ISR ưu tiên cao hơn mọi task chưa nằm trong R(control) |

---

## 1. Dự đoán RTA (Bảng T / D / C / R khớp `W4E1_RTA_TABLE`)

| Role | Criticality | T (µs) | D (µs) | C_LO (µs) | C_HI / `wcet_us` (µs) | R_LO dự đoán (µs) | R_HI / `response_time_us` (µs) | Margin D − R_HI (µs) | Priority |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `control` | **HI** | 1.000 | 1.000 | 70 | **97** | 70 | **97** | 903 *(Margin tới trần 113 µs, tính theo cận trên độ trễ: **16**)* | **8** |
| `imu` | **HI** | 2.000 | 2.000 | 165 | **332** | 235 | **429** | 1.571 *(E2E chờ bus: 862 → **1.138**)* | **7** |
| `telemetry` | **LO** | 10.000 | 10.000 | 180 | **180** *(Shed → 0)* | 415 | **609** *(Shed → N/A)* | 9.391 | **5** |
| `shell` | **LO** | 50.000 | 200.000 | 420 | **420** *(Shed → 0)* | 835 | **1.126** *(Shed → N/A)* | 198.874 | **3** |
| `idle_aux` | **LO** | 100.000 | 100.000 | 250 | **250** *(HI → 80)* | 1.155 | **1.376** *(HI → 509)* | 98.624 | **2** |

### 1.1. Phân rã WCET C_i (72 MHz, `-O2`) và Nguồn Kế thừa theo từng Week

| Vai trò (Prio) | Thành phần công việc | µs | Nhãn | Nguồn Week & Căn cứ |
|---|---|---:|---|---|
| **`control`** (P8, 1 kHz) | `TIM3_IRQHandler` + `vTaskNotifyGiveFromISR` + context switch | 8 | Suy luận | **W1.2** (OUT→IN 219–244 cycles ≈ 3,0–3,4 µs ở `-O2`) |
| | Đọc mẫu `w4e2_imu_sample_t` qua SPSC seqlock | 1 | Suy luận | **W2.2** (pop 24 cycles ≈ 0,33 µs, làm tròn lên; số đo là ring phần tử 4 B, slot 28 B + `seq` chưa đo, W4.2 đo bằng DWT) |
| | Bộ lọc bổ sung + PID 3 trục + cập nhật `status` & heartbeat | 61 | Ước lượng | **W4.2** (PID 56 + status/HB 5; đo lại bằng DWT) |
| | ⇒ **C_LO / Cộng HI**: nhánh safe-hold (+11) + 1 ISR UART RX (+16) | **70 / 97** | Suy luận | **W3.1** (220 + 12 × 64 B = 988 cycles ≈ 13,7 µs ≤ 16 µs) |
| **`imu`** (P7, 500 Hz) | Đánh thức sau `TIM3 ÷2` & `I2C1` (7) + quy đổi 14 B & ghi SPSC (98) | 105 | Ước lượng | **W2.2 / W4.2** (mẫu cần cả accel + gyro → burst 14 B) |
| | 19 lần vào ISR `I2C1_EV/ER` (ghi 4 + đọc 14 B: 15) × 3,18 / 5,583 µs | 60 / 107 | Ước lượng | **W2.1** (marker EV 1,000–5,583 µs đo ở 100 kHz và gồm cả thao tác GPIO nên là cận trên; W2.1 chỉ đo ghi 1 byte = 4 lần vào ISR, số 19 lần và 3,18 µs chưa có số đo; nâng `I2C1` lên 400 kHz) |
| | Giải cứu kẹt SDA trong task `imu`: 9 xung SCL (90) + START/STOP (17,75) + re-init (12) | +120 | Suy luận | **W2.1** (START/STOP đã đo; nhánh 9 xung `PULSES=0` chưa chạy) |
| | ⇒ **C_LO / C_HI** *(Chờ bus 400 kHz: 433 µs, task Blocked, không thuộc C)* | **165 / 332** | Suy luận | **W2.1** (`CCR=30`, `TRISE=11`; ở 100 kHz chờ 1.619 µs sẽ vỡ hạn) |
| **`telemetry`** (P5, 100 Hz) | CRC32 khung 70 B (107) + đóng gói, nạp `DMA1_Ch4` TX 1 Mbps & TC (73) | **180** | Suy luận / ƯL | **W3.1** (110 cycles/B đã kiểm gián tiếp; DMA phát không tốn CPU) |
| **`shell`** (P3, T_min 50 ms) | Parser + CRC32 + `shell_exec()` (350) + format reply (45) + ISR RX (25) | **420** | Ước lượng / SL | **W3.1 / W4.2** (ISR khung 70 B: 2×220 + 70×12 = 1.280 cyc ≈ 18 µs) |
| **`idle_aux`** (P2, 100 ms) | Kiểm tra heartbeat, feed `IWDG` (180) + `TIM2` stats & 5×HWM (50) + LSI cal (20) | **250** | Ước lượng | **W1.4 / W2.4 / W3.1 / W3.2** (HI-Mode rút xuống 80 µs) |

### 1.2. Các bước lặp hội tụ RTA bằng tay (chế độ `HI-Stress`)

$$
R_i^{(k+1)} = C_i + \sum_{j \in hp(i)} \left\lceil \frac{R_i^{(k)}}{T_j} \right\rceil C_j
$$

- **`control` (i = 0)**: R_0 = C_0 = **97 µs** ≤ 1.000 µs (và ≤ trần jitter 113 µs).
- **`imu` (i = 1)**: 332 → 332 + ⌈332 / 1000⌉ × 97 = **429 µs** ≤ 2.000 µs.
- **`telemetry` (i = 2)**: 180 → 180 + 97 + 332 = **609 µs** ≤ 10.000 µs.
- **`shell` (i = 3)**: 420 → 420 + 97 + 332 + 180 = 1.029 → 420 + 2×97 + 332 + 180 = **1.126 µs** ≤ 200.000 µs (và ≤ T_min = 50 ms nên RTA cổ điển hợp lệ).
- **`idle_aux` (i = 4)**: 250 → 250 + 97 + 332 + 180 + 420 = 1.279 → 250 + 2×97 + 332 + 180 + 420 = **1.376 µs** ≤ 100.000 µs.
- **Kiểm tra hoàn tất `imu` có chờ bus** *(suspension-oblivious, S = 433 µs)*: R = 332 + 433 + ⌈R / 1000⌉ × 97 ⇒ 765 → **862 µs** ≤ 2.000 µs. Jitter hoàn tất J_imu = 862 − 332 = 530 µs không làm đổi R của các task thấp hơn.
- **Phép thử độ nhạy `control` có ISR** *(bổ sung 29/11/2026, Suy luận, không thay bảng RTA)*: ISR luôn preempt mọi task nên R(control) = C_core + Σ ⌈R / T_k⌉ · C_k. Giữ nguyên R = **97 µs** của bảng (đã gồm 1 ISR UART RX 16 µs). Cộng `SysTick` 6,8 µs/ms (W1.3) ⇒ **103,8 µs**, dư 9,2 µs so với 113 µs. Nếu ISR `I2C1_EV` (5,583 µs, ≈ 22,8 µs/lần) chồng vào cửa sổ `control` mà không cách ly pha thì R hội tụ ≈ **142,9 µs > 113 µs**. Do đó bảng RTA chỉ hợp lệ với **giả định "TIM3 lệch pha, `imu` bắt đầu sau khi `control` xong"**, W4.2/W4.3 phải đo bằng logic analyzer. Trong cửa sổ ~100 µs chỉ có 1 ISR UART (⌈R / 640 µs⌉ = 1) nên không cộng thêm ISR UART.

- **Task có R_i gần D_i nhất (margin nhỏ nhất)**:
  - Theo **biên tuyệt đối (D_i − R_i)**: **`control`**, margin 1.000 − 97 = **903 µs**; riêng theo **trần Jitter cứng** (`113 µs`), margin chỉ còn 113 − 97 = **16 µs**. *Lưu ý:* 113 µs là trần jitter, còn 97 µs là cận trên độ trễ phản hồi (R_max); không có R_min trong thiết kế giấy, nên phép so này là bảo thủ chứ không phải đo jitter. W4.3 đo jitter bằng độ lệch cạnh ra so với mốc `TIM3`.
  - Theo **tỷ lệ (R_i / D_i)**: **`imu`** cao nhất (429 / 2.000 = 21,45%; tính cả chờ bus là 862 / 2.000 = 43,1%, margin **1.138 µs**).

---

## 2. Dự đoán Ngân sách Tài nguyên Tĩnh

- **Tổng RAM tĩnh dự đoán (`W4E1_RAM_BUDGET_BYTES`)**: **`11.776 / 15.684 bytes`** (chiếm **75,08%**, dư biên **3.908 bytes**; chi tiết 18 mục gắn nguồn W1.2–W3.3 xem tại [REPORT.md](REPORT.md) §2.2 và `W4E1_RAM_BUDGET_TABLE`).
- **Tổng CPU utilization dự đoán (`W4E1_CPU_BUDGET_PERCENT_MAX`)**:
  - `LO-Mode` danh định: **18,14%** (5 task) + **2,10%** (nền ISR `SysTick` W1.3 + `TIM2` W3.1 = 21 µs / 1 ms) = **20,24% / 76%**.
  - `HI-Stress / Worst-Case`: **29,19%** (5 task) + **2,10%** (nền ISR) = **31,29% / 76%** (dư **44,71%**; khi shed `telemetry` + `shell` ở `HI-Mode` còn 26,38% + 2,10% = 28,48%).

---

## 3. Rủi ro đã lường trước

1. **Ảnh hưởng của I2C1 bus-recovery (W2.1) lên WCRT của `control`**:
   - Không có tài nguyên dùng chung nào chặn `control` (chỉ còn critical section ngắn của kernel, đo ở W4.3); WCRT của `control` tăng tối đa 70 → **97 µs** ≤ 113 µs nhờ: (a) chuỗi 9 xung SCL chạy trong task `imu` (P7) với ngắt mở, `control` (P8) preempt tức thời; (b) truyền mẫu qua SPSC seqlock không khóa (W2.2); (c) `I2C1_ER_IRQHandler` chỉ xóa cờ, tắt ngắt I2C và gọi `xTaskNotifyFromISR` (< 6 µs).
2. **Các điểm rủi ro mentor có thể yêu cầu rà soát khi duyệt thiết kế**:
   - **Xung đột `STOP mode` (W3.2) vs `TIM3` 1 kHz**: Dự báo W3.2 thoát STOP + khóa lại `HSE/PLL 72 MHz` mất 1,71–2,21 ms và STOP dừng APB (`TIM3`, `DMA1`). Giải pháp: **Adaptive Sleep Gating** — bình thường giữa nhịp 1 ms chỉ dùng **`SLEEP mode` (`WFI`, trễ < 2 µs)**; chỉ hạ `STOP mode` qua `RTC LSI` khi lệnh shell đưa hệ thống về trạng thái rảnh dài hạn (≥ 5 ticks).
   - **Nâng `I2C1` lên 400 kHz (W2.1 chỉ đo 100 kHz)**: W4.2 phải đo lại sườn lên SCL (≤ 300 ns) bằng logic analyzer; nếu kéo lên yếu, phương án dự phòng là đọc gyro xen kẽ (250 Hz) ở 100 kHz.
   - **Thu hẹp vòng DMA RX về 128 B (W3.1 dùng 256 B)**: Nửa vòng còn 0,64 ms ở 1 Mbps (ngắt HT/TC tối đa 1.562,5 Hz ≈ 2,14% CPU khi flood liên tục), nên khi phát hiện `UART_FLOOD` phải mask cả `USART1 IDLEIE` **lẫn `DMA1_Ch5 HTIE/TCIE`** trong 50 ms cooldown; W4.2 phải kiểm chứng `dma_late = 0`, `dropped = 0`.

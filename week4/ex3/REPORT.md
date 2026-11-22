# W4.3 – REPORT (KIỂM CHỨNG & FAULT INJECTION)

- **MSSV**: `2452882` | **MCU**: `STM32F103C8T6` (`72 MHz`, `20 KiB SRAM`) | **Ngày đo**: `22/11/2026`
- **Hồ sơ đối chiếu (SSOT)**: [week4/ex1/include/mixed_criticality_design.h](../ex1/include/mixed_criticality_design.h), [week4/ex1/REPORT.md](../ex1/REPORT.md), [PREDICTION.md](PREDICTION.md), [include/params.h](include/params.h), [include/fault_injection.h](include/fault_injection.h).
- **Điều kiện đo thực tế**:
  - Toàn bộ log UART và Logic Analyzer được thu qua adapter **Silicon Labs CP210x (`COM19`, `USB\VID_10C4&PID_EA60\0001`)** có giới hạn phần cứng ở **`921.600 bps`**, nên firmware lúc đo được cấu hình tạm với `-DW4E2_UART_BAUD_OVERRIDE=921600`.
  - Sau khi hoàn tất đo, cấu hình mặc định của target `w4e3` đã được trả về đúng SSOT `W4E1_TELEMETRY_BAUD_BPS = 1.000.000 bps` (`W4E2_UART_BAUD_OVERRIDE=""`, `FLASH = 36.108 B`, `RAM tĩnh = 10.236 B + MSP 1.024 B = 11.260 B <= 11.776 B`).
  - Lưu ý kênh Logic Analyzer: các file `.sr` ghi nhận đầy đủ `PB6 (SCL)`, `PB7 (SDA)`, `PA9 (UART TX)`, `PA10 (UART RX)` và `PA0 (STOP/reset pulse)`; riêng kênh `probe1 (PA4)` trong bản chụp bị mất tiếp xúc đầu dò nên không dùng để suy diễn chu kỳ `PA4`, toàn bộ WCRT và jitter của `control` được đo chính xác trực tiếp từ `DWT->CYCCNT` trên `62.061` khung telemetry và shell.

---

## 1. Bảng dự đoán RTA vs đo (chạy ổn định `620,96 s`, không fault)

- **Nguồn số đo**: [w4e3_steady_10m.csv](measurements/w4e3_steady_10m.csv) (`62.061` khung `W4E2` `80 B`, `tick_ms = 4.020 -> 624.982 ms`, `0` lỗi CRC32), [w4e3_steady_shell.log](measurements/w4e3_steady_shell.log) (lệnh `status`, `stats`, `wcrt`, `wcrt lo`, `runtime`), và [w4e3_steady_24mhz.sr](measurements/w4e3_steady_24mhz.sr) (`24 MHz`, `2.083,3 ms`: chu kỳ `PA9 = 10,00 ms`, `SCL` nghỉ giữa burst `<= 1,62 ms` ứng với chu kỳ `2,00 ms`).

| Task (`w4e1_task_role_t`) | Prio | W4.1 `R_LO / R_HI` (µs) | WCRT đo được (µs) | Sai số vs `R_LO` (%) | Sai số vs `R_HI` (%) | Trong ngưỡng `12%`? |
|---|---:|---:|---:|---:|---:|---|
| `control` | **8** | `70 / 97` *(W4.2: `46,97`)* | **`44,71`** (`wcrt`: `45`, sau shell: `55`) | `-36,1%` *(`-4,8%` vs W4.2)* | `-53,9%` | Thấp hơn RTA bảo thủ *(bám sát W4.2 trong `±12%`)* |
| `imu` (Active / E2E) | **7** | `235 / 429` *(E2E: `862`)* | **`237`** *(E2E: **`511`**)* | **`+0,85%`** *(E2E: `-40,7%`)* | `-44,8%` | **Đạt (`+0,85% <= 12%`)** |
| `telemetry` | **5** | `415 / 609` | **`68`** | `-83,6%` | `-88,8%` | Thấp hơn RTA bảo thủ |
| `shell` | **3** | `835 / 1.126` | **`122`** (`wcrt lo` sau in `wcrt`: **`206`**) | `-75,3%` .. `-85,4%` | `-81,7%` .. `-89,2%` | Thấp hơn RTA bảo thủ |
| `idle_aux` | **2** | `1.155 / 1.376` | **`389`** | `-66,3%` | `-71,7%` | Thấp hơn RTA bảo thủ |

- **CPU load đo được** (`TIM2` `100 kHz` qua `62.061` khung + `vTaskGetRunTimeStats()`): **`8,99%`** (`min = 8%` ở `369` mẫu, `max = 9%` ở `61.692` mẫu; phân rã `runtime`: `ctl = 3%`, `imu = 3%`, `tel/sh/aux/load/tmr = 0%`, `idle = 91%`, phần còn lại `~3%` thuộc ISR nền `SysTick`/`TIM2`/`TIM3`/`I2C1`), thấp hơn `8,4×` so với trần `76%`.
- **Jitter & Overrun `control` (`10 phút`)**: `jitter_max = 27,01 µs <= 113 µs`, **`control_overrun_count = 0`**, `stale` giữ cố định `104` (phát sinh trong ~104 ms khởi động MPU6050 sau boot, `stale_delta = 0` suốt `620,96 s`), `imu_rec = 0`, `rx_faults = 0`, `tx_errors = 0`.
- **Stack high-water-mark thấp nhất còn lại (`uxTaskGetStackHighWaterMark`)**: **`114 words`** ở `imu` (`114/192 w`, dùng đỉnh `78 w`). Toàn bộ 5 task ổn định suốt 10 phút: `control = 146/192 w`, `imu = 114/192 w`, `telemetry = 148/192 w`, `shell = 202/256 w` (giảm xuống `188/256 w` sau lệnh `wcrt`), `idle_aux = 130/192 w` (`hb_miss = 0`, `stack_low = 0`, mọi task dư `>= 114 words >> 23 words`).

---

## 2. Log từng kịch bản fault (`W4E3_ASSIGNED_FAULT_NAMES`)

| Kịch bản | Nguồn log / capture | Hành vi quan sát | `control` trễ deadline? | Suy giảm công bố ở W4.1? | Watchdog & Lý do reset (`.noinit`) |
|---|---|---|---|---|---|
| **1. `SENSOR_UNPLUG`** | [w4e3_fault1_unplug.log](measurements/w4e3_fault1_unplug.log), [w4e3_unplug_12mhz.sr](measurements/w4e3_unplug_12mhz.sr) + lệnh kiểm chứng sạch | **Pha phần mềm (`fault sensor_unplug`)**: `stale` tăng `225 -> 731 -> 1344`, `control` chạy safe-hold, `jitter_us = 27 µs`, `wcrt_us = 44 µs`, `overrun = 0`.<br>**Pha rút dây `PB7` (`SDA`)**: trên `.sr` thấy `SCL` đánh cụm 9 xung recovery đều đặn mỗi `20 ms`; `fault result` sau pha rút dây đầu tiên ghi nhận `kind=SENSOR_UNPLUG miss=0 decl=1` *(lưu ý ở lần rút tay lặp lại, rung chạm dây gây reset sụt áp/NRST và làm `overrun=321` trước khi tách bạch kiểm chứng lại bằng `fault sensor_unplug` sạch `overrun=0`)*. | **Không** (`miss=0`, `overrun=0` ở nhánh cô lập I2C sạch) | **Có** (`decl=1`, `W4E1_FAILURE_MODE_TABLE[0]`) | Không reset (`wdg_code=00000000`). |
| **2. `UART_FLOOD`** | [w4e3_fault2_flood.log](measurements/w4e3_fault2_flood.log), [w4e3_flood_12mhz.sr](measurements/w4e3_flood_12mhz.sr) | Bơm bão `128 B / 1,5 ms` (`~85 KB/s`) vào `PA10` suốt `1,5 s` (`28.160` cạnh RX trên `.sr`). Hệ thống cắt bão ngắt trong `50 ms` cooldown và hạ nhịp `PA9` (`telemetry`) từ `10,00 ms` (`100 Hz`) xuống **`99,15 ms` (~`100 ms` = `10 Hz`)**; `SCL`/`SDA` vẫn giữ nguyên `max_gap = 1,62 ms`. `cpu` nhích nhẹ `9% -> 12%`, `jitter = 27,32 µs`, `wcrt = 45,25 µs`. | **Không** (`miss=0`, `overrun=0`) | **Có** (`decl=1`, `W4E1_FAILURE_MODE_TABLE[1]`) | Không reset (`wdg_code=00000000`). |
| **3A. `CPU_OVERLOAD` (`Prio < 8`)** | [w4e3_fault3a_cpu_lo.log](measurements/w4e3_fault3a_cpu_lo.log), [w4e3_cpulo_12mhz.sr](measurements/w4e3_cpulo_12mhz.sr) | `fault cpu_overload` kích task `load` ở P6 (`cpu` tăng `9% -> 47% -> >76%`). Sau `~150 ms`, hệ thống vào **`HI-Mode`**: đình chỉ `telemetry` (`PA9` ngừng phát suốt `859,22 ms` trên `.sr`), park `shell` sang `idle_aux`, giữ nguyên `I2C` (`max_gap = 1,62 ms`), `jitter = 27 µs`, `wcrt = 45 µs`. `fault clear` trả về `LO`. | **Không** (`miss=0`, `overrun=0`) | **Có** (`decl=1`, `W4E1_FAILURE_MODE_TABLE[2]`) | Không reset (`wdg_code=00000000`). |
| **3B. `CPU_OVERLOAD_HI` (`Prio >= 8`)** | [w4e3_fault3b_cpu_hi.log](measurements/w4e3_fault3b_cpu_hi.log), [w4e3_cpuhi_4mhz.sr](measurements/w4e3_cpuhi_4mhz.sr) | `fault cpu_overload_hi` nâng `load` lên P9 chặn cứng cả `control` P8 lẫn `imu` P7 (`SCL`/`SDA` ngừng `221,04 ms`, `PA9` ngừng `224,28 ms` trên `.sr`; host đo reboot sau **`227,1 ms <= 296 ms`**). `TIM3` (NVIC 5) chụp kịp `PC`/`LR` vào `.noinit` trước khi `IWDG` reset. | **Có** (`miss=1`, đã công bố trước trong W4.1 cho task giả `Prio >= 8`) | **Có** (`decl=1`, `W4.1 REPORT.md` §2.3) | **IWDG reset `227,1 ms`** (`224,28 ms` trên `.sr`).<br>`wdg_code=00000406`, `role=load`, `pc=08003830` (`w4e3_fault_check_hang` tại `fault_injection.c:307`), `lr=08004d69` (`xTaskResumeAll` tại `tasks.c:4103`), `cfsr=00000000`, `t=516357`. |
| **4. `TASK_HANG`** | [w4e3_fault4_task_hang.log](measurements/w4e3_fault4_task_hang.log), [w4e3_taskhang_4mhz.sr](measurements/w4e3_taskhang_4mhz.sr) | `fault task_hang` treo vô hạn `telemetry` (P5): `PA9` ngừng `214,56 ms` trên `.sr` (host đo reboot **`217,0 ms <= 296 ms`**), trong khi `SCL`/`SDA` (`imu` P7) chỉ ngưng `99,93 ms` ở pha reset phần cứng + khởi động lại cảm biến (tức `control` P8 và `imu` P7 tiếp tục chạy bình thường suốt thời gian `telemetry` bị treo trước lúc `IWDG` nổ). | **Không** (`miss=0`) | **Có** (`decl=1`, `W4E1_FAILURE_MODE_TABLE[3]`) | **IWDG reset `217,0 ms`** (`214,56 ms` trên `.sr`).<br>`wdg_code=00000103`, `role=tel`, `pc=08003830` (`w4e3_fault_check_hang` tại `fault_injection.c:307`), `lr=0800381f` (`fault_injection.c:302`), `cfsr=00000000`, `t=144370`. |

---

## 3. Giải thích sai lệch (ĐỊNH LƯỢNG)

1. **Task bám sát W4.1 nhất trong ngưỡng `12%` là `imu` (`+0,85%`), không phải `idle_aux` (`-66,3%`)**:
   - Trong [PREDICTION.md](PREDICTION.md), dự đoán `idle_aux` có thể chạm `1.020–1.120 µs` (sát `R_LO = 1.155 µs`) nếu xảy ra **Critical Instant** bị cả 4 task phía trên preempt liên tiếp trong một lượt gọi `vTaskGetRunTimeStats()`. Thực tế chạy 10 phút, `TIM3` đặt lệch pha `+500 µs` so với `SysTick`, `shell` không chạy liên tục và `w4e3_wait_for_stats_window()` xếp lượt `uxTaskGetSystemState()` ngay sau nhịp `control`, nên `idle_aux` chỉ đạt `389 µs` (`-66,3%`).
   - Ngược lại, **`imu`** có chu kỳ `2 ms` đồng pha với `control` (`TIM3 ÷2`), nên đúng mỗi nhịp đọc cảm biến `imu` đều gánh 1 lần thực thi `control` (`~45 µs`) cộng phần chuyển đổi float + 19 ISR `I2C1` (`~192 µs`), đạt **`237 µs`** so với dự đoán `R_LO = 235 µs` (sai lệch **`+0,85%`**, nằm gọn trong khoảng dự đoán `210–255 µs`). `E2E = 511 µs` khớp biên dưới khoảng dự đoán `510–570 µs` (thấp hơn trần `862 µs` của W4.1 vì `C_HI` W4.1 cộng thêm `120 µs` recovery).
2. **`control`, `telemetry`, `shell` thấp hơn W4.1 từ `-36,1%` đến `-85,4%`, khớp sát baseline W4.2**:
   - `control` đo `44,71 µs` (`45 µs`, tăng lên `55 µs` khi `shell` chạy đồng thời gây 1–2 lần `USART1` ISR xen ngang), thấp hơn `W4.2 = 46,97 µs` chỉ `-4,8%` (và khớp khoảng dự đoán `47–52 µs` sau khi cộng shell). Nguyên nhân lệch so với `R_LO = 70 µs` / `R_HI = 97 µs` là do PID 1 trục gọn ở `-O2` (không dùng `libm`).
   - `telemetry` (`68 µs` vs `415 µs`) và `shell` (`122–206 µs` vs `835 µs`) thấp hơn nhiều so với W4.1 vì bảng `CRC32` 16-entry ở `-O2` và `reply_writer_t` tĩnh nhanh hơn nhiều so với ước lượng `110 cycles/B` + `snprintf` ban đầu ở W4.1.
3. **CPU load (`8,99%`) và Stack HWM (`imu = 114/192 w`)**:
   - CPU `8,99%` nằm sát đỉnh khoảng dự đoán `7,0%–9,0%` (cao hơn W4.2 `8,00%` khoảng `+1%` do thêm đo `DWT` ở mọi task và đồng bộ `stats_waiter`).
   - HWM thấp nhất `imu = 114/192 w` khớp đúng biên dưới dự đoán `114–118 w`; `control = 146 w` (`145–149`), `idle_aux = 130 w` (`122–135`), `shell = 188–202 w` (khớp `180–194 w`), `telemetry = 148 w` (dư thêm `6 w` so với `138–142 w` nhờ compiler tối ưu hàm tách sang `verification.c`).
4. **Thời gian phục hồi `IWDG` (`214,56–227,1 ms`)**:
   - Thời gian cắt phần cứng trên `.sr` là `214,56 ms` (`TASK_HANG`) và `224,28 ms` (`CPU_OVERLOAD_HI`), cộng độ trễ USB/serial phía host thành `217,0 ms` và `227,1 ms` — khớp sát tính toán `~221,4 ms` với `IWDG PR=/8, RLR=1109` tại tần số `LSI ≈ 40,11 kHz` của board (`<= 296 ms`).

---

## 4. Trả lời câu hỏi trade-off

**Kịch bản gây suy giảm nhiều nhất**: **`CPU_OVERLOAD`** (ở mức `Priority < 8` gây suy giảm chức năng rộng nhất do phải đình chỉ toàn bộ `telemetry` và `shell` trong `HI-Mode`; còn ở mức `Priority >= 8` gây ngắt vòng điều khiển `224,28 ms` trước khi `IWDG` reset toàn hệ thống).

- **Đánh giá thiết kế suy giảm ở W4.1 bằng số đo thực nghiệm**:
  1. **Hợp lý ở tầng kiểm soát tính đúng hạn (`Priority < 8`) và khôi phục sự cố (`>= P8` / `TASK_HANG`)**: Số đo chứng minh khi tải phụ ở P6 đẩy CPU vượt `76%`, việc shed hoàn toàn các task LO giữ cho `control` đạt **`overrun = 0`**, **`jitter = 27 µs <= 113 µs`**, `I2C1` tiếp tục đọc `500 Hz` liên tục suốt `859,22 ms` `PA9` im lặng. Khi gặp task giả P9 chặn đứng CPU (`CPU_OVERLOAD_HI`), `IWDG` (`RLR = 1109`, `/8`) đã reset và phục hồi trong **`224,28–227,1 ms <= 296 ms`**, đồng thời `TIM3` (NVIC 5) kịp chụp chính xác `PC = 0x08003830`, `role = load`, `miss = 1` vào `.noinit`.
  2. **Ba điểm đề xuất cải thiện thiết kế W4.1 / W4.3 rút ra từ số đo thực tế**:
     - **Giữ nhịp telemetry tối giản trong `HI-Mode` (`1–2 Hz`)**: Hiện tại khi `CPU_OVERLOAD` (3A) vào `HI-Mode`, `telemetry` bị `vTaskSuspend` hoàn toàn (`PA9` im lặng suốt `859,22 ms`), khiến trạm mặt đất không phân biệt được MCU đang `HI-Mode` sống hay vừa bị treo chờ `IWDG`. Giảm nhịp xuống `1 Hz` (chỉ tốn `< 0,1%` CPU) giúp giữ quan sát liên tục mà vẫn thu hồi `~1,7%` CPU.
     - **Phát hiện `CPU_OVERLOAD` mức `>= P8` sớm hơn trong `TIM3` để cắt/hạ ưu tiên hoặc reset chủ động**: `idle_aux` (P2) không bao giờ chạy khi task P9 chiếm CPU, nên chỉ trông vào `IWDG` (`224 ms`). Có thể cho `TIM3` (NVIC 5) đếm ngưỡng `control_misses >= 5` (`5 ms`) rồi ghi `.noinit` và kích `NVIC_SystemReset()` ngay (giảm thời gian mất điều khiển từ `~224 ms` xuống `~10 ms`).
     - **Bổ sung điện trở pull-up `I2C1` (`4,7 kΩ`) ở phía MCU**: Thực nghiệm rút dây `SDA` cho thấy nếu pull-up chỉ nằm trên module MPU6050, đầu `PB7` phía STM32 bị thả nổi khi đứt dây khiến dòng rò/nhiễu dễ làm `recover_bus()` chạy lại liên tục; thêm pull-up nhẹ phía board chủ giúp nhận diện đứt dây sạch sẽ qua `AF` (NACK) mà không tạo xung nhiễu.

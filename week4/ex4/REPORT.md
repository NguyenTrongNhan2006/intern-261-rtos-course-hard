# W4.4 – REPORT

## 0. Bản tóm tắt 1 trang mang theo buổi bảo vệ (chuẩn bị trước buổi bảo vệ)

- **MSSV**: `2452882` | **MCU**: `STM32F103C8T6` (`72 MHz`, `20 KiB SRAM`) | **RTOS**: FreeRTOS V11.1.0 (`100%` cấp phát tĩnh, `0` heap)
- **Phiên bảo vệ (`week4/ex4/include/params.h`)**: `W4E4_DEFENSE_DURATION_MIN = 15 phút` | `W4E4_UNKNOWN_FAULT_COUNT = 1` | `W4E4_MUTATION_TARGET_HINT = "W4E2_TASK_PRIORITY"`

### 0.1. Kiến trúc hệ thống & Điểm chốt kỹ thuật
- **5 task + 2 daemon (`configMAX_PRIORITIES = 10`, `configUSE_TIME_SLICING = 0`)**: `control` (`P8`, 1 kHz) > `imu` (`P7`, 500 Hz) > `telemetry` (`P5`, 100 Hz) > `shell` (`P3`, sporadic) > `idle_aux` (`P2`, 100 ms); `Tmr Svc` (`P1`), `Idle` (`P0`); riêng `load_task` W4.3 ở `P6` (`LO`) / `P9` (`HI`).
- **Tách ISR / Ngắt NVIC (`configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5`)**: `TIM3` (NVIC `5`, lệch pha `+500` us so với `SysTick` NVIC `15`) đánh thức `control` và `imu` (`÷2`) qua Direct Notification; `I2C1` 400 kHz (NVIC `6`); `USART1`/`DMA1_Ch5/Ch4` (NVIC `7`).
- **Cô lập lỗi & Bảo vệ thời gian thực**:
  - `imu -> control` truyền qua **SPSC lock-free** (`16 x 32 B`, `atomic` acquire/release, `B = 0`); `imu` quá `> 3 ticks` -> `control` chạy **safe-hold** (`0` block). Recovery `I2C1` (9 xung SCL) chạy ở ngữ cảnh `imu` (`P7`, mở ngắt).
  - **Adaptive Sleep Gating (`configUSE_TICKLESS_IDLE = 2`)**: chạy `SLEEP WFI` (`< 2` us) giữa chu kỳ 1 ms; chỉ vào `STOP LPDS` (`<= 80 ticks` để kịp nạp `IWDG`) khi `quiesce on`.
  - **Watchdog & Post-mortem**: `IWDG` (`PR = /8`, `RLR = 1109` -> `296,0` ms tại `LSI = 30 kHz`, `148,0` ms tại `60 kHz`, thực tế board `~221,4` ms) + `.noinit` 2 slot (`canary = 0x6C217697`, checksum FNV-1a).

### 0.2. Tóm tắt ngân sách tổng (`w4e4_defense_summary_t`)

| Trường (`defense_summary.h`) | Ngân sách W4.1 | Thiết kế W4.1 | Hệ thống W4.2 | Hệ thống cuối W4.3 | Biên dư thực tế |
|---|---:|---:|---:|---:|---|
| `ram_budget_bytes` / `ram_used_bytes` | `15.684` B | `11.776` B | `9.624` B | **`11.260` B** (`10.236` + `1.024` MSP) | Dư **`4.424` B** (`28,21%`) |
| `cpu_budget_percent` / `cpu_measured_percent` | `76%` | `20,24%` / `31,29%` | `7,13%–8,00%` | **`8,99%`** (`62.061` khung, `min 8 / max 9%`) | Dư **`67,01%`** (`8,4x` dưới trần) |
| `jitter_budget_us` / `jitter_measured_us` | `113` us | `97` us (`R_HI`) | `29,61` us *(STOP)* | **`27,01` us** (`27,32` us khi flood) | Dư **`85,99` us** (`83,39` us W4.2) |

### 0.3. Bảng RTA dự đoán W4.1 vs WCRT thực đo W4.3 (`w4e4_summary_row_t`)

| `role_name` | `priority` | Crit | T / D (us) | `wcrt_predicted_us` (`R_LO / R_HI`) | `wcrt_measured_us` (W4.3) | Sai lệch vs `R_LO` | HWM thấp nhất (`words`) |
|---|---:|---|---:|---:|---:|---:|---|
| `control` | `8` | HI | `1.000 / 1.000` | `70` / **`97`** | **`44,71`** (`wcrt`: `45`; `lo`: `55`) | `-36,1%` *(`-4,8%` vs W4.2)* | `146 / 192` |
| `imu` | `7` | HI | `2.000 / 2.000` | `235` / **`429`** *(E2E `862`)* | **`237`** *(E2E **`511`**)* | **`+0,85%`** *(đạt `<= 12%`)* | **`114 / 192`** *(margin nhỏ nhất)* |
| `telemetry` | `5` | LO | `10.000 / 10.000` | `415` / **`609`** | **`68`** | `-83,6%` | `148 / 192` |
| `shell` | `3` | LO | `50.000 / 200.000` | `835` / **`1.126`** | **`122`** (`wcrt lo`: `206`) | `-75,3%` .. `-85,4%` | `188–208 / 256` |
| `idle_aux` | `2` | LO | `100.000 / 100.000` | `1.155` / **`1.376`** | **`389`** | `-66,3%` | `130 / 192` |

### 0.4. Bảng 4 kịch bản fault đã kiểm chứng ở W4.3 (`w4e4_fault_summary_row_t`)

| `fault_name` | `control_deadline_missed` | `was_controlled_degradation` | Phản ứng & số liệu kiểm chứng thực nghiệm |
|---|---:|---:|---|
| `SENSOR_UNPLUG` | `0` *(nhánh I2C sạch)* | `1` | `imu` recovery 9 xung SCL mỗi `20` ms; `control` safe-hold (`jitter = 27` us, `overrun = 0`, `wdg_code = 0`). |
| `UART_FLOOD` | `0` | `1` | Mask `IDLEIE + DMA1_Ch5` `50` ms, `PA9` hạ `100 -> 10` Hz (`99,15` ms); `cpu = 12%`, `jitter = 27,32` us, `overrun = 0`. |
| `CPU_OVERLOAD` | 3A (`P6`): `0` / 3B (`P9`): `1` | `1` | **3A**: `HI-Mode` shed `telemetry` (`PA9` tắt `859,22` ms) + park `shell`, `overrun = 0`. **3B**: `.noinit` `00000406` (`load`, `pc=08003830`), `IWDG` reset **`227,1` ms** (`224,28` ms `.sr`). |
| `TASK_HANG` | `0` *(treo `tel` P5)* | `1` | `control` & `imu` chạy tiếp tới lúc reset; `.noinit` `00000103` (`tel`, `pc=08003830`), `IWDG` reset **`217,0` ms** (`214,56` ms `.sr`). |

### 0.5. Tham chiếu nhanh khi đổi tham số & Chẩn đoán tại chỗ (`<= 15 phút`)
- **Đổi `W4E2_TASK_PRIORITY = {2, 3, 5, 7, 8}` — Cờ đỏ assert**: `ex2/mixed_criticality_system.c:409` và `ex3/mixed_criticality_system.c:594` có `configASSERT(priority == W4E1_RTA_TABLE[...].priority)` chạy trước `IWDG` (`ex3/main.c:14-15`) -> nếu đổi lệch bảng mà không cập nhật/nới assert sẽ đứng cứng trước khi bật `IWDG`. Khi chạy được: RAM tĩnh **không đổi (`0` B)**; đưa task nền `>= P(control)` hoặc giảm `control <= P(imu)` -> **Criticality Inversion**, `WCRT`/`jitter` `control` **tăng mạnh** (`> 113` us); giảm `imu` -> tăng rủi ro `stale > 3 ticks`; giảm `idle_aux -> 0` -> cạnh tranh `Idle Task` (no time-slicing), trễ kick `IWDG`.
- **Chiến lược chẩn đoán 3 tầng**: (1) **`< 30 s`**: xem `w4e2_monitor.py`, gõ `postmortem` + `addr2line` nếu reboot, hoặc `status` / `stats` / `wcrt` / `runtime` nếu còn sống; (2) **`1–3 phút`**: Logic Analyzer (`PA4`, `PB6/PB7`, `PA9/PA10`, `PA0`); (3) **`3–10 phút`**: OpenOCD + GDB halt không reset (`pxCurrentTCB`, `xTickCount`, `pxReadyTasksLists`, `SCB->CFSR/ICSR`, `journal`).

---

## Diễn biến buổi bảo vệ
- Tham số mentor đổi tại chỗ (nhóm `W4E4_MUTATION_TARGET_HINT`), giá trị cũ -> mới: ___ -> ___.
- Dự đoán hướng ảnh hưởng của bạn (từ PREDICTION.md) có đúng không: ___. Nếu sai, giải thích vì sao.
- Lỗi chưa biết trước mentor tiêm: mô tả triệu chứng quan sát được, công cụ dùng để chẩn đoán, kết luận nguyên nhân gốc, thời gian chẩn đoán được (so với `W4E4_DEFENSE_DURATION_MIN`).

## Giải thích sai lệch (ĐỊNH LƯỢNG)
So PREDICTION.md với diễn biến thực tế buổi bảo vệ; định lượng nếu đo lại được con số cụ thể sau khi mentor đổi tham số (không chỉ hướng tăng/giảm mà cả độ lớn).

___

## Trả lời câu hỏi trade-off
Nhìn lại toàn bộ W4.1-W4.3: nếu được làm lại từ đầu, bạn sẽ đổi 1 quyết định thiết kế nào (priority? ngân sách RAM? chiến lược suy giảm?) để buổi bảo vệ này dễ dàng hơn, và chứng minh bằng chính số đo đã có.

___

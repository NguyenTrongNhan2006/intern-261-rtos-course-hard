# W4.4 – PREDICTION (điền TRƯỚC buổi bảo vệ, commit trước)

- **MSSV**: `2452882` | **MCU**: `STM32F103C8T6` (`Cortex-M3 @ 72 MHz`, `20 KiB SRAM`) | **RTOS**: FreeRTOS V11.1.0 (`100%` cấp phát tĩnh, `0` heap) | **Ngày chốt**: `22/11/2026`
- **Cấu hình buổi bảo vệ (`week4/ex4/include/params.h`)**: `W4E4_DEFENSE_DURATION_MIN = 15 phút` | `W4E4_UNKNOWN_FAULT_COUNT = 1` | `W4E4_MUTATION_TARGET_HINT = "W4E2_TASK_PRIORITY"`
- **Hồ sơ đối chiếu (SSOT)**: `week4/ex1/include/mixed_criticality_design.h`, `week4/ex1/REPORT.md`, `week4/ex2/include/params.h`, `week4/ex2/REPORT.md`, `week4/ex3/PREDICTION.md`, `week4/ex3/REPORT.md`, `week4/ex4/include/defense_summary.h`.

---

## Tóm tắt số liệu mang theo (điền từ W4.1-W4.3, đối chiếu khớp `w4e4_defense_summary_t`)

- **RAM**:
  - Thiết kế W4.1 (`W4E1_DESIGN_RAM_USED_BYTES`): **`11.776` B** / `W4E1_RAM_BUDGET_BYTES = 15.684` B (`75,08%`, dư `3.908` B).
  - Hệ thống W4.2 (`build/w4e2/w4e2.map`): **`9.624` B** (`8.600` B tĩnh `.data/.bss`/align + `1.024` B MSP; dư `6.060` B so với ngân sách; `FLASH = 24.348` B).
  - Hệ thống W4.3 cuối cùng (kèm verification + `.noinit` 2 slot): **`11.260` B** (`10.236` B tĩnh section + `1.024` B MSP; `71,79%` ngân sách, dư `4.424` B so với `15.684` B và vẫn `<= 11.776` B thiết kế W4.1; `FLASH = 36.108` B).
- **CPU**: **`8,99%`** / `W4E1_CPU_BUDGET_PERCENT_MAX = 76%` *(dư `67,01%`, thấp hơn `8,4x` so với trần)* — đo qua `TIM2` `100 kHz` trong `620,96 s` (`62.061` khung `W4E2` ở W4.3, `min = 8%` ở `369` mẫu / `max = 9%` ở `61.692` mẫu; phân rã `runtime`: `ctl = 3%`, `imu = 3%`, `tel/sh/aux/load/tmr = 0%`, `idle = 91%`, phần còn lại `~3%` là nền ISR `SysTick`/`TIM2`/`TIM3`/`I2C1`). Baseline W4.2 đạt `7,13%–8,00%`; dự đoán RTA bảo thủ W4.1 là `20,24%` (`LO`) / `31,29%` (`HI`).
- **Jitter control loop đo được xấu nhất**: **`27,01` us** / `W4E1_CONTROL_LOOP_JITTER_MAX_US = 113` us *(dư `85,99` us)* qua `62.061` khung ổn định W4.3 (`27,32` us khi bơm bão `UART_FLOOD`, `overrun = 0`). Trên W4.2, jitter ổn định là `22,56` us và đỉnh xấu nhất là **`29,61` us** (dư `83,39` us) ngay chu kỳ đầu thoát `STOP mode`.
- **Kịch bản fault có margin suy giảm MỎNG NHẤT (gần vi phạm deadline nhất dù đã kiểm soát)**:
  - **Xét theo biên thời gian phần cứng (`IWDG <= 296 ms`) — `CPU_OVERLOAD_HI` (`Prio >= 8`) và `TASK_HANG` có margin mỏng nhất**:
    - Thực đo trên board (`LSI ~ 40,11 kHz` với `IWDG PR = /8`, `RLR = 1109`): `CPU_OVERLOAD_HI` (task `load` ở P9 chặn cứng `control` P8) reboot sau **`227,1` ms** (`224,28` ms trên `.sr`), còn dư **`68,9` ms** (`71,72` ms trên mạch) so với trần `296 ms`; `TASK_HANG` (treo `telemetry` P5) reboot sau **`217,0` ms** (`214,56` ms trên `.sr`), còn dư **`79,0` ms** (`81,44` ms trên mạch).
    - Tại góc xấu nhất theo datasheet STM32F103 (`LSI = 30 kHz`), `T_wdg = 1110 x 8 / 30.000 = 296,0 ms` -> **biên dư lý thuyết bằng đúng `0` ms** (khóa bằng `_Static_assert` tại `week4/ex3/fault_injection.c:14-16`). Ở góc nhanh nhất (`LSI = 60 kHz`), `T_wdg = 148,0 ms` so với chu kỳ kiểm tra heartbeat `100 ms` của `idle_aux` chỉ dư **`48` ms** (và chỉ dư `28` ms sau mốc chụp `.noinit` `DIAGNOSTIC_AGE_MS = 120 ms` trong `TIM3` ISR).
  - **Xét theo biên jitter `control` (`113` us) & rủi ro thực nghiệm vật lý**:
    - Ở phần mềm sạch, cả 3 kịch bản không kích `IWDG` đều giữ `overrun = 0` với jitter `27,00–27,32` us (dư `85,68–86,00` us so với `113` us): `UART_FLOOD` (`27,32` us, tăng `+0,31` us), `CPU_OVERLOAD` 3A ở P6 (`27` us, nhưng làm mất quan sát `PA9` trong `HI-Mode` suốt `859,22` ms), `SENSOR_UNPLUG` phần mềm (`27` us).
    - Tuy nhiên khi kích hoạt **vật lý** trên mạch, **`SENSOR_UNPLUG` rút dây `PB7` (`SDA`)** có độ nhạy phần cứng mỏng nhất nếu bus `I2C1` không có pull-up phía MCU: trong `w4e3_fault1_unplug.log`, pha rút dây đầu tiên đạt `miss=0 decl=1`, nhưng thao tác rút chạm lặp lại gây nhiễu/sụt áp NRST khiến `overrun = 321`, `jitter = 994` us trước khi kiểm chứng lại nhánh phần mềm sạch (`overrun = 0`).

### Bảng 1A — Số liệu tổng mang theo (`w4e4_defense_summary_t`)

| Trường trong `w4e4_defense_summary_t` | Giá trị W4.1 (Ngân sách / Thiết kế) | Giá trị W4.2 | Giá trị cuối W4.3 (thực đo) | Biên dư so với trần SSOT |
|---|---:|---:|---:|---|
| `ram_budget_bytes` (`W4E1_RAM_BUDGET_BYTES`) | `15.684` B | `15.684` B | `15.684` B | Trần cứng (`20 KiB SRAM`) |
| `ram_used_bytes` (`100%` static + `1.024` B MSP) | `11.776` B | `9.624` B | **`11.260` B** | Dư **`4.424` B** (`28,21%`) |
| `cpu_budget_percent` (`W4E1_CPU_BUDGET_PERCENT_MAX`) | `76%` | `76%` | `76%` | Trần cứng hệ thống |
| `cpu_measured_percent` (`TIM2` `100 kHz`) | `20,24%` (`LO`) / `31,29%` (`HI`) | `7,13%–8,00%` | **`8,99%`** (`min 8%` / `max 9%`) | Dư **`67,01%`** (`8,4x` dưới trần) |
| `jitter_budget_us` (`W4E1_CONTROL_LOOP_JITTER_MAX_US`) | `113` us (`R_HI = 97` us) | `113` us | `113` us | Trần cứng vòng `1 kHz` |
| `jitter_measured_us` (`DWT->CYCCNT`) | `97` us (dự trù) | `29,61` us (thoát STOP) | **`27,01` us** (`27,32` us khi flood) | Dư **`85,99` us** (`83,39` us ở W4.2) |

### Bảng 1B — WCRT & Priority theo từng vai trò (`w4e4_summary_row_t`)

| `role_name` (`w4e1_task_role_t`) | `priority` | `wcrt_predicted_us` W4.1 (`R_LO` / `R_HI`) | `wcrt_measured_us` W4.3 (`w4e3_steady_shell.log`) | Sai lệch vs `R_LO` (%) | Stack HWM W4.3 (`10 phút`, `words`) |
|---|---:|---:|---:|---:|---|
| `control` (`W4E1_ROLE_CONTROL`) | **`8`** | `70` / **`97`** us | **`44,71` us** (`wcrt`: `45`; `wcrt lo`: `55`) | `-36,1%` *(`-4,8%` vs W4.2 `46,97` us)* | `146 / 192` w *(dư `123` w)* |
| `imu` (`W4E1_ROLE_IMU`) | **`7`** | `235` / **`429`** us *(E2E: `862`)* | **`237` us** *(E2E: **`511` us**)* | **`+0,85%`** *(đạt `<= 12%`)* | **`114 / 192` w** *(nhỏ nhất, `>> 23` w)* |
| `telemetry` (`W4E1_ROLE_TELEMETRY`) | **`5`** | `415` / **`609`** us | **`68` us** | `-83,6%` | `148 / 192` w |
| `shell` (`W4E1_ROLE_SHELL`) | **`3`** | `835` / **`1.126`** us | **`122` us** (`wcrt lo` khi in bảng: **`206`**) | `-75,3%` .. `-85,4%` | `188–208 / 256` w |
| `idle_aux` (`W4E1_ROLE_IDLE_AUX`) | **`2`** | `1.155` / **`1.376`** us | **`389` us** | `-66,3%` | `130 / 192` w |

### Bảng 1C — Tổng hợp 4 kịch bản fault (`w4e4_fault_summary_row_t`)

| `fault_name` | `control_deadline_missed` | `was_controlled_degradation` | Số liệu đo W4.3 & hành vi xác nhận |
|---|---:|---:|---|
| **`SENSOR_UNPLUG`** | **`0`** (`false`, nhánh cô lập I2C sạch) | **`1`** (`true`, `W4E1_FAILURE_MODE_TABLE[0]`) | `imu` recovery 9 xung SCL mỗi `20 ms` (mở ngắt); `control` chạy safe-hold (`stale` tăng, `jitter = 27` us, `overrun = 0`); `wdg_code = 0`. *(Rút tay gây rung NRST tạo ngoại lệ `overrun = 321` trong log cũ trước khi tách kiểm chứng sạch.)* |
| **`UART_FLOOD`** | **`0`** (`false`) | **`1`** (`true`, `W4E1_FAILURE_MODE_TABLE[1]`) | Bơm `128 B / 1,5 ms` (`28.160` cạnh RX): mask `IDLEIE` + `DMA1_Ch5 HTIE/TCIE` `50 ms`, hạ `PA9` về `99,15 ms` (`10 Hz`); `cpu = 12%`, `jitter = 27,32` us, `wcrt = 45,25` us, `overrun = 0`, `wdg_code = 0`. |
| **`CPU_OVERLOAD`** *(3A `P6` / 3B `P9`)* | **3A: `0`** / **3B: `1`** *(đã công bố W4.1 cho Prio `>= 8`)* | **`1`** (`true`, `W4E1_FAILURE_MODE_TABLE[2]`) | **3A (P6)**: `cpu > 76%` -> vào `HI-Mode` shed `telemetry` (`PA9` tắt `859,22 ms`) + park `shell`; `jitter = 27` us, `overrun = 0`. **3B (P9)**: chặn `control` -> `TIM3` ghi `.noinit` (`wdg_code = 00000406`, `role = load`, `pc = 08003830`, `miss = 1`), `IWDG` reset **`227,1` ms** (`224,28` ms trên `.sr`) `<= 296 ms`. |
| **`TASK_HANG`** | **`0`** (`false`, treo `telemetry` P5) | **`1`** (`true`, `W4E1_FAILURE_MODE_TABLE[3]`) | `control` & `imu` tiếp tục chạy trong khi `PA9` ngừng `214,56` ms trên `.sr`; `IWDG` reset **`217,0` ms** `<= 296 ms`; `.noinit` ghi `wdg_code = 00000103`, `role = tel`, `pc = 08003830`, `lr = 0800381f`. |

---

## Dự đoán phản ứng khi mentor đổi tham số tại chỗ

- **Nhóm tham số có thể bị đổi (`W4E4_MUTATION_TARGET_HINT`)**: **`W4E2_TASK_PRIORITY`** trong `week4/ex2/include/params.h`.
  - Giá trị hiện tại (thứ tự tăng dần `[idle_aux, shell, telemetry, imu, control]`): **`{2, 3, 5, 7, 8}`**.
  - Các mức ưu tiên khác đang tồn tại trong hệ thống FreeRTOS (`configMAX_PRIORITIES = 10`, hợp lệ `0..9`; `configUSE_PREEMPTION = 1`; `configUSE_TIME_SLICING = 0`; `configIDLE_SHOULD_YIELD = 1`): `Idle Task = 0`, `Timer Daemon (Tmr Svc) = 1`, `load_task = 6` (chế độ `CPU_OVERLOAD` LO) và `load_task = 9` (chế độ `CPU_OVERLOAD_HI`).

- **Cảnh báo cờ đỏ mã nguồn BẮT BUỘC kiểm tra trước khi build/chạy sau khi đổi tham số**:
  1. **Bẫy `configASSERT` khi khởi tạo (`week4/ex2/mixed_criticality_system.c:409` và `week4/ex3/mixed_criticality_system.c:594`)**: Cả W4.2 và W4.3 đều kiểm tra `configASSERT(priority == W4E1_RTA_TABLE[...].priority)` khi tạo 5 task. Hơn nữa ở W4.3 (`week4/ex3/main.c:14-15`), `mixed_criticality_system_init()` chạy **trước** `fault_injection_init(NULL)` (nơi bật `IWDG`). Do đó nếu mentor chỉ sửa `W4E2_TASK_PRIORITY` trong `params.h` mà **không cập nhật `W4E1_RTA_TABLE` hoặc nới assert**, firmware sẽ tự khóa cứng vĩnh viễn ngay trong `configASSERT` (`__disable_irq(); for (;;)`) trước khi `IWDG` kịp bật và không xuất bất kỳ byte UART nào.
  2. **Giới hạn `configMAX_PRIORITIES = 10` (`third_party/FreeRTOS-Kernel/tasks.c:1892-1897`)**: Nếu giá trị ưu tiên bị tăng lên `>= 10`, FreeRTOS gọi `configASSERT(uxPriority < configMAX_PRIORITIES)` ngay trong `xTaskCreateStatic()` (cũng đứng máy nếu bật assert; nếu tắt assert mới kẹp về `9`).
  3. Các dự đoán định hướng lập lịch dưới đây áp dụng khi hệ thống đã đồng bộ kiểm tra assert để nạp và chạy được trên board:

- **Nếu giá trị trong nhóm `W4E2_TASK_PRIORITY` TĂNG**:
  - *Trường hợp 1 — Tăng ưu tiên bất kỳ task nền nào (`imu`, `telemetry`, `shell`, `idle_aux`) lên `>= priority(control)` (mặc định `>= 8`)*:
    - Phá vỡ thứ tự Criticality/Rate-Monotonic, gây **Criticality Inversion**.
    - **WCRT và jitter của `control`: TĂNG MẠNH** (cả khi `>` lẫn khi `== 8`, vì `configUSE_TIME_SLICING = 0` nên các task cùng ưu tiên chạy FIFO không chia lát: nếu task khác đang giữ CPU trước khi `TIM3` notify `control`, `control` vẫn phải chờ tới khi task đó block). Dẫn theo RTA W4.1 §4: đưa `imu > control` đẩy `R_control` lên `235` us (`LO`) / `429` us (`HI`); đưa `telemetry > control` đẩy lên `277` us (`HI`); đưa `shell > control` đẩy lên `>= 517` us (vỡ deadline `1.000` us và mất điều khiển khi `UART_FLOOD`) — tất cả đều **vượt trần `113` us** và dễ tạo `overrun > 0`.
    - **WCRT của task được tăng**: **GIẢM** (vì hết bị `control` hoặc các tầng trên nó preempt).
  - *Trường hợp 2 — Tăng `idle_aux` (`2 -> 4..6`) hoặc `shell` (`3 -> 4..6`) vượt lên trên `telemetry` (`5`) nhưng vẫn `< imu` (`7`)*:
    - **`control` và `imu`**: **KHÔNG ĐỔI** WCRT/jitter.
    - **Task được tăng (`idle_aux` / `shell`)**: **GIẢM** WCRT.
    - **Task bị vượt mặt (`telemetry`)**: **TĂNG** WCRT (gánh thêm blocking/preemption từ `idle_aux` khi quét `uxTaskGetSystemState` hoặc từ `shell` khi in reply; lưu ý trong W4.3 nếu `idle_aux` vượt lên `>= 6`, khi chạy `CPU_OVERLOAD` LO thì `idle_aux` vẫn chạy trước `load_task` P6, nhưng `telemetry` P5 sẽ đói lâu hơn).
  - *Trường hợp 3 — Tăng `control` (`8 -> 9`, vẫn `< 10`)*:
    - **WCRT, jitter `control` và các task còn lại**: **KHÔNG ĐỔI** ở chế độ thường vì `control` vốn đã cao nhất. Khác biệt duy nhất khi kích `CPU_OVERLOAD_HI`: `load_task` (P9) trở thành đồng mức FIFO với `control` (P9) thay vì cao hơn hẳn.
  - **RAM tĩnh khi TĂNG priority**: **KHÔNG ĐỔI (`0` B tăng/giảm)** vì `pxReadyTasksLists[configMAX_PRIORITIES]` đã cấp phát tĩnh cố định cho 10 mức trong `.bss`.

- **Nếu giá trị trong nhóm `W4E2_TASK_PRIORITY` GIẢM**:
  - *Trường hợp 1 — Giảm `control` xuống `<= priority(imu)` (`<= 7`) hoặc thấp hơn nữa*:
    - **WCRT và jitter của `control`: TĂNG MẠNH** (cộng thêm WCET/thời gian chạy của mọi task nằm trên hoặc ngang `control`, dễ vượt `113` us và gây `overrun > 0`; nếu tụt xuống `<= 6` thì ngay cả `load_task` P6 trong kịch bản `CPU_OVERLOAD` LO cũng preempt được `control`).
    - **WCRT của các task vừa xếp trên `control`**: **GIẢM** nhẹ (`~45` us mỗi nhịp không còn bị `control` chen ngang).
  - *Trường hợp 2 — Giảm `imu` xuống dưới `telemetry`/`shell`/`idle_aux` (giữ `control = 8`)*:
    - **WCRT và jitter `control`**: **KHÔNG ĐỔI** (do đọc qua SPSC lock-free `B = 0`, `control` không bao giờ chờ `imu`).
    - **WCRT và E2E của `imu`**: **TĂNG** (chịu thêm preemption từ `telemetry`/`shell`/`idle_aux`). Nếu `imu` bị `shell` + `telemetry` chen kéo E2E vượt `2.000` us (mỗi 100 ms hoặc lúc flood/gõ lệnh), tuổi mẫu SPSC tăng quá `W4E1_DESIGN_IMU_STALE_TICKS = 3`, làm tăng `imu_stale_count` và đẩy `control` sang **safe-hold giả**.
  - *Trường hợp 3 — Giảm `telemetry` xuống dưới `shell` (`<= 3`)*:
    - **WCRT `telemetry`**: **TĂNG** (gánh thêm thời gian `shell` xử lý lệnh), **WCRT `shell`**: **GIẢM**, **`control`/`imu`**: **KHÔNG ĐỔI**.
  - *Trường hợp 4 — Giảm `idle_aux` xuống `1` hoặc `0` (`tskIDLE_PRIORITY`)*:
    - Giảm xuống `1`: đồng mức FIFO với `Timer Daemon` (`configTIMER_TASK_PRIORITY = 1`, `configUSE_TIME_SLICING = 0`).
    - Giảm xuống `0`: tụt xuống dưới `Timer Daemon` và chia sẻ mức `0` với **`Idle Task`** (`vApplicationIdleHook` gọi `__WFI()`). Do `configUSE_TIME_SLICING = 0` và `configIDLE_SHOULD_YIELD = 1` (`tasks.c:5785`), `Idle Task` chỉ nhường sau khi thoát `__WFI()` / mỗi lượt vòng lặp; **WCRT của `idle_aux` TĂNG**, chu kỳ kiểm tra heartbeat `100 ms` + nạp `IWDG` bị trễ (cũng chậm giải phóng `shell_parked` ở `HI-Mode`), làm **tăng rủi ro `IWDG` timeout reset giả** (nhất là ở chip có `LSI = 60 kHz` chỉ có biên `148 - 100 = 48 ms`).
  - **RAM tĩnh khi GIẢM priority**: **KHÔNG ĐỔI (`0` B)**.

### Bảng 2 — Ma trận tra cứu nhanh hướng ảnh hưởng khi đổi `W4E2_TASK_PRIORITY`

| Kịch bản đổi `W4E2_TASK_PRIORITY` | WCRT & Jitter `control` | WCRT task còn lại | RAM tĩnh | Rủi ro chính trên hệ thống |
|---|---|---|---|---|
| Đổi lệch `W4E1_RTA_TABLE` mà không sửa assert | Treo trước scheduler | Treo trước scheduler | `0` B | Dừng ngay tại `configASSERT` (`ex2:409`, `ex3:594`) trước khi bật `IWDG` |
| Tăng task lên `>= 10` (`>= configMAX_PRIORITIES`) | Treo (nếu bật assert) / kẹp `9` | Tương ứng FIFO ở `9` | `0` B | `configASSERT(uxPriority < configMAX_PRIORITIES)` tại `tasks.c:1892` |
| Tăng task nền lên `>= priority(control)` | **TĂNG MẠNH** (`> 113` us) | Task được tăng **GIẢM** | `0` B | **Criticality Inversion**, `overrun > 0` |
| Tăng `control` (`8 -> 9`) | **KHÔNG ĐỔI** | **KHÔNG ĐỔI** | `0` B | Đồng mức FIFO với `load_task = 9` khi `CPU_OVERLOAD_HI` |
| Giảm `control` xuống `<= priority(imu)` | **TĂNG MẠNH** (`> 113` us) | Task trên `control` **GIẢM** | `0` B | Vỡ deadline `control`, `load_task` P6 có thể chặn `control` |
| Giảm `imu` xuống `< telemetry/shell` | **KHÔNG ĐỔI** (`SPSC`) | `imu` **TĂNG**; task vượt **GIẢM** | `0` B | `imu` E2E trễ gây `stale > 3 ticks` -> safe-hold giả |
| Giảm `idle_aux` xuống `0` (`tskIDLE_PRIORITY`) | **KHÔNG ĐỔI** | `idle_aux` **TĂNG** | `0` B | Cạnh tranh `Idle Task` (no slicing) -> trễ kick `IWDG`, rủi ro reset giả |

---

## Chiến lược chẩn đoán lỗi chưa biết trước (`W4E4_UNKNOWN_FAULT_COUNT = 1` trong `<= 15 phút`)

Thứ tự ưu tiên từ **nhanh, không xâm lấn qua kênh đo tự xây** đến **phần cứng ngoài** và **debug nhân sâu qua SWD** để chốt nguyên nhân gốc trong `< 15 phút`:

1. **Tầng 1 (`0 – 30 s`) — Quan sát luồng telemetry `w4e2_monitor.py` & Shell chẩn đoán nội bộ**:
   - Quan sát ngay khung `W4E2` (`100 Hz` / `10 Hz`) và bản ghi reset:
     - **Nếu mất khung đột ngột + MCU tự reboot (hoặc `postmortem` có mã `wdg_code != 0`)**: Gõ ngay **`postmortem`** (hoặc `fault result`) để đọc bản ghi `.noinit` (`kind`, `miss`, `wdg_code`, `pc`, `lr`, `role`, `cfsr`, `t`), sau đó giải mã địa chỉ lệnh bằng:
       `arm-none-eabi-addr2line -e build/w4e3/w4e3.elf -f -p -a <pc> <lr>`
       -> Nếu `cfsr != 0`: phân tích ngay loại HardFault/BusFault/UsageFault (W3.3). Nếu `cfsr == 0` + `wdg_code != 0`: xác định ngay role gây treo/chiếm CPU (`role`) và dòng code đang chạy lúc bị `TIM3` / `IWDG` bắt.
     - **Nếu hệ thống vẫn sống và phản hồi shell**: Gõ tuần tự 4 lệnh:
       1. **`status`**: kiểm tra `overrun` (trễ hạn `control`), `stale` (lỗi bus/cảm biến `imu`), `jitter_us` (so với `100` / `113` us), `wcrt_us`, `stop`, và trạng thái **`LO` / `HI`**.
       2. **`stats`**: kiểm tra `HWMw=aux/sh/tel/imu/ctl` (tìm tràn hoặc sát ngưỡng `23 w`), `hb_miss` (bitmask role trễ heartbeat 100 ms), `low`, `cpu`.
       3. **`wcrt`** và **`wcrt lo`**: xác định chính xác task nào có `M` (WCRT thực đo) phình bất thường vượt `R_HI` / `R_LO`, và kiểm tra `E2E` của `imu`.
       4. **`runtime`**: xem phân bố `RT% ctl/imu/tel/sh/aux/load/idle/tmr` để bắt task hoặc nhóm ISR nào đang ngốn CPU bất thường.

2. **Tầng 2 (`1 – 3 phút`) — Đo phần cứng không xâm lấn qua Logic Analyzer / PulseView**:
   - Nếu shell bị câm/lag (nghi bão ngắt, kẹt bus, hoặc thay đổi chu kỳ phần cứng), kiểm tra ngay 5 chân đã kẹp sẵn trên Logic Analyzer:
     - **`PA4` (`control`)**: đo chu kỳ (`1.000` us hay mất nhịp/giãn chu kỳ) và độ rộng xung (`~16` us bình thường hay bị ngắt chen dài).
     - **`PB6` / `PB7` (`I2C1` SCL/SDA)**: kiểm tra `400 kHz` burst mỗi `2 ms`, dấu hiệu `NACK`, kẹt `SDA LOW`, hoặc cụm `9` xung clock recovery mỗi `20 ms`.
     - **`PA9` / `PA10` (`USART1` TX/RX)**: kiểm tra baud thực tế (`1 Mbps` / `921.600 bps`), bão khung ở `PA10` RX, chu kỳ `PA9` giảm về `10 Hz` (`100 ms`) hay tắt hẳn (`HI-Mode`), hay kẹt TX.
     - **`PA0` (`STOP mode`)**: kiểm tra MCU có bị kẹt vào `STOP` nhầm lúc đang chạy hoặc giữ mức bất thường khi reset.

3. **Tầng 3 (`3 – 10 phút`) — OpenOCD + `arm-none-eabi-gdb` không xâm lấn (theo phương pháp W3.4)**:
   - Dùng ngay khi MCU treo cứng (không reboot vì `IWDG` chưa kịp bật hoặc lỗi nằm trong critical section / `configASSERT` / ISR storm / deadlock mà vẫn giữ CPU ở một điểm dừng):
     1. Nối ST-Link (`openocd -f interface/stlink.cfg -f target/stm32f1x.cfg`) và attach GDB với `build/w4e3/w4e3.elf`, sau đó `monitor halt` (không reset để giữ nguyên trạng thái RAM).
     2. Chụp ngữ cảnh hiện tại: `info registers`, `bt`, `x/1wx 0xE000ED04` (`SCB->ICSR` đọc trường `VECTACTIVE` để biết đang kẹt trong thread hay ISR nào), `x/1wx 0xE000ED28` (`SCB->CFSR`), `x/1wx 0xE000ED2C` (`SCB->HFSR`).
     3. Kiểm tra trạng thái bộ lập lịch FreeRTOS trong RAM:
        - `p *pxCurrentTCB` (`pcTaskName`, `uxPriority`, `pxTopOfStack`).
        - `p xTickCount` (nếu đứng im -> `SysTick` bị tắt hoặc bị ISR ưu tiên cao hơn khóa cứng).
        - `p pxReadyTasksLists[0]@10`, `p *pxDelayedTaskList`, `p xSuspendedTaskList` (xác định task nào đang sẵn sàng chiếm CPU hay bị suspend/block).
        - Nếu nghi deadlock hoặc priority inversion trên mutex: kiểm tra `pxMutexHolder` của các `StaticSemaphore_t` (như UART TX mutex / I2C1 semaphore) và `xEventGroup` `heartbeat`.
     4. Đọc biến chẩn đoán ứng dụng: `p status`, `p control_misses`, `p diagnostics`, `p hi_mode`, `p journal` (vùng `.noinit`) và `p max_cycles` để chốt nguyên nhân gốc trước khi hết `15 phút`.

### Bảng 3 — Bảng tra nhanh Triệu chứng -> Công cụ tầng đầu

| Triệu chứng quan sát đầu tiên | Công cụ dùng ngay | Thứ cần đọc & Kết luận phân loại |
|---|---|---|
| Mất khung UART rồi MCU tự reboot | Tầng 1: `postmortem` + `addr2line` | `wdg_code`, `role`, `pc`, `lr`, `cfsr` -> phân biệt `HardFault` (`cfsr != 0`), `TASK_HANG`, hay `CPU_OVERLOAD_HI` |
| Còn telemetry nhưng `overrun > 0` / `jitter > 113` | Tầng 1: `status`, `wcrt`, `runtime` -> Tầng 2: `PA4` | Task/ISR nào chiếm `RT%` hoặc phình `M` ở `wcrt`; kiểm tra critical section / đổi ưu tiên |
| Mất telemetry `PA9`, `status`/`shell` im lặng, không reboot | Tầng 2: `PA4/PB6/PA9` -> Tầng 3: `OpenOCD + GDB` | Kiểm tra đang ở `HI-Mode` (chỉ mất `PA9`, `PA4` & `PB6` vẫn chạy) hay treo tại `configASSERT` / deadlock / ISR storm |
| `stale` tăng liên tục, `control` vẫn `overrun = 0` | Tầng 1: `status` -> Tầng 2: `PB6/PB7` | Lỗi đường truyền `I2C1` / cảm biến `MPU6050` (`NACK` / kẹt `SDA` / cụm 9 xung recovery) |
| Tràn bộ đệm / nhiễu UART hoặc `hb_miss != 0` | Tầng 1: `stats`, `runtime` -> Tầng 2: `PA10/PA9` | `HWMw < 23` (gần tràn stack), bão RX trên `PA10`, hoặc `hb_miss` chỉ rõ role đang bị starve/block |

# AI_LOG – Nhật ký sử dụng AI

Nguyễn Trọng Nhân – MSSV 2452882. Cập nhật: 22/11/2026.

AI sử dụng: Codex, Gemini, Claude. Các prompt dưới đây được tóm tắt từ yêu cầu và nhật ký làm việc thực tế, không trích nguyên văn. AI hỗ trợ phân tích kiến trúc, gợi ý mã nguồn/công cụ đo, rà lỗi và rà soát trình bày báo cáo; em trực tiếp lắp mạch, nạp firmware, vận hành đo phần cứng (UART/Logic Analyzer/GDB), kiểm chứng lại số liệu và chịu trách nhiệm giải thích toàn bộ bài nộp.

## W1E1 – Clock, GPIO và FreeRTOS

Prompt tóm tắt: hướng dẫn cấu hình clock, tạo xung TIM 1 kHz và kiểm tra lịch task. AI giải thích startup, linker, RCC, Flash, GPIO và scheduler; hỗ trợ code và lệnh build/flash. Em nối dây, nạp và đo bằng PulseView. Nhật ký đã ghi nhận Verified OK, TIM khoảng 1 kHz và chu kỳ task A khoảng 264 ms.

## W1E2 – Tracer và đo context switch

Prompt tóm tắt: xây dựng tracer, rà lỗi và hướng dẫn đo lại O0/O2. AI hỗ trợ UART, tracer, cấu hình FreeRTOS, phân tích CSV/logic analyzer và rà báo cáo. Em nạp firmware, thu UART và PulseView. Bằng chứng đo lại được lưu trong week1/ex2; kết quả chỉ áp dụng cho cấu hình đã đo.

## W1E3 – RM, RTA và WCRT

Prompt tóm tắt: phân tích RTA, chuẩn bị prediction, workload và hướng dẫn build O0/O2. AI hỗ trợ code, DWT calibration, IRQ profiling, parser và bố cục báo cáo. Theo xác nhận mới nhất của em: W1E3 mới build, chưa nạp lên board. Các số liệu/capture đã lưu trước đó chưa được xác nhận cho lượt hiện tại; chưa kết luận WCRT hoặc timing phần cứng.

## W1E4 – Heap và cấp phát tĩnh

Prompt tóm tắt: hướng dẫn thử heap_4, chuyển sang static allocation, tinh chỉnh stack và gom log. AI hỗ trợ code, tính RAM, đọc high-water mark/linker map và rà báo cáo. Em build, nạp và thu UART. Các log heap cùng ba firmware static được lưu trong measurements/; khả năng an toàn stack chỉ được đánh giá trong các lượt đã chạy.

## W2E1 – Driver I2C1 và bus recovery

Prompt tóm tắt: viết driver theo STEP, tối ưu code và rút gọn note thanh ghi; kiểm tra đã đo đủ chưa, rà prediction/report rồi commit W2.1–W2.3. AI hỗ trợ FSM, ISR, mutex, task notification, timeout, recovery và hai task MPU6050. Em nối dây, nạp, chèn lỗi và thu UART/PulseView. Khi rà hồ sơ 30/10, AI đếm lại ba log: 38/38/40 recovery liên tiếp có OK kế tiếp xác nhận, đọc sample trong capture và dựng hình EV/ER/recovery. PULSES luôn 0 nên chưa chứng minh nhánh phát clock gỡ SDA-stuck; báo cáo ghi rõ phần đo bổ sung. Mock/build không thay thế phép đo board.

## W2E2 – SPSC ring buffer và Queue

Prompt tóm tắt: viết prediction và code tối giản để tự gõ, chạy stress test và so sánh cycle với Queue. AI hỗ trợ spsc_ring.h, DMB, ISR producer, task consumer, DWT benchmark và CMake. Em build, nạp và cung cấp ảnh UART: stress 1.000.000 phần tử PASS; benchmark 7.048 mẫu PASS cho cả Ring và Queue. Ảnh nằm trong week2/ex2/measurements/.

Rà ngày 30/10: AI đọc lại ảnh gốc, đối chiếu source/params, giữ số đo Ring 29/24 cycle và Queue 210/197 cycle, chỉnh cách giải thích benchmark và prediction. Chưa có raw UART file cho W2.2; không mô tả phần chép từ ảnh thành log raw.

## W2E3 – Blocking và Priority Ceiling

Prompt tóm tắt: cung cấp blocking_app.c, priority_ceiling.c, FreeRTOSConfig.h; hướng dẫn từng bước build, nạp, lấy số đo sáu TEST_CASE bằng Serial Debug Assistant, rồi hoàn thiện report/prediction và commit lên GitHub. Em nối UART/ST-Link, build, nạp và gửi sáu file UART. AI kiểm tra CASE/STATUS/overflow/số record, tách block đầu, dựng Gantt và chú thích các lần H chờ A/B, circular wait và kết quả ceiling. WAIT_US_EST lần lượt 47.195 / 32.205 / NA / 17.004 / 17.008 / 32.008 ms; case 2 circular wait, các case khác COMPLETE. Các giá trị ceiling có Ready delay đo theo tick 1 ms; không tuyên bố độ chính xác microsecond cho phần Ready. Giữ nguyên số dự đoán trước đo, tách khỏi số thực nghiệm; các block log lặp không tự chứng minh số phép đo độc lập. Kiểm tra build/API sau rà hồ sơ là kiểm tra source, không phải lần chạy board bổ sung.

## W2E4 – Barrier và bug mất notification

Prompt tóm tắt: tiếp tục từ buggy.log.txt, kiểm tra có cần logic analyzer không, sau đó rà prediction, điền report và kiểm tra build/API cho cả buggy/fixed. Em nạp và thu hai log UART đầy đủ; AI đối chiếu source, đếm lại 1000 marker gửi và 500 marker nhận mỗi lượt. Buggy nhận 500 sự kiện, fixed nhận count 2 trong cả 500 lần nên tổng 1000; TRACE_DROPPED bằng 0. AI tách EV/Gantt, tạo CSV và biểu đồ từ log gốc, ghi rõ Gantt chỉ bao phủ khoảng 0.29 s còn EV bao phủ toàn lượt khoảng 5 s. Báo cáo giữ cycle đo được 297/571 và 303/581: notification không nhanh hơn trong benchmark tự notify/wait này. RAM 460/380 byte là chi phí đối tượng; hai image vẫn giữ semaphore benchmark và cùng dùng 6800 byte RAM. Giữ các con số prediction định lượng đã có, ghi rõ chưa có commit prediction định lượng riêng trước đo; không chỉnh lịch sử hoặc số dự đoán để khớp kết quả. Build/API sau rà hồ sơ tách khỏi bằng chứng chạy board.

## W3E1 – USART1 DMA + IDLE và Stream Buffer

Prompt tóm tắt: hiện thực cơ chế nhận khung UART tốc độ cao bằng DMA1 vòng + IDLE, Stream Buffer tĩnh, đo tải CPU qua TIM2 100 kHz và rà kết quả stress 10 phút. AI hỗ trợ cấu trúc driver `uart_dma_rx.c`, wrapper `tools/uart_stress_w3e1.py` và đối chiếu thống kê. Em đấu nối USB-to-TTL, build/nạp firmware và chạy stress thực tế 600 s ở 460.800 bps (`40.200` khung OK, `0` lỗi CRC, `0` byte rơi, tải CPU parser `0,78%`).

## W3E2 – Tickless Idle và STOP Mode qua RTC

Prompt tóm tắt: tích hợp `configUSE_TICKLESS_IDLE = 2` trên Blue Pill dùng LSI, tính bù tick và giảm trôi thời gian trong 10 phút. AI hỗ trợ hàm `tickless_rtc.c`, quy đổi DWT/LSI và kiểm tra log `w3e2_drift.py`. Em nạp firmware, thao tác giữ RESET khi board vào STOP mode và đo hai lượt thử nghiệm (lượt hiệu chuẩn LSI định kỳ đạt chênh lệch `−144,8 ms` / `−241 ppm` sau 600 s, `rtc_faults = 0`; dòng tiêu thụ chưa đo do chưa có đồng hồ nối tiếp).

## W3E3 – HardFault Handler và .noinit Post-mortem

Prompt tóm tắt: viết `HardFault_Handler` naked tách MSP/PSP, bộ canh NULL qua DWT + DebugMonitor và lưu bản ghi `.noinit` có checksum FNV-1a qua reset mềm. AI hỗ trợ khung `fault_postmortem.c`, script bắt log `w3e3_capture.py` và rà `addr2line`. Em tự xử lý tắt `C_DEBUGEN` khi nạp qua OpenOCD, chạy đủ 4 kịch bản fault (`NULL_DEREF_WRITE`, `NULL_DEREF_READ`, `INVALID_PC_JUMP`, `UNALIGNED_WORD_ACCESS`) với `canary MATCH` và đối chiếu dòng lỗi.

## W3E4 – Chẩn đoán Deadlock Black-box qua GDB

Prompt tóm tắt: đọc RAM và thanh ghi của `w3e4.elf` bằng OpenOCD + GDB không xâm lấn để xác định nguyên nhân treo. AI hỗ trợ giải thích cấu trúc `TCB_t`/`Queue_t` từ DWARF, viết script `debug_w3e4.gdb` chỉ đọc và kiểm tra log 14 lệnh GDB. Em nối ST-Link, nạp và halt tại hai mốc `xTickCount = 2033` và `4049`, xác định deadlock chéo giữa `task_a` và `task_b` trên `s_mutex1`/`s_mutex2`.

## W4E1 – Thiết kế hệ thống mixed-criticality (trên giấy)

Prompt tóm tắt: thảo luận bản chất kiến trúc W4.1, kiểm tra tham số theo MSSV 2452882, chạy RTA bằng tay (LO-mode, HI-mode, AMC-rtb và thời gian chờ bus I2C1), quy hoạch ngân sách RAM tĩnh 100%, lập ma trận 4 kịch bản fault, đồng bộ `include/mixed_criticality_design.h` và xuất 2 sơ đồ kiến trúc dạng PDF vector cùng bản `.docx` review. AI hỗ trợ rà soát tính nhất quán số liệu với W1–W3, đề xuất nâng I2C1 lên 400 kHz cho burst 14 byte, giảm vòng DMA RX về 128 B, bổ sung mask `DMA1_Ch5` khi `UART_FLOOD`, và viết script kiểm tra `tools/check_w4e1.py`. Em trực tiếp đối chiếu từng ràng buộc, duyệt đề xuất chỉnh sửa, kiểm tra sơ đồ và chịu trách nhiệm bảo vệ toàn bộ phép tính RTA/trade-off trước khi sang W4.2.

## W4E2 – Hiện thực Hệ thống Mixed-Criticality tĩnh 100%

Prompt tóm tắt: hiện thực 5 vai trò task theo RTA W4.1, dùng `TIM3` lệch pha `SysTick`, kênh SPSC lock-free `imu -> control`, UART DMA RX/TX, Adaptive Sleep Gating và kiểm chứng 0 heap. AI hỗ trợ khung code các module thanh ghi, `tools/w4e2_monitor.py` và rà bảng đối chiếu stack/CPU. Em thiết lập phần cứng (MPU6050 400 kHz, điều chỉnh baud `921600` cho CP2102 cũ, kẹp Logic Analyzer `24 MHz`/`1 MHz`), thu hai phiên UART `3.095` và `3.059` khung (`0` CRC error, `WCRT = 46,97 µs`, `jitter = 29,61 µs`, CPU `7–8%`, `+52` lần `STOP`) và đối chiếu waveform trước khi trả cấu hình build về `1 Mbps`.

## W4E3 – Kiểm chứng WCRT 10 phút, Watchdog và Fault Injection

Prompt tóm tắt: chốt `PREDICTION.md` trước khi code, đo WCRT 5 task bằng DWT, hiện thực `vTaskGetRunTimeStats` tĩnh, thiết lập `IWDG <= 296 ms` + `.noinit` 2 slot và chạy 4 kịch bản fault (`SENSOR_UNPLUG`, `UART_FLOOD`, `CPU_OVERLOAD`, `TASK_HANG`). AI hỗ trợ khung `fault_injection.c`/`verification.c`, hậu kiểm sửa lỗi gọi `xEventGroupSetBits` trong critical section và phân tích file `.csv`/`.sr`. Em kiểm tra bản dự đoán, nối mạch + PulseView (`4–24 MHz`), thu phiên ổn định `620,96 s` (`62.061` khung, `overrun = 0`, `CPU = 8,99%`, `imu = 237 µs` lệch `+0,85%` so với `R_LO`, `HWM` nhỏ nhất `114 w`), trực tiếp thực hiện rút dây `SDA`, bơm `UART_FLOOD`, chạy `CPU_OVERLOAD` (3A/3B) và `TASK_HANG` (IWDG reset `217,0–227,1 ms <= 296 ms`, đọc `postmortem`), rồi trả firmware về SSOT `1 Mbps` và hoàn thiện báo cáo.

## Giới hạn kiểm chứng

Build, API check và host test không chứng minh firmware chạy đúng trên phần cứng. Các kết quả phải gắn với đúng phiên bản, log hoặc ảnh đã thu. Em cần tự giải thích code và đối chiếu dự đoán với phép đo khi bảo vệ bài.

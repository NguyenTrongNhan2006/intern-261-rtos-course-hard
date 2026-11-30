#ifndef W4E2_INTERNAL_H
#define W4E2_INTERNAL_H

#include "FreeRTOS.h"
#include "mixed_criticality_system.h"

/* STEP 1: Slot notification riêng cho I2C1/DMA TX và kích thước mỗi gói TX 128 B. */
enum { W4E2_IO_NOTIFY_INDEX = 1u, W4E2_UART_TX_BYTES = 128u };

/* STEP 2: Nhịp TIM3 1 kHz (control_clock.c) và cờ cho phép hạ STOP mode. */
void w4e2_control_clock_start(void);
void w4e2_control_clock_stop(void);
uint32_t w4e2_control_release_cycles(void);
uint32_t w4e2_control_missed_releases(void);
bool w4e2_system_allows_stop(void);

/* STEP 3: Driver I2C1 400 kHz đọc MPU6050 và bộ đếm recovery (imu_i2c.c). */
void w4e2_imu_init(void);
bool w4e2_imu_wake(void);
bool w4e2_imu_configure(void);
bool w4e2_imu_read(w4e2_imu_sample_t *sample);
bool w4e2_imu_busy(void);
uint32_t w4e2_imu_recoveries(void);
uint32_t w4e2_imu_recovery_pulses(void);

/* STEP 4: Driver USART1 DMA RX/TX + cooldown flood (uart_dma.c) và sleep/RTC (power.c). */
void w4e2_uart_init(void);
bool w4e2_uart_send(const void *data, size_t len, TickType_t wait);
size_t w4e2_uart_receive(uint8_t *byte, TickType_t wait);
bool w4e2_uart_cooling(void);
bool w4e2_uart_fault_active(void);
void w4e2_uart_bad_frame(void);
uint32_t w4e2_uart_rx_faults(void);
uint32_t w4e2_uart_tx_errors(void);
bool w4e2_uart_prepare_stop(void);
void w4e2_uart_resume(bool rx_edge);

void w4e2_power_init(void);
uint32_t w4e2_stop_entries(void);
uint32_t w4e2_stop_faults(void);

#endif

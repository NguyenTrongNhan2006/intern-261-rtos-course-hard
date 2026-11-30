#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
#include "w4e3_internal.h"

/* STEP 1. MPU6050 ở địa chỉ 0x68. Biến transfer giữ trạng thái giao dịch đang chạy qua ISR. */
#define MPU_ADDRESS 0x68u
#define MPU_PWR_MGMT_1 0x6bu
#define MPU_SAMPLE_DIV 0x19u
#define MPU_ACCEL_XOUT_H 0x3bu
#define I2C_TIMEOUT_MS 28u
#define I2C_LINES (GPIO_IDR_IDR6 | GPIO_IDR_IDR7)
#define I2C_INTERRUPTS (I2C_CR2_ITERREN | I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN)
#define I2C_ERRORS (I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR)

enum transfer_phase { WRITE_ADDRESS, WRITE_DATA, READ_ADDRESS, READ_DATA };

static volatile struct {
    TaskHandle_t owner;
    enum transfer_phase phase;
    const uint8_t *tx;
    uint8_t *rx;
    uint8_t tx_len, rx_len, pos;
    bool ok, busy;
} transfer;
static StaticSemaphore_t bus_storage;
static SemaphoreHandle_t bus;
static volatile uint32_t recovery_count, last_recovery_pulses;
static volatile bool disconnected;
void *volatile w4e3_imu_waiter;
static volatile uint32_t bus_wait_start, bus_wait_cycles, bus_isr_cycles;

void w4e3_imu_set_cut(bool cut)
{
    disconnected = cut;
}

bool w4e3_imu_is_cut(void)
{
    return disconnected;
}

/* STEP 2. Đo khoảng IMU block chờ I2C (qua FreeRTOSConfig trace slot 1) trừ tổng thời gian I2C_EV/ER ISR
 * chạy trong lúc chờ để ra chờ bus thuần; đuôi ISR sau khi đã unblock nằm sẵn trong active WCRT của imu. */
uint32_t w4e3_imu_bus_wait_cycles(void)
{
    return bus_wait_cycles - bus_isr_cycles;
}

/* FreeRTOS calls this only when the indexed notification must block.
 * If I2C already completed before this hook, no suspension is subtracted. */
void w4e3_imu_wait_started(void)
{
    taskENTER_CRITICAL();
    if (transfer.owner != NULL && transfer.owner == w4e3_running_task && transfer.rx_len != 0u) {
        bus_wait_start = DWT->CYCCNT;
        w4e3_imu_waiter = transfer.owner;
    }
    taskEXIT_CRITICAL();
}

void w4e3_imu_wait_finished(void)
{
    bus_wait_cycles = DWT->CYCCNT - bus_wait_start;
    w4e3_imu_waiter = NULL;
}

static void delay_us(uint32_t us)
{
    const uint32_t start = DWT->CYCCNT;
    const uint32_t clocks = us * (SystemCoreClock / 1000000u);
    while (DWT->CYCCNT - start < clocks) {
        __NOP();
    }
}

/* STEP 3. PB6/PB7 dùng AF Open-Drain với I2C1 400 kHz, chuyển GPIO Open-Drain khi recovery. */
static void configure_pins(bool alternate)
{
    GPIOB->BSRR = GPIO_BSRR_BS6 | GPIO_BSRR_BS7;
    const uint32_t mode = alternate ?
        (GPIO_CRL_MODE6 | GPIO_CRL_MODE7) : (GPIO_CRL_MODE6_1 | GPIO_CRL_MODE7_1);
    const uint32_t cnf = alternate ?
        (GPIO_CRL_CNF6 | GPIO_CRL_CNF7) : (GPIO_CRL_CNF6_0 | GPIO_CRL_CNF7_0);
    GPIOB->CRL = (GPIOB->CRL & ~(GPIO_CRL_MODE6 | GPIO_CRL_CNF6 |
                                GPIO_CRL_MODE7 | GPIO_CRL_CNF7)) |
                 mode | cnf;
}

static void configure_i2c(void)
{
    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;
    I2C1->CR2 = 36u;
    I2C1->CCR = I2C_CCR_FS | 30u;
    I2C1->TRISE = 11u;
    I2C1->OAR1 = 1u << 14u;
    I2C1->CR1 = I2C_CR1_PE;
}

void w4e3_imu_init(void)
{
    bus = xSemaphoreCreateMutexStatic(&bus_storage);
    configASSERT(bus != NULL);
    configASSERT((RCC->CFGR & RCC_CFGR_PPRE1) == RCC_CFGR_PPRE1_DIV2);
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPBEN;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    (void)RCC->APB1ENR;
    configure_pins(true);
    configure_i2c();
    NVIC_SetPriority(I2C1_EV_IRQn, 6u);
    NVIC_SetPriority(I2C1_ER_IRQn, 6u);
    NVIC_ClearPendingIRQ(I2C1_EV_IRQn);
    NVIC_ClearPendingIRQ(I2C1_ER_IRQn);
    NVIC_EnableIRQ(I2C1_EV_IRQn);
    NVIC_EnableIRQ(I2C1_ER_IRQn);
}

bool w4e3_imu_busy(void)
{
    return transfer.busy || (I2C1->SR2 & I2C_SR2_BUSY) != 0u;
}

uint32_t w4e3_imu_recoveries(void)
{
    return recovery_count;
}

uint32_t w4e3_imu_recovery_pulses(void)
{
    return last_recovery_pulses;
}

static bool bus_free(void)
{
    return (I2C1->CR1 & (I2C_CR1_START | I2C_CR1_STOP)) == 0u &&
           (I2C1->SR2 & I2C_SR2_BUSY) == 0u &&
           (GPIOB->IDR & I2C_LINES) == I2C_LINES;
}

static bool wait_scl_high(void)
{
    const uint32_t start = DWT->CYCCNT;
    const uint32_t limit = SystemCoreClock / 10000u;
    while ((GPIOB->IDR & GPIO_IDR_IDR6) == 0u) {
        if (DWT->CYCCNT - start >= limit) {
            return false;
        }
    }
    return true;
}

static void recover_bus(void)
{
    /* STEP 4. Giữ mutex bus và mở ngắt khi phát tối đa 9 xung SCL rồi cấu hình lại I2C1. */
    ++recovery_count;
    last_recovery_pulses = 0u;
    I2C1->CR2 &= ~I2C_INTERRUPTS;
    I2C1->CR1 = 0u;
    configure_pins(false);
    delay_us(5u);
    for (uint32_t pulse = 0u; pulse < 9u; ++pulse) {
        if (!wait_scl_high()) {
            break;
        }
        GPIOB->BRR = GPIO_BRR_BR6;
        delay_us(5u);
        GPIOB->BSRR = GPIO_BSRR_BS6;
        ++last_recovery_pulses;
        if (!wait_scl_high()) {
            break;
        }
        delay_us(5u);
    }

    /* Toggle both lines as in W2.1 for the STM32F1 analog-filter erratum. */
    if ((GPIOB->IDR & I2C_LINES) == I2C_LINES) {
        GPIOB->BRR = GPIO_BRR_BR7;
        delay_us(5u);
        GPIOB->BRR = GPIO_BRR_BR6;
        delay_us(5u);
        GPIOB->BSRR = GPIO_BSRR_BS6;
        if (wait_scl_high()) {
            delay_us(5u);
        }
        GPIOB->BSRR = GPIO_BSRR_BS7;
        delay_us(5u);
    }
    configure_pins(true);
    configure_i2c();
}

/* STEP 5. Ghi kết quả giao dịch, tắt ngắt I2C và đánh thức owner qua notification slot 1. */
static void complete_from_isr(bool ok)
{
    I2C1->CR2 &= ~I2C_INTERRUPTS;
    const TaskHandle_t owner = transfer.owner;
    if (owner != NULL) {
        if (w4e3_imu_waiter != NULL) {
            w4e3_imu_wait_finished();
        }
        transfer.ok = ok;
        transfer.owner = NULL;
        BaseType_t woken = pdFALSE;
        vTaskNotifyGiveIndexedFromISR(owner, W4E3_IO_NOTIFY_INDEX, &woken);
        portYIELD_FROM_ISR(woken);
    }
}

static void handle_error(void)
{
    const uint32_t errors = I2C1->SR1 & I2C_ERRORS;
    if (errors != 0u) {
        I2C1->SR1 = I2C_ERRORS & ~errors;
        if (errors == I2C_SR1_AF && (I2C1->SR2 & I2C_SR2_MSL) != 0u) {
            I2C1->CR1 |= I2C_CR1_STOP;
        }
        complete_from_isr(false);
    }
}

static void read_byte(void)
{
    transfer.rx[transfer.pos] = (uint8_t)I2C1->DR;
    ++transfer.pos;
}

static void receive_from_isr(uint32_t sr1)
{
    const uint8_t remaining = transfer.rx_len - transfer.pos;
    if (remaining == 1u && (sr1 & I2C_SR1_RXNE) != 0u) {
        read_byte();
        complete_from_isr(true);
    } else if ((sr1 & I2C_SR1_BTF) != 0u && remaining > 3u) {
        read_byte();
    } else if ((sr1 & I2C_SR1_BTF) != 0u && remaining == 3u) {
        /* W2.1 / RM0008: NACK and STOP must precede the final byte.
         * Keep the DR-to-STOP sequence contiguous for the F1 erratum. */
        const uint32_t primask = __get_PRIMASK();
        __disable_irq();
        I2C1->CR1 &= ~I2C_CR1_ACK;
        read_byte();
        I2C1->CR1 |= I2C_CR1_STOP;
        read_byte();
        I2C1->CR2 |= I2C_CR2_ITBUFEN;
        __set_PRIMASK(primask);
    }
}

/* STEP 6. Ghi địa chỉ thanh ghi, Repeated START rồi đọc burst. Nhánh lỗi báo về task để recovery. */
static void handle_event(void)
{
    const uint32_t sr1 = I2C1->SR1;
    if ((sr1 & I2C_ERRORS) != 0u) {
        handle_error();
        return;
    }
    if (transfer.owner == NULL) {
        I2C1->CR2 &= ~I2C_INTERRUPTS;
        return;
    }

    switch (transfer.phase) {
    case WRITE_ADDRESS:
    case READ_ADDRESS:
        if ((sr1 & I2C_SR1_SB) != 0u) {
            I2C1->DR = (MPU_ADDRESS << 1u) | (transfer.phase == READ_ADDRESS);
        } else if ((sr1 & I2C_SR1_ADDR) != 0u) {
            const bool reading = transfer.phase == READ_ADDRESS;
            transfer.phase = reading ? READ_DATA : WRITE_DATA;
            if (!reading) {
                I2C1->CR2 |= I2C_CR2_ITBUFEN;
            }
            (void)I2C1->SR2;
        }
        break;
    case WRITE_DATA:
        if (transfer.pos < transfer.tx_len && (sr1 & I2C_SR1_TXE) != 0u) {
            I2C1->DR = transfer.tx[transfer.pos++];
            if (transfer.pos == transfer.tx_len) {
                I2C1->CR2 &= ~I2C_CR2_ITBUFEN;
            }
        } else if (transfer.pos == transfer.tx_len && (sr1 & I2C_SR1_BTF) != 0u) {
            if (transfer.rx_len != 0u) {
                transfer.pos = 0u;
                transfer.phase = READ_ADDRESS;
                I2C1->CR1 |= I2C_CR1_START;
            } else {
                I2C1->CR1 |= I2C_CR1_STOP;
                complete_from_isr(true);
            }
        }
        break;
    case READ_DATA:
        receive_from_isr(sr1);
        break;
    }
}

static void account_isr(uint32_t start, bool was_waiting)
{
    if (was_waiting) {
        /* The final ISR tail after unblocking is already in the task's
         * response interval. Only add ISR work inside the suspension. */
        const uint32_t end = w4e3_imu_waiter != NULL ? DWT->CYCCNT :
            bus_wait_start + bus_wait_cycles;
        bus_isr_cycles += end - start;
    }
}

void I2C1_EV_IRQHandler(void)
{
    const uint32_t start = DWT->CYCCNT;
    const bool was_waiting = w4e3_imu_waiter != NULL;
    handle_event();
    account_isr(start, was_waiting);
}

void I2C1_ER_IRQHandler(void)
{
    const uint32_t start = DWT->CYCCNT;
    const bool was_waiting = w4e3_imu_waiter != NULL;
    handle_error();
    account_isr(start, was_waiting);
}

/* STEP 7. Task giữ mutex và chờ ISR tối đa 28 ms; nếu !bus_free() hoặc disconnected=true (tiêm SENSOR_UNPLUG
 * giả lập hay rút dây thật) đều rẽ sang recover_bus() ở ngữ cảnh P7 mở ngắt (control P8 không bị block). */
static bool exchange(const uint8_t *tx, uint8_t tx_len, uint8_t *rx, uint8_t rx_len)
{
    configASSERT(rx_len == 0u || rx_len >= 3u);
    const TickType_t timeout = pdMS_TO_TICKS(I2C_TIMEOUT_MS);
    if (xSemaphoreTake(bus, timeout) != pdTRUE) {
        return false;
    }

    bool ok = false;
    transfer.busy = true;
    bus_wait_cycles = 0u;
    bus_isr_cycles = 0u;
    if (!disconnected && bus_free()) {
        (void)ulTaskNotifyTakeIndexed(W4E3_IO_NOTIFY_INDEX, pdTRUE, 0u);
        taskENTER_CRITICAL();
        transfer.phase = WRITE_ADDRESS;
        transfer.owner = xTaskGetCurrentTaskHandle();
        transfer.tx = tx;
        transfer.rx = rx;
        transfer.tx_len = tx_len;
        transfer.rx_len = rx_len;
        transfer.pos = 0u;
        transfer.ok = false;
        I2C1->SR1 = 0u;
        I2C1->CR1 = I2C_CR1_PE | I2C_CR1_ACK;
        I2C1->CR2 |= I2C_CR2_ITERREN | I2C_CR2_ITEVTEN;
        I2C1->CR1 |= I2C_CR1_START;
        taskEXIT_CRITICAL();

        const uint32_t done = ulTaskNotifyTakeIndexed(W4E3_IO_NOTIFY_INDEX, pdTRUE, timeout);
        taskENTER_CRITICAL();
        I2C1->CR2 &= ~I2C_INTERRUPTS;
        transfer.owner = NULL;
        w4e3_imu_waiter = NULL;
        ok = done != 0u && transfer.ok && !disconnected;
        taskEXIT_CRITICAL();
        if (ok) {
            const uint32_t start = DWT->CYCCNT;
            const uint32_t limit = SystemCoreClock / 20000u;
            while (!bus_free() && DWT->CYCCNT - start < limit) {
                __NOP();
            }
            ok = bus_free();
        }
    }
    if (!ok) {
        recover_bus();
    }
    transfer.busy = false;
    (void)xSemaphoreGive(bus);
    return ok;
}

bool w4e3_imu_wake(void)
{
    static const uint8_t command[] = { MPU_PWR_MGMT_1, 0x01u };
    return exchange(command, sizeof command, NULL, 0u);
}

bool w4e3_imu_configure(void)
{
    /* DLPF on: 1 kHz internal rate / (1 + 1), +/-2 g, +/-250 deg/s. */
    static const uint8_t command[] = { MPU_SAMPLE_DIV, 1u, 3u, 0u, 0u };
    return exchange(command, sizeof command, NULL, 0u);
}

static int16_t read_be16(const uint8_t *raw)
{
    return (int16_t)(((uint16_t)raw[0] << 8u) | raw[1]);
}

/* STEP 8. Đọc burst 14 byte, đổi dữ liệu sang g/deg/s và giữ tick trước giao dịch để kiểm tra mẫu cũ. */
bool w4e3_imu_read(w4e2_imu_sample_t *sample)
{
    static const uint8_t reg = MPU_ACCEL_XOUT_H;
    uint8_t raw[14];
    const TickType_t acquisition_tick = xTaskGetTickCount();
    if (!exchange(&reg, 1u, raw, sizeof raw)) {
        return false;
    }
    for (uint32_t axis = 0u; axis < 3u; ++axis) {
        sample->accel_g[axis] = (float)read_be16(raw + 2u * axis) * (1.0f / 16384.0f);
        sample->gyro_dps[axis] = (float)read_be16(raw + 8u + 2u * axis) * (1.0f / 131.0f);
    }
    sample->sample_tick = acquisition_tick;
    return true;
}

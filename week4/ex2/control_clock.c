#include "FreeRTOS.h"
#include "task.h"
#include "mixed_criticality_system.h"
#include "../ex1/include/mixed_criticality_design.h"
#include "w4e2_internal.h"

/* STEP 1: TIM3 đếm 1 MHz, chu kỳ 1000 us (1 kHz), compare tại +500 us lệch pha SysTick , timer 3 và cơ chế Watchdog cho task control 
 * để cạnh đánh thức control không va chạm với xTaskIncrementTick() ở NVIC 15. */
#define TIMER_HZ 1000000u
#define CONTROL_PERIOD_US (TIMER_HZ / W4E1_CONTROL_LOOP_HZ)
#define CONTROL_PHASE_US (CONTROL_PERIOD_US / 2u)

static volatile uint32_t release_cycles, missed_releases;
static bool release_valid;
static uint32_t last_release_rt;

/* STEP 2: Khởi động lại TIM3 sau init hoặc thoát quiesce; đồng bộ CNT theo pha SysTick hiện tại. lưu ý : Cơ chế chống lệch pha +500 µs ? tránh 2 lần ngắt stick TIM3->CNT */
void w4e2_control_clock_start(void)
{
    TIM3->SR = 0u;
    TIM3->EGR = TIM_EGR_UG;
    while ((TIM3->SR & TIM_SR_UIF) == 0u) {
        __NOP();
    }
    const uint32_t cycles_per_us = SystemCoreClock / TIMER_HZ;
    const uint32_t left = SysTick->VAL;
    const uint32_t phase = left == 0u ? 0u :
        (SystemCoreClock / configTICK_RATE_HZ - left) / cycles_per_us;

    TIM3->CNT = phase;
    release_valid = false; /* Bỏ qua tính miss ở nhịp đầu tiên sau khi bật lại. */
    TIM3->SR = 0u;
    NVIC_ClearPendingIRQ(TIM3_IRQn);
    TIM3->CR1 = TIM_CR1_CEN;
}

void w4e2_control_clock_stop(void)
{
    TIM3->CR1 = 0u;
    TIM3->SR = 0u;
    NVIC_ClearPendingIRQ(TIM3_IRQn);
}

/* STEP 3: Ghi đè hook weak của FreeRTOS port: dựng cả SysTick (1 kHz) và TIM3 CC1 (NVIC 5). */
void vPortSetupTimerInterrupt(void)
{
    configASSERT(SystemCoreClock == 72000000u);
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    (void)RCC->APB1ENR;
    TIM3->CR1 = 0u;
    TIM3->PSC = SystemCoreClock / TIMER_HZ - 1u;
    TIM3->ARR = CONTROL_PERIOD_US - 1u;
    TIM3->CCR1 = CONTROL_PHASE_US;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->DIER = TIM_DIER_CC1IE;
    NVIC_SetPriority(TIM3_IRQn, 5u);

    SysTick->CTRL = 0u;
    SysTick->LOAD = SystemCoreClock / configTICK_RATE_HZ - 1u;
    SysTick->VAL = 0u;
    SysTick->CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk |
                    SysTick_CTRL_CLKSOURCE_Msk;
    w4e2_control_clock_start();
    NVIC_EnableIRQ(TIM3_IRQn);
}

uint32_t w4e2_control_release_cycles(void)
{
    return release_cycles;
}

uint32_t w4e2_control_missed_releases(void)
{
    return missed_releases;
}

/* STEP 4: Tính bù trễ late_us; ISR nhịp 1 kHz: trừ phần trễ từ lúc CNT == CCR1 để chốt đúng mốc release DWT/TIM2,
 * phát hiện mất nhịp nếu ISR bị che quá 1 chu kỳ rồi đánh thức control (+ imu chia 2). */
void TIM3_IRQHandler(void)
{
    if ((TIM3->SR & TIM_SR_CC1IF) != 0u) {
        TIM3->SR = ~TIM_SR_CC1IF;
        const uint32_t phase = TIM3->CNT;
        const uint32_t late_us = phase >= CONTROL_PHASE_US ?
            phase - CONTROL_PHASE_US : phase + CONTROL_PERIOD_US - CONTROL_PHASE_US;
        const uint32_t clocks_per_us = SystemCoreClock / TIMER_HZ;
        const uint32_t next_release = DWT->CYCCNT - late_us * clocks_per_us;
        /* TIM2 keeps counting in shallow sleep, even when the CPU is gated. => không bị nhiễm độ trễ vào ISR:  */
        const uint32_t release_rt = w3e1_runtime_stats_now() - late_us / 10u;
        const uint32_t period_rt = CONTROL_PERIOD_US / 10u;
        if (release_valid) {
            const uint32_t periods = (release_rt - last_release_rt + period_rt / 2u) / period_rt;
            if (periods > 1u) {
                missed_releases += periods - 1u;
            } // Phát hiện mất nhịp missed_releases & chia 2 đánh thức imu
        }
        release_valid = true;
        last_release_rt = release_rt;
        release_cycles = next_release;
        mixed_criticality_system_on_control_tick();
    }
}


#include "FreeRTOS.h"
#include "task.h"
#include "gpio.h"
#include "mixed_criticality_system.h"
#include "w4e2_internal.h"

/* STEP 1: Chốt 4-bit preemption NVIC, bật DWT đo chu kỳ và PA4 trace cho control_task. */
int main(void)
{
    NVIC_SetPriorityGrouping(0u);
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    gpio_clock_enable(GPIOA);
    gpio_config_output_pp_2mhz(GPIOA, 4u);
    gpio_clear(GPIOA, 4u);

    /* STEP 2: Hiệu chuẩn RTC/EXTI trước, tạo 5 task tĩnh rồi vào scheduler (không return). */
    w4e2_power_init();
    mixed_criticality_system_init();
    vTaskStartScheduler();
    configASSERT(false);
    return 1;
}

/* Bắt tràn stack mức 2 (pattern 0xA5 bị ghi đè): giữ CPU để tra tên task qua debugger. */
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    configASSERT(false);
}

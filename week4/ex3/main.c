#include "gpio.h"
#include "w4e3_internal.h"

/* STEP 1. Bật DWT->CYCCNT (bắt buộc bật DEMCR_TRCENA trước nếu không CYCCNT=0 làm treo hiệu chuẩn LSI),
 * khóa 4-bit preemption NVIC (0) cho FreeRTOS và đặt PA4 mức LOW làm chân trace WCRT cho control_task. */
int main(void)
{
    NVIC_SetPriorityGrouping(0u);
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    gpio_clock_enable(GPIOA);
    gpio_config_output_pp_2mhz(GPIOA, 4u);
    gpio_clear(GPIOA, 4u);

    /* STEP 2. Thứ tự bắt buộc: power_init hiệu chuẩn LSI (~51 ms, timeout 1,2 s) -> tạo task tĩnh ->
     * fault_injection_init đọc .noinit rồi mới bật IWDG (tránh nổ watchdog khi đang hiệu chuẩn LSI) -> chạy scheduler. */
    w4e3_power_init();
    mixed_criticality_system_init();
    fault_injection_init(NULL);
    vTaskStartScheduler();
    configASSERT(false);
    return 1;
}

/* STEP 3. Khi FreeRTOS bắt tràn stack (mức 2), tra role từ w4e3_running_task (traceTASK_SWITCHED_IN),
 * ghi mã nguồn 0x20000000 vào .noinit rồi NVIC_SystemReset() ngay (không return). */
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    w4e3_fault_stack_overflow(w4e3_current_role());
}

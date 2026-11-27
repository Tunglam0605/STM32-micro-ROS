#include "FreeRTOS.h"
#include "task.h"

#include "application/app_runtime.h"
#include "platform/time/platform_time.h"
#include "platform/transport/board_led.h"
#include "stm32f4xx.h"

void platform_fatal(void)
{
    __disable_irq();
    for (;;) {
        __WFI();
    }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    platform_fatal();
}

int main(void)
{
    SystemCoreClockUpdate();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);
    platform_time_init();
    board_led_init();
    app_runtime_create_tasks();
    vTaskStartScheduler();
    platform_fatal();
}

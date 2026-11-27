#include "platform/time/platform_time.h"

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f4xx.h"

#define TIMEBASE_HZ 1000000U

uint32_t platform_apb1_timer_hz(void)
{
    RCC_ClocksTypeDef clocks;
    RCC_GetClocksFreq(&clocks);
    return clocks.HCLK_Frequency == clocks.PCLK1_Frequency
        ? clocks.PCLK1_Frequency : 2U * clocks.PCLK1_Frequency;
}

void platform_time_init(void)
{
    const uint32_t timer_hz = platform_apb1_timer_hz();
    configASSERT(timer_hz >= TIMEBASE_HZ && timer_hz % TIMEBASE_HZ == 0U);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM5, ENABLE);
    RCC_APB1PeriphResetCmd(RCC_APB1Periph_TIM5, ENABLE);
    RCC_APB1PeriphResetCmd(RCC_APB1Periph_TIM5, DISABLE);
    TIM5->PSC = timer_hz / TIMEBASE_HZ - 1U;
    TIM5->ARR = UINT32_MAX;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->CR1 = TIM_CR1_CEN;

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t platform_time_ticks(void)
{
    return TIM5->CNT;
}

uint64_t platform_time_us(void)
{
    static uint32_t previous;
    static uint64_t elapsed;

    /* Monitor samples once per second, well within the 32-bit timer period. */
    taskENTER_CRITICAL();
    const uint32_t now = platform_time_ticks();
    elapsed += now - previous;
    previous = now;
    const uint64_t result = elapsed;
    taskEXIT_CRITICAL();
    return result;
}

#include "application/realtime/realtime.h"

#include "FreeRTOS.h"
#include "task.h"
#include "platform/time/platform_time.h"
#include "stm32f4xx.h"

#include <stdbool.h>

#define RELEASE_HZ 1000U
#define RELEASE_PERIOD_US (1000000U / RELEASE_HZ)
#define REALTIME_STACK_WORDS 256U

static TaskHandle_t worker;
static volatile uint32_t released_at_us;
static volatile uint32_t skipped_interrupts;
static uint32_t next_release_us;
static volatile bool reset_requested;
static realtime_stats_t stats;

void TIM3_IRQHandler(void)
{
    if ((TIM3->SR & TIM_SR_UIF) == 0U) {
        return;
    }
    TIM3->SR = (uint16_t)~TIM_SR_UIF;
    const uint32_t now = platform_time_ticks();
    const int32_t lateness = (int32_t)(now - next_release_us);
    const uint32_t skipped = lateness > 0 ? (uint32_t)lateness / RELEASE_PERIOD_US : 0U;
    released_at_us = next_release_us + skipped * RELEASE_PERIOD_US;
    skipped_interrupts += skipped;
    next_release_us = released_at_us + RELEASE_PERIOD_US;
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(worker, &wake);
    portYIELD_FROM_ISR(wake);
}

static void start_release_timer(void)
{
    const uint32_t timer_hz = platform_apb1_timer_hz();
    const uint32_t prescale = 1000U;
    configASSERT(timer_hz % (RELEASE_HZ * prescale) == 0U);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);
    RCC_APB1PeriphResetCmd(RCC_APB1Periph_TIM3, ENABLE);
    RCC_APB1PeriphResetCmd(RCC_APB1Periph_TIM3, DISABLE);
    TIM3->PSC = prescale - 1U;
    TIM3->ARR = timer_hz / (prescale * RELEASE_HZ) - 1U;
    TIM3->CR1 = TIM_CR1_URS;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR = 0U;
    NVIC_ClearPendingIRQ(TIM3_IRQn);
    NVIC_SetPriority(TIM3_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY);
    NVIC_EnableIRQ(TIM3_IRQn);
    TIM3->DIER = TIM_DIER_UIE;
    next_release_us = platform_time_ticks() + RELEASE_PERIOD_US;
    TIM3->CR1 = TIM_CR1_URS | TIM_CR1_CEN;
}

static void run_realtime(void *argument)
{
    (void)argument;
    const uint32_t expected = SystemCoreClock / RELEASE_HZ;
    uint32_t previous = 0U;
    uint32_t last_skipped = 0U;
    bool have_previous = false;
    start_release_timer();

    for (;;) {
        uint32_t releases = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        taskENTER_CRITICAL();
        releases += ulTaskNotifyTake(pdTRUE, 0U);
        const uint32_t released = released_at_us;
        const uint32_t skipped = skipped_interrupts;
        taskEXIT_CRITICAL();
        const uint32_t start = DWT->CYCCNT;

        if (reset_requested) {
            stats = (realtime_stats_t){0};
            reset_requested = false;
            have_previous = false;
        }
        if (have_previous) {
            const uint32_t period = start - previous;
            const uint32_t jitter = period > expected ? period - expected : expected - period;
            stats.period_sum_cycles += period;
            if (stats.samples == 0U || period < stats.period_min_cycles) {
                stats.period_min_cycles = period;
            }
            if (period > stats.period_max_cycles) {
                stats.period_max_cycles = period;
            }
            if (jitter > stats.jitter_max_cycles) {
                stats.jitter_max_cycles = jitter;
            }
            ++stats.samples;
        }
        previous = start;
        have_previous = true;
        const uint32_t missed = releases - 1U + (skipped - last_skipped);
        last_skipped = skipped;
        stats.missed_releases += missed;

        const uint32_t end = DWT->CYCCNT;
        const uint32_t execution = end - start;
        if (execution > stats.wcet_cycles) {
            stats.wcet_cycles = execution;
        }
        stats.deadline_misses += missed +
            ((int32_t)(platform_time_ticks() - released) >= (int32_t)RELEASE_PERIOD_US);
    }
}

void realtime_create(void)
{
    const BaseType_t result = xTaskCreate(run_realtime, "Realtime", REALTIME_STACK_WORDS,
                                          NULL, 3U, &worker);
    configASSERT(result == pdPASS);
}

realtime_stats_t realtime_snapshot(void)
{
    taskENTER_CRITICAL();
    realtime_stats_t result = stats;
    taskEXIT_CRITICAL();
    result.stack_words_free = uxTaskGetStackHighWaterMark(worker);
    return result;
}

void realtime_request_reset(void)
{
    taskENTER_CRITICAL();
    reset_requested = true;
    taskEXIT_CRITICAL();
}

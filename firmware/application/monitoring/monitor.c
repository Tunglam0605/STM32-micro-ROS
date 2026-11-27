#include "application/monitoring/monitor.h"

#include "FreeRTOS.h"
#include "task.h"
#include "platform/time/platform_time.h"
#include "platform/transport/board_led.h"

#define MONITOR_STACK_WORDS 384U

static volatile monitor_snapshot_t latest;

static void run_monitor(void *argument)
{
    (void)argument;
    TickType_t wake = xTaskGetTickCount();
    uint32_t last_time = platform_time_ticks();
    uint32_t last_idle = ulTaskGetIdleRunTimeCounter();

    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(1000));
        const uint32_t now = platform_time_ticks();
        const uint32_t idle = ulTaskGetIdleRunTimeCounter();
        const uint32_t elapsed = now - last_time;
        const uint32_t idle_elapsed = idle - last_idle;
        const monitor_snapshot_t snapshot = {
            .uptime_seconds = (uint32_t)(platform_time_us() / 1000000U),
            .free_heap = xPortGetFreeHeapSize(),
            .minimum_free_heap = xPortGetMinimumEverFreeHeapSize(),
            .monitor_stack_words_free = uxTaskGetStackHighWaterMark(NULL),
            .cpu_usage = idle_elapsed < elapsed
                ? 100.0f * (float)(elapsed - idle_elapsed) / (float)elapsed : 0.0f,
            .realtime = realtime_snapshot(),
#if defined(MICRO_ROS_MODE) || defined(SERIAL_BENCH_MODE)
            .serial = serial_stats(),
#endif
#ifdef MICRO_ROS_MODE
            .connection = micro_ros_state(),
            .ros_stack_words_free = micro_ros_stack_words_free(),
#endif
        };
#if defined(BOARD_LED_ENABLED) && !defined(MICRO_ROS_MODE)
        (void)board_led_set((snapshot.uptime_seconds & 1U) != 0U);
#endif
        last_time = now;
        last_idle = idle;
        taskENTER_CRITICAL();
        latest = snapshot;
        taskEXIT_CRITICAL();
    }
}

void monitor_create(void)
{
    const BaseType_t result = xTaskCreate(run_monitor, "Monitor", MONITOR_STACK_WORDS,
                                          NULL, 1U, NULL);
    configASSERT(result == pdPASS);
}

monitor_snapshot_t monitor_snapshot(void)
{
    taskENTER_CRITICAL();
    const monitor_snapshot_t result = latest;
    taskEXIT_CRITICAL();
    return result;
}

#include "platform/transport/serial_transport.h"

#include "FreeRTOS.h"
#include "task.h"
#include "platform/time/platform_time.h"

#define MAX_REQUEST 256U
#define FRAME_TIMEOUT_US 100000U

static bool receive_exact(uint8_t *data, size_t length, uint32_t deadline)
{
    while (length != 0U) {
        const int32_t remaining = (int32_t)(deadline - platform_time_ticks());
        if (remaining <= 0) {
            return false;
        }
        uint8_t error;
        const size_t count = serial_read(data, length, (remaining + 999) / 1000, &error);
        if (error != 0U || count == 0U) {
            return false;
        }
        data += count;
        length -= count;
    }
    return true;
}

static void run_serial_bench(void *argument)
{
    (void)argument;
    uint8_t data[MAX_REQUEST];

    for (;;) {
        if (!serial_open()) {
            vTaskDelay(pdMS_TO_TICKS(250));
            continue;
        }
        uint8_t header[2];
        uint8_t error;
        if (serial_read(header, 1U, 100, &error) == 0U && error == 0U) {
            continue;
        }
        const uint32_t deadline = platform_time_ticks() + FRAME_TIMEOUT_US;
        if (error == 0U && receive_exact(&header[1], 1U, deadline)) {
            const size_t length = header[0] | ((size_t)header[1] << 8U);
            if (length != 0U && length <= sizeof(data) && receive_exact(data, length, deadline)
                && serial_write(data, length, &error) == length) {
                continue;
            }
        }
        (void)serial_close();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void serial_bench_create(void)
{
    const BaseType_t result = xTaskCreate(run_serial_bench, "SerialBench", 384,
                                          NULL, 2U, NULL);
    configASSERT(result == pdPASS);
}

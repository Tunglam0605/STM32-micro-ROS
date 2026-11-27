#include "platform/transport/serial_transport.h"

#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "platform/time/platform_time.h"

#define TX_CHUNK_BYTES 256U
#define UART_BITS_PER_BYTE 10U
#define TX_WAIT_MARGIN_US 3000U
#define EVENT_RX (1U << 0)
#define EVENT_TX_OK (1U << 1)
#define EVENT_TX_ERROR (1U << 2)
#define EVENT_TX (EVENT_TX_OK | EVENT_TX_ERROR)

static uint8_t tx_buffer[TX_CHUNK_BYTES] __attribute__((aligned(4)));
static TaskHandle_t owner;
static bool tx_usable;
static volatile uint32_t tx_errors;
static volatile uint32_t tx_timeouts;

static void notify_owner(uint32_t event)
{
    BaseType_t wake = pdFALSE;
    (void)xTaskNotifyFromISR(owner, event, eSetBits, &wake);
    portYIELD_FROM_ISR(wake);
}

static void on_rx_event(void)
{
    notify_owner(EVENT_RX);
}

static void on_tx_event(bool successful)
{
    notify_owner(successful ? EVENT_TX_OK : EVENT_TX_ERROR);
}

static uint32_t wait_for_event(uint32_t deadline, TickType_t ceiling)
{
    const int32_t remaining = (int32_t)(deadline - platform_time_ticks());
    uint32_t events = 0U;
    TickType_t ticks = remaining > 0
        ? pdMS_TO_TICKS(((uint32_t)remaining + 999U) / 1000U) : 0U;
    if (ticks > ceiling) {
        ticks = ceiling;
    }
    (void)xTaskNotifyWait(0, UINT32_MAX, &events, ticks);
    return events;
}

bool serial_open(void)
{
    if (owner != NULL) {
        return owner == xTaskGetCurrentTaskHandle();
    }
    owner = xTaskGetCurrentTaskHandle();
    (void)xTaskNotifyWait(0, UINT32_MAX, NULL, 0);
    tx_usable = board_serial_open(RESEARCH_BAUD, on_rx_event, on_tx_event);
    if (tx_usable) {
        return true;
    }
    owner = NULL;
    return false;
}

bool serial_close(void)
{
    if (owner == NULL) {
        return true;
    }
    const bool closed = board_serial_close();
    owner = NULL;
    return closed;
}

size_t serial_write(const uint8_t *data, size_t length, uint8_t *error)
{
    *error = 0;
    if (owner == NULL || !tx_usable || length == 0U) {
        *error = owner == NULL || !tx_usable;
        return 0U;
    }

    if (length > sizeof(tx_buffer)) {
        length = sizeof(tx_buffer);
    }
    memcpy(tx_buffer, data, length);
    (void)xTaskNotifyWait(0, UINT32_MAX, NULL, 0);
    const uint32_t wire_us = (uint32_t)(((uint64_t)length * UART_BITS_PER_BYTE * 1000000U
                                      + RESEARCH_BAUD - 1U) / RESEARCH_BAUD);
    const uint32_t deadline = platform_time_ticks() + wire_us + TX_WAIT_MARGIN_US;
    if (!board_serial_tx_start(tx_buffer, length)) {
        *error = 1;
        ++tx_errors;
        return 0U;
    }
    uint32_t events;
    do {
        events = wait_for_event(deadline, portMAX_DELAY);
        if ((events & EVENT_TX_OK) != 0U) {
            return length;
        }
    } while ((events & EVENT_TX_ERROR) == 0U &&
             (int32_t)(deadline - platform_time_ticks()) > 0);

    taskENTER_CRITICAL();
    uint32_t late_events = 0U;
    (void)xTaskNotifyWait(0, UINT32_MAX, &late_events, 0U);
    events |= late_events;
    if ((events & EVENT_TX_OK) != 0U) {
        taskEXIT_CRITICAL();
        return length;
    }
    tx_usable = board_serial_tx_abort();
    taskEXIT_CRITICAL();
    if ((events & EVENT_TX_ERROR) != 0U) {
        ++tx_errors;
    } else {
        ++tx_timeouts;
    }
    *error = 1;
    return 0U;
}

size_t serial_read(uint8_t *data, size_t length, int timeout_ms, uint8_t *error)
{
    *error = 0U;
    if (owner == NULL) {
        *error = 1U;
        return 0U;
    }
    if (length == 0U) {
        return 0U;
    }
    const uint32_t duration = timeout_ms <= 0 ? 0U
        : ((uint32_t)timeout_ms > INT32_MAX / 1000U
            ? (uint32_t)INT32_MAX : (uint32_t)timeout_ms * 1000U);
    const uint32_t deadline = platform_time_ticks() + duration;

    for (;;) {
        bool failed;
        const size_t count = board_serial_rx_read(data, length, &failed);
        if (failed) {
            *error = 1U;
            return 0U;
        }
        if (count != 0U || (int32_t)(deadline - platform_time_ticks()) <= 0) {
            return count;
        }
        /* The next DMA byte clears a parked IDLE flag before the IRQ can rearm. */
        (void)wait_for_event(deadline, 1U);
    }
}

serial_stats_t serial_stats(void)
{
    taskENTER_CRITICAL();
    const serial_stats_t result = {
        .board = board_serial_stats(),
        .tx_errors = tx_errors,
        .tx_timeouts = tx_timeouts,
    };
    taskEXIT_CRITICAL();
    return result;
}

void serial_reset_stats(void)
{
    taskENTER_CRITICAL();
    board_serial_reset_stats();
    tx_errors = 0U;
    tx_timeouts = 0U;
    taskEXIT_CRITICAL();
}

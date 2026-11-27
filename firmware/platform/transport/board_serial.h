#ifndef BOARD_SERIAL_H
#define BOARD_SERIAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t uart_overrun;
    uint32_t uart_framing;
    uint32_t uart_noise;
    uint32_t uart_parity;
    uint32_t dma_rx_errors;
    uint32_t dma_rx_overflow;
} board_serial_stats_t;

typedef void (*board_serial_rx_event_t)(void);
typedef void (*board_serial_tx_event_t)(bool successful);

/* Single task owns all calls. Event callbacks run at an RTOS-safe IRQ priority. */
bool board_serial_open(uint32_t baud, board_serial_rx_event_t rx_event,
                       board_serial_tx_event_t tx_event);
bool board_serial_close(void);
bool board_serial_tx_start(const uint8_t *data, size_t length);
bool board_serial_tx_abort(void);
size_t board_serial_rx_read(uint8_t *data, size_t capacity, bool *error);
board_serial_stats_t board_serial_stats(void);
void board_serial_reset_stats(void);

#endif

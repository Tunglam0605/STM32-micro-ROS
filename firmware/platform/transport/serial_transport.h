#ifndef SERIAL_TRANSPORT_H
#define SERIAL_TRANSPORT_H

#include "platform/transport/board_serial.h"

typedef struct {
    board_serial_stats_t board;
    uint32_t tx_errors;
    uint32_t tx_timeouts;
} serial_stats_t;

bool serial_open(void);
bool serial_close(void);
size_t serial_write(const uint8_t *data, size_t length, uint8_t *error);
size_t serial_read(uint8_t *data, size_t length, int timeout_ms, uint8_t *error);
serial_stats_t serial_stats(void);
void serial_reset_stats(void);

#endif

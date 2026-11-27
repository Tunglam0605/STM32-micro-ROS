#ifndef BOARD_LED_H
#define BOARD_LED_H

#include <stdbool.h>

#ifdef BOARD_LED_ENABLED
void board_led_init(void);
bool board_led_set(bool on);
#else
static inline void board_led_init(void) {}
static inline bool board_led_set(bool on)
{
    (void)on;
    return false;
}
#endif

#endif

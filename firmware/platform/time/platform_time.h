#ifndef PLATFORM_TIME_H
#define PLATFORM_TIME_H

#include <stdint.h>

void platform_time_init(void);
uint32_t platform_time_ticks(void);
uint64_t platform_time_us(void);
uint32_t platform_apb1_timer_hz(void);

#endif

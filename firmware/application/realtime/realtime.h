#ifndef REALTIME_H
#define REALTIME_H

#include <stdint.h>

typedef struct {
    uint64_t period_sum_cycles;
    uint32_t samples;
    uint32_t period_min_cycles;
    uint32_t period_max_cycles;
    uint32_t jitter_max_cycles;
    uint32_t wcet_cycles;
    uint32_t missed_releases;
    uint32_t deadline_misses;
    uint32_t stack_words_free;
} realtime_stats_t;

void realtime_create(void);
realtime_stats_t realtime_snapshot(void);
void realtime_request_reset(void);

#endif

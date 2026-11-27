#ifndef MONITOR_H
#define MONITOR_H

#include "application/realtime/realtime.h"

#if defined(MICRO_ROS_MODE) || defined(SERIAL_BENCH_MODE)
#include "platform/transport/serial_transport.h"
#endif
#ifdef MICRO_ROS_MODE
#include "application/micro_ros_node/micro_ros_node.h"
#endif

typedef struct {
    uint32_t uptime_seconds;
    uint32_t free_heap;
    uint32_t minimum_free_heap;
    uint32_t monitor_stack_words_free;
    float cpu_usage;
    realtime_stats_t realtime;
#if defined(MICRO_ROS_MODE) || defined(SERIAL_BENCH_MODE)
    serial_stats_t serial;
#endif
#ifdef MICRO_ROS_MODE
    micro_ros_state_t connection;
    uint32_t ros_stack_words_free;
#endif
} monitor_snapshot_t;

void monitor_create(void);
monitor_snapshot_t monitor_snapshot(void);

#endif

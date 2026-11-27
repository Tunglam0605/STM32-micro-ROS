/**
  ******************************************************************************
  * @file    micro_ros_time.c
  * @author  Tunglam0605
  * @brief   Provide clock functions for the micro-ROS middleware.
  ******************************************************************************
  */

#include "platform/time/platform_time.h"

#include <errno.h>
#include <sys/time.h>
#include <time.h>
#include "newlib_clock.h"

int clock_gettime(clockid_t clock_id, struct timespec *time)
{
    if (clock_id != CLOCK_MONOTONIC && clock_id != CLOCK_REALTIME) {
        errno = EINVAL;
        return -1;
    }
    /* ROS transport time is elapsed board time. UTC is unavailable here. */
    const uint64_t now = platform_time_us();
    time->tv_sec = (time_t)(now / 1000000U);
    time->tv_nsec = (long)((now % 1000000U) * 1000U);
    return 0;
}

int _gettimeofday(struct timeval *time, void *zone)
{
    (void)zone;
    const uint64_t now = platform_time_us();
    time->tv_sec = (time_t)(now / 1000000U);
    time->tv_usec = (suseconds_t)(now % 1000000U);
    return 0;
}

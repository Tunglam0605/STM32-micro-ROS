/**
  ******************************************************************************
  * @file    newlib_clock.h
  * @author  Tunglam0605
  * @brief   Declare the clock interfaces used with Newlib.
  ******************************************************************************
  */

#ifndef MICRO_ROS_NEWLIB_CLOCK_H
#define MICRO_ROS_NEWLIB_CLOCK_H

#include <time.h>

#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 4
#endif

#ifdef __cplusplus
extern "C" {
#endif
int clock_gettime(clockid_t clock_id, struct timespec *time);
#ifdef __cplusplus
}
#endif

#endif

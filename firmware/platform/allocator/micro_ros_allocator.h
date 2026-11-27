/**
  ******************************************************************************
  * @file    micro_ros_allocator.h
  * @author  Tunglam0605
  * @brief   Declare the micro-ROS allocator backed by FreeRTOS.
  ******************************************************************************
  */

#ifndef MICRO_ROS_ALLOCATOR_H
#define MICRO_ROS_ALLOCATOR_H

#include <rcutils/allocator.h>

rcutils_allocator_t micro_ros_allocator(void);

#endif

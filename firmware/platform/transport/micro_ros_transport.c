/**
  ******************************************************************************
  * @file    micro_ros_transport.c
  * @author  Tunglam0605
  * @brief   Register the stream transport callbacks with micro-ROS.
  ******************************************************************************
  */

#include "platform/transport/micro_ros_transport.h"

#include "platform/transport/serial_transport.h"

#include <rmw_microros/rmw_microros.h>

static bool transport_open(struct uxrCustomTransport *transport)
{
    (void)transport;
    return serial_open();
}

static bool transport_close(struct uxrCustomTransport *transport)
{
    (void)transport;
    return serial_close();
}

static size_t transport_write(struct uxrCustomTransport *transport, const uint8_t *data,
                              size_t length, uint8_t *error)
{
    (void)transport;
    return serial_write(data, length, error);
}

static size_t transport_read(struct uxrCustomTransport *transport, uint8_t *data,
                             size_t length, int timeout_ms, uint8_t *error)
{
    (void)transport;
    return serial_read(data, length, timeout_ms, error);
}

bool micro_ros_transport_register(void)
{
    return rmw_uros_set_custom_transport(true, NULL, transport_open, transport_close,
                                         transport_write, transport_read) == RMW_RET_OK;
}

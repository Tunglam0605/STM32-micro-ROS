#include "application/micro_ros_node/micro_ros_node.h"

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"
#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <rclc/executor.h>
#include <rclc/rclc.h>
#include <rmw_microros/rmw_microros.h>
#include <std_msgs/msg/bool.h>
#include <std_msgs/msg/float32.h>
#include <std_msgs/msg/u_int32.h>
#include <std_msgs/msg/u_int8_multi_array.h>
#include <std_srvs/srv/empty.h>

#include "application/monitoring/monitor.h"
#include "platform/allocator/micro_ros_allocator.h"
#include "platform/time/platform_time.h"
#include "platform/transport/board_led.h"
#include "platform/transport/micro_ros_transport.h"
#include "platform/transport/serial_transport.h"

#define BENCHMARK_CAPACITY 1024U
#define ROS_STACK_WORDS 2048U
#define PROBE_TIMEOUT_MS 80U
#define PROBE_INTERVAL_MS 500U
#define EXECUTOR_TIMEOUT_NS 2000000ULL

enum publisher_id {
    COUNTER, LED, ECHO, CPU, HEAP, UPTIME, JITTER, UART_ERRORS, BENCHMARK, PUB_COUNT
};
enum subscription_id { LED_CMD, ECHO_IN, BENCHMARK_IN, SUB_COUNT };
enum service_id { RESET_COUNTER, RESET_STATS, SERVICE_COUNT };

typedef struct {
    rclc_support_t support;
    rcl_node_t node;
    rclc_executor_t executor;
    rcl_publisher_t publishers[PUB_COUNT];
    rcl_subscription_t subscriptions[SUB_COUNT];
    rcl_service_t services[SERVICE_COUNT];
    unsigned int publishers_ready;
    unsigned int subscriptions_ready;
    unsigned int services_ready;
    bool support_ready;
    bool node_ready;
    bool executor_ready;
} entities_t;

static entities_t entities;
static TaskHandle_t ros_task;
static volatile micro_ros_state_t state;
static rcl_allocator_t allocator;
static uint32_t counter;
static bool led_state;
static bool publish_failed;
static std_msgs__msg__Bool led_command;
static std_msgs__msg__UInt32 echo_input;
static uint8_t benchmark_payload[BENCHMARK_CAPACITY];
static std_msgs__msg__UInt8MultiArray benchmark_input;
static std_srvs__srv__Empty_Request requests[SERVICE_COUNT];
static std_srvs__srv__Empty_Response responses[SERVICE_COUNT];

static void publish(enum publisher_id id, const void *message)
{
    const rcl_ret_t result = rcl_publish(&entities.publishers[id], message, NULL);
    if (result != RCL_RET_OK) {
        rcl_reset_error();
        /* Benchmark backpressure is counted by the host's missing echoes. */
        if (id != BENCHMARK) {
            publish_failed = true;
        }
    }
}

static void on_led(const void *message)
{
    const bool requested = ((const std_msgs__msg__Bool *)message)->data;
    if (requested != led_state && board_led_set(requested)) {
        led_state = requested;
        const std_msgs__msg__Bool state = {.data = led_state};
        publish(LED, &state);
    }
}

static void on_echo(const void *message)
{
    publish(ECHO, message);
}

static void on_benchmark(const void *message)
{
    const std_msgs__msg__UInt8MultiArray *incoming = message;
    if (incoming->layout.dim.size == 0U && incoming->data.size <= BENCHMARK_CAPACITY) {
        publish(BENCHMARK, incoming);
    }
}

static void reset_counter(const void *request, void *response)
{
    (void)request;
    (void)response;
    counter = 0U;
}

static void reset_statistics(const void *request, void *response)
{
    (void)request;
    (void)response;
    realtime_request_reset();
    serial_reset_stats();
}

static rcl_ret_t initialize_publisher(enum publisher_id id)
{
    const rosidl_message_type_support_t *uint32 = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt32);
    const char *topics[PUB_COUNT] = {
        "/stm32/counter", "/stm32/led_state", "/stm32/echo_out", "/stm32/cpu_usage",
        "/stm32/free_heap", "/stm32/uptime", "/stm32/realtime_jitter",
        "/stm32/uart_errors", "/stm32/benchmark_out",
    };
    const rosidl_message_type_support_t *types[PUB_COUNT] = {
        uint32, ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Bool), uint32,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float32), uint32, uint32,
        uint32, uint32, ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray),
    };
    rcl_publisher_t *publisher = &entities.publishers[id];
    *publisher = rcl_get_zero_initialized_publisher();
#ifdef BENCHMARK_RELIABLE
    if (id == BENCHMARK) {
        return rclc_publisher_init_default(publisher, &entities.node, types[id], topics[id]);
    }
#endif
    return rclc_publisher_init_best_effort(publisher, &entities.node, types[id], topics[id]);
}

static rcl_ret_t initialize_subscription(enum subscription_id id)
{
    const char *topics[SUB_COUNT] = {
        "/stm32/led_cmd", "/stm32/echo_in", "/stm32/benchmark_in",
    };
    const rosidl_message_type_support_t *types[SUB_COUNT] = {
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Bool),
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt32),
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, UInt8MultiArray),
    };
    rcl_subscription_t *subscription = &entities.subscriptions[id];
    *subscription = rcl_get_zero_initialized_subscription();
#ifdef BENCHMARK_RELIABLE
    if (id == BENCHMARK_IN) {
        return rclc_subscription_init_default(subscription, &entities.node, types[id], topics[id]);
    }
#endif
    return rclc_subscription_init_best_effort(subscription, &entities.node, types[id], topics[id]);
}

static bool create_entities(void)
{
    entities = (entities_t){0};
    if (rclc_support_init(&entities.support, 0, NULL, &allocator) != RCL_RET_OK) {
        /* Support may already own a context if clock initialization failed. */
        entities.support_ready = rcl_context_is_valid(&entities.support.context);
        return false;
    }
    entities.support_ready = true;
    entities.node = rcl_get_zero_initialized_node();
    if (rclc_node_init_default(&entities.node, "stm32_controller", "", &entities.support)
        != RCL_RET_OK) {
        return false;
    }
    entities.node_ready = true;

    for (unsigned int id = 0; id < PUB_COUNT; ++id) {
        if (initialize_publisher(id) != RCL_RET_OK) {
            return false;
        }
        ++entities.publishers_ready;
    }
    for (unsigned int id = 0; id < SUB_COUNT; ++id) {
        if (initialize_subscription(id) != RCL_RET_OK) {
            return false;
        }
        ++entities.subscriptions_ready;
    }
    static const char *const service_topics[SERVICE_COUNT] = {
        "/stm32/reset_counter", "/stm32/reset_statistics",
    };
    for (unsigned int id = 0; id < SERVICE_COUNT; ++id) {
        rcl_service_t *service = &entities.services[id];
        *service = rcl_get_zero_initialized_service();
        if (rclc_service_init_default(service, &entities.node,
                ROSIDL_GET_SRV_TYPE_SUPPORT(std_srvs, srv, Empty), service_topics[id]) != RCL_RET_OK) {
            return false;
        }
        ++entities.services_ready;
        if (rmw_uros_set_service_session_timeout(rcl_service_get_rmw_handle(service), 50U)
            != RMW_RET_OK) {
            return false;
        }
    }

    entities.executor = rclc_executor_get_zero_initialized_executor();
    if (rclc_executor_init(&entities.executor, &entities.support.context,
                           SUB_COUNT + SERVICE_COUNT, &allocator) != RCL_RET_OK) {
        return false;
    }
    entities.executor_ready = true;
    benchmark_input = (std_msgs__msg__UInt8MultiArray){0};
    benchmark_input.data.data = benchmark_payload;
    benchmark_input.data.capacity = sizeof(benchmark_payload);
    void *const messages[SUB_COUNT] = {&led_command, &echo_input, &benchmark_input};
    const rclc_subscription_callback_t callbacks[SUB_COUNT] = {on_led, on_echo, on_benchmark};
    for (unsigned int id = 0; id < SUB_COUNT; ++id) {
        if (rclc_executor_add_subscription(&entities.executor, &entities.subscriptions[id],
                                           messages[id], callbacks[id], ON_NEW_DATA) != RCL_RET_OK) {
            return false;
        }
    }
    const rclc_service_callback_t handlers[SERVICE_COUNT] = {reset_counter, reset_statistics};
    for (unsigned int id = 0; id < SERVICE_COUNT; ++id) {
        if (rclc_executor_add_service(&entities.executor, &entities.services[id], &requests[id],
                                      &responses[id], handlers[id]) != RCL_RET_OK) {
            return false;
        }
    }
    return rclc_executor_prepare(&entities.executor) == RCL_RET_OK;
}

static void clear_entities(void)
{
    rcl_reset_error();
    if (entities.support_ready) {
        rmw_context_t *context = rcl_context_get_rmw_context(&entities.support.context);
        if (context != NULL) {
            (void)rmw_uros_set_context_entity_destroy_session_timeout(context, 0);
        }
    }
    if (entities.executor_ready) {
        rcl_ret_t result = rclc_executor_fini(&entities.executor);
        (void)result;
    }
    while (entities.services_ready > 0U) {
        rcl_ret_t result = rcl_service_fini(&entities.services[--entities.services_ready], &entities.node);
        (void)result;
    }
    while (entities.subscriptions_ready > 0U) {
        rcl_ret_t result = rcl_subscription_fini(
            &entities.subscriptions[--entities.subscriptions_ready], &entities.node);
        (void)result;
    }
    while (entities.publishers_ready > 0U) {
        rcl_ret_t result = rcl_publisher_fini(
            &entities.publishers[--entities.publishers_ready], &entities.node);
        (void)result;
    }
    if (entities.node_ready) {
        rcl_ret_t result = rcl_node_fini(&entities.node);
        (void)result;
    }
    if (entities.support_ready) {
        rcl_ret_t result = rclc_support_fini(&entities.support);
        (void)result;
    }
    (void)serial_close();
    rcl_reset_error();
}

static bool due(uint32_t now, uint32_t *next, uint32_t interval_us)
{
    if ((int32_t)(now - *next) < 0) {
        return false;
    }
    /* Skip expired slots rather than bursting after a blocking session call. */
    *next += ((now - *next) / interval_us + 1U) * interval_us;
    return true;
}

static void publish_telemetry(uint32_t now, uint32_t *next_counter,
                              uint32_t *next_jitter, uint32_t *next_monitor)
{
    if (due(now, next_counter, 1000000U / COUNTER_RATE_HZ)) {
        const std_msgs__msg__UInt32 message = {.data = counter++};
        publish(COUNTER, &message);
    }
    if (due(now, next_jitter, 100000U)) {
        const realtime_stats_t realtime = realtime_snapshot();
        const std_msgs__msg__UInt32 message = {
            .data = (uint32_t)((uint64_t)realtime.jitter_max_cycles * 1000000000U /
                               configCPU_CLOCK_HZ),
        };
        publish(JITTER, &message);
    }
    if (due(now, next_monitor, 1000000U)) {
        const monitor_snapshot_t monitor = monitor_snapshot();
        const board_serial_stats_t uart = monitor.serial.board;
        const std_msgs__msg__Float32 cpu = {.data = monitor.cpu_usage};
        const std_msgs__msg__UInt32 free_heap = {.data = monitor.free_heap};
        const std_msgs__msg__UInt32 uptime = {.data = monitor.uptime_seconds};
        const std_msgs__msg__UInt32 errors = {
            .data = uart.uart_overrun + uart.uart_framing + uart.uart_noise + uart.uart_parity,
        };
        publish(CPU, &cpu);
        publish(HEAP, &free_heap);
        publish(UPTIME, &uptime);
        publish(UART_ERRORS, &errors);
    }
}

static void run_micro_ros(void *argument)
{
    (void)argument;
    allocator = micro_ros_allocator();
    configASSERT(rcutils_set_default_allocator(&allocator));
    configASSERT(micro_ros_transport_register());

    state = WAITING_AGENT;
    unsigned int missed_pings = 0U;
    uint32_t next_ping = 0U, next_counter = 0U, next_jitter = 0U, next_monitor = 0U;
    for (;;) {
        switch (state) {
            case WAITING_AGENT:
                if (rmw_uros_ping_agent(PROBE_TIMEOUT_MS, 1) == RMW_RET_OK) {
                    state = CREATING_ENTITIES;
                } else {
                    vTaskDelay(pdMS_TO_TICKS(PROBE_INTERVAL_MS));
                }
                break;
            case CREATING_ENTITIES:
                if (create_entities()) {
                    const uint32_t now = platform_time_ticks();
                    next_counter = next_jitter = next_monitor = now;
                    next_ping = now + PROBE_INTERVAL_MS * 1000U;
                    missed_pings = 0;
                    publish_failed = false;
                    state = CONNECTED;
#ifdef BOARD_LED_ENABLED
                    const std_msgs__msg__Bool initial_led = {.data = led_state};
                    publish(LED, &initial_led);
#endif
                } else {
                    state = DESTROYING_ENTITIES;
                }
                break;
            case CONNECTED: {
                const rcl_ret_t result = rclc_executor_spin_some(&entities.executor, EXECUTOR_TIMEOUT_NS);
                if (result != RCL_RET_OK && result != RCL_RET_TIMEOUT) {
                    state = DESTROYING_ENTITIES;
                    break;
                }
                const uint32_t now = platform_time_ticks();
                publish_telemetry(now, &next_counter, &next_jitter, &next_monitor);
                if (due(now, &next_ping, PROBE_INTERVAL_MS * 1000U)) {
                    const rmw_ret_t ping = rmw_uros_ping_agent(PROBE_TIMEOUT_MS, 1);
                    missed_pings = ping == RMW_RET_OK ? 0U : missed_pings + 1U;
                }
                if (publish_failed || missed_pings >= 2U) {
                    state = DESTROYING_ENTITIES;
                }
                vTaskDelay(1U);
                break;
            }
            case DESTROYING_ENTITIES:
                clear_entities();
                state = WAITING_AGENT;
                vTaskDelay(pdMS_TO_TICKS(PROBE_INTERVAL_MS));
                break;
        }
    }
}

void micro_ros_node_create(void)
{
    const BaseType_t result = xTaskCreate(run_micro_ros, "MicroRos", ROS_STACK_WORDS,
                                          NULL, 2U, &ros_task);
    configASSERT(result == pdPASS);
}

micro_ros_state_t micro_ros_state(void)
{
    return state;
}

uint32_t micro_ros_stack_words_free(void)
{
    return uxTaskGetStackHighWaterMark(ros_task);
}

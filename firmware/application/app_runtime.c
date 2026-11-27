#include "application/app_runtime.h"

#include "application/monitoring/monitor.h"
#include "application/realtime/realtime.h"

#if defined(MICRO_ROS_MODE)
#include "application/micro_ros_node/micro_ros_node.h"
#elif defined(SERIAL_BENCH_MODE)
void serial_bench_create(void);
#endif

void app_runtime_create_tasks(void)
{
    realtime_create();
    monitor_create();

#if defined(MICRO_ROS_MODE)
    micro_ros_node_create();
#elif defined(SERIAL_BENCH_MODE)
    serial_bench_create();
#endif
}

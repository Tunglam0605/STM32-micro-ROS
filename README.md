# STM32 micro-ROS Real-time Robotics Controller

Research firmware for STM32F407 with SPL, FreeRTOS, DMA-backed RS485, and a
ROS 2 Humble host benchmark. The application runs a 1 kHz task independently
of the communications session.

## Project status

The public firmware provides standalone baseline, serial bench and micro-ROS
targets. All three build locally with the required board package. The host
benchmark has a ROS 2 echo-fixture test. Hardware performance, RS485
half-duplex behavior and realtime timing remain open qualification items.

A separate board-specific integration has passed bench UART tests for
bootloader handoff, counter and telemetry, bidirectional echo, service calls
and Agent reconnection. Those results apply to the local integration.
Its board package, gateway firmware and host gateway remain local dependencies.

## Requirements

- STM32F407 bench board with a local SPL/CMSIS/FreeRTOS BSP and a verified
  half-duplex RS485 adapter.
- GNU Arm Embedded 15.3.1, CMake 3.22+, Ninja, Python 3, and Docker.
- ROS 2 Humble on the host or the pinned Jammy containers used by the scripts.
- A local, reviewed board contract for the clock, application flash region,
  and serial adapter. The firmware uses the Cortex-M4F hard-float ABI.

## Build

Supply the SPL/CMSIS/FreeRTOS board package and a local CMake file defining
`APP_FLASH_ORIGIN`, `APP_FLASH_LENGTH`, `BOARD_HSE_HZ`, and
`BOARD_DEFINITION`. The board configuration can set `BOARD_SYSTEM_SOURCE`
when the default CMSIS startup clock source needs a board-specific variant.
Serial modes also require an implementation of
`firmware/platform/transport/board_serial.h`. The current serial ELF checks
expect USART1, DMA2 Stream5 RX and DMA2 Stream7 TX interrupt handlers.

```sh
scripts/setup.sh
board=(-DBOARD_PLATFORM="$PWD/local/b300_platform" -DBOARD_CONFIG="$PWD/local/board.cmake")
serial=(-DBOARD_SERIAL_SOURCE="$PWD/local/board_serial.c")
scripts/build.sh baseline "${board[@]}"
scripts/build.sh serial-bench "${board[@]}" "${serial[@]}"
scripts/build_micro_ros.sh
scripts/build.sh micro-ros "${board[@]}" "${serial[@]}"
```

The example paths refer to local inputs you supply. A board may provide its
verified status LED through `BOARD_LED_SOURCE`. The default firmware leaves LED access disabled.
Artifacts include `controller.elf` and `controller.map` in each build
directory. The build script checks the vector table and ABI.

The Humble recipe uses the upstream `generate_lib` build, with the development
and target workspaces locked to commit SHAs. Colcon configures one node,
nine publishers, three subscriptions, two services, and a 1200-byte custom
transport MTU. The ROS build reserves a 24 KiB FreeRTOS heap for task stacks
and middleware allocations plus a 2 KiB MSP stack outside the heap. The
linker map accounts for the middleware pools and DMA staging separately.
[Upstream micro-ROS build](https://github.com/micro-ROS/micro_ros_setup)

The default `colcon.meta` matches the standalone firmware. The optional
`colcon-mux.meta` is a library build profile for the separately supplied
integration. Use `MICRO_ROS_COLCON_META` and a separate
`MICRO_ROS_BUILD_WORK` to build that archive without replacing the standalone
archive.

## Agent and node graph

Start the Agent using an identified port and the baud rate built into the
firmware. Both containers use the host ROS domain.

```sh
scripts/run_agent.sh /dev/serial/by-id/YOUR_ADAPTER 230400
scripts/benchmark.sh --baud 230400 --frequency 100 --payload 64 \
  --qos best-effort --output baseline-64
```

| Endpoint | Type | Behavior |
| --- | --- | --- |
| `/stm32/counter` | `std_msgs/UInt32` | Publishes at a target of 100 Hz |
| `/stm32/led_cmd`, `/stm32/led_state` | `std_msgs/Bool` | Command and state for a verified board LED |
| `/stm32/echo_in`, `/stm32/echo_out` | `std_msgs/UInt32` | Echo on reception |
| `/stm32/cpu_usage` | `std_msgs/Float32` | Scheduler utilization estimate, percent |
| `/stm32/free_heap`, `/stm32/uptime`, `/stm32/uart_errors` | `std_msgs/UInt32` | 1 Hz reporting |
| `/stm32/realtime_jitter` | `std_msgs/UInt32` | Peak observed period deviation in ns, updated at 10 Hz |
| `/stm32/reset_counter`, `/stm32/reset_statistics` | `std_srvs/Empty` | Reset counter and timing/serial counters |
| `/stm32/benchmark_in`, `/stm32/benchmark_out` | `std_msgs/UInt8MultiArray` | Echo 4–1024 payload bytes |

The node is `/stm32_controller`. Telemetry and simple echo are best effort.
For a reliable benchmark, build with `-DBENCHMARK_RELIABLE=ON` and run the
host with `--qos reliable`.

## Scheduling and transport

The hardware timer releases RealtimeTask at the highest application
priority. MicroRosTask owns transport, entity lifecycle, and the RCLC executor.
MonitorTask samples FreeRTOS and transport counters at 1 Hz. The transport
uses RX circular DMA and hardware error/boundary interrupts. For TX,
the board reports completion after the final USART stop bit and returns
the transceiver to receive. See [architecture](docs/architecture/controller.md).

## Benchmark and troubleshooting

The benchmark writes per-message CSV and a summary with RTT percentiles,
loss, duplicates, and echo payload goodput. See [benchmark methodology and
bench sequence](docs/benchmarks/methodology.md). Hardware results are pending.

If discovery times out, compare firmware and host QoS and verify the serial
device, baud, and ROS domain. If one-way serial tests pass but Agent sessions
fail, inspect the bus and both driver-enable signals during turnaround.
The stock Agent's baud table and actual adapter support both affect the
maximum usable rate. [eProsima Agent documentation](https://github.com/eProsima/Micro-XRCE-DDS-docs/blob/master/docs/agent.rst)

The development sequence is baseline boot and output verification, raw DMA
traffic, ROS entities and recovery, baud qualification, and 24-hour testing.

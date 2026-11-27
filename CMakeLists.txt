cmake_minimum_required(VERSION 3.22)
project(stm32_micro_ros LANGUAGES C ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(BOARD_PLATFORM "${CMAKE_SOURCE_DIR}/local/b300_platform" CACHE PATH "Local SPL board package")
set(BOARD_CONFIG "${CMAKE_SOURCE_DIR}/local/board.cmake" CACHE FILEPATH "Local flash and clock contract")
set(FREERTOS_GCC_PORT "${CMAKE_SOURCE_DIR}/local/freertos-gcc/portable/GCC/ARM_CM4F"
    CACHE PATH "GCC FreeRTOS port matching the local kernel")
include("${BOARD_CONFIG}")

set(CMSIS "${BOARD_PLATFORM}/CMSIS")
set(DEVICE "${CMSIS}/Device/ST/STM32F4xx")
if(NOT DEFINED BOARD_SYSTEM_SOURCE)
    set(BOARD_SYSTEM_SOURCE "${DEVICE}/Source/Templates/system_stm32f4xx.c")
endif()
set(SPL "${BOARD_PLATFORM}/STM32F4xx_StdPeriph_Driver")
set(KERNEL "${BOARD_PLATFORM}/FreeRTOS Source")
math(EXPR VECTOR_OFFSET "${APP_FLASH_ORIGIN} - 0x08000000" OUTPUT_FORMAT HEXADECIMAL)
configure_file(cmake/stm32f407.ld.in controller.ld @ONLY)

add_executable(controller
    "${DEVICE}/Source/Templates/TrueSTUDIO/startup_stm32f40_41xxx.s"
    "${BOARD_SYSTEM_SOURCE}"
    "${KERNEL}/tasks.c" "${KERNEL}/queue.c" "${KERNEL}/list.c"
    "${KERNEL}/portable/heap_4.c" "${FREERTOS_GCC_PORT}/port.c"
    "${SPL}/src/misc.c" "${SPL}/src/stm32f4xx_rcc.c" "${SPL}/src/stm32f4xx_tim.c"
    firmware/main.c firmware/platform/newlib_syscalls.c
    firmware/application/app_runtime.c
    firmware/application/realtime/realtime.c
    firmware/application/monitoring/monitor.c
    firmware/platform/time/platform_time.c
)
target_include_directories(controller PRIVATE firmware firmware/config
    "${KERNEL}/include" "${FREERTOS_GCC_PORT}" "${DEVICE}/Include"
    "${CMSIS}/Include" "${SPL}/inc" "${BOARD_PLATFORM}/User")
target_compile_definitions(controller PRIVATE STM32F40_41xxx USE_STDPERIPH_DRIVER
    HSE_VALUE=${BOARD_HSE_HZ} VECT_TAB_OFFSET=${VECTOR_OFFSET} ${BOARD_DEFINITION})
target_compile_options(controller PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra;-Wformat=2;-fno-common;--specs=nano.specs>)
target_link_options(controller PRIVATE --specs=nano.specs --specs=nosys.specs -nostartfiles
    "-T${CMAKE_CURRENT_BINARY_DIR}/controller.ld"
    "-Wl,--gc-sections,-Map=${CMAKE_CURRENT_BINARY_DIR}/controller.map"
    -Wl,--print-memory-usage)
set_target_properties(controller PROPERTIES SUFFIX ".elf"
    LINK_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/controller.ld")

set(CONTROLLER_MODE baseline CACHE STRING "baseline, serial-bench or micro-ros")
set_property(CACHE CONTROLLER_MODE PROPERTY STRINGS baseline serial-bench micro-ros)
set(RESEARCH_BAUD 230400 CACHE STRING "Board-qualified baud rate")
if(NOT RESEARCH_BAUD MATCHES "^[1-9][0-9]*$" OR RESEARCH_BAUD GREATER 10500000)
    message(FATAL_ERROR "RESEARCH_BAUD must be a positive integer up to 10500000")
endif()
if(NOT CONTROLLER_MODE MATCHES "^(baseline|serial-bench|micro-ros)$")
    message(FATAL_ERROR "Unknown CONTROLLER_MODE=${CONTROLLER_MODE}")
endif()
if(NOT CONTROLLER_MODE STREQUAL "baseline")
    set(BOARD_SERIAL_SOURCE "${CMAKE_SOURCE_DIR}/local/board_serial.c" CACHE FILEPATH
        "Board-specific serial BSP implementation")
    target_sources(controller PRIVATE "${BOARD_SERIAL_SOURCE}"
        firmware/platform/transport/serial_transport.c
        "${SPL}/src/stm32f4xx_gpio.c" "${SPL}/src/stm32f4xx_dma.c"
        "${SPL}/src/stm32f4xx_usart.c")
    target_include_directories(controller PRIVATE
        "${BOARD_PLATFORM}/BSP/Center" "${BOARD_PLATFORM}/BSP/Board")
    target_compile_definitions(controller PRIVATE RESEARCH_BAUD=${RESEARCH_BAUD})
endif()
if(CONTROLLER_MODE STREQUAL "serial-bench")
    target_sources(controller PRIVATE firmware/application/serial_bench/serial_bench.c)
    target_compile_definitions(controller PRIVATE SERIAL_BENCH_MODE)
endif()

set(BOARD_LED_SOURCE "" CACHE FILEPATH "Bench-verified status LED adapter")
if(BOARD_LED_SOURCE)
    target_sources(controller PRIVATE "${BOARD_LED_SOURCE}")
    target_include_directories(controller PRIVATE "${BOARD_PLATFORM}/BSP/Center")
    target_compile_definitions(controller PRIVATE BOARD_LED_ENABLED)
endif()

if(CONTROLLER_MODE STREQUAL "micro-ros")
    set(MICRO_ROS_INSTALL "${CMAKE_SOURCE_DIR}/local/uros-work/firmware/build" CACHE PATH
        "Official static-library build output")
    if(NOT EXISTS "${MICRO_ROS_INSTALL}/libmicroros.a")
        message(FATAL_ERROR "Build the pinned Humble static library or set MICRO_ROS_INSTALL")
    endif()
    target_sources(controller PRIVATE firmware/platform/allocator/micro_ros_allocator.c
        firmware/platform/time/micro_ros_time.c
        firmware/platform/transport/micro_ros_transport.c
        firmware/application/micro_ros_node/micro_ros_node.c)
    target_include_directories(controller SYSTEM PRIVATE "${MICRO_ROS_INSTALL}/include")
    target_include_directories(controller PRIVATE middleware/micro_ros)
    option(BENCHMARK_RELIABLE "Use reliable QoS for the benchmark pair" OFF)
    if(BENCHMARK_RELIABLE)
        target_compile_definitions(controller PRIVATE BENCHMARK_RELIABLE)
    endif()
    set(COUNTER_RATE_HZ 100 CACHE STRING "Requested counter publisher frequency")
    if(NOT COUNTER_RATE_HZ MATCHES "^[1-9][0-9]*$" OR COUNTER_RATE_HZ GREATER 2000)
        message(FATAL_ERROR "COUNTER_RATE_HZ must be an integer between 1 and 2000")
    endif()
    target_compile_definitions(controller PRIVATE MICRO_ROS_MODE CONTROLLER_HEAP_BYTES=24576
        COUNTER_RATE_HZ=${COUNTER_RATE_HZ})
    target_link_libraries(controller PRIVATE "${MICRO_ROS_INSTALL}/libmicroros.a" m)
endif()

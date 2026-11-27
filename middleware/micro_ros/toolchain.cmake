include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/arm-none-eabi.cmake")
set(CMAKE_C_FLAGS_INIT "${CMAKE_C_FLAGS_INIT} --specs=nano.specs -include ${CMAKE_CURRENT_LIST_DIR}/newlib_clock.h")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_CXX_FLAGS_INIT} --specs=nano.specs -include ${CMAKE_CURRENT_LIST_DIR}/newlib_clock.h")
set(__BIG_ENDIAN__ 0)

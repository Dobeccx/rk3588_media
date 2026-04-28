cmake_minimum_required(VERSION 3.10)
project(rk3588_v4l2_capture C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if (NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "This sample must be built on a Linux target with V4L2 headers, such as RK3588.")
endif()

add_executable(v4l2_capture
    main.c
    capture.c
    capture_utils.c
)

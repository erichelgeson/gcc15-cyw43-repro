cmake_minimum_required(VERSION 3.13)

# Support custom boards (bluescsi_ultra) from this project's boards/ dir
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/boards/include)

# Pull in SDK (via PICO_SDK_PATH env var)
include($ENV{PICO_SDK_PATH}/pico_sdk_init.cmake)

project(gcc15_cyw43_repro C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(gcc15_cyw43_repro main.c)

target_link_libraries(gcc15_cyw43_repro
    pico_stdlib
    pico_cyw43_arch_none
)

pico_enable_stdio_usb(gcc15_cyw43_repro 1)
pico_enable_stdio_uart(gcc15_cyw43_repro 1)

pico_add_extra_outputs(gcc15_cyw43_repro)

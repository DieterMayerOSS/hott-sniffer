cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(hott-sniffer C CXX ASM)

pico_sdk_init()

add_executable(hott-sniffer src/main.c)
target_include_directories(hott-sniffer PRIVATE src)
target_link_libraries(hott-sniffer pico_stdlib hardware_uart)

# Decoded output goes to the USB-CDC serial port, not the UART
pico_enable_stdio_usb(hott-sniffer 1)
pico_enable_stdio_uart(hott-sniffer 0)

pico_add_extra_outputs(hott-sniffer)

cmake_minimum_required(VERSION 3.24)

project(ws281x)

set(CMAKE_C_STANDARD 11)

set(LIB_TARGET ws281x)

set(LIB_PUBLIC_HEADERS
    pi/ws2811.h
    pi/rpihw.h
    pi/pwm.h
    pi/clk.h
    pi/dma.h
    pi/gpio.h
    pi/mailbox.h
    pi/pcm.h
)

set(LIB_SOURCES
    pi/mailbox.c
    pi/ws2811.c
    pi/pwm.c
    pi/pcm.c
    pi/dma.c
    pi/rpihw.c
)

include(GNUInstallDirs)

set(DEST_HEADERS_DIR include/ws2811)
set(DEST_LIB_DIR lib)

add_library(${LIB_TARGET} STATIC ${LIB_SOURCES})

target_include_directories(${LIB_TARGET} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/pi)
target_link_libraries(${LIB_TARGET} m)
set_target_properties(${LIB_TARGET} PROPERTIES PUBLIC_HEADER "${LIB_PUBLIC_HEADERS}")

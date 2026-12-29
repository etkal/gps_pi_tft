#
# GPS module - Platform-independent abstraction with platform-specific implementations
#
# The GPS class provides NMEA sentence parsing and satellite tracking
# Platform-specific implementations handle UART communication:
#   - Pi: Linux UART (serial port via /dev/ttyXXX)
#   - Pico: RP2040 hardware UART with DMA
#

if(GPS_PLATFORM STREQUAL "PICO" OR (NOT DEFINED GPS_PLATFORM AND DEFINED PICO_BOARD))
    target_sources(${PROJECT_NAME} PUBLIC
        pico/gps_uart.cpp
        pico/gps.cpp
        gpsdevice.cpp
    )

    if(ENABLE_WIFI)
        target_sources(${PROJECT_NAME} PUBLIC pico/gps_gpsd.cpp)
    endif()
else()
    add_library(gps_tft_gps INTERFACE)
    target_sources(gps_tft_gps INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/gps_parser.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/pi/gps.cpp
    )
    target_include_directories(gps_tft_gps INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(gps_tft_gps INTERFACE gps_tft_common)
endif()

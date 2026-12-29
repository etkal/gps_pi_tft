#
# Font library for GPS TFT Display
#
# Provides font rendering utilities and font definitions
# Platform-independent (used by both Pi and Pico)
#

if(GPS_PLATFORM STREQUAL "PICO" OR (NOT DEFINED GPS_PLATFORM AND DEFINED PICO_BOARD))
    target_sources(${PROJECT_NAME} PRIVATE font_factory.cpp)
else()
    add_library(gps_tft_fonts INTERFACE)
    target_sources(gps_tft_fonts INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/font_factory.cpp)
    target_include_directories(gps_tft_fonts INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(gps_tft_fonts INTERFACE gps_tft_display)
endif()

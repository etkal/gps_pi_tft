if(GPS_PLATFORM STREQUAL "PICO" OR (NOT DEFINED GPS_PLATFORM AND DEFINED PICO_BOARD))
    target_sources(${PROJECT_NAME} PRIVATE display.cpp framebuf.cpp)
else()
    add_library(gps_tft_display STATIC display.cpp framebuf.cpp)

    target_include_directories(gps_tft_display PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${CMAKE_CURRENT_SOURCE_DIR}/../font
    )

    set_target_properties(gps_tft_display PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
endif()

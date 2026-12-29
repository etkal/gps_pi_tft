if(GPS_PLATFORM STREQUAL "PICO" OR (NOT DEFINED GPS_PLATFORM AND DEFINED PICO_BOARD))
    target_sources(${PROJECT_NAME} PRIVATE
        pico/log.cpp
        pico/timers.cpp
        simple_timer.cpp
        timemgr.cpp
    )
else()
    add_library(gps_tft_common STATIC
        pi/log.cpp
        timemgr.cpp
        pi/timers.cpp
        simple_timer.cpp
        thread_pool.cpp
    )

    target_include_directories(gps_tft_common PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(gps_tft_common PUBLIC Threads::Threads)

    set_target_properties(gps_tft_common PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
endif()

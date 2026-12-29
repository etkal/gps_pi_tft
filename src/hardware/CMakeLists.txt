if(GPS_PLATFORM STREQUAL "PICO" OR (NOT DEFINED GPS_PLATFORM AND DEFINED PICO_BOARD))
    target_compile_definitions(${PROJECT_NAME} PRIVATE GPS_PLATFORM_PICO)
    target_sources(${PROJECT_NAME} PRIVATE
        pico/button.cpp
        led.cpp
        pico/led.cpp
        pico/powermgr.cpp
        ili_tft.cpp
        pico/ili_tft.cpp
        pico/ssd1306.cpp
        touch.cpp
    )
else()
    add_subdirectory(ws281x)

    add_library(gps_tft_hardware STATIC
        pi/button.cpp
        led.cpp
        pi/led.cpp
        ili_tft.cpp
        pi/ili_tft.cpp
        pi/io.cpp
        touch.cpp
    )

    target_include_directories(gps_tft_hardware PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${CMAKE_CURRENT_SOURCE_DIR}/../common
    )

    target_link_libraries(gps_tft_hardware PUBLIC
        gps_tft_display
        gps_tft_common
        ws281x
        pthread
    )
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_libraries(gps_tft_hardware PUBLIC PkgConfig::GPIOD)
    else()
        target_link_libraries(gps_tft_hardware PUBLIC gpiod)
    endif()
    target_compile_definitions(gps_tft_hardware PRIVATE GPS_TFT_GPIO_CHIP="${GPS_TFT_GPIO_CHIP}")

    set_target_properties(gps_tft_hardware PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
endif()

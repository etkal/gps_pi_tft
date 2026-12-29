add_subdirectory(display)
add_subdirectory(hardware)
add_subdirectory(common)
add_subdirectory(gps)
add_subdirectory(font)

target_sources(gps_tft PUBLIC
    gps_tft.cpp
    gps/gpsdevice.cpp
    main.cpp
)

target_link_libraries(gps_tft PRIVATE
    gps_tft_display
    gps_tft_hardware
    gps_tft_common
    gps_tft_gps
    gps_tft_fonts
    pthread
)

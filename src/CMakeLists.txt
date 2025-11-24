add_subdirectory(ws281x)

target_sources(gps_tft PUBLIC
    gps_tft.cpp
    gps.cpp
    led.cpp
    framebuf.cpp
    ili_tft.cpp
    main.cpp
)

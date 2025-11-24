cmake_minimum_required(VERSION 3.24)

# Enable WS2812 LED (requires sudo)
add_compile_definitions(WS281X_GPIO=18)

# Set the display type
add_compile_definitions(DISPLAY_ILI934X)
#add_compile_definitions(DISPLAY_ILI948X)

# For reduced memory you may need to limit the framebuffer size
# and draw the display in quadrants (supports 1, 2 or 4). This was
# required on the RP2040 but probably not needed on Pi.
add_compile_definitions(DISPLAY_QUADRANTS=4)

# Set additional GPIO pins used for display
add_compile_definitions(TFT_LED_GPIO=22) # LED enable (optional)
add_compile_definitions(TFT_DC_GPIO=24)  # Data/Command
add_compile_definitions(TFT_RST_GPIO=25) # Reset

project(gps_tft CXX)

find_package(Boost REQUIRED)

set(CMAKE_CXX_STANDARD 20)

add_executable(gps_tft)
target_link_libraries(
    gps_tft
    PRIVATE
        ws281x
        pigpiod_if2
    PUBLIC
        Boost::headers
)

include(cmake/utilities.cmake)

add_subdirectory(src)

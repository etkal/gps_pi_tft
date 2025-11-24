# GPS_PI_OLED_cpp
GPS implementation in C++ using Raspberry Pi with TFT LED display

![Raspberry Pi 4B showing GPS module and ILI9341 display](images/Pi_GPS_TFT.jpg)

- Background

  This project is a port of my Raspberry Pi Pico RP2040 application.
  
- Hardware

  Raspberry Pi with serial and I2C ports, along with a simple 3.3 volt GPS module (in this implementation it's an AdaFruit GPS Breakout board), and a TFT LED display. The serial port can be the UART or USB serial device.

  This version also supports a WS2812B LED connected via GPIO 18 (uses DMA). Note that the LED requires running as root due to the hardware access limitations. Define WS281X_GPIO in the top level CMakeLists.txt file to enable its use.

  The display uses SPI so ensure you enable it using raspi-config. For SPI access the application uses `pigpiod`, which should be installed by default on modern Raspberry Pi OS. To have it automatically started, enable the service:
  ```
  sudo systemctl enable pigpiod
  ```
  The primary SPI device is used with the default GPIO pins:
    MISO = GPIO 9 (unused)
    MOSI = GPIO 10
    SCLK = GPIO 11
    CE0  = GPIO 8
  In addition, additional pins are used for DC (data/command), Reset, and LED enable (not needed if pin is wired to VCC); set these in the top level CMakeLists.txt
  
- Software Requirements

  Raspberry Pi, conan install using conancenter repo (for boost).
  If using cmake without conan install a boost version 1.80 or later (bookworm does not come with but seems to support 1.81):
  ```
  sudo apt install libboost1.81-dev
  ```

  For conan run the ./configure.sh script, then open with VS Code, or build from command line:
  ```
  cmake --build --preset conan-release
  ```
  If using cmake directly, for command line example:
  ```
  rm -rf ./build
  mkdir ./build
  cd ./build
  cmake .. -DCMAKE_BUILD_TYPE=Release
  cmake --build .
  ```

  For remote development and debug use VS Code and install the `Remote - SSH` extension.

  Since gps_tft requires sudo for LED operation, copy the binary to a standard location like `/user/local/bin` and run:
  ```
  sudo chown root:root /usr/local/bin/gps_tft
  sudo chmod u+s /usr/local/bin/gps_tft
  ```

- Operation

  In main.cpp the required abstraction objects are created, and the program reads NMEA 0183 sentences from the GPS serial port. Boost::asio is used for threading, e.g. for the LED blink a timer is used to turn the LED back off instead of using an inline sleep that might affect the serial port GPS data reads.

  The data is correlated and displayed in textual and graphical form on the display.  For the TFT LED display it displays the latitude, longitude, altitude, GMT time and an indication of the number of satellites and fix type.  A graphical representation of the satellite positions is displayed, as well as a bar graph of the satellite signal strengths.

- Enjoy!!

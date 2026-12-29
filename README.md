# GPS_PI_OLED_cpp
GPS implementation in C++ using Raspberry Pi with TFT LED display

> Modernization is in progress. The application builds on 64-bit Raspberry Pi
> OS. HAT orientation and Key1 operation are confirmed, and the USB GPS
> receives NMEA data; fix-dependent display information, other hardware and
> cross-compilation still need verification.

![Raspberry Pi 4B showing GPS module and ILI9341 display](images/Pi_GPS_TFT.jpg)

- Background

  This project is a port of my Raspberry Pi Pico RP2040 application.
  
- Hardware

  Raspberry Pi with serial and I2C ports, along with a simple 3.3 volt GPS module (in this implementation it's an AdaFruit GPS Breakout board), and a TFT LED display. The serial port can be the UART or USB serial device.

  This version also supports a WS2812B LED connected via GPIO 18 (uses DMA). Note that the LED requires running as root due to the hardware access limitations. Define WS281X_GPIO in the top level CMakeLists.txt file to enable its use.

  Enable SPI using `raspi-config`. The Pi uses libgpiod v2 for GPIO and
  Linux spidev for SPI; `pigpiod` is not required. The user running the
  application needs access to `/dev/gpiochip0` and `/dev/spidev0.0` (and
  the GPS device). GPIO lines are held exclusively while in use, so stop
  other processes using the same pins. For a different GPIO chip, configure
  `-DGPS_TFT_GPIO_CHIP=/dev/gpiochipN`, selecting the chip whose line
  offsets correspond to the configured BCM GPIO numbers.
  The primary SPI device is used with the default GPIO pins:
    MISO = GPIO 9 (used by touch if present)
    MOSI = GPIO 10
    SCLK = GPIO 11
    CE0  = GPIO 8
  In addition, additional pins are used for DC (data/command), Reset, and LED enable (not needed if pin is wired to VCC); set these in the top level CMakeLists.txt

  Supported TFT controllers are ILI9341, ILI9488, ST7796, and the Waveshare
  1.44-inch ST7735S 128x128 LCD HAT (Pi only). Select the
  controller at configure time with `-DGPS_TFT_DISPLAY=ILI934X`, `ILI948X`,
  `ST7796` or `ST7735S_HAT` (the default is `ILI934X`). The HAT orientation
  has been confirmed on the Pi; further hardware validation is still needed.

  The HAT uses SPI0 CE0 (GPIO 8), MOSI (GPIO 10), SCLK (GPIO 11), DC
  (GPIO 25), reset (GPIO 27), and backlight (GPIO 24), with SPI mode 0 at
  9 MHz. These pins are selected automatically for `ST7735S_HAT`; do not
  connect other devices that conflict with them. The HAT uses RGB565 and its
  controller RAM offsets are adjusted for rotation by the driver. The top half shows the
  OLED-style satellite map and GPS fix. The bottom half starts with satellite signal bars;
  tap Key1 (GPIO 21) to cycle signal bars, speed, clock, and position. A longer press
  cycles speed units, switches analog/text time, or switches altitude units;
  a long press returns to the signal bars. The analog and text clocks use the
  Pi's configured time zone (including daylight saving time) and GPS date and
  time; the UTC time remains visible separately. Set the Pi's time zone with
  `sudo timedatectl set-timezone <zone>`. The other keys and joystick are not
  yet integrated. `TimeMgr` uses the Pi's system clock and time zone by
  default; the application does not set the system clock from GPS or perform
  its own NTP synchronization.

  `AlarmTimer` and `DelayedRepeatingTimer` have the same application-facing
  API on Pi and Pico. Pi timers use a worker thread per timer; callbacks run
  on that worker and must synchronize shared state. `Stop()` waits for an
  in-flight callback unless called from the callback itself. Pico timers
  continue to use alarm-pool callbacks. `SimpleTimer` remains manually polled
  and, along with `Stopwatch`, is available on both platforms.
  See the [Waveshare HAT documentation](https://www.waveshare.com/wiki/1.44inch_LCD_HAT).
  
- Software Requirements

  The source subdirectories are synchronized with the Pico project. CMake selects
  platform-specific files using `GPS_PLATFORM` or, for Pico, `PICO_BOARD`.
  Display controller initialization is common, while SPI, GPIO, DMA and LED
  implementations are selected for each platform. Button and XPT2046 touch
  drivers also support Pi; power and OLED drivers remain Pico-only. The Pi
  NMEA parser and data model are separated from its serial transport, but Pico
  still uses its own GPS parser and screen. The Pi screen inherits `GPSDevice`
  and shares its satellite, clock, signal-bar and text drawing methods.

  Pi logging uses the Pico `LogInfo`/`LogInfoD` interface, with thread IDs and
  local timestamps. Debug messages are disabled in release builds.

  To run the platform-independent display tests on macOS or Linux:
  ```
  cmake -S . -B /tmp/gps-tft-display-tests -DGPS_TFT_BUILD_TESTS=ON
  cmake --build /tmp/gps-tft-display-tests --target log_test timemgr_test timers_test gps_parser_test led_test button_pi_test touch_pi_test framebuf_test ili_transfer_test_RGB565 ili_transfer_test_RGB666 ili_transfer_test_RGB565_BYTE ili_transfer_test_RGB666_BYTE ili_transfer_test_RGB565_NIBBLE ili_transfer_test_RGB666_NIBBLE ili_transfer_test_RGB_order ili_pico_controller_test_standard ili_pico_controller_test_restouch
  ctest --test-dir /tmp/gps-tft-display-tests --output-on-failure
  ```
  On Linux, also build `gps_serial_test` and `gps_screen_test` before running
  CTest. The SPI and LED tests use mock drivers; the GPS tests use a
  pseudo-terminal.
  To run the HAT-specific mock test, configure a separate build with
  `-DGPS_TFT_DISPLAY=ST7735S_HAT`, build `st7735s_hat_test`, and run
  `ctest --test-dir <build-directory> -R '^st7735s_hat_test$'`.

  The current CMake configuration links the bundled WS281x library, the
  system libgpiod v2 C library and threads. It does not require pigpiod,
  Boost or Conan packages. On Raspberry Pi OS Trixie, install the build
  dependency with `sudo apt install libgpiod-dev pkg-config`; a deployed
  executable needs the `libgpiod3` runtime package. On a Raspberry Pi:
  ```
  cmake -S . -B build/pi-native -DCMAKE_BUILD_TYPE=Release
  cmake --build build/pi-native
  ```

  For remote development and debug use VS Code and install the `Remote - SSH` extension.

  Since gps_tft requires sudo for WS2812 LED operation, copy the binary to a standard location like `/usr/local/bin` and run:
  ```
  sudo chown root:root /usr/local/bin/gps_tft
  sudo chmod u+s /usr/local/bin/gps_tft
  ```

- Operation

  The application is intended to read NMEA 0183 sentences from the GPS serial port and update the display and LED without Boost.

  The HAT's Key1 controls the lower display, and tapping Key3 cycles its four
  rotations. Other buttons and touch are not yet connected. A `Button` uses an active-low GPIO
  with a pull-up; construct it with `std::make_shared<Button>(gpio)`, set the
  event callback, and call `Initialize()`. A sleeping worker samples the pin
  every 5 ms and invokes callbacks on that worker thread; synchronize any
  application state accessed by the callback. The callback receives the GPIO
  pin as well as the event type, so one callback can distinguish buttons.

  At startup the display shows a 16-color RGB565 palette and a product
  message, each for one second in release builds or two seconds in debug
  builds. The Pi splash advances automatically; touch is not yet integrated.

  For XPT2046 touch, wire MISO/MOSI/SCLK and a separate hardware chip select.
  For example, `Touch(1, irqGpio, rotation)` selects main SPI CE1 (GPIO 7);
  the display uses CE0 (GPIO 8). The IRQ pin is active-low with a pull-up.
  The optional fourth argument is the SPI speed (default 2 MHz), and the fifth
  selects auxiliary SPI instead of main SPI. Initialize touch after the
  display, call `SetCalibration` for the actual panel and orientation, and
  call `DoWork()` regularly on the display thread; consume events with
  `GetEvent()` or a callback. The Pi default is an uncalibrated linear mapping,
  not the Pico-ResTouch calibration. Pico-ResTouch boards accept Pico modules
  and their hardware-specific definitions are not Pi configurations.
  HAT Key1 operation has been confirmed on the Pi; detailed button timing and
  touch wiring and calibration still need physical testing.

  The data is correlated and displayed in textual and graphical form on the display.  For the TFT LED display it displays the latitude, longitude, altitude, GMT time and an indication of the number of satellites and fix type.  A graphical representation of the satellite positions is displayed, as well as a bar graph of the satellite signal strengths.

- Enjoy!!

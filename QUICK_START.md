# Quick Start

The application builds on an AArch64 Pi; macOS-to-Pi cross-compilation is not yet
verified. Ensure the Pi has CMake, a C/C++ toolchain and the libgpiod v2 development
library, then run from the repository root on the Pi. The build directory
(`build/pi-native` here) is only a name; CMake creates it on first configure, so
it will not exist until you build, and not on the Mac. The ST7735S HAT build on
the Pi currently uses `build/hat`.

```sh
cmake -S . -B build/pi-native -DCMAKE_BUILD_TYPE=Debug -DGPS_TFT_BUILD_TESTS=ON
cmake --build build/pi-native -j 4
ctest --test-dir build/pi-native --output-on-failure
```

For the HAT, add `-DGPS_TFT_DISPLAY=ST7735S_HAT` and use `-B build/hat`
(and `build/hat` in the later commands).

The executable is `build/pi-native/gps_tft`. Select a supported controller at
configure time with `-DGPS_TFT_DISPLAY=ILI934X`, `ILI948X`, `ST7796` or
`ST7735S_HAT`. Ensure the GPS and selected display are connected and configured.
The connected HAT's orientation and Key1 work; GPS fix-dependent display
information is awaiting validation. See
[README.md](./README.md) for hardware requirements.

No cross-toolchain is configured; see
[CROSS_COMPILE_GUIDE.md](./CROSS_COMPILE_GUIDE.md). For current work and test
status see [NEXT_STEPS.md](./NEXT_STEPS.md) and
[BUILD_AND_DEPLOY_STATUS.md](./BUILD_AND_DEPLOY_STATUS.md).

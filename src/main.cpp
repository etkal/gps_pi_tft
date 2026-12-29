
/*
 * GPS TFT Display Application for Raspberry Pi
 *
 * Copyright (c) 2025-2026 Erik Tkal
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include <iostream>
#include <stdio.h>
#include <vector>
#include <thread>
#include <csignal>
#include <memory>
#include <string>

#include "hardware/led.h"
#include "hardware/ili_tft.h"
#include "gps/gps.h"
#include "gps_tft.h"
#include "common/thread_pool.h"
#include "common/log.h"
#include "display/display.h"

#define GPS_DEVICE "/dev/ttyACM0" // USB serial GPS
// #define GPS_DEVICE "/dev/ttyS0"

static volatile sig_atomic_t sg_stopRequested = 0;

void signalHandler(int signum)
{
    (void)signum;
    sg_stopRequested = 1;
}

int main()
{
    LogInfo("GPS TFT Application starting...");

    // Set up signal handlers for clean shutdown
    struct sigaction sa;
    sa.sa_handler = signalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    // Create thread pool for background tasks (replaces boost::asio)
    auto spThreadPool = std::make_shared<ThreadPool>(2);

    // Create the GPS object
    GPS::Shared spGPS = std::make_shared<GPS>(GPS_DEVICE);
    if (0 != spGPS->Initialize())
    {
        fprintf(stderr, "Failed to initialize GPS\n");
        return 1;
    }

    // Create the LED object if configured
    LED::Shared spLED;
#if defined(WS281X_GPIO)
    try
    {
        spLED = CreateNeoLED(1, WS281X_GPIO);
        spLED->Initialize();
        spLED->SetPixel(0, led_green);
        spLED->Show();
        LogInfo("LED (WS2812) initialized successfully");
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "Failed to initialize LED: %s\n", e.what());
        spLED.reset();
    }
#endif

    // Create the selected display, rotated 270 degrees for landscape
    Display::Shared spDisplay;
#if defined(DISPLAY_ST7735S_HAT)
    spDisplay = std::make_shared<ST7735S_HAT>(MIRRORED90DEG);
#elif defined(DISPLAY_ST7796)
    spDisplay = std::make_shared<ST7796>(R270DEG);
#elif defined(DISPLAY_ILI948X)
    spDisplay = std::make_shared<ILI948X>(R270DEG);
#elif defined(DISPLAY_ILI934X)
    spDisplay = std::make_shared<ILI934X>(R270DEG);
#else
#error "Unsupported display specified"
#endif

    if (!spDisplay)
    {
        fprintf(stderr, "Failed to create display\n");
        return 1;
    }

    try
    {
        spDisplay->Initialize();
        LogInfo("Display initialized: " + std::to_string(spDisplay->Width()) + " x " + std::to_string(spDisplay->Height()));
        spDisplay->Clear();
        spDisplay->Show();
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "Failed to initialize display: %s\n", e.what());
        return 1;
    }

    // Create the GPS_TFT display object
    auto spDevice = std::make_shared<GPS_TFT>(spDisplay, spGPS, spLED);

    if (!spDevice->Initialize())
    {
        fprintf(stderr, "Failed to initialize GPS_TFT\n");
        return 1;
    }

#if defined(DISPLAY_ST7735S_HAT)
    auto key1 = std::make_shared<Button>(BUTTON_KEY1);
    key1->SetEventCallback(spDevice.get(), [](void* context, uint pin, ButtonEvent event) {
        static_cast<GPS_TFT*>(context)->QueueButtonEvent(pin, event);
    });
    auto key3 = std::make_shared<Button>(BUTTON_KEY3);
    key3->SetEventCallback(spDevice.get(), [](void* context, uint pin, ButtonEvent event) {
        static_cast<GPS_TFT*>(context)->QueueButtonEvent(pin, event);
    });
    try
    {
        key1->Initialize();
        key3->Initialize();
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "Failed to initialize HAT Key1 or Key3: %s\n", e.what());
        std::static_pointer_cast<ST7735S_HAT>(spDisplay)->Stop();
        return 1;
    }
#endif

    LogInfo("Starting main event loop...");

    // Start the GPS_TFT system
    spDevice->Start();

    // Run the main event loop
    // This calls DoWork() on each component periodically without blocking
    while (!sg_stopRequested)
    {
        // Call DoWork on GPS_TFT to process GPS UART data and update display
        spDevice->DoWork();

        // Call DoWork on LED to handle blink timers
        if (spLED)
        {
            spLED->DoWork();
        }

        // Small sleep to prevent busy-waiting
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    LogInfo("Cleaning up and exiting...");
#if defined(DISPLAY_ST7735S_HAT)
    key1.reset();
    key3.reset();
#endif
    spDevice->Stop();
#if defined(DISPLAY_ST7735S_HAT)
    std::static_pointer_cast<ST7735S_HAT>(spDisplay)->Stop();
#endif

    spThreadPool->Shutdown();

    return 0;
}

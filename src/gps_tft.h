/*
 * GPS using TFT display
 *
 * (c) 2024 Erik Tkal
 *
 */

#pragma once

#include <stdio.h>
#include <ctime>
#include <memory>
#include <mutex>
#include <vector>

#include "gps/gpsdevice.h"
#include "gps/gps.h"
#include "hardware/led.h"
#include "hardware/button.h"
#include "common/async_task.h"

// GPS_TFT class
//
// This combines a TFT display, GPS module and LED.
// The devices are initialized here and then callbacks are set up in order
// to receive data from the GPS, and the resulting data is displayed
// and the LED can be used to indicate a position lock and/or other
// status.
//
class GPS_TFT : public GPSDevice, public IAsyncTask
{
public:
    typedef std::shared_ptr<GPS_TFT> Shared;

    GPS_TFT(Display::Shared spDisplay, GPS::Shared spGPS, LED::Shared spLED);
    ~GPS_TFT();

    bool Initialize();

    // IAsyncTask interface
    void Start() override;
    void Stop() override;
    bool IsRunning() const override;
    void DoWork() override;
    void QueueButtonEvent(uint pin, ButtonEvent event);

private:
    static void sentenceCB(void* pCtx, std::string strSentence);
    static void gpsDataCB(void* pCtx, GPSData::Shared spGPSData);

    void updateUI(GPSData::Shared spGPSData);
    void renderUI();
    void showSplashScreen();
    void drawCompactUI();
    bool handleButtonEvent(const ButtonEventData& event);
    GPS::Shared m_spGPS;
    LED::Shared m_spLED;
    bool m_bRunning;
    mutable std::mutex m_mtxRunning;

    GPSData::Shared m_spGPSData;
    enum class CompactMode { Time, Signal, Position, Speed };
    enum class SpeedUnit { Mph, Kph, Knots };
    CompactMode m_compactMode {CompactMode::Time};
    SpeedUnit m_speedUnit {SpeedUnit::Mph};
    bool m_textTime {false};
    bool m_altitudeFeet {true};
    std::mutex m_buttonMutex;
    std::vector<ButtonEventData> m_buttonEvents;
};

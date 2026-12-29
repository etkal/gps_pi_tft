/*
 * GPS using TFT display
 *
 * Copyright (c) 2025 Erik Tkal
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

#include <stdio.h>
#include <string>
#include <iostream>
#include <chrono>
#include <math.h>
#include <iomanip>
#include <mutex>
#include <thread>
#include <ctime>
#include <cctype>
#include <algorithm>
#include <optional>
#include <stdexcept>

#include "display/display.h"
#include "font/font_factory.h"
#include "common/timemgr.h"
#include "common/log.h"
#include "gps_tft.h"
#if defined(DISPLAY_ST7735S_HAT)
#include "hardware/ili_tft.h"
#endif

GPS_TFT::GPS_TFT(Display::Shared spDisplay, GPS::Shared spGPS, LED::Shared spLED)
    : GPSDevice(spDisplay),
      m_spGPS(spGPS),
      m_spLED(spLED),
      m_bRunning(false)
{
    m_satIconRadius = Width() == 128 && Height() == 128 ? 2 : 4;
}

GPS_TFT::~GPS_TFT()
{
}

bool GPS_TFT::Initialize()
{
    showSplashScreen();
    SetFont(get_recommended_font(m_spDisplay->RecommendedFontSize()));
    if (Width() == 128 && Height() == 128)
    {
        m_spGPSData = std::make_shared<GPSData>();
        renderUI();
    }
    else
    {
        m_spDisplay->DoQuadrants([this]() {
            drawText(0, "Waiting for GPS", COLOUR_WHITE, false, 0);
        });
    }

    m_spGPS->SetSentenceCallback(this, sentenceCB);
    m_spGPS->SetGpsDataCallback(this, gpsDataCB);

    return true;
}

void GPS_TFT::showSplashScreen()
{
#if defined(NDEBUG)
    constexpr auto splashDelay = std::chrono::milliseconds(1000);
#else
    constexpr auto splashDelay = std::chrono::milliseconds(2000);
#endif
    struct NamedColour
    {
        const char* name;
        uint16_t value;
    };
    static const NamedColour colours[] = {
        {"BLACK",   COLOUR_BLACK  },
        {"MAROON",  COLOUR_MAROON },
        {"GREEN",   COLOUR_GREEN  },
        {"OLIVE",   COLOUR_OLIVE  },
        {"NAVY",    COLOUR_NAVY   },
        {"PURPLE",  COLOUR_PURPLE },
        {"TEAL",    COLOUR_TEAL   },
        {"SILVER",  COLOUR_SILVER },
        {"GRAY",    COLOUR_GRAY   },
        {"RED",     COLOUR_RED    },
        {"LIME",    COLOUR_LIME   },
        {"YELLOW",  COLOUR_YELLOW },
        {"BLUE",    COLOUR_BLUE   },
        {"FUCHSIA", COLOUR_FUCHSIA},
        {"AQUA",    COLOUR_AQUA   },
        {"WHITE",   COLOUR_WHITE  },
    };
    const int cellWidth     = Width() / 4;
    const int cellHeight    = Height() / 4;
    const auto* paletteFont = get_recommended_font(m_spDisplay->RecommendedFontSize());
    if (cellWidth < 7 * paletteFont->width + 3 || cellHeight < 2 * paletteFont->height + 3)
    {
        paletteFont = get_terminus_font(12);
    }
    SetFont(paletteFont);

    m_spDisplay->DoQuadrants([this, cellWidth, cellHeight, paletteFont]() {
        for (int i = 0; i < 16; ++i)
        {
            const int col    = i % 4;
            const int row    = i / 4;
            const int x      = col * cellWidth;
            const int y      = row * cellHeight;
            const int width  = col == 3 ? Width() - x : cellWidth;
            const int height = row == 3 ? Height() - y : cellHeight;
            const auto color = colours[i].value;
            FillRect(x, y, width, height, color);
            const unsigned r         = ((color >> 11) & 0x1f) * 255 / 31;
            const unsigned g         = ((color >> 5) & 0x3f) * 255 / 63;
            const unsigned b         = (color & 0x1f) * 255 / 31;
            const uint16_t textColor = (299 * r + 587 * g + 114 * b) / 1000 > 140 ? COLOUR_BLACK : COLOUR_WHITE;

            const int padding         = width >= 7 * paletteFont->width + 3 ? 3 : 0;
            const size_t charsPerLine = (width - padding) / paletteFont->width;
            int textY                 = y + padding;
            char hex[7];
            snprintf(hex, sizeof(hex), "0x%04X", static_cast<unsigned>(color));
            for (const std::string text : {std::string(colours[i].name), std::string(hex)})
            {
                for (size_t pos = 0; charsPerLine && pos < text.size(); pos += charsPerLine)
                {
                    if (textY + paletteFont->height > y + height)
                        break;
                    Text(text.substr(pos, charsPerLine).c_str(), x + padding, textY, textColor);
                    textY += paletteFont->height;
                }
            }
        }
    });
    std::this_thread::sleep_for(splashDelay);

    const std::string message     = "ET GPS TFT";
    const BitmapFont* messageFont = get_terminus_font(24);
    for (int height : {24, 18, 14, 12, 8})
    {
        messageFont = get_terminus_font(height);
        if (message.size() * messageFont->width <= Width() && messageFont->height <= Height())
            break;
    }
    SetFont(messageFont);
    m_spDisplay->DoQuadrants([this, &message, messageFont]() {
        const int x = (Width() - static_cast<int>(message.size() * messageFont->width)) / 2;
        const int y = (Height() - messageFont->height) / 2;
        Text(message.c_str(), x, y, COLOUR_RED);
    });
    std::this_thread::sleep_for(splashDelay);
}

void GPS_TFT::Start()
{
    {
        std::lock_guard<std::mutex> lock(m_mtxRunning);
        m_bRunning = true;
    }
    m_spGPS->Start();
}

void GPS_TFT::Stop()
{
    {
        std::lock_guard<std::mutex> lock(m_mtxRunning);
        m_bRunning = false;
    }
    m_spGPS->Stop();
    printf("\nCleaning up GPS_TFT...\n");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    m_spDisplay->Clear();
}

bool GPS_TFT::IsRunning() const
{
    std::lock_guard<std::mutex> lock(m_mtxRunning);
    return m_bRunning;
}

void GPS_TFT::DoWork()
{
    if (!IsRunning())
        return;

    m_spGPS->DoWork();
    std::vector<ButtonEventData> events;
    {
        std::lock_guard<std::mutex> lock(m_buttonMutex);
        events.swap(m_buttonEvents);
    }
    if (!events.empty() && Width() == 128 && Height() == 128)
    {
        bool update = false;
        for (const auto& event : events)
            update |= handleButtonEvent(event);
        if (update)
            renderUI();
    }
}

void GPS_TFT::QueueButtonEvent(uint pin, ButtonEvent event)
{
    if (event != ButtonEvent::None)
    {
        std::lock_guard<std::mutex> lock(m_buttonMutex);
        m_buttonEvents.push_back({pin, event});
    }
}

bool GPS_TFT::handleButtonEvent(const ButtonEventData& event)
{
#if defined(DISPLAY_ST7735S_HAT)
    if (event.pin == BUTTON_KEY3)
    {
        if (event.type != ButtonEvent::Tap)
            return false;
        auto* display = dynamic_cast<ST7735S_HAT*>(m_spDisplay.get());
        if (!display)
            throw std::logic_error("Key3 rotation requires an ST7735S HAT display");
        display->RotateClockwise();
        return true;
    }
    if (event.pin != BUTTON_KEY1)
        return false;
#endif
    {
        if (event.type == ButtonEvent::Tap)
        {
            switch (m_compactMode)
            {
            case CompactMode::Time:
                m_compactMode = CompactMode::Signal;
                break;
            case CompactMode::Signal:
                m_compactMode = CompactMode::Position;
                break;
            case CompactMode::Position:
                m_compactMode = CompactMode::Speed;
                break;
            case CompactMode::Speed:
                m_compactMode = CompactMode::Time;
                break;
            }
        }
        else if (event.type == ButtonEvent::Press)
        {
            switch (m_compactMode)
            {
            case CompactMode::Speed:
                switch (m_speedUnit)
                {
                case SpeedUnit::Mph:
                    m_speedUnit = SpeedUnit::Kph;
                    break;
                case SpeedUnit::Kph:
                    m_speedUnit = SpeedUnit::Knots;
                    break;
                case SpeedUnit::Knots:
                    m_speedUnit = SpeedUnit::Mph;
                    break;
                }
                break;
            case CompactMode::Time:
                m_textTime = !m_textTime;
                break;
            case CompactMode::Position:
                m_altitudeFeet = !m_altitudeFeet;
                break;
            case CompactMode::Signal:
                break;
            }
        }
        else if (event.type == ButtonEvent::LongPress)
        {
            m_compactMode = CompactMode::Signal;
        }
    }
    return true;
}

void GPS_TFT::sentenceCB(void* pCtx, std::string strSentence)
{
    // printf("sentenceCB received: %s\n", strSentence.c_str());
}

void GPS_TFT::gpsDataCB(void* pCtx, GPSData::Shared spGPSData)
{
    GPS_TFT* pThis = reinterpret_cast<GPS_TFT*>(pCtx);
    pThis->updateUI(spGPSData);
}

void GPS_TFT::updateUI(GPSData::Shared spGPSData)
{
    m_spGPSData = std::make_shared<GPSData>(*spGPSData);
    if (m_spLED)
    {
        if (m_spGPSData->bHasPosition)
        {
            m_spLED->SetPixel(0, m_spGPSData->bExternalAntenna ? led_blue : led_green);
        }
        else
        {
            m_spLED->SetPixel(0, led_red);
        }
        m_spLED->Blink_ms(0, 10);
    }

#if !defined(NDEBUG)
    auto startTime = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    static uint64_t showTime = 0;
#endif
    renderUI();
#if !defined(NDEBUG)
    showTime = static_cast<uint64_t>(
                   std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()) -
               startTime;
    LogInfo("Frame show: " + std::to_string(showTime / 1000) + "ms");
#endif
}

void GPS_TFT::renderUI()
{
    uint16_t nWidth  = m_spDisplay->Width();
    uint16_t nHeight = m_spDisplay->Height();
    const uint X_PAD = getCharWidth();

    for (auto nQuadrant : m_spDisplay->GetQuadrants())
    {
        m_spDisplay->SetQuadrant(nQuadrant);
        m_spDisplay->Fill(COLOUR_BLACK);

        if (nWidth == 128 && nHeight == 128)
        {
            drawCompactUI();
            m_spDisplay->Show();
            continue;
        }

        const auto& spGPSData = m_spGPSData;
        // Draw the satellite map on the left half of the screen
        // Draw satellite grid, 3 rings
        if (m_spDisplay->Landscape())
        {
            drawSatGrid(m_spGPSData, nWidth / 4 + getCharWidth(), nHeight / 2, nWidth / 4 - getCharWidth() / 2, 3);
        }
        else
        {
            drawSatGrid(m_spGPSData, nWidth / 3 + getCharWidth(), nHeight / 2, nWidth / 3 - getCharWidth() / 2, 3);
        }

        // Draw fix and #sats text
        drawText(1, spGPSData->strMode3D + (m_spGPSData->bExternalAntenna ? "*" : ""), COLOUR_WHITE, false, X_PAD);
        drawText(5, spGPSData->strNumSats, COLOUR_WHITE, true, X_PAD);

        if (!spGPSData->strGPSTime.empty())
        {
            drawText(7, spGPSData->strGPSTime, COLOUR_WHITE, true, X_PAD);
        }
        if (!spGPSData->strLatitude.empty())
        {
            drawText(1, spGPSData->strLatitude, COLOUR_WHITE, true, X_PAD);
            drawText(2, spGPSData->strLongitude, COLOUR_WHITE, true, X_PAD);
            drawText(3, spGPSData->strAltitude, COLOUR_WHITE, true, X_PAD);
            drawText(4, spGPSData->strSpeed, COLOUR_WHITE, true, X_PAD);
        }

        // Draw clock
        std::tm localTime{};
        if (TimeMgr::LocalTimeFromGps(spGPSData->strGPSTimeRaw, spGPSData->strGPSDateRaw, localTime))
        {
            uint radius = m_spDisplay->ShorterSide() / 8;
            uint xPos   = m_spDisplay->Landscape() ? nWidth / 2 : nWidth / 3 + getCharWidth() - radius;
            drawClock(xPos + radius, getLineAdvance() + radius, radius, localTime);
        }

        // Draw bar graph
        if (m_spGPSData->mSatList.size() > 0)
        {
            uint xPos   = m_spDisplay->Landscape() ? nWidth / 2 : nWidth / 4;
            uint yPos   = m_spDisplay->Landscape() ? nHeight * 2 / 3 : nHeight * 3 / 4;
            uint width  = m_spDisplay->Landscape() ? nWidth / 2 - X_PAD : 3 * nWidth / 4 - X_PAD;
            uint height = m_spDisplay->Landscape() ? nHeight / 3 - getLineAdvance() : nHeight / 4 - getLineAdvance();
            drawBarGraph(m_spGPSData, xPos, yPos, width, height);
        }

        // blit the framebuf to the display quadrant
        m_spDisplay->Show();
    }
}

void GPS_TFT::drawCompactUI()
{
    const auto& data = *m_spGPSData;
    SetFont(get_terminus_font(12));
    drawSatGrid(m_spGPSData, 38, 32, 26, 2);
    drawText(0, data.strMode3D + (data.bExternalAntenna ? "*" : ""), COLOUR_WHITE, false);
    drawText(3, data.strNumSats);
    if (!data.strLatitude.empty())
    {
        drawText(0, data.strLatitude);
        drawText(1, data.strLongitude);
        drawText(2, m_altitudeFeet ? data.strAltitudeFeet : data.strAltitude);
    }
    Text(data.strGPSTime.c_str(), Width() - data.strGPSTime.size() * getCharWidth(), 52, COLOUR_WHITE);

    auto centered = [this](const std::string& text, int y) {
        Text(text.c_str(), (static_cast<int>(Width()) - static_cast<int>(text.size() * getCharWidth())) / 2, y, COLOUR_WHITE);
    };

    if (m_compactMode == CompactMode::Speed)
    {
        const std::string& speed = m_speedUnit == SpeedUnit::Mph   ? data.strSpeedMph
                                   : m_speedUnit == SpeedUnit::Kph ? data.strSpeedKph
                                                                   : data.strSpeedKts;
        if (speed.empty())
            centered("No GPS Speed", 88);
        else
        {
            const auto space = speed.find(' ');
            const auto value = speed.substr(0, space);
            SetFont(get_terminus_font(value.size() <= 8 ? 32 : 18));
            centered(value, 65);
            SetFont(get_terminus_font(14));
            if (space != std::string::npos)
                centered(speed.substr(space + 1), 110);
        }
    }
    else if (m_compactMode == CompactMode::Time)
    {
        if (data.strGPSTime.empty())
            centered("No GPS Time", 88);
        else
        {
            std::tm localTime{};
            const bool hasLocalTime = TimeMgr::LocalTimeFromGps(data.strGPSTimeRaw, data.strGPSDateRaw, localTime);
            if (hasLocalTime && !m_textTime)
                drawClock(63, 95, 25, localTime);
            else if (hasLocalTime)
            {
                char buffer[32];
                std::strftime(buffer, sizeof(buffer), "%m/%d/%y local", &localTime);
                centered(buffer, 64);
                std::strftime(buffer, sizeof(buffer), "%H:%M:%S", &localTime);
                centered(buffer, 79);
                const auto& date = data.strGPSDateRaw;
                centered(date.substr(2, 2) + "/" + date.substr(0, 2) + "/" + date.substr(4, 2) + " UTC", 94);
                centered(data.strGPSTime, 109);
            }
            else
            {
                centered("No local time", 75);
                centered(data.strGPSTime, 95);
            }
        }
    }
    else if (m_compactMode == CompactMode::Signal)
    {
        if (data.mSatList.empty())
            centered("No Satellites", 88);
        else
            drawBarGraph(m_spGPSData, 0, 66, Width(), 60);
    }
    else if (!data.bHasPosition)
        centered("No GPS Position", 88);
    else
    {
        SetFont(get_terminus_font(18));
        auto right = [this](const std::string& text, int y) {
            Text(text.c_str(), static_cast<int>(Width()) - 1 - static_cast<int>(text.size() * getCharWidth()), y, COLOUR_WHITE);
        };
        right(data.strLatitude, 64);
        right(data.strLongitude, 79);
        right(m_altitudeFeet ? data.strAltitudeFeet : data.strAltitude, 94);
    }
    SetFont(get_terminus_font(12));
}

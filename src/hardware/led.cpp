/*
 * Shared LED interface implementation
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

#include "led.h"

#if !defined(GPS_PLATFORM_PICO)
#include <chrono>
#include <stdexcept>
#endif

std::deque<LED::Shared> LED::sm_mapLEDs;

#if defined(GPS_PLATFORM_PICO)
LED::LED()
    : LED(1)
{
}

LED::LED(uint numPixels)
    : m_BlinkContexts(numPixels),
      m_nIndexInMapLEDs(sm_mapLEDs.size())
{
    sm_mapLEDs.push_back(Shared(this));
}

LED::~LED()
{
    sm_mapLEDs.erase(sm_mapLEDs.begin() + m_nIndexInMapLEDs);
}

void LED::Blink_ms(uint idx, uint duration)
{
    const uint64_t offTime = time_us_64() + static_cast<uint64_t>(duration) * 1000;
    const uint64_t deadline = offTime == 0 ? 1 : offTime;
    if (idx == led_all)
    {
        for (BlinkContext& context : m_BlinkContexts)
        {
            context.offTime = deadline;
        }
    }
    else if (idx < m_BlinkContexts.size())
    {
        m_BlinkContexts[idx].offTime = deadline;
    }

    On(idx);
}

void LED::DoWork()
{
    const uint64_t now = time_us_64();
    bool bShow = false;
    for (size_t idx = 0; idx < m_BlinkContexts.size(); ++idx)
    {
        BlinkContext& context = m_BlinkContexts[idx];
        if (context.offTime != 0 && now >= context.offTime)
        {
            SetPixel(static_cast<uint>(idx), led_off);
            context.offTime = 0;
            bShow = true;
        }
    }

    if (bShow)
    {
        Show();
    }
}

#else
LED::LED(uint numPixels)
{
    m_BlinkContexts.resize(numPixels);
}

LED::~LED()
{
}

void LED::Blink_ms(uint idx, uint duration)
{
    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (idx == led_all)
    {
        for (auto& context : m_BlinkContexts)
            context.offTime = now + duration;
    }
    else if (idx < m_BlinkContexts.size())
        m_BlinkContexts[idx].offTime = now + duration;
    else
        throw std::out_of_range("LED index out of range");
    On(idx);
}

void LED::DoWork()
{
    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();

    for (size_t i = 0; i < m_BlinkContexts.size(); ++i)
    {
        if (m_BlinkContexts[i].offTime > 0 && now >= m_BlinkContexts[i].offTime)
        {
            m_BlinkContexts[i].offTime = 0;
            Off(i);
            Show();
        }
    }
}

#endif

LED::Shared LED::GetLED(uint nLEDIndex)
{
    if (nLEDIndex < sm_mapLEDs.size())
    {
        return sm_mapLEDs[nLEDIndex];
    }
    return nullptr;
}

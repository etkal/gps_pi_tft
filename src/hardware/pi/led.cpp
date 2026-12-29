/*
 * LED implementation for Raspberry Pi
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
#include "io.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "hardware/ws281x/pi/ws2811.h"

// Platform detection and includes
#ifdef __linux__
#include <unistd.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#endif

// Simple GPIO LED implementation
class LED_Pi : public LED
{
public:
    LED_Pi(uint pin);
    virtual ~LED_Pi();

    void Initialize() override;
    void On(uint idx = 0) override;
    void Off(uint idx = 0) override;
    void Show() override;
    void SetPixel(uint idx, uint32_t color, uint8_t brightness = 0) override;
    uint32_t GetPixel(uint idx) override;
    void SetIgnore(std::vector<uint32_t> vIgnore) override;

protected:
    uint m_nPin;
    uint32_t m_nColor;
    std::vector<uint32_t> m_vIgnore;
    
private:
    std::unique_ptr<PiGpio> m_gpio;
    void writeGPIO(bool state);
};

LED_Pi::LED_Pi(uint pin)
    : LED(1),
      m_nPin(pin),
      m_nColor(led_off)
{
}

LED_Pi::~LED_Pi()
{
    if (m_gpio)
    {
        try { m_gpio->Write(false); }
        catch (const std::runtime_error& error) { std::cerr << "GPIO LED shutdown failed: " << error.what() << '\n'; }
    }
}

void LED_Pi::writeGPIO(bool state)
{
    if (!m_gpio)
        throw std::logic_error("GPIO LED is not initialized");
    m_gpio->Write(state);
}

void LED_Pi::Initialize()
{
    if (m_gpio)
        throw std::logic_error("GPIO LED already initialized");
    m_gpio = std::make_unique<PiGpio>(m_nPin, PiGpio::Direction::Output);
}

void LED_Pi::On(uint idx)
{
    if (idx == 0 || idx == led_all)
    {
        writeGPIO(true);
    }
}

void LED_Pi::Off(uint idx)
{
    if (idx == 0 || idx == led_all)
    {
        writeGPIO(false);
    }
}

void LED_Pi::Show()
{
    // No-op for simple GPIO LED
}

void LED_Pi::SetPixel(uint idx, uint32_t color, uint8_t brightness)
{
    if (idx == 0)
    {
        m_nColor = color;
        // Check if this color should be ignored
        for (auto ignore : m_vIgnore)
        {
            if (ignore == color)
            {
                Off(idx);
                return;
            }
        }
        if (color != led_off)
        {
            On(idx);
        }
        else
        {
            Off(idx);
        }
    }
}

uint32_t LED_Pi::GetPixel(uint idx)
{
    if (idx == 0)
    {
        return m_nColor;
    }
    return led_off;
}

void LED_Pi::SetIgnore(std::vector<uint32_t> vIgnore)
{
    m_vIgnore = vIgnore;
}

// WS2812 NeoPixel LED implementation (using existing ws281x library)
class LED_Neo : public LED
{
public:
    LED_Neo(uint numLEDs, uint pin);
    virtual ~LED_Neo();

    void Initialize() override;
    void On(uint idx = 0) override;
    void Off(uint idx = 0) override;
    void Show() override;
    void SetPixel(uint idx, uint32_t color, uint8_t brightness = 0) override;
    uint32_t GetPixel(uint idx) override;

private:
    uint m_nPin;
    uint m_nNumLEDs;
    std::vector<uint32_t> m_vPixels;
    ws2811_t m_strip {};
    bool m_initialized {false};
};

LED_Neo::LED_Neo(uint numLEDs, uint pin)
    : LED(numLEDs),
      m_nPin(pin),
      m_nNumLEDs(numLEDs)
{
    m_vPixels.resize(numLEDs, led_off);
}

LED_Neo::~LED_Neo()
{
    if (m_initialized)
    {
        std::fill(m_vPixels.begin(), m_vPixels.end(), led_off);
        for (size_t i = 0; i < m_vPixels.size(); ++i)
            m_strip.channel[0].leds[i] = 0;
        if (ws2811_render(&m_strip) != WS2811_SUCCESS)
            std::cerr << "Failed to turn off NeoPixel LEDs during shutdown\n";
        ws2811_fini(&m_strip);
    }
}

void LED_Neo::Initialize()
{
    if (m_initialized)
        throw std::runtime_error("NeoPixel LED already initialized");
    m_strip.freq = WS2811_TARGET_FREQ;
    m_strip.dmanum = 10;
    m_strip.channel[0].gpionum = m_nPin;
    m_strip.channel[0].count = m_nNumLEDs;
    m_strip.channel[0].strip_type = WS2811_STRIP_GRB;
    m_strip.channel[0].brightness = 255;
    auto result = ws2811_init(&m_strip);
    if (result != WS2811_SUCCESS)
        throw std::runtime_error(std::string("ws2811_init failed: ") + ws2811_get_return_t_str(result));
    m_initialized = true;
    Show();
}

void LED_Neo::On(uint idx)
{
    if (idx < m_nNumLEDs || idx == led_all)
        Show();
    else
        throw std::out_of_range("LED index out of range");
}

void LED_Neo::Off(uint idx)
{
    SetPixel(idx, led_off);
    Show();
}

void LED_Neo::Show()
{
    if (!m_initialized)
        throw std::runtime_error("NeoPixel LED is not initialized");
    for (size_t i = 0; i < m_vPixels.size(); ++i)
        m_strip.channel[0].leds[i] = m_vPixels[i];
    auto result = ws2811_render(&m_strip);
    if (result != WS2811_SUCCESS)
        throw std::runtime_error(std::string("ws2811_render failed: ") + ws2811_get_return_t_str(result));
}

void LED_Neo::SetPixel(uint idx, uint32_t color, uint8_t brightness)
{
    if (idx == led_all)
    {
        std::fill(m_vPixels.begin(), m_vPixels.end(), scale_color(color, brightness ? brightness : max_lum));
    }
    else if (idx < m_nNumLEDs)
        m_vPixels[idx] = scale_color(color, brightness ? brightness : max_lum);
    else
        throw std::out_of_range("LED index out of range");
}

uint32_t LED_Neo::GetPixel(uint idx)
{
    if (idx < m_nNumLEDs)
    {
        return m_vPixels[idx];
    }
    return led_off;
}

LED::Shared CreateGPIOLED(uint pin)
{
    return std::make_shared<LED_Pi>(pin);
}

LED::Shared CreateNeoLED(uint numLEDs, uint pin)
{
    if (numLEDs == 0)
        throw std::invalid_argument("NeoPixel LED count must be nonzero");
    return std::make_shared<LED_Neo>(numLEDs, pin);
}

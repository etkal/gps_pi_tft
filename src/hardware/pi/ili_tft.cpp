/*
 * ILI TFT display driver class
 *
 * Supports ILI9341, ILI9488 and ST7796 displays.
 *
 * (c) 2024-2026 Erik Tkal
 *
 * Modified from Darren Horrocks version to fix command/data/select timing, as well
 * as removing the GFXFont support.
 * Modified to inherit from Framebuffer (itself a version modified from analyzing
 * the Damien P. George MicroPython modframebuf.c).
 */

/*
BSD 3-Clause License

Copyright (c) 2022, Darren Horrocks
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include "ili_tft.h"
#include "io.h"

#include <algorithm>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <unistd.h>

using std::min;

ILI_TFT::ILI_TFT(ROTATION rotation)
    : Display(ILI934X_HW_WIDTH, ILI934X_HW_HEIGHT),  // Default, will be overridden in derived class
#if defined(TFT_LED_GPIO)
      m_led(TFT_LED_GPIO),
#else
      m_led(0),
#endif
      m_dc(TFT_DC_GPIO),
      m_rst(TFT_RST_GPIO),
      m_madctl(DISPLAY_COLOUR_ORDER),
      m_rotation(rotation)
{
    m_nQuadrants = DISPLAY_QUADRANTS;
    m_eQuadrant = FULL_FRAME;
}

ILI_TFT::~ILI_TFT() = default;

void ILI_TFT::Initialize()
{
    if (m_spi)
        throw std::logic_error("Display already initialized");
    auto dcLine = std::make_unique<PiGpio>(m_dc, PiGpio::Direction::Output);
    auto rstLine = std::make_unique<PiGpio>(m_rst, PiGpio::Direction::Output);
#if defined(TFT_LED_GPIO)
    auto ledLine = std::make_unique<PiGpio>(m_led, PiGpio::Direction::Output, true);
#endif

#if defined(DISPLAY_ST7735S_HAT)
    auto constexpr nSpeed = 9000000;
    auto constexpr nMode = 0x00000000;
#else
    // Set SPI to 30MHz, 8 bpw, Mode 3. Anything faster is flaky on a RPi 4.
    auto constexpr nSpeed = 30000000;
    auto constexpr nMode = 0x00000003;
#endif
    auto spi = std::make_unique<PiSpi>(0, nSpeed, nMode);
    m_dcLine = std::move(dcLine);
    m_rstLine = std::move(rstLine);
#if defined(TFT_LED_GPIO)
    m_ledLine = std::move(ledLine);
#endif
    m_spi = std::move(spi);
}

void ILI_TFT::Stop()
{
    Clear();
#if defined(TFT_LED_GPIO)
    m_ledLine->Write(false); // Turn off LED
#endif
}

void ILI_TFT::Show()
{
    Show(0, 0, Framebuf::width(), Framebuf::height());
}

void ILI_TFT::Show(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    const auto* source = static_cast<const uint8_t*>(Framebuf::buffer());
    if (!source || x >= width() || y >= height() || w == 0 || h == 0)
    {
        return;
    }

    w = min(w, static_cast<uint16_t>(width() - x));
    h = min(h, static_cast<uint16_t>(height() - y));
    const size_t bytesPerPixel = pixelSize();
    const size_t bytesPerLine = static_cast<size_t>(w) * bytesPerPixel;
    uint8_t target[_MAX_CHUNK_SIZE];
    if (bytesPerPixel == 0 || bytesPerLine > sizeof(target))
    {
        fprintf(stderr, "Unsupported framebuffer format or display width\n");
        return;
    }

    const size_t linesPerChunk = sizeof(target) / bytesPerLine;
    const uint16_t dispX = x + GetXOffset();
    const uint16_t dispY = y + GetYOffset();
    writeBlock(dispX, dispY, dispX + w - 1, dispY + h - 1);
    for (size_t row = 0; row < h; row += linesPerChunk)
    {
        const size_t lines = min(linesPerChunk, static_cast<size_t>(h) - row);
        for (size_t line = 0; line < lines; ++line)
        {
            const size_t pixel = (static_cast<size_t>(y) + row + line) * width() + x;
            auto* destination = target + line * bytesPerLine;
            if (isPalettized())
            {
                expandPixels(source, pixel, destination, w);
            }
            else
            {
                memcpy(destination, source + pixel * storedPixelSize(), bytesPerLine);
            }
        }
        sendData(target, lines * bytesPerLine);
    }
}

void ILI_TFT::command_select()
{
    m_dcLine->Write(false);
}

void ILI_TFT::data_select()
{
    m_dcLine->Write(true);
}


void ILI_TFT::spi_write_blocking(uint8_t* tx_buffer, uint8_t* rx_buffer, size_t len)
{
    m_spi->Write(tx_buffer, len);
}


void ILI_TFT::writeByte(uint8_t data)
{
    spi_write_blocking(&data, nullptr, 1);
}

void ILI_TFT::writeCmd(uint8_t cmd, uint8_t* data, size_t dataLen)
{
    command_select();
    spi_write_blocking(&cmd, nullptr, 1);

    // Send command parameters individually; some commands may not take properly
    // if sent together. Framebuffer data is sent separately in chunks.
    if (data != NULL)
    {
        for (size_t i = 0; i < dataLen; ++i)
        {
            sendData(data[i]);
        }
    }
}







void ILI_TFT::sendData(uint8_t* data, size_t dataLen)
{
    data_select();
    spi_write_blocking(data, nullptr, dataLen);
}


void ILI_TFT::resetHardware()
{
    m_rstLine->Write(true);
    delayMs(50);
    m_rstLine->Write(false);
    delayMs(50);
    m_rstLine->Write(true);
    delayMs(50);
}

void ILI_TFT::delayMs(unsigned int milliseconds)
{
    usleep(milliseconds * 1000);
}

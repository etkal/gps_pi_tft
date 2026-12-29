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

#include <cstring>
#include <iostream>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/dma.h"
#include "log.h"

#if !defined(DISPLAY_QUADRANTS)
#define DISPLAY_QUADRANTS 4
#endif
#if !defined(DISPLAY_SPI_SPEED)
#define DISPLAY_SPI_SPEED 20000000
#endif

ILI_TFT::ILI_TFT(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation)
    : Display(0, 0), // will adjust later
      m_spi(spi),
      m_miso(miso),
      m_mosi(mosi),
      m_sck(sck),
      m_cs(cs),
      m_dc(dc),
      m_rst(rst),
      m_bl(bl),
      m_madctl(DISPLAY_COLOUR_ORDER),
      m_rotation(rotation)
{
    m_nQuadrants = DISPLAY_QUADRANTS;
    m_eQuadrant = FULL_FRAME;
}

ILI_TFT::~ILI_TFT() = default;

void ILI_TFT::Initialize()
{
    // Base initialization for all ILI TFT displays. Derived classes will implement the specific initialization
    // sequence for the display type.
    auto spiSpeed = spi_init(m_spi, DISPLAY_SPI_SPEED);
    LogInfo("SPI initialized with speed: " + std::to_string(spiSpeed));
    gpio_set_function(m_miso, GPIO_FUNC_SPI);
    gpio_set_function(m_sck, GPIO_FUNC_SPI);
    gpio_set_function(m_mosi, GPIO_FUNC_SPI);
    // Sharper edges and more drive for high SPI clock rates ###ET###
    gpio_set_slew_rate(m_sck, GPIO_SLEW_RATE_FAST);
    gpio_set_slew_rate(m_mosi, GPIO_SLEW_RATE_FAST);
    gpio_set_drive_strength(m_sck, GPIO_DRIVE_STRENGTH_8MA);
    gpio_set_drive_strength(m_mosi, GPIO_DRIVE_STRENGTH_8MA);
    gpio_init(m_cs);
    gpio_set_dir(m_cs, GPIO_OUT);
    gpio_put(m_cs, 1);
    gpio_init(m_dc);
    gpio_set_dir(m_dc, GPIO_OUT);
    gpio_init(m_rst);
    gpio_set_dir(m_rst, GPIO_OUT);

    // Enable display. Can also just tie the display enable line to 3v3.
    if (0 != m_bl)
    {
        gpio_init(m_bl);
        gpio_set_dir(m_bl, GPIO_OUT);
        gpio_put(m_bl, 1);
    }
}

void ILI_TFT::Show()
{
    Show(0, 0, Framebuf::width(), Framebuf::height());
}

void ILI_TFT::Show(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    uint16_t disp_x = x + GetXOffset();
    uint16_t disp_y = y + GetYOffset();

    uint16_t _x = MIN(Framebuf::width() - 1, MAX(0, x));
    uint16_t _y = MIN(Framebuf::height() - 1, MAX(0, y));
    uint16_t _w = MIN(Framebuf::width() - x, MAX(1, w));
    uint16_t _h = MIN(Framebuf::height() - y, MAX(1, h));

    uint8_t* pSrcData8 = reinterpret_cast<uint8_t*>(Framebuf::buffer());
    if (pSrcData8 == nullptr)
    {
        std::cout << "Framebuf::buffer() is nullptr, nothing to show" << std::endl;
        return;
    }
    uint16_t fWidth = Framebuf::width(); // framebuf width

    // Staging buffers are double-buffered: while DMA clocks out one chunk over SPI, the next
    // chunk is being converted/copied into the other buffer.
    static uint8_t tgtBuffer[2][_MAX_CHUNK_SIZE * sizeof(uint16_t)];
    size_t bytesPerPixel = Framebuf::pixelSize();    // as sent to display
    size_t storedPerPixel = Framebuf::storedPixelSize(); // as held in framebuf
    if (bytesPerPixel == 0 || storedPerPixel == 0)
    {
        return;
    }
    const bool palettized = Framebuf::isPalettized();
    size_t bytesPerLine = static_cast<size_t>(_w) * bytesPerPixel;
    size_t chunkBufferBytes = sizeof(tgtBuffer[0]);

    if (bytesPerLine > chunkBufferBytes)
    {
        std::cout << "Display line too wide for staging buffer" << std::endl;
        return;
    }

    uint16_t linesPerChunk = static_cast<uint16_t>(chunkBufferBytes / bytesPerLine);
    if (linesPerChunk == 0)
    {
        linesPerChunk = 1;
    }

    static int dmaChan = -1;
    if (dmaChan < 0)
    {
        dmaChan = dma_claim_unused_channel(false);
    }

    // Tell the display where we are going to write the data
    writeBlock(disp_x, disp_y, disp_x + _w - 1, disp_y + _h - 1);

    cs_select();
    data_select();

    dma_channel_config cfg;
    if (dmaChan >= 0)
    {
        cfg = dma_channel_get_default_config(dmaChan);
        channel_config_set_transfer_data_size(&cfg, DMA_SIZE_8);
        channel_config_set_dreq(&cfg, spi_get_dreq(m_spi, true));
        channel_config_set_read_increment(&cfg, true);
        channel_config_set_write_increment(&cfg, false);
    }

    int cur = 0;
    for (uint16_t iy = 0; iy < _h; iy += linesPerChunk)
    {
        uint16_t lines = MIN(linesPerChunk, static_cast<uint16_t>(_h - iy));
        uint8_t* dst = tgtBuffer[cur];
        for (uint16_t l = 0; l < lines; ++l)
        {
            size_t nSrcOffset = (static_cast<size_t>(_y + iy + l) * fWidth + _x) * storedPerPixel;
            if (palettized)
            {
                Framebuf::expandPixels(pSrcData8, static_cast<size_t>(_y + iy + l) * fWidth + _x, dst + static_cast<size_t>(l) * bytesPerLine, _w);
            }
            else
            {
                memcpy(dst + static_cast<size_t>(l) * bytesPerLine, &pSrcData8[nSrcOffset], bytesPerLine);
            }
        }
        size_t nBytes = static_cast<size_t>(lines) * bytesPerLine;
        if (dmaChan >= 0)
        {
            dma_channel_wait_for_finish_blocking(dmaChan); // previous chunk (other buffer)
            dma_channel_configure(dmaChan, &cfg, &spi_get_hw(m_spi)->dr, dst, nBytes, true);
            cur ^= 1;
        }
        else
        {
            spi_write_blocking(m_spi, dst, nBytes);
        }
    }
    if (dmaChan >= 0)
    {
        dma_channel_wait_for_finish_blocking(dmaChan);
        while (spi_get_hw(m_spi)->sr & SPI_SSPSR_BSY_BITS)
        {
            tight_loop_contents();
        }
        // Clear any RX overrun/FIFO residue from TX-only transfer
        spi_get_hw(m_spi)->icr = SPI_SSPICR_RORIC_BITS;
        while (spi_is_readable(m_spi))
        {
            (void)spi_get_hw(m_spi)->dr;
        }
    }
    cs_deselect();
}

void ILI_TFT::writeByte(uint8_t data)
{
    spi_write_blocking(m_spi, &data, 1);
}

void ILI_TFT::writeCmd(uint8_t cmd, uint8_t* data, size_t dataLen)
{
    cs_select();
    command_select();

    // spi write
    uint8_t commandBuffer[1];
    commandBuffer[0] = cmd;

    while (!spi_is_writable(m_spi))
    {
        sleep_us(1);
    }

    spi_write_blocking(m_spi, commandBuffer, 1);

    cs_deselect();

    // Write the data if any. Some commands won't take properly if we blast it all
    // at once so send individual bytes (this method is not used for framebuffer data,
    // which is sent in chunks).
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
    cs_select();
    data_select();

    spi_write_blocking(m_spi, data, dataLen);

    cs_deselect();
}

void ILI_TFT::sendFramebufferData(uint8_t* data, size_t dataLen)
{
    sendData(data, dataLen);
}


void ILI_TFT::cs_select() { gpio_put(m_cs, 0); } // Active low
void ILI_TFT::cs_deselect() { gpio_put(m_cs, 1); }
void ILI_TFT::command_select() { gpio_put(m_dc, 0); }
void ILI_TFT::data_select() { gpio_put(m_dc, 1); }

void ILI_TFT::resetHardware()
{
    gpio_put(m_rst, 1);
    delayMs(50);
    gpio_put(m_rst, 0);
    delayMs(50);
    gpio_put(m_rst, 1);
    delayMs(50);
}

void ILI_TFT::delayMs(unsigned int milliseconds)
{
    sleep_ms(milliseconds);
}

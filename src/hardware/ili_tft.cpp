/*
 * ILI TFT display driver class
 *
 * Supports ILI9341, ILI9488, ST7796 and the Pi ST7735S HAT.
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

#if defined(GPS_PLATFORM_PICO)
ILI934X::ILI934X(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation)
    : ILI_TFT(spi, miso, mosi, sck, cs, dc, rst, bl, rotation)
#else
ILI934X::ILI934X(ROTATION rotation)
    : ILI_TFT(rotation)
#endif
{
}

#if defined(GPS_PLATFORM_PICO)
ILI948X::ILI948X(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation)
    : ILI_TFT(spi, miso, mosi, sck, cs, dc, rst, bl, rotation)
#else
ILI948X::ILI948X(ROTATION rotation)
    : ILI_TFT(rotation)
#endif
{
}

#if defined(GPS_PLATFORM_PICO)
ST7796::ST7796(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation)
    : ILI_TFT(spi, miso, mosi, sck, cs, dc, rst, bl, rotation)
#else
ST7796::ST7796(ROTATION rotation)
    : ILI_TFT(rotation)
#endif
{
}

#if !defined(GPS_PLATFORM_PICO)
ST7735S_HAT::ST7735S_HAT(ROTATION rotation)
    : ILI_TFT(rotation)
{
}

void ST7735S_HAT::Initialize()
{
    ILI_TFT::Initialize();
    setHatRotation(m_rotation);
    initializeFramebuf(RGB565, true);
    Reset();

    writeCmd(0xb1, (uint8_t*)"\x01\x2c\x2d", 3);
    writeCmd(0xb2, (uint8_t*)"\x01\x2c\x2d", 3);
    writeCmd(0xb3, (uint8_t*)"\x01\x2c\x2d\x01\x2c\x2d", 6);
    writeCmd(0xb4, (uint8_t*)"\x07", 1);
    writeCmd(_PWCTRL1, (uint8_t*)"\xa2\x02\x84", 3);
    writeCmd(_PWCTRL2, (uint8_t*)"\xc5", 1);
    writeCmd(_PWCTRL3, (uint8_t*)"\x0a\x00", 2);
    writeCmd(0xc3, (uint8_t*)"\x8a\x2a", 2);
    writeCmd(0xc4, (uint8_t*)"\x8a\xee", 2);
    writeCmd(_VMCTRL1, (uint8_t*)"\x0e", 1);
    writeCmd(_PGAMCTRL, (uint8_t*)"\x0f\x1a\x0f\x18\x2f\x28\x20\x22\x1f\x1b\x23\x37\x00\x07\x02\x10", 16);
    writeCmd(_NGAMCTRL, (uint8_t*)"\x0f\x1b\x0f\x17\x33\x2c\x29\x2e\x30\x30\x39\x3f\x00\x07\x03\x10", 16);
    writeCmd(0xf0, (uint8_t*)"\x01", 1);
    writeCmd(0xf6, (uint8_t*)"\x00", 1);
    writeCmd(_COLMOD, (uint8_t*)"\x05", 1);
    writeCmd(_MADCTL, &m_madctl, 1);
    delayMs(200);
    writeCmd(_SLPOUT);
    delayMs(120);
    writeCmd(_DISPON);
}

void ST7735S_HAT::Reset()
{
    resetHardware();
}

void ST7735S_HAT::RotateClockwise()
{
    const auto next = static_cast<ROTATION>((m_rotation / 4) * 4 + (m_rotation + 3) % 4);
    setHatRotation(next);
    writeCmd(_MADCTL, &m_madctl, 1);
    m_rotation = next;
}

void ST7735S_HAT::setHatRotation(ROTATION rotation)
{
    setRotation(128, 128, rotation);
    // The panel's asymmetric row margin changes when the scan direction is reversed.
    const uint16_t rowOffset = (m_madctl & MADCTL_MY) ? 3 : 1;
    m_columnOffset = (m_madctl & MADCTL_MV) ? rowOffset : 2;
    m_rowOffset = (m_madctl & MADCTL_MV) ? 2 : rowOffset;
}

void ST7735S_HAT::sendData(uint8_t data)
{
    ILI_TFT::sendData(&data, 1);
}
#endif

void ILI934X::Initialize()
{
    ILI_TFT::Initialize();

    setRotation(ILI934X_HW_WIDTH, ILI934X_HW_HEIGHT, m_rotation); // Sets width, height and MADCTL value
    initializeFramebuf(DISPLAY_COLOUR_FORMAT, true);

    // Reset the display
    Reset();

    // Set the registers
    writeCmd(_RDDSDR, (uint8_t*)"\x03\x80\x02", 3);
    writeCmd(_PWCRTLB, (uint8_t*)"\x00\xc1\x30", 3);
    writeCmd(_PWRONCTRL, (uint8_t*)"\x64\x03\x12\x81", 4);
    writeCmd(_DTCTRLA, (uint8_t*)"\x85\x00\x78", 3);
    writeCmd(_PWCTRLA, (uint8_t*)"\x39\x2c\x00\x34\x02", 5);
    writeCmd(_PRCTRL, (uint8_t*)"\x20", 1);
    writeCmd(_DTCTRLB, (uint8_t*)"\x00\x00", 2);
    writeCmd(_PWCTRL1, (uint8_t*)"\x23", 1);
    writeCmd(_PWCTRL2, (uint8_t*)"\x10", 1);
    writeCmd(_VMCTRL1, (uint8_t*)"\x3e\x28", 2);
    writeCmd(_VMCTRL2, (uint8_t*)"\x86", 1);
    writeCmd(_MADCTL, &m_madctl, 1);
    uint8_t colmod = pixelSize() == 3 ? 0x66 : 0x55;
    writeCmd(_COLMOD, &colmod, 1);
    writeCmd(_FRMCTR1, (uint8_t*)"\x00\x18", 2);
    writeCmd(_DISCTRL, (uint8_t*)"\x08\x82\x27", 3);
    writeCmd(_ENA3G, (uint8_t*)"\x00", 1);
    writeCmd(_GAMSET, (uint8_t*)"\x01", 1);
    writeCmd(_PGAMCTRL, (uint8_t*)"\x0f\x31\x2b\x0c\x0e\x08\x4e\xf1\x37\x07\x10\x03\x0e\x09\x00", 15);
    writeCmd(_NGAMCTRL, (uint8_t*)"\x00\x0e\x14\x03\x11\x07\x31\xc1\x48\x08\x0f\x0c\x31\x36\x0f", 15);

    writeCmd(_SLPOUT);
    writeCmd(_DISPON);
}

void ILI948X::Initialize()
{
    ILI_TFT::Initialize();

    setRotation(ILI948X_HW_WIDTH, ILI948X_HW_HEIGHT, m_rotation); // Sets width, height and MADCTL value
    initializeFramebuf(DISPLAY_COLOUR_FORMAT, true);

    // Reset the display
    Reset();

    // Set the registers
#if !defined(GPS_PLATFORM_PICO) || defined(DISPLAY_PICO_RESTOUCH)
    writeCmd(_DSPINVON);
#else
    writeCmd(_DSPINVOFF);
#endif
    writeCmd(_PWCTRL3, (uint8_t*)"\x33", 1);
    writeCmd(_VMCTRL1, (uint8_t*)"\x00\x1e\x80", 3);
    writeCmd(_MADCTL, &m_madctl, 1);
    uint8_t colmod = pixelSize() == 3 ? 0x66 : 0x55;
    writeCmd(_COLMOD, &colmod, 1);
    writeCmd(_FRMCTR1, (uint8_t*)"\xb0", 1);
    writeCmd(_DISCTRL, (uint8_t*)"\x00\x02", 2);
    writeCmd(_PGAMCTRL, (uint8_t*)"\x00\x13\x18\x04\x0f\x06\x3a\x56\x4d\x03\x0a\x06\x30\x3e\x0f", 15);
    writeCmd(_NGAMCTRL, (uint8_t*)"\x00\x13\x18\x01\x11\x06\x38\x34\x4d\x06\x0d\x0b\x31\x37\x0f", 15);
    writeCmd(_SLPOUT);
    delayMs(50);
    writeCmd(_DISPON);
}

void ST7796::Initialize()
{
    ILI_TFT::Initialize();
    setRotation(ST7796_HW_WIDTH, ST7796_HW_HEIGHT, m_rotation); // Sets width, height and MADCTL value
    initializeFramebuf(DISPLAY_COLOUR_FORMAT, true);

    Reset();

    writeCmd(0x01); // Software reset
    delayMs(5);
    writeCmd(_SLPOUT); // Sleep exit
    delayMs(120);
    writeCmd(_CSCON, (uint8_t*)"\xC3", 1);
    writeCmd(_CSCON, (uint8_t*)"\x96", 1);
    writeCmd(_MADCTL, &m_madctl, 1);
    uint8_t colmod = pixelSize() == 3 ? 0x66 : 0x55;
    writeCmd(_COLMOD, &colmod, 1);
    writeCmd(_DISCTRL, (uint8_t*)"\x00\x02", 2);
    writeCmd(_DTCTRLA, (uint8_t*)"\x40\x8A\x00\x00\x29\x19\xA5\x33", 8);
    writeCmd(_PWCTRL3);
    writeCmd(_VMCTRL1, (uint8_t*)"\x24", 1);
    writeCmd(_PGAMCTRL, (uint8_t*)"\xF0\x09\x13\x12\x12\x2B\x3C\x44\x4B\x1B\x18\x17\x1D\x21", 14);
    writeCmd(_NGAMCTRL, (uint8_t*)"\xF0\x09\x13\x0C\x0D\x27\x3B\x44\x4D\x0B\x17\x17\x1D\x21", 14);
    writeCmd(_CSCON, (uint8_t*)"\x3C", 1);
    writeCmd(_CSCON, (uint8_t*)"\x69", 1);
    writeCmd(_SLPOUT);
    delayMs(50);
    writeCmd(_DISPON);
}

void ILI934X::Reset()
{
    resetHardware();
}

void ILI934X::sendData(uint8_t data)
{
    ILI_TFT::sendData(&data, 1);
}

void ILI948X::Reset()
{
    resetHardware();
}

void ILI948X::sendData(uint8_t data)
{
    ILI_TFT::sendData(&data, 1);
}

void ST7796::Reset()
{
    resetHardware();
}

void ST7796::sendData(uint8_t data)
{
    ILI_TFT::sendData(&data, 1);
}

void ILI_TFT::setRotation(uint16_t screenWidth, uint16_t screenHeight, ROTATION rotation)
{
    m_madctl &= ~(MADCTL_MX | MADCTL_MY | MADCTL_MV);
    switch (rotation)
    {
    case R0DEG:
        m_madctl |= MADCTL_MX;
        m_dispWidth  = screenWidth;
        m_dispHeight = screenHeight;
        break;
    case R90DEG:
        m_madctl |= MADCTL_MV;
        m_dispWidth  = screenHeight;
        m_dispHeight = screenWidth;
        break;
    case R180DEG:
        m_madctl |= MADCTL_MY;
        m_dispWidth  = screenWidth;
        m_dispHeight = screenHeight;
        break;
    case R270DEG:
        m_madctl |= (MADCTL_MY | MADCTL_MX | MADCTL_MV);
        m_dispWidth  = screenHeight;
        m_dispHeight = screenWidth;
        break;
    case MIRRORED0DEG:
        m_madctl |= MADCTL_MY | MADCTL_MX;
        m_dispWidth  = screenWidth;
        m_dispHeight = screenHeight;
        break;
    case MIRRORED90DEG:
        m_madctl |= (MADCTL_MX | MADCTL_MV);
        m_dispWidth  = screenHeight;
        m_dispHeight = screenWidth;
        break;
    case MIRRORED180DEG:
        m_dispWidth  = screenWidth;
        m_dispHeight = screenHeight;
        break;
    case MIRRORED270DEG:
        m_madctl |= (MADCTL_MY | MADCTL_MV);
        m_dispWidth  = screenHeight;
        m_dispHeight = screenWidth;
        break;
    }
}

void ILI_TFT::writeBlock(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint8_t* data, size_t dataLen)
{
    uint16_t buffer[2];
    uint8_t* pBuffer = reinterpret_cast<uint8_t*>(buffer);

    buffer[0] = __builtin_bswap16(x0 + m_columnOffset);
    buffer[1] = __builtin_bswap16(x1 + m_columnOffset);

    writeCmd(_CASET, pBuffer, 4);

    buffer[0] = __builtin_bswap16(y0 + m_rowOffset);
    buffer[1] = __builtin_bswap16(y1 + m_rowOffset);

    writeCmd(_PASET, pBuffer, 4);

    writeCmd(_RAMWR);
    if (data && dataLen)
    {
        sendData(data, dataLen);
    }
}

/*
 * ILI TFT display driver shared by Raspberry Pi and Pico
 *
 * Supports ILI9341, ILI9488, ST7796 and the Pi ST7735S HAT.
 * GPIO and SPI access are implemented separately for each platform.
 *
 * Adapted from original Pi implementation to inherit from Display abstraction.
 * (c) 2024-2026 Erik Tkal
 *
 * Modified from Darren Horrocks ILI934X version to fix command/data/select timing,
 * as well as removing the GFXFont support.
 * Modified to inherit from Display abstraction.
 *
 * Notes:
 *   1) To use framebuf, set portrait mode, i.e. width = 240, height = 320 for ILI934X,
 *      width = 320, height = 480 for ILI948X and ST7796, then rotate appropriately, e.g. 270 degrees.
 *      Let the framebuf return its width and height for content calculation purposes.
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

#pragma once

#include <memory>
#include "display/display.h"

#if defined(GPS_PLATFORM_PICO)
#include "hardware/spi.h"
#else
class PiGpio;
class PiSpi;
#endif

#define _MAX_CHUNK_SIZE 4096

// ILI TFT commands
#define _RDDSDR          0x0f // Read Display Self-Diagnostic Result
#define _SLPOUT          0x11 // Sleep Out
#define _GAMSET          0x26 // Gamma Set
#define _DISPOFF         0x28 // Display Off
#define _DISPON          0x29 // Display On
#define _CASET           0x2a // Column Address Set
#define _PASET           0x2b // Page Address Set
#define _RAMWR           0x2c // Memory Write
#define _RAMRD           0x2e // Memory Read
#define _MADCTL          0x36 // Memory Access Control
#define _VSCRSADD        0x37 // Vertical Scrolling Start Address
#define _COLMOD          0x3a // Pixel Color Mode Set
#define _PWCTRLA         0xcb // Power Control A
#define _PWCRTLB         0xcf // Power Control B
#define _DTCTRLA         0xe8 // Driver Timing Control A
#define _DTCTRLB         0xea // Driver Timing Control B
#define _PWRONCTRL       0xed // Power on Sequence Control
#define _PRCTRL          0xf7 // Pump Ratio Control
#define _PWCTRL1         0xc0 // Power Control 1
#define _PWCTRL2         0xc1 // Power Control 2
#define _PWCTRL3         0xc2 // Power Control 3
#define _VMCTRL1         0xc5 // VCOM Control 1
#define _VMCTRL2         0xc7 // VCOM Control 2
#define _FRMCTR1         0xb1 // Frame Rate Control 1
#define _DISCTRL         0xb6 // Display Function Control
#define _ENA3G           0xf2 // Enable 3G
#define _PGAMCTRL        0xe0 // Positive Gamma Control
#define _NGAMCTRL        0xe1 // Negative Gamma Control
#define _DSPINVON        0x21 // Display Inversion On
#define _DSPINVOFF       0x20 // Display Inversion Off
#define _CSCON           0xf0 // Command Set Control for ST7796

#define MADCTL_MY        0x80 ///< Bottom to top
#define MADCTL_MX        0x40 ///< Right to left
#define MADCTL_MV        0x20 ///< Reverse Mode
#define MADCTL_ML        0x10 ///< LCD refresh Bottom to top
#define MADCTL_MH        0x04 ///< LCD refresh right to left

#define MADCTL_RGB       0x00 ///< Red-Green-Blue pixel order
#define MADCTL_BGR       0x08 ///< Blue-Green-Red pixel order

#define COLOUR_ORDER_RGB MADCTL_RGB
#define COLOUR_ORDER_BGR MADCTL_BGR

#if !defined(DISPLAY_COLOUR_ORDER)
#define DISPLAY_COLOUR_ORDER COLOUR_ORDER_BGR
#endif

#define ILI934X_HW_WIDTH  240
#define ILI934X_HW_HEIGHT 320
#define ILI948X_HW_WIDTH  320
#define ILI948X_HW_HEIGHT 480
#define ST7796_HW_WIDTH   320
#define ST7796_HW_HEIGHT  480

#if defined(DISPLAY_ST7735S_HAT)
// Waveshare 128x128 ST7735S HAT button - use GPIO as ID
#define BUTTON_KEY1       21
#define BUTTON_KEY2       20
#define BUTTON_KEY3       16
#define BUTTON_UP         6
#define BUTTON_DOWN       19
#define BUTTON_LEFT       5
#define BUTTON_RIGHT      26
#define BUTTON_SELECT     13
#endif

// Base ILI TFT class
class ILI_TFT : public Display
{
public:
    typedef std::shared_ptr<ILI_TFT> Shared;

#if defined(GPS_PLATFORM_PICO)
    ILI_TFT(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation = R0DEG);
#else
    ILI_TFT(ROTATION rotation = R0DEG);
#endif
    virtual ~ILI_TFT();

    void Initialize() override;
    void Show() override;
#if !defined(GPS_PLATFORM_PICO)
    void Stop();
#endif
    uint RecommendedFontSize() const override
    {
        auto shorterSide = ShorterSide();
        if (shorterSide >= 320)
            return 18;
        if (shorterSide >= 240)
            return 14;
        return 12;
    }

#if defined(GPS_PLATFORM_PICO)
    virtual void Reset() = 0;
#else
    void Reset() override = 0;
#endif
    void Show(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

    static inline uint16_t Colour565(uint8_t r, uint8_t g, uint8_t b)
    {
        return (((r >> 3) & 0x1f) << 11) | (((g >> 2) & 0x3f) << 5) | ((b >> 3) & 0x1f);
    }

protected:
    void command_select();
    void data_select();
    void resetHardware();
    static void delayMs(unsigned int milliseconds);

    virtual void sendData(uint8_t data) = 0;

#if !defined(GPS_PLATFORM_PICO)
    void spi_write_blocking(uint8_t* tx_buffer, uint8_t* rx_buffer, size_t len);
#endif
    void writeByte(uint8_t data);
    void writeCmd(uint8_t cmd, uint8_t* data = NULL, size_t dataLen = 0);
    void sendData(uint8_t* data, size_t dataLen = 0);
#if defined(GPS_PLATFORM_PICO)
    virtual void sendFramebufferData(uint8_t* data, size_t dataLen = 0);
    void cs_select();
    void cs_deselect();
#endif
    void writeBlock(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint8_t* data = NULL, size_t dataLen = 0);
    void setRotation(uint16_t screenWidth, uint16_t screenHeight, ROTATION rotation = R0DEG);

protected:
    // Hardware pins and platform-specific SPI state
#if defined(GPS_PLATFORM_PICO)
    spi_inst_t* m_spi;
    uint m_miso;
    uint m_mosi;
    uint m_sck;
    uint m_cs;
    uint m_dc;
    uint m_rst;
    uint m_bl;
#else
    std::unique_ptr<PiSpi> m_spi;
    std::unique_ptr<PiGpio> m_dcLine;
    std::unique_ptr<PiGpio> m_rstLine;
    std::unique_ptr<PiGpio> m_ledLine;
    uint8_t m_led;
    uint8_t m_dc;
    uint8_t m_rst;
#endif
    // Display properties
    uint8_t m_madctl;
    ROTATION m_rotation;
    uint16_t m_columnOffset = 0;
    uint16_t m_rowOffset    = 0;
};

// ILI934X-specific TFT class
class ILI934X : public ILI_TFT
{
public:
#if defined(GPS_PLATFORM_PICO)
    ILI934X(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation = R0DEG);
#else
    ILI934X(ROTATION rotation = R0DEG);
#endif
    virtual ~ILI934X() = default;

    void Initialize() override;
    void Reset() override;

private:
    void sendData(uint8_t data) override;
};

// ILI948X-specific TFT class
class ILI948X : public ILI_TFT
{
public:
#if defined(GPS_PLATFORM_PICO)
    ILI948X(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation = R0DEG);
#else
    ILI948X(ROTATION rotation = R0DEG);
#endif
    virtual ~ILI948X() = default;

    void Initialize() override;
    void Reset() override;

private:
    void sendData(uint8_t data) override;
};

// ST7796-specific TFT class
class ST7796 : public ILI_TFT
{
public:
#if defined(GPS_PLATFORM_PICO)
    ST7796(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation = R0DEG);
#else
    ST7796(ROTATION rotation = R0DEG);
#endif
    virtual ~ST7796() = default;

    void Initialize() override;
    void Reset() override;

private:
    void sendData(uint8_t data) override;
};

#if !defined(GPS_PLATFORM_PICO)
// Waveshare 1.44-inch LCD HAT
class ST7735S_HAT : public ILI_TFT
{
public:
    ST7735S_HAT(ROTATION rotation = R0DEG);
    void Initialize() override;
    void Reset() override;
    void RotateClockwise();

private:
    void setHatRotation(ROTATION rotation);
    void sendData(uint8_t data) override;
};
#endif

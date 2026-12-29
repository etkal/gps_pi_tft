/*
 * Display device base class - platform independent abstraction
 *
 * Adapted from RP2040 Pico version
 * (c) 2026 Erik Tkal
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

#pragma once

#include <memory>
#include <cstdint>
#include <list>
#include <functional>

#include "framebuf.h"

enum ROTATION
{
    R0DEG,
    R90DEG,
    R180DEG,
    R270DEG,
    MIRRORED0DEG,
    MIRRORED90DEG,
    MIRRORED180DEG,
    MIRRORED270DEG
};

enum QUADRANT
{
    FULL_FRAME,
    LEFT_HALF,
    RIGHT_HALF,
    UPPER_HALF,
    LOWER_HALF,
    UPPER_LEFT,
    LOWER_LEFT,
    UPPER_RIGHT,
    LOWER_RIGHT
};

class Display : public std::enable_shared_from_this<Display>, public Framebuf
{
public:
    typedef std::shared_ptr<Display> Shared;

    Display(uint16_t dispWidth, uint16_t dispHeight)
        : m_dispWidth(dispWidth),
          m_dispHeight(dispHeight)
    {
    }
    Display() = delete;
    Display(const Display&) = delete;
    Display& operator=(const Display&) = delete;

    virtual ~Display() = default;

    virtual void Initialize() = 0;
    virtual void Reset() {}
    virtual void Clear();
    virtual void Show() = 0;
    virtual unsigned int RecommendedFontSize() const = 0;

    void SetQuadrant(QUADRANT eQuadrant);
    std::list<QUADRANT> GetQuadrants();
    void DoQuadrants(const std::function<void()>& drawAction);

    uint16_t Width()
    {
        return m_dispWidth;
    }
    uint16_t Height()
    {
        return m_dispHeight;
    }

    bool Landscape() const
    {
        return m_dispWidth >= m_dispHeight;
    }
    bool Portrait() const
    {
        return !Landscape();
    }
    uint16_t ShorterSide() const
    {
        return (m_dispWidth < m_dispHeight) ? m_dispWidth : m_dispHeight;
    }

    static inline uint16_t Colour565(uint8_t r, uint8_t g, uint8_t b)
    {
        return (((r >> 3) & 0x1f) << 11) | (((g >> 2) & 0x3f) << 5) | ((b >> 3) & 0x1f);
    }

protected:
    void initializeFramebuf(ePixelFormat eFormat = DISPLAY_COLOUR_FORMAT, bool bReverseBytes = false);

    uint16_t m_dispWidth;
    uint16_t m_dispHeight;

    uint16_t m_nQuadrants;
    std::list<QUADRANT> quadrantList;
    QUADRANT m_eQuadrant;
};

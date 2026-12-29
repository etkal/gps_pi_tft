#ifdef NDEBUG
#undef NDEBUG
#endif

#include "display/display.h"

#include <cassert>
#include <cstdint>

class TestDisplay : public Display
{
public:
    TestDisplay() : Display(6, 4)
    {
        m_nQuadrants = 2;
    }

    void Initialize() override { initializeFramebuf(RGB565, false); }
    void Show() override { ++shows; }
    uint RecommendedFontSize() const override { return 8; }

    int shows = 0;
};

class TestFramebuf : public Framebuf
{
public:
    using Framebuf::buffer;
    using Framebuf::expandPixels;
    using Framebuf::SetOffset;
};

int main()
{
    TestFramebuf frame;
    for (auto format : {RGB565, RGB666, RGB565_BYTE, RGB666_BYTE, RGB565_NIBBLE, RGB666_NIBBLE})
    {
        frame.Initialize(3, 2, format, true, 5);
        frame.Fill(COLOUR_BLACK);
        frame.SetPixel(0, 0, COLOUR_RED);
        frame.SetPixel(2, 1, COLOUR_LIME);
        assert(frame.GetPixel(0, 0) == COLOUR_RED);
        assert(frame.GetPixel(2, 1) == COLOUR_LIME);
        assert(frame.GetPixel(1, 1) == COLOUR_BLACK);
        if (format == RGB565_BYTE || format == RGB565_NIBBLE ||
            format == RGB666_BYTE || format == RGB666_NIBBLE)
        {
            uint8_t expanded[3] = {};
            frame.expandPixels(static_cast<const uint8_t*>(frame.buffer()), 7, expanded, 1);
            if (format == RGB565_BYTE || format == RGB565_NIBBLE)
            {
                assert(expanded[0] == 0x07 && expanded[1] == 0xe0);
            }
            else
            {
                assert(expanded[0] == 0 && expanded[1] == 0xfc && expanded[2] == 0);
            }
        }
    }

    frame.Initialize(16, 16, RGB565);
    frame.Fill(COLOUR_BLACK);
    frame.Text("A", 0, 0, COLOUR_WHITE, 2);
    bool foundGlyph = false;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            foundGlyph |= frame.GetPixel(x, y) == COLOUR_WHITE;
    assert(foundGlyph);

    TestDisplay display;
    display.Initialize();
    display.SetQuadrant(RIGHT_HALF);
    display.SetPixel(3, 0, COLOUR_RED);
    assert(display.GetPixel(3, 0) == COLOUR_RED);
    assert(display.GetPixel(0, 0) == COLOUR_BLACK);
    display.Clear();
    assert(display.shows == 2);
}

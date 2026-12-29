#ifdef NDEBUG
#undef NDEBUG
#endif

#include "hardware/ili_tft.h"
#include "hardware/pi/io.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

struct Command
{
    uint8_t code;
    std::vector<uint8_t> data;
    bool operator==(const Command&) const = default;
};

static bool dataMode = false;
static std::vector<Command> commands;
static std::vector<std::pair<unsigned, unsigned>> gpioWrites;
static std::vector<unsigned> configuredPins;
static unsigned spiChannel;
static unsigned spiSpeed;
static unsigned spiFlags;

PiGpio::PiGpio(unsigned pin, Direction, bool initial) : m_pin(pin)
{
    configuredPins.push_back(pin);
    if (initial)
        gpioWrites.emplace_back(pin, 1);
}
PiGpio::~PiGpio() = default;
void PiGpio::Write(bool value)
{
    gpioWrites.emplace_back(m_pin, value);
    if (m_pin == TFT_DC_GPIO)
        dataMode = value != 0;
}
PiSpi::PiSpi(unsigned channel, unsigned speed, unsigned flags, bool) : m_speed(speed)
{
    spiChannel = channel;
    spiSpeed = speed;
    spiFlags = flags;
}
PiSpi::~PiSpi() = default;
void PiSpi::Write(const uint8_t* data, size_t length)
{
    if (!dataMode)
        commands.push_back({static_cast<uint8_t>(data[0]), {}});
    else
        commands.back().data.insert(commands.back().data.end(), data, data + length);
}

int main()
{
    ST7735S_HAT display(MIRRORED90DEG);
    display.Initialize();
    assert(display.Width() == 128 && display.Height() == 128);
    assert((configuredPins == std::vector<unsigned>{25, 27, 24}));
    assert(spiChannel == 0 && spiSpeed == 9000000 && spiFlags == 0);
    assert(std::find(gpioWrites.begin(), gpioWrites.end(), std::pair<unsigned, unsigned>{24, 1}) != gpioWrites.end());
    std::vector<unsigned> resetValues;
    for (const auto& [pin, value] : gpioWrites)
        if (pin == 27)
            resetValues.push_back(value);
    assert((resetValues == std::vector<unsigned>{1, 0, 1}));
    assert((commands == std::vector<Command>{
        {0xb1, {0x01, 0x2c, 0x2d}},
        {0xb2, {0x01, 0x2c, 0x2d}},
        {0xb3, {0x01, 0x2c, 0x2d, 0x01, 0x2c, 0x2d}},
        {0xb4, {0x07}},
        {_PWCTRL1, {0xa2, 0x02, 0x84}},
        {_PWCTRL2, {0xc5}},
        {_PWCTRL3, {0x0a, 0x00}},
        {0xc3, {0x8a, 0x2a}},
        {0xc4, {0x8a, 0xee}},
        {_VMCTRL1, {0x0e}},
        {_PGAMCTRL, {0x0f, 0x1a, 0x0f, 0x18, 0x2f, 0x28, 0x20, 0x22, 0x1f, 0x1b, 0x23, 0x37, 0x00, 0x07, 0x02, 0x10}},
        {_NGAMCTRL, {0x0f, 0x1b, 0x0f, 0x17, 0x33, 0x2c, 0x29, 0x2e, 0x30, 0x30, 0x39, 0x3f, 0x00, 0x07, 0x03, 0x10}},
        {0xf0, {0x01}},
        {0xf6, {0x00}},
        {_COLMOD, {0x05}},
        {_MADCTL, {MADCTL_BGR | MADCTL_MX | MADCTL_MV}},
        {_SLPOUT, {}},
        {_DISPON, {}},
    }));

    display.SetQuadrant(UPPER_LEFT);
    display.SetPixel(0, 0, COLOUR_RED);
    display.SetPixel(1, 0, COLOUR_LIME);
    commands.clear();
    display.Show(0, 0, 2, 1);
    assert((commands == std::vector<Command>{
        {_CASET, {0, 1, 0, 2}},
        {_PASET, {0, 2, 0, 2}},
        {_RAMWR, {0xf8, 0x00, 0x07, 0xe0}},
    }));

    display.SetQuadrant(LOWER_RIGHT);
    display.SetPixel(127, 127, COLOUR_BLUE);
    commands.clear();
    display.Show(63, 63, 1, 1);
    assert((commands == std::vector<Command>{
        {_CASET, {0, 128, 0, 128}},
        {_PASET, {0, 129, 0, 129}},
        {_RAMWR, {0x00, 0x1f}},
    }));

    struct RotationWindow
    {
        uint8_t madctl;
        uint8_t xOffset;
        uint8_t yOffset;
    };
    const std::vector<RotationWindow> rotations = {
        {MADCTL_BGR | MADCTL_MY | MADCTL_MX, 2, 3},
        {MADCTL_BGR | MADCTL_MY | MADCTL_MV, 3, 2},
        {MADCTL_BGR, 2, 1},
        {MADCTL_BGR | MADCTL_MX | MADCTL_MV, 1, 2},
    };
    for (const auto& rotation : rotations)
    {
        commands.clear();
        display.RotateClockwise();
        assert((commands == std::vector<Command>{{_MADCTL, {rotation.madctl}}}));
        assert(display.Width() == 128 && display.Height() == 128);

        const uint8_t xOffset = rotation.xOffset;
        const uint8_t yOffset = rotation.yOffset;
        display.SetQuadrant(UPPER_LEFT);
        commands.clear();
        display.Show(0, 0, 1, 1);
        assert(commands.size() == 3);
        assert(commands[0] == (Command{_CASET, {0, xOffset, 0, xOffset}}));
        assert(commands[1] == (Command{_PASET, {0, yOffset, 0, yOffset}}));
        display.SetQuadrant(LOWER_RIGHT);
        commands.clear();
        display.Show(63, 63, 1, 1);
        assert(commands.size() == 3);
        const uint8_t xEnd = 127 + xOffset;
        const uint8_t yEnd = 127 + yOffset;
        assert(commands[0] == (Command{_CASET, {0, xEnd, 0, xEnd}}));
        assert(commands[1] == (Command{_PASET, {0, yEnd, 0, yEnd}}));
    }
    assert((configuredPins == std::vector<unsigned>{25, 27, 24}));
    assert(spiChannel == 0 && spiSpeed == 9000000 && spiFlags == 0);

    display.Stop();
    assert(std::find(gpioWrites.begin(), gpioWrites.end(), std::pair<unsigned, unsigned>{24, 0}) != gpioWrites.end());

    ST7735S_HAT unmirrored(R0DEG);
    unmirrored.Initialize();
    unmirrored.SetQuadrant(UPPER_LEFT);
    commands.clear();
    unmirrored.Show(0, 0, 1, 1);
    assert(commands.size() == 3);
    assert(commands[0] == (Command{_CASET, {0, 2, 0, 2}}));
    assert(commands[1] == (Command{_PASET, {0, 1, 0, 1}}));
    commands.clear();
    unmirrored.RotateClockwise();
    assert((commands == std::vector<Command>{{_MADCTL, {MADCTL_BGR | MADCTL_MY | MADCTL_MX | MADCTL_MV}}}));
}

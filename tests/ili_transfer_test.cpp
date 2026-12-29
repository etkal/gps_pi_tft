#ifdef NDEBUG
#undef NDEBUG
#endif

#include "hardware/ili_tft.h"
#include "hardware/pi/io.h"

#include <cassert>
#include <cstdint>
#include <vector>

static bool dataMode = false;
static uint8_t command = 0;
static uint8_t colmod = 0;
static std::vector<std::vector<uint8_t>> writes;
struct Command
{
    uint8_t code;
    std::vector<uint8_t> data;
    bool operator==(const Command&) const = default;
};
static std::vector<Command> commands;
static std::vector<unsigned> resets;

PiGpio::PiGpio(unsigned pin, Direction, bool) : m_pin(pin) {}
PiGpio::~PiGpio() = default;
void PiGpio::Write(bool value)
{
    if (m_pin == TFT_DC_GPIO)
        dataMode = value != 0;
    if (m_pin == TFT_RST_GPIO)
        resets.push_back(value);
}
PiSpi::PiSpi(unsigned, unsigned speed, unsigned, bool) : m_speed(speed) {}
PiSpi::~PiSpi() = default;
void PiSpi::Write(const uint8_t* data, size_t length)
{
    if (!dataMode && length == 1)
    {
        command = static_cast<uint8_t>(data[0]);
        commands.push_back({command, {}});
    }
    else if (dataMode && command == _COLMOD && length == 1)
        colmod = static_cast<uint8_t>(data[0]);
    if (dataMode && !commands.empty())
        commands.back().data.insert(commands.back().data.end(), data, data + length);
    if (dataMode && length > 1)
        writes.emplace_back(data, data + length);
}

int main()
{
    ILI934X display(R270DEG);
    display.Initialize();
    display.SetQuadrant(UPPER_RIGHT);
    display.SetPixel(160, 0, COLOUR_RED);
    display.SetPixel(161, 0, COLOUR_LIME);

    writes.clear();
    display.Show(0, 0, 2, 1);
    const bool rgb666 = DISPLAY_COLOUR_FORMAT == RGB666 ||
                        DISPLAY_COLOUR_FORMAT == RGB666_BYTE ||
                        DISPLAY_COLOUR_FORMAT == RGB666_NIBBLE;
    assert(colmod == (rgb666 ? 0x66 : 0x55));
    const std::vector<uint8_t> expected = rgb666
        ? std::vector<uint8_t>{0xf8, 0x00, 0x00, 0x00, 0xfc, 0x00}
        : std::vector<uint8_t>{0xf8, 0x00, 0x07, 0xe0};
    assert(writes.size() == 1 && writes[0] == expected);

    writes.clear();
    display.Show();
    size_t bytes = 0;
    for (const auto& write : writes)
    {
        assert(write.size() <= _MAX_CHUNK_SIZE);
        bytes += write.size();
    }
    assert(bytes == 160 * 120 * (rgb666 ? 3 : 2));

    commands.clear();
    resets.clear();
    ST7796 st7796(R270DEG);
    st7796.Initialize();
    assert(st7796.Width() == 480 && st7796.Height() == 320);
    assert((resets == std::vector<unsigned>{1, 0, 1}));
    const std::vector<Command> expectedInit = {
        {0x01, {}},
        {_SLPOUT, {}},
        {_CSCON, {0xc3}},
        {_CSCON, {0x96}},
        {_MADCTL, {static_cast<uint8_t>(DISPLAY_COLOUR_ORDER | MADCTL_MY | MADCTL_MX | MADCTL_MV)}},
        {_COLMOD, {static_cast<uint8_t>(rgb666 ? 0x66 : 0x55)}},
        {_DISCTRL, {0x00, 0x02}},
        {_DTCTRLA, {0x40, 0x8a, 0x00, 0x00, 0x29, 0x19, 0xa5, 0x33}},
        {_PWCTRL3, {}},
        {_VMCTRL1, {0x24}},
        {_PGAMCTRL, {0xf0, 0x09, 0x13, 0x12, 0x12, 0x2b, 0x3c, 0x44, 0x4b, 0x1b, 0x18, 0x17, 0x1d, 0x21}},
        {_NGAMCTRL, {0xf0, 0x09, 0x13, 0x0c, 0x0d, 0x27, 0x3b, 0x44, 0x4d, 0x0b, 0x17, 0x17, 0x1d, 0x21}},
        {_CSCON, {0x3c}},
        {_CSCON, {0x69}},
        {_SLPOUT, {}},
        {_DISPON, {}},
    };
    assert(commands == expectedInit);

    st7796.SetQuadrant(UPPER_RIGHT);
    st7796.SetPixel(240, 0, COLOUR_RED);
    st7796.SetPixel(241, 0, COLOUR_LIME);
    commands.clear();
    writes.clear();
    st7796.Show(0, 0, 2, 1);
    assert((commands == std::vector<Command>{
        {_CASET, {0x00, 0xf0, 0x00, 0xf1}},
        {_PASET, {0x00, 0x00, 0x00, 0x00}},
        {_RAMWR, expected},
    }));
    assert(writes.size() == 1 && writes[0] == expected);

    commands.clear();
    ST7796 portrait(R0DEG);
    portrait.Initialize();
    assert(portrait.Width() == 320 && portrait.Height() == 480);
    assert((commands[4] == Command{_MADCTL, {static_cast<uint8_t>(DISPLAY_COLOUR_ORDER | MADCTL_MX)}}));
}

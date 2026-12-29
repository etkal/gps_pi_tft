#ifdef NDEBUG
#undef NDEBUG
#endif

#include "hardware/ili_tft.h"

#include <cassert>
#include <cstdlib>
#include <vector>

struct Command
{
    uint8_t code;
    std::vector<uint8_t> data;
};

static std::vector<Command> commands;
static unsigned resetCount = 0;

ILI_TFT::ILI_TFT(spi_inst_t* spi, uint miso, uint mosi, uint sck, uint cs, uint dc, uint rst, uint bl, ROTATION rotation)
    : Display(0, 0), m_spi(spi), m_miso(miso), m_mosi(mosi), m_sck(sck), m_cs(cs),
      m_dc(dc), m_rst(rst), m_bl(bl), m_madctl(DISPLAY_COLOUR_ORDER), m_rotation(rotation)
{
    m_nQuadrants = 4;
    m_eQuadrant = FULL_FRAME;
}

ILI_TFT::~ILI_TFT() = default;
void ILI_TFT::Initialize() {}
void ILI_TFT::Show() {}
void ILI_TFT::resetHardware() { ++resetCount; }
void ILI_TFT::delayMs(unsigned int) {}
void ILI_TFT::sendData(uint8_t*, size_t) {}
void ILI_TFT::sendFramebufferData(uint8_t*, size_t) {}
void ILI_TFT::writeCmd(uint8_t cmd, uint8_t* data, size_t length)
{
    commands.push_back({cmd, {}});
    if (data)
        commands.back().data.assign(data, data + length);
}

static const Command& findCommand(uint8_t code)
{
    for (const auto& command : commands)
        if (command.code == code)
            return command;
    assert(false);
    std::abort();
}

int main()
{
    ILI948X display(nullptr, 0, 0, 0, 0, 0, 0, 0, R270DEG);
    display.Initialize();
    assert(resetCount == 1);
    assert(display.Width() == 480 && display.Height() == 320);
#if defined(DISPLAY_PICO_RESTOUCH)
    assert(commands.front().code == _DSPINVON);
#else
    assert(commands.front().code == _DSPINVOFF);
#endif
    const uint8_t expectedFormat = DISPLAY_COLOUR_FORMAT == RGB666_BYTE ? 0x66 : 0x55;
    assert((findCommand(_COLMOD).data == std::vector<uint8_t>{expectedFormat}));
    assert((findCommand(_MADCTL).data == std::vector<uint8_t>{MADCTL_BGR | MADCTL_MY | MADCTL_MX | MADCTL_MV}));

    commands.clear();
    ILI934X ili934x(nullptr, 0, 0, 0, 0, 0, 0, 0, R0DEG);
    ili934x.Initialize();
    assert(resetCount == 2 && ili934x.Width() == 240 && ili934x.Height() == 320);
    assert((findCommand(_COLMOD).data == std::vector<uint8_t>{expectedFormat}));

    commands.clear();
    ST7796 st7796(nullptr, 0, 0, 0, 0, 0, 0, 0, R0DEG);
    st7796.Initialize();
    assert(resetCount == 3 && st7796.Width() == 320 && st7796.Height() == 480);
    assert(commands.front().code == 0x01);
    assert((findCommand(_CSCON).data == std::vector<uint8_t>{0xc3}));
    assert((findCommand(_COLMOD).data == std::vector<uint8_t>{expectedFormat}));
    assert(commands.back().code == _DISPON);
}

#ifdef NDEBUG
#undef NDEBUG
#endif

#include "gps_tft.h"
#include "font/font_factory.h"
#if defined(DISPLAY_ST7735S_HAT)
#include "hardware/ili_tft.h"
#include "hardware/pi/io.h"
constexpr uint testButtonPin = BUTTON_KEY1;
#else
constexpr uint testButtonPin = 21;
#endif

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <fcntl.h>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#if defined(DISPLAY_ST7735S_HAT)
namespace
{
bool dataMode = false;
uint8_t lastCommand = 0;
std::vector<uint8_t> rotationCommands;
size_t framebufferBytes = 0;
unsigned spiOpens = 0;
}

PiGpio::PiGpio(unsigned pin, Direction, bool) : m_pin(pin) {}
PiGpio::~PiGpio() = default;
void PiGpio::Write(bool value)
{
    if (m_pin == TFT_DC_GPIO)
        dataMode = value;
}
PiSpi::PiSpi(unsigned, unsigned speed, unsigned, bool) : m_speed(speed) { ++spiOpens; }
PiSpi::~PiSpi() = default;
void PiSpi::Write(const uint8_t* data, size_t length)
{
    if (!dataMode && length == 1)
        lastCommand = data[0];
    else if (dataMode && lastCommand == _MADCTL && length == 1)
        rotationCommands.push_back(data[0]);
    else if (dataMode && lastCommand == _RAMWR)
        framebufferBytes += length;
}
#endif

class TestDisplay : public Display
{
public:
    TestDisplay(unsigned w = 320, unsigned h = 240) : Display(w, h), pixels(w * h) { m_nQuadrants = 4; }
    void Initialize() override { initializeFramebuf(RGB565); }
    uint RecommendedFontSize() const override { return ShorterSide() <= 128 ? 12 : 14; }
    void Show() override
    {
        ++shows;
        const auto xOffset = GetXOffset();
        const auto yOffset = GetYOffset();
        for (int y = 0; y < height(); ++y)
            for (int x = 0; x < width(); ++x)
                pixels[(y + yOffset) * Width() + x + xOffset] = GetPixel(x + xOffset, y + yOffset);
        if (shows == 4 || shows == 8)
            startupFrames.push_back(pixels);
    }

    size_t litPixels(int x1, int y1, int x2, int y2) const
    {
        size_t count = 0;
        for (int y = y1; y < y2; ++y)
            for (int x = x1; x < x2; ++x)
                count += pixels[y * m_dispWidth + x] != COLOUR_BLACK;
        return count;
    }

    bool hasText(int x, int y, const std::string& text, int fontHeight) const
    {
        const auto* font = get_terminus_font(fontHeight);
        Framebuf expected;
        expected.Initialize(m_dispWidth, m_dispHeight, RGB565);
        expected.Fill(COLOUR_BLACK);
        expected.Text(text.c_str(), x, y, COLOUR_WHITE, *font);
        bool lit = false;
        for (int row = y; row < y + font->height; ++row)
            for (int col = x; col < x + static_cast<int>(text.size() * font->width); ++col)
            {
                const auto pixel = expected.GetPixel(col, row);
                lit |= pixel == COLOUR_WHITE;
                if (pixels[row * m_dispWidth + col] != pixel)
                    return false;
            }
        return lit;
    }

    bool hasStartupText(size_t frame, int x, int y, const std::string& text,
                        uint16_t foreground, uint16_t background, int fontHeight) const
    {
        const auto* font = get_terminus_font(fontHeight);
        Framebuf expected;
        expected.Initialize(m_dispWidth, m_dispHeight, RGB565);
        expected.Fill(background);
        expected.Text(text.c_str(), x, y, foreground, *font);
        for (int row = y; row < y + font->height; ++row)
            for (int col = x; col < x + static_cast<int>(text.size() * font->width); ++col)
                if (startupFrames[frame][row * m_dispWidth + col] != expected.GetPixel(col, row))
                    return false;
        return true;
    }

    int shows = 0;
    std::vector<uint16_t> pixels;
    std::vector<std::vector<uint16_t>> startupFrames;
};

class TestGPSDevice : public GPSDevice
{
public:
    using GPSDevice::GPSDevice;
    using GPSDevice::drawBarGraph;
    using GPSDevice::drawSatGrid;
};

int main()
{
    assert(setenv("TZ", "America/New_York", 1) == 0);
    tzset();

    int master = posix_openpt(O_RDWR | O_NOCTTY);
    assert(master >= 0);
    assert(grantpt(master) == 0 && unlockpt(master) == 0);
    const char* path = ptsname(master);
    assert(path);

    auto gps = std::make_shared<GPS_Pi>(path);
    assert(gps->Initialize() == 0);
    auto display = std::make_shared<TestDisplay>();
    display->Initialize();
    GPS_TFT screen(display, gps, nullptr);
    assert(screen.Initialize());
    assert(screen.GetFont() && screen.GetFont()->height == 14);
    assert(display->shows == 12);
    assert(display->startupFrames.size() == 2);
    assert(display->startupFrames[0][320 * 30 + 90] == COLOUR_MAROON);
    assert(display->startupFrames[0][320 * 90 + 10] == COLOUR_NAVY);
    assert(std::find(display->startupFrames[1].begin(), display->startupFrames[1].end(), COLOUR_RED) !=
           display->startupFrames[1].end());
    assert(display->litPixels(0, 0, 150, 14) > 0);

    screen.Start();
    const std::string sentences =
        "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n"
        "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47\r\n";
    assert(write(master, sentences.data(), sentences.size()) == static_cast<ssize_t>(sentences.size()));
    for (int i = 0; i < 50 && display->shows == 12; ++i)
    {
        screen.DoWork();
        usleep(1000);
    }
    assert(display->shows == 16);
    assert(display->litPixels(200, 12, 312, 26) > 0);
    assert(display->litPixels(20, 40, 150, 200) > 0);
    screen.Stop();

    auto compact = std::make_shared<TestDisplay>(128, 128);
    compact->Initialize();
    GPS_TFT compactScreen(compact, gps, nullptr);
    assert(compactScreen.Initialize());
    assert(compact->startupFrames.size() == 2);
    assert(compact->startupFrames[0][16 * 128 + 48] == COLOUR_MAROON);
    assert(compact->startupFrames[0][63 * 128 + 31] == COLOUR_NAVY);
    assert(compact->hasStartupText(0, 0, 0, "BLACK", COLOUR_WHITE, COLOUR_BLACK, 12));
    assert(compact->hasStartupText(0, 0, 12, "0x000", COLOUR_WHITE, COLOUR_BLACK, 12));
    assert(std::find(compact->startupFrames[1].begin(), compact->startupFrames[1].end(), COLOUR_RED) !=
           compact->startupFrames[1].end());
    compactScreen.Start();
    assert(compact->hasText(31, 88, "No GPS Time", 12));
#if defined(DISPLAY_ST7735S_HAT)
    const int showsBeforeOtherButton = compact->shows;
    compactScreen.QueueButtonEvent(BUTTON_KEY2, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(compact->shows == showsBeforeOtherButton);
    assert(compact->hasText(31, 88, "No GPS Time", 12));
#endif
    std::thread buttonThread([&] { compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap); });
    buttonThread.join();
    compactScreen.DoWork();
    assert(compact->hasText(25, 88, "No Satellites", 12));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(compact->hasText(19, 88, "No GPS Position", 12));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(compact->hasText(28, 88, "No GPS Speed", 12));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(compact->hasText(31, 88, "No GPS Time", 12));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(compact->hasText(25, 88, "No Satellites", 12));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::LongPress);
    compactScreen.DoWork();
    assert(compact->hasText(25, 88, "No Satellites", 12));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    const std::string satelliteSentences =
        "$GPGSA,A,3,03,,,,,,,,,,,,1.8,1.0,1.5*3D\r\n"
        "$GPGSV,1,1,01,03,45,120,40*4D\r\n" + sentences;
    assert(write(master, satelliteSentences.data(), satelliteSentences.size()) == static_cast<ssize_t>(satelliteSentences.size()));
    const int showsBeforeGPS = compact->shows;
    for (int i = 0; i < 50 && compact->shows == showsBeforeGPS; ++i)
    {
        compactScreen.DoWork();
        usleep(1000);
    }
    assert(compact->shows == showsBeforeGPS + 4);
    assert(compact->litPixels(10, 15, 55, 55) > 0);
    assert(compact->pixels[40 * 128 + 52] == COLOUR_BLUE);
    assert(compact->hasText(32, 65, "25.8", 32));
    assert(compact->hasText(52, 110, "mph", 14));
    auto upper = std::vector<uint16_t>(compact->pixels.begin(), compact->pixels.begin() + 128 * 64);
    auto speed = compact->pixels;

    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Press);
    compactScreen.DoWork();
    assert(compact->hasText(52, 110, "kph", 14));
    assert(std::equal(upper.begin(), upper.end(), compact->pixels.begin()));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Press);
    compactScreen.DoWork();
    assert(compact->hasText(52, 110, "kts", 14));
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Press);
    compactScreen.DoWork();
    assert(compact->pixels == speed);

    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(std::equal(upper.begin(), upper.end(), compact->pixels.begin()));
    assert(std::find(compact->pixels.begin() + 64 * 128, compact->pixels.end(), COLOUR_LIME) != compact->pixels.end());
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Press);
    compactScreen.DoWork();
    assert(compact->hasText(28, 94, "03/23/94 UTC", 12));
    assert(compact->hasText(37, 109, "12:35:19Z", 12));
    assert(compact->hasText(40, 79, "07:35:19", 12));
    const auto textClock = compact->pixels;

    assert(setenv("TZ", "Asia/Kolkata", 1) == 0);
    tzset();
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Press);
    compactScreen.DoWork();
    assert(compact->pixels != textClock);
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Press);
    compactScreen.DoWork();
    assert(compact->hasText(40, 79, "18:05:19", 12));
    assert(setenv("TZ", "America/New_York", 1) == 0);
    tzset();

    auto sendRmc = [&](const std::string& body) {
        unsigned char checksum = 0;
        for (char ch : body)
            checksum ^= static_cast<unsigned char>(ch);
        char suffix[6];
        snprintf(suffix, sizeof(suffix), "*%02X\r\n", checksum);
        const auto sentence = "$" + body + suffix;
        const int before = compact->shows;
        assert(write(master, sentence.data(), sentence.size()) == static_cast<ssize_t>(sentence.size()));
        for (int i = 0; i < 50 && compact->shows == before; ++i)
        {
            compactScreen.DoWork();
            usleep(1000);
        }
        assert(compact->shows == before + 4);
    };
    sendRmc("GPRMC,123520,A,4807.038,N,01131.000,E,022.4,084.4");
    assert(compact->hasText(25, 75, "No local time", 12));
    assert(compact->hasText(37, 95, "12:35:20Z", 12));
    sendRmc("GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,010724");
    assert(compact->hasText(40, 79, "08:35:19", 12));

    const std::string rollover = "$GPRMC,003019,A,4807.038,N,01131.000,E,022.4,084.4,010124,003.1,W*65\r\n";
    assert(write(master, rollover.data(), rollover.size()) == static_cast<ssize_t>(rollover.size()));
    const int showsBeforeRollover = compact->shows;
    for (int i = 0; i < 50 && compact->shows == showsBeforeRollover; ++i)
    {
        compactScreen.DoWork();
        usleep(1000);
    }
    assert(compact->shows == showsBeforeRollover + 4);
    assert(compact->hasText(22, 64, "12/31/23 local", 12));
    assert(compact->hasText(28, 94, "01/01/24 UTC", 12));
    assert(compact->hasText(40, 79, "19:30:19", 12));
    upper.assign(compact->pixels.begin(), compact->pixels.begin() + 128 * 64);

    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(std::equal(upper.begin(), upper.end(), compact->pixels.begin()));
    assert(compact->litPixels(10, 64, 128, 109) > 0);
    auto position = compact->pixels;
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Press);
    compactScreen.DoWork();
    assert(compact->pixels != position);
    upper.assign(compact->pixels.begin(), compact->pixels.begin() + 128 * 64);
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(std::equal(upper.begin(), upper.end(), compact->pixels.begin()));
    assert(std::find(compact->pixels.begin() + 64 * 128, compact->pixels.end(), COLOUR_BLUE) != compact->pixels.end());
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::LongPress);
    compactScreen.DoWork();
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    compactScreen.QueueButtonEvent(testButtonPin, ButtonEvent::Tap);
    compactScreen.DoWork();
    assert(compact->hasText(32, 65, "25.8", 32));
    compactScreen.Stop();
#if defined(DISPLAY_ST7735S_HAT)
    auto hat = std::make_shared<ST7735S_HAT>(MIRRORED90DEG);
    hat->Initialize();
    GPS_TFT hatScreen(hat, gps, nullptr);
    assert(hatScreen.Initialize());
    hatScreen.Start();
    rotationCommands.clear();
    hatScreen.QueueButtonEvent(BUTTON_KEY3, ButtonEvent::Press);
    hatScreen.QueueButtonEvent(BUTTON_KEY3, ButtonEvent::LongPress);
    hatScreen.QueueButtonEvent(BUTTON_KEY1, ButtonEvent::Tap);
    hatScreen.DoWork();
    assert(rotationCommands.empty());
    const std::vector<uint8_t> rotations = {
        MADCTL_BGR | MADCTL_MY | MADCTL_MX,
        MADCTL_BGR | MADCTL_MY | MADCTL_MV,
        MADCTL_BGR,
        MADCTL_BGR | MADCTL_MX | MADCTL_MV,
    };
    for (auto value : rotations)
    {
        const auto count = rotationCommands.size();
        const auto bytesBefore = framebufferBytes;
        hatScreen.QueueButtonEvent(BUTTON_KEY3, ButtonEvent::Tap);
        hatScreen.DoWork();
        assert(rotationCommands.size() == count + 1);
        assert(rotationCommands.back() == value);
        assert(framebufferBytes - bytesBefore == 128 * 128 * 2);
    }
    assert(rotationCommands == rotations);
    assert(spiOpens == 1);
    hatScreen.Stop();
#endif
    close(master);

    auto sharedDisplay = std::make_shared<TestDisplay>(128, 128);
    sharedDisplay->Initialize();
    TestGPSDevice sharedDevice(sharedDisplay);
    sharedDevice.SetFont(get_terminus_font(12));
    auto data = std::make_shared<GPSData>();
    auto drawGrid = [&] {
        sharedDisplay->DoQuadrants([&] { sharedDevice.drawSatGrid(data, 38, 32, 26, 2); });
    };
    drawGrid();
    const auto emptyGrid = sharedDisplay->pixels;
    for (unsigned num = 1; num <= 12; ++num)
        data->mSatList.emplace(num, SatInfo(num, 0, 0, 40, false));
    drawGrid();
    assert(sharedDisplay->pixels == emptyGrid);
    sharedDisplay->DoQuadrants([&] { sharedDevice.drawBarGraph(data, 0, 66, 128, 60); });
    assert(sharedDisplay->hasText(8, 102, "03", 12));
    assert(sharedDisplay->litPixels(0, 66, 128, 100) > 0);
}

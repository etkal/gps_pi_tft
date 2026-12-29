#ifdef NDEBUG
#undef NDEBUG
#endif

#include "hardware/touch.h"
#include "hardware/pi/io.h"

#include <cassert>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace
{
int level = 1;
int channel = -1;
int flags = -1;
int speed = -1;
int closes = 0;
int stops = 0;
bool failTransfer = false;
bool failRead = false;
std::vector<TouchEvent> callbacks;

void onEvent(void*, const TouchEvent& event) { callbacks.push_back(event); }

void runFor(Touch& touch, std::chrono::milliseconds duration)
{
    const auto end = std::chrono::steady_clock::now() + duration;
    do
    {
        touch.DoWork();
        std::this_thread::sleep_for(5ms);
    } while (std::chrono::steady_clock::now() < end);
}
}

PiGpio::PiGpio(unsigned pin, Direction direction, bool) : m_pin(pin)
{
    assert(pin == 17 && direction == Direction::InputPullUp);
}
PiGpio::~PiGpio() { ++stops; }
bool PiGpio::Read() const
{
    if (failRead)
        throw std::runtime_error("read failed");
    return level;
}
PiSpi::PiSpi(unsigned ch, unsigned baud, unsigned mode, bool auxiliary) : m_speed(baud)
{
    channel = ch;
    speed = baud;
    assert(mode == 0);
    flags = auxiliary ? 0x100 : 0;
}
PiSpi::~PiSpi() { ++closes; }
void PiSpi::Transfer(const uint8_t* tx, uint8_t* rx, size_t count)
{
    assert(count == 3);
    if (failTransfer)
        throw std::runtime_error("transfer failed");
    const int value = tx[0] == 0xD0 ? 1200 : 2000;
    rx[0] = 0;
    rx[1] = static_cast<char>((value << 3) >> 8);
    rx[2] = static_cast<char>(value << 3);
}

int main()
{
    {
        Touch touch(1, 17, R90DEG, 1000000);
        touch.Initialize(320, 240);
        assert(channel == 1 && speed == 1000000 && flags == 0);

        level = 0;
        runFor(touch, 50ms);
        level = 1;
        runFor(touch, 85ms);
        TouchEvent event;
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Down);
        assert(event.x == 226 && event.y == 117);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Up);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Tap);
        assert(!touch.GetEvent(event));

        touch.SetCalibration({false, 0.1f, 0.1f, 0, 0, 320, 240});
        touch.AddArea(42, 280, 190, 300, 210);
        touch.SetEventCallback(nullptr, onEvent);

        level = 0;
        runFor(touch, 140ms);
        level = 1;
        runFor(touch, 100ms);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Down);
        assert(event.x == 289 && event.y == 200 && event.bHasArea && event.nAreaId == 42);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Up);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Tap);
        assert(!touch.GetEvent(event));
        assert(callbacks.size() == 3);
        assert(touch.GetGridCell(319, 239, 4, 3) == 11);

        level = 0;
        runFor(touch, 1600ms);
        level = 1;
        runFor(touch, 100ms);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Down);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::LongPress);
        assert(touch.GetEvent(event) && event.eType == TouchEventType::Up);
        assert(!touch.GetEvent(event));

        const auto callbackCount = callbacks.size();
        for (int i = 0; i < 3; ++i)
        {
            level = 0;
            runFor(touch, 50ms);
            level = 1;
            runFor(touch, 85ms);
        }
        assert(callbacks.size() == callbackCount + 9);
        int queued = 0;
        while (touch.GetEvent(event))
            ++queued;
        assert(queued == 8);

        failRead = true;
        bool caught = false;
        try { touch.DoWork(); }
        catch (const std::runtime_error&) { caught = true; }
        assert(caught);
        failRead = false;
        level = 0;
        failTransfer = true;
        caught = false;
        try { touch.DoWork(); }
        catch (const std::runtime_error&) { caught = true; }
        assert(caught);
        failTransfer = false;
    }
    assert(closes == 1 && stops == 1);
    level = 1;
    {
        Touch touch(2, 17, R0DEG, TOUCH_SPI_SPEED, true);
        touch.Initialize(320, 240);
        assert(channel == 2 && flags == 0x100);
    }
    assert(closes == 2 && stops == 2);
    {
        Touch touch(1, 17, R0DEG);
        failTransfer = true;
        bool caught = false;
        try { touch.Initialize(320, 240); }
        catch (const std::runtime_error&) { caught = true; }
        assert(caught);
        failTransfer = false;
    }
    assert(closes == 3 && stops == 3);
}

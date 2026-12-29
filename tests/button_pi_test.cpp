#ifdef NDEBUG
#undef NDEBUG
#endif

#include "hardware/button.h"
#include "hardware/pi/io.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace
{
std::atomic<int> levels[32];
std::atomic<int> stops {0};
bool failSetup = false;

struct Events
{
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<ButtonEventData> values;
};

void onEvent(void* ctx, uint pin, ButtonEvent event)
{
    auto& events = *static_cast<Events*>(ctx);
    std::lock_guard<std::mutex> lock(events.mutex);
    events.values.push_back({pin, event});
    events.changed.notify_all();
}

void expect(Events& events, size_t count, uint pin, ButtonEvent event)
{
    std::unique_lock<std::mutex> lock(events.mutex);
    assert(events.changed.wait_for(lock, 1s, [&] { return events.values.size() >= count; }));
    assert(events.values.size() == count);
    assert(events.values.back().pin == pin && events.values.back().type == event);
}
}

PiGpio::PiGpio(unsigned pin, Direction direction, bool) : m_pin(pin)
{
    assert(direction == Direction::InputPullUp);
    if (failSetup)
        throw std::runtime_error("setup failed");
}
PiGpio::~PiGpio() { ++stops; }
bool PiGpio::Read() const { return levels[m_pin].load(); }

int main()
{
    Events events;
    levels[12] = 1;
    levels[13] = 1;
    {
        auto button = std::make_shared<Button>(12, 15, 75, 180);
        button->SetEventCallback(&events, onEvent);
        button->Initialize();
        assert(Button::GetButton(12) == button);

        levels[12] = 0;
        std::this_thread::sleep_for(5ms);
        levels[12] = 1;
        std::this_thread::sleep_for(35ms);
        {
            std::lock_guard<std::mutex> lock(events.mutex);
            assert(events.values.empty());
        }

        levels[12] = 0;
        std::this_thread::sleep_for(40ms);
        levels[12] = 1;
        expect(events, 1, 12, ButtonEvent::Tap);

        levels[12] = 0;
        std::this_thread::sleep_for(120ms);
        levels[12] = 1;
        expect(events, 2, 12, ButtonEvent::Press);

        levels[12] = 0;
        expect(events, 3, 12, ButtonEvent::LongPress);
        levels[12] = 1;
        std::this_thread::sleep_for(50ms);
        {
            std::lock_guard<std::mutex> lock(events.mutex);
            assert(events.values.size() == 3);
        }

        auto second = std::make_shared<Button>(13, 15, 75, 180);
        second->SetEventCallback(&events, onEvent);
        second->Initialize();
        levels[13] = 0;
        std::this_thread::sleep_for(40ms);
        levels[13] = 1;
        expect(events, 4, 13, ButtonEvent::Tap);
        levels[12] = 0;
        std::this_thread::sleep_for(40ms);
        levels[12] = 1;
        expect(events, 5, 12, ButtonEvent::Tap);

        auto duplicate = std::make_shared<Button>(12);
        bool caught = false;
        try { duplicate->Initialize(); }
        catch (const std::runtime_error&) { caught = true; }
        assert(caught);
    }
    assert(!Button::GetButton(12));
    assert(stops == 2);
    failSetup = true;
    {
        auto button = std::make_shared<Button>(13);
        bool caught = false;
        try { button->Initialize(); }
        catch (const std::runtime_error&) { caught = true; }
        assert(caught);
    }
    assert(stops == 2);
}

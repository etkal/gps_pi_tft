#ifdef NDEBUG
#undef NDEBUG
#endif

#include "common/timers.h"

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

using namespace std::chrono_literals;

int main()
{
    int polledCalls = 0;
    SimpleTimer polled(0, [&] { ++polledCalls; });
    assert(polledCalls == 0 && polled.IsRunning());
    assert(polled.Update() && polledCalls == 1 && !polled.IsRunning());
    assert(!polled.Update());
    polled.Reset();
    assert(polled.Update() && polledCalls == 2);

    std::mutex mutex;
    std::condition_variable changed;
    int calls = 0;
    AlarmTimer alarm([&] {
        std::lock_guard<std::mutex> lock(mutex);
        ++calls;
        changed.notify_all();
    });

    alarm.Start(300);
    alarm.Stop();
    {
        std::unique_lock<std::mutex> lock(mutex);
        assert(!changed.wait_for(lock, 350ms, [&] { return calls != 0; }));
    }
    assert(!alarm.IsRunning());
    alarm.Start(300);
    alarm.Start(10);
    {
        std::unique_lock<std::mutex> lock(mutex);
        assert(changed.wait_for(lock, 2s, [&] { return calls == 1; }));
    }
    assert(!alarm.IsRunning());
    alarm.Stop();

    int ticks = 0;
    DelayedRepeatingTimer* repeatPtr = nullptr;
    DelayedRepeatingTimer repeat(5, 10, [&] {
        std::lock_guard<std::mutex> lock(mutex);
        if (++ticks == 3)
            repeatPtr->Stop();
        changed.notify_all();
    });
    repeatPtr = &repeat;
    repeat.Start();
    {
        std::unique_lock<std::mutex> lock(mutex);
        assert(changed.wait_for(lock, 2s, [&] { return ticks == 3; }));
    }
    repeat.Stop();
    assert(!repeat.IsRunning());
    {
        std::unique_lock<std::mutex> lock(mutex);
        assert(!changed.wait_for(lock, 50ms, [&] { return ticks > 3; }));
    }

    bool singleCalled = false;
    bool singleWasRunning = false;
    DelayedRepeatingTimer* singlePtr = nullptr;
    DelayedRepeatingTimer single(5, 0, [&] {
        std::lock_guard<std::mutex> lock(mutex);
        singleWasRunning = singlePtr->IsRunning();
        singleCalled = true;
        changed.notify_all();
    });
    singlePtr = &single;
    single.Start();
    {
        std::unique_lock<std::mutex> lock(mutex);
        assert(changed.wait_for(lock, 2s, [&] { return singleCalled; }));
    }
    single.Stop();
    assert(singleWasRunning && !single.IsRunning());

    bool entered = false;
    bool release = false;
    bool stopped = false;
    bool stopping = false;
    AlarmTimer* blockingPtr = nullptr;
    AlarmTimer blocking([&] {
        std::unique_lock<std::mutex> lock(mutex);
        entered = true;
        changed.notify_all();
        changed.wait(lock, [&] { return release; });
        blockingPtr->Start(300);
    });
    blockingPtr = &blocking;
    blocking.Start(0);
    {
        std::unique_lock<std::mutex> lock(mutex);
        assert(changed.wait_for(lock, 2s, [&] { return entered; }));
    }
    std::thread stopper([&] {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            changed.notify_all();
        }
        blocking.Stop();
        std::lock_guard<std::mutex> lock(mutex);
        stopped = true;
        changed.notify_all();
    });
    {
        std::unique_lock<std::mutex> lock(mutex);
        assert(changed.wait_for(lock, 2s, [&] { return stopping; }));
        assert(!changed.wait_for(lock, 50ms, [&] { return stopped; }));
        release = true;
        changed.notify_all();
        assert(changed.wait_for(lock, 2s, [&] { return stopped; }));
    }
    stopper.join();
    assert(!blocking.IsRunning());
}

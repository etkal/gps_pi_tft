/*
 * Native Raspberry Pi implementation of the shared timer interfaces.
 *
 * Copyright (c) 2026 Erik Tkal
 */

#include "timers.h"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

class TimerWorker
{
    struct State
    {
        explicit State(std::function<void()> callback) : callback(std::move(callback)) {}

        std::mutex mutex;
        std::condition_variable changed;
        std::function<void()> callback;
        std::chrono::steady_clock::time_point deadline;
        std::chrono::milliseconds interval {0};
        uint64_t generation {0};
        bool running {false};
        bool inCallback {false};
        bool stopBeforeCallback {false};
        bool firstTick {true};
        bool shutdown {false};
    };

public:
    explicit TimerWorker(std::function<void()> callback)
        : m_state(std::make_shared<State>(std::move(callback))),
          m_thread([state = m_state] { run(state); })
    {
    }

    ~TimerWorker()
    {
        {
            std::lock_guard<std::mutex> lock(m_state->mutex);
            m_state->shutdown = true;
            m_state->running = false;
            ++m_state->generation;
        }
        m_state->changed.notify_all();
        if (m_thread.get_id() == std::this_thread::get_id())
            m_thread.detach();
        else
            m_thread.join();
    }

    void Start(uint32_t delayMs, uint32_t intervalMs, bool stopBeforeCallback)
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(delayMs);
        m_state->interval = std::chrono::milliseconds(intervalMs);
        m_state->stopBeforeCallback = stopBeforeCallback;
        m_state->firstTick = true;
        m_state->running = true;
        ++m_state->generation;
        m_state->changed.notify_all();
    }

    void Stop()
    {
        std::unique_lock<std::mutex> lock(m_state->mutex);
        m_state->running = false;
        ++m_state->generation;
        m_state->changed.notify_all();
        if (m_thread.get_id() != std::this_thread::get_id())
        {
            m_state->changed.wait(lock, [this] { return !m_state->inCallback; });
            m_state->running = false;
            ++m_state->generation;
            m_state->changed.notify_all();
        }
    }

    bool IsRunning() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->running;
    }

private:
    static void run(const std::shared_ptr<State>& state)
    {
        std::unique_lock<std::mutex> lock(state->mutex);
        while (!state->shutdown)
        {
            state->changed.wait(lock, [&] { return state->shutdown || state->running; });
            if (state->shutdown)
                break;

            const auto generation = state->generation;
            const auto deadline = state->deadline;
            if (state->changed.wait_until(lock, deadline, [&] {
                    return state->shutdown || !state->running || state->generation != generation;
                }))
                continue;

            const auto interval = state->interval;
            const bool firstTick = state->firstTick;
            if (interval.count() == 0 && state->stopBeforeCallback)
                state->running = false;
            state->inCallback = true;
            lock.unlock();
            if (state->callback)
                state->callback();
            lock.lock();
            state->inCallback = false;
            state->changed.notify_all();
            if (state->running && state->generation == generation)
            {
                if (interval.count() == 0)
                    state->running = false;
                else
                    state->deadline = (firstTick ? std::chrono::steady_clock::now() : deadline) + interval;
                state->firstTick = false;
            }
        }
    }

    std::shared_ptr<State> m_state;
    std::thread m_thread;
};

DelayedRepeatingTimer::DelayedRepeatingTimer(uint32_t delayMs, uint32_t intervalMs, std::function<void()> callback)
    : m_delayMs(delayMs), m_intervalMs(intervalMs), m_worker(std::make_unique<TimerWorker>(std::move(callback)))
{
}

DelayedRepeatingTimer::~DelayedRepeatingTimer() = default;

void DelayedRepeatingTimer::Start()
{
    m_worker->Start(m_delayMs, m_intervalMs, false);
}

void DelayedRepeatingTimer::Stop()
{
    m_worker->Stop();
}

bool DelayedRepeatingTimer::IsRunning() const
{
    return m_worker->IsRunning();
}

AlarmTimer::AlarmTimer(std::function<void()> callback)
    : m_worker(std::make_unique<TimerWorker>(std::move(callback)))
{
}

AlarmTimer::~AlarmTimer() = default;

void AlarmTimer::Start(uint32_t delayMs)
{
    m_worker->Start(delayMs, 0, true);
}

void AlarmTimer::Stop()
{
    m_worker->Stop();
}

bool AlarmTimer::IsRunning() const
{
    return m_worker->IsRunning();
}

/*
 * Timer utilities.
 *
 * Copyright (c) 2026 Erik Tkal
 *
 */

#pragma once

#include <functional>
#include <memory>
#include <cstdint>

#if defined(GPS_PLATFORM_PICO)
#include "pico/time.h"
#include "pico/types.h"
#else
class TimerWorker;
#endif

// DelayedRepeatingTimer is a utility class that provides a mechanism to execute a callback
// function after a specified delay and then repeatedly at a specified interval.
// It is useful for scheduling periodic tasks in applications. The timer can be started and
// stopped, and it provides a method to check if it is currently running.
//
class DelayedRepeatingTimer
{
public:
    typedef std::shared_ptr<DelayedRepeatingTimer> Shared;

#if defined(GPS_PLATFORM_PICO)
    DelayedRepeatingTimer(uint32_t delayMs, uint32_t intervalMs, std::function<void()> callback, alarm_pool_t* pAlarmPool = nullptr);
#else
    DelayedRepeatingTimer(uint32_t delayMs, uint32_t intervalMs, std::function<void()> callback);
#endif
    ~DelayedRepeatingTimer();
    DelayedRepeatingTimer(const DelayedRepeatingTimer&) = delete;
    DelayedRepeatingTimer& operator=(const DelayedRepeatingTimer&) = delete;

    void Start();
    void Stop();
    bool IsRunning() const;

private:
#if defined(GPS_PLATFORM_PICO)
    static int64_t delayAlarmCallback(alarm_id_t alarmId, void* pUserData);
    static bool repeatingTimerCallback(repeating_timer* pRepeatingTimer);

    int64_t onDelayAlarm(alarm_id_t alarmId);
    bool onRepeatingTick();

    uint32_t m_delayMs;
    uint32_t m_intervalMs;
    std::function<void()> m_callback;
    alarm_pool_t* m_pAlarmPool;
    alarm_id_t m_delayAlarmId;
    repeating_timer m_repeatingTimer;
    bool m_bRepeatingActive;
    bool m_bRunning;
#else
    uint32_t m_delayMs;
    uint32_t m_intervalMs;
    std::unique_ptr<TimerWorker> m_worker;
#endif
};

// AlarmTimer is a utility class that executes a callback once at a specific future time.
//
class AlarmTimer
{
public:
    typedef std::shared_ptr<AlarmTimer> Shared;

#if defined(GPS_PLATFORM_PICO)
    explicit AlarmTimer(std::function<void()> callback, alarm_pool_t* pAlarmPool = nullptr);
#else
    explicit AlarmTimer(std::function<void()> callback);
#endif
    ~AlarmTimer();
    AlarmTimer(const AlarmTimer&) = delete;
    AlarmTimer& operator=(const AlarmTimer&) = delete;

    void Start(uint32_t delayMs);
    void Stop();
    bool IsRunning() const;

private:
#if defined(GPS_PLATFORM_PICO)
    static int64_t alarmCallback(alarm_id_t alarmId, void* pUserData);

    int64_t onAlarm(alarm_id_t alarmId);

    std::function<void()> m_callback;
    alarm_pool_t* m_pAlarmPool;
    alarm_id_t m_alarmId;
    bool m_bRunning;
#else
    std::unique_ptr<TimerWorker> m_worker;
#endif
};

// Poll-driven timer; callbacks run only when Update is called.
class SimpleTimer
{
public:
    SimpleTimer(uint64_t delayMs, std::function<void()> callback);
    ~SimpleTimer();

    bool Update();
    void Reset();
    bool IsRunning() const { return m_bRunning; }

private:
    std::function<void()> m_callback;
    uint64_t m_delayMs;
    uint64_t m_startUs;
    bool m_bRunning;
};

class Stopwatch
{
public:
    Stopwatch();
    void Start();
    void Stop();
    void Reset();
    uint64_t ElapsedMilliseconds() const;
    uint64_t ElapsedMicroseconds() const;
    double ElapsedSeconds() const;

private:
    uint64_t m_startUs {0};
    uint64_t m_elapsedMs {0};
    bool m_bRunning {false};
};

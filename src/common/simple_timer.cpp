/*
 * Timer utilities implementation
 *
 * (c) 2026 Erik Tkal
 */

#include "simple_timer.h"

#include <chrono>
#include <utility>

namespace
{
uint64_t monotonicMicroseconds()
{
#if defined(GPS_PLATFORM_PICO)
    return time_us_64();
#else
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}
}

SimpleTimer::SimpleTimer(uint64_t delayMs, std::function<void()> callback)
    : m_callback(std::move(callback)),
      m_delayMs(delayMs),
      m_startUs(monotonicMicroseconds()),
      m_bRunning(true)
{
}

SimpleTimer::~SimpleTimer()
{
}

bool SimpleTimer::Update()
{
    if (!m_bRunning)
        return false;
    
    if ((monotonicMicroseconds() - m_startUs) / 1000 >= m_delayMs)
    {
        if (m_callback)
        {
            m_callback();
        }
        m_bRunning = false;
        return true;
    }
    
    return false;
}

void SimpleTimer::Reset()
{
    m_startUs = monotonicMicroseconds();
    m_bRunning = true;
}

Stopwatch::Stopwatch()
{
}

void Stopwatch::Start()
{
    m_startUs = monotonicMicroseconds();
    m_bRunning = true;
    m_elapsedMs = 0;
}

void Stopwatch::Stop()
{
    if (m_bRunning)
    {
        m_elapsedMs = (monotonicMicroseconds() - m_startUs) / 1000;
        m_bRunning = false;
    }
}

void Stopwatch::Reset()
{
    m_elapsedMs = 0;
    m_bRunning = false;
}

uint64_t Stopwatch::ElapsedMilliseconds() const
{
    if (m_bRunning)
    {
        return (monotonicMicroseconds() - m_startUs) / 1000;
    }
    return m_elapsedMs;
}

uint64_t Stopwatch::ElapsedMicroseconds() const
{
    if (m_bRunning)
    {
        return monotonicMicroseconds() - m_startUs;
    }
    return m_elapsedMs * 1000;
}

double Stopwatch::ElapsedSeconds() const
{
    return ElapsedMilliseconds() / 1000.0;
}

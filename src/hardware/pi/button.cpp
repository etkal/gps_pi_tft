/*
 * Raspberry Pi GPIO button implementation.
 *
 * Copyright (c) 2025-2026 Erik Tkal
 */

#include "button.h"
#include "io.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <string>

namespace
{
std::mutex buttonMutex;
std::map<uint, std::weak_ptr<Button>> buttons;
}

struct Button::PiState
{
    using Clock = std::chrono::steady_clock;

    void run()
    {
        bool rawPressed = pressed;
        bool debouncePending = false;
        bool longPressFired = false;
        bool pressStarted = false;
        auto debounceDue = Clock::now();
        auto pressStart = Clock::now();

        std::unique_lock<std::mutex> lock(mutex);
        while (!stopping)
        {
            if (wake.wait_for(lock, std::chrono::milliseconds(5), [this] { return stopping; }))
                break;
            lock.unlock();
            bool level;
            try
            {
                level = gpio->Read();
            }
            catch (const std::runtime_error& error)
            {
                std::fprintf(stderr, "Button GPIO read failed: %s\n", error.what());
                return;
            }
            const auto now = Clock::now();
            lock.lock();
            if (stopping)
                break;
            const bool rawNow = !level;
            if (rawNow != rawPressed)
            {
                rawPressed = rawNow;
                debouncePending = true;
                debounceDue = now + std::chrono::milliseconds(debounceMs);
            }

            ButtonEvent event = ButtonEvent::None;
            if (debouncePending && now >= debounceDue)
            {
                debouncePending = false;
                if (pressed != rawPressed)
                {
                    pressed = rawPressed;
                    if (pressed)
                    {
                        pressStart = now;
                        longPressFired = false;
                        pressStarted = true;
                    }
                    else if (pressStarted && !longPressFired)
                    {
                        const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - pressStart).count();
                        event = duration >= longPressMs ? ButtonEvent::LongPress :
                                duration >= pressMs ? ButtonEvent::Press : ButtonEvent::Tap;
                    }
                }
            }
            if (pressed && pressStarted && !longPressFired && now - pressStart >= std::chrono::milliseconds(longPressMs))
            {
                longPressFired = true;
                event = ButtonEvent::LongPress;
            }
            auto callback = eventCallbackFn;
            auto context = eventContext;
            if (event != ButtonEvent::None && callback)
            {
                lock.unlock();
                callback(context, pin, event);
                lock.lock();
            }
        }
    }

    std::unique_ptr<PiGpio> gpio;
    uint pin {0};
    uint debounceMs {0};
    uint pressMs {0};
    uint longPressMs {0};
    bool pressed {false};
    bool stopping {false};
    eventCallback eventCallbackFn {nullptr};
    void* eventContext {nullptr};
    std::mutex mutex;
    std::condition_variable wake;
};

Button::Button(uint nButtonPin, uint nDebounceMs, uint nPressMs, uint nLongPressMs)
    : m_piState(std::make_shared<PiState>()),
      m_nPin(nButtonPin),
      m_nDebounceMs(nDebounceMs),
      m_nPressMs(nPressMs),
      m_nLongPressMs(nLongPressMs)
{
}

Button::~Button()
{
    {
        std::lock_guard<std::mutex> lock(buttonMutex);
        auto it = buttons.find(m_nPin);
        if (it != buttons.end() && it->second.expired())
            buttons.erase(it);
    }
    {
        std::lock_guard<std::mutex> lock(m_piState->mutex);
        m_piState->stopping = true;
    }
    m_piState->wake.notify_one();
    if (m_thread.joinable())
    {
        if (m_thread.get_id() == std::this_thread::get_id())
            m_thread.detach();
        else
            m_thread.join();
    }
}

void Button::Initialize()
{
    if (m_thread.joinable() || m_piState->gpio)
        throw std::logic_error("Button already initialized");
    auto self = shared_from_this();
    std::lock_guard<std::mutex> registryLock(buttonMutex);
    auto existing = buttons.find(m_nPin);
    if (existing != buttons.end() && !existing->second.expired())
        throw std::runtime_error("Button GPIO already in use: " + std::to_string(m_nPin));

    auto gpio = std::make_unique<PiGpio>(m_nPin, PiGpio::Direction::InputPullUp);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const bool level = gpio->Read();

    m_piState->gpio = std::move(gpio);
    m_piState->pin = m_nPin;
    m_piState->debounceMs = m_nDebounceMs;
    m_piState->pressMs = m_nPressMs;
    m_piState->longPressMs = m_nLongPressMs;
    m_piState->pressed = !level;
    buttons[m_nPin] = self;
    m_thread = std::thread([state = m_piState] { state->run(); });
}

void Button::SetEventCallback(void* pCtx, eventCallback pCB)
{
    std::lock_guard<std::mutex> lock(m_piState->mutex);
    m_piState->eventContext = pCtx;
    m_piState->eventCallbackFn = pCB;
}

Button::Shared Button::GetButton(uint nButtonPin)
{
    std::lock_guard<std::mutex> lock(buttonMutex);
    auto it = buttons.find(nButtonPin);
    return it == buttons.end() ? nullptr : it->second.lock();
}

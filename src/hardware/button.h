/*
 * Pico Button class
 *
 * Copyright (c) 2026 Erik Tkal
 *
 * Button class for handling GPIO button events on Raspberry Pi and Pico.
 *
 * Constructed with a GPIO pin number, debounce time, press time, and long press time.
 * Anything longer than the debounce timer is considered a valid press, with three levels
 * supported: tap, press and long press.
 *
 */

#pragma once

#include <memory>
#include <map>

#if defined(GPS_PLATFORM_PICO)
#include "pico/stdlib.h"

#include "timers.h"
#else
#include <thread>
#include <sys/types.h>
#endif

enum class ButtonEvent
{
    None,
    Tap,
    Press,
    LongPress
};

struct ButtonEventData
{
    uint pin {0};
    ButtonEvent type {ButtonEvent::None};
};

typedef void (*eventCallback)(void* pCtx, uint pin, ButtonEvent eType);

class Button : public std::enable_shared_from_this<Button>
{
public:
    typedef std::shared_ptr<Button> Shared;

    Button(uint nButtonPin, uint nDebounceMs = 25, uint nPressMs = 500, uint nLongPressMs = 1500);
    virtual ~Button();

    void Initialize();
    void SetEventCallback(void* pCtx, eventCallback pCB);
    static Button::Shared GetButton(uint nButtonPin);

private:
#if defined(GPS_PLATFORM_PICO)
    static void irqHandler(uint gpio, uint32_t events);
    void onDebounceTimer();
    void onLongPressTimer();
#else
    struct PiState;
    std::shared_ptr<PiState> m_piState;
    std::thread m_thread;
#endif

    uint m_nPin {0};
    uint m_nDebounceMs {0};
    uint m_nPressMs {0};
    uint m_nLongPressMs {0};

#if defined(GPS_PLATFORM_PICO)
    AlarmTimer m_debounceTimer;
    AlarmTimer m_longPressTimer;
    bool m_bLongPressFired {false}; // long press reported while still held
    bool m_bPressed {false};        // debounced logical state (true = pressed)
    uint64_t m_nPressStartTime {0};

    eventCallback m_pEventCB {nullptr};
    void* m_pEventCtx {nullptr};

    static std::map<uint, Button::Shared> sm_mapButtons;
#endif
};

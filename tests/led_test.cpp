#ifdef NDEBUG
#undef NDEBUG
#endif

#include "hardware/led.h"
#include "hardware/pi/io.h"
#include "hardware/ws281x/pi/ws2811.h"

#include <cassert>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

static std::vector<uint32_t> pixels;
static std::vector<uint32_t> rendered;
static bool finished = false;
static int gpioState = -1;
static bool failInit = false;
static bool failRender = false;

PiGpio::PiGpio(unsigned pin, Direction direction, bool initial) : m_pin(pin)
{
    assert(direction == Direction::Output);
    gpioState = initial;
}
PiGpio::~PiGpio() = default;
void PiGpio::Write(bool value) { gpioState = value; }

extern "C" ws2811_return_t ws2811_init(ws2811_t* strip)
{
    if (failInit)
        return WS2811_ERROR_GENERIC;
    assert(strip->channel[0].gpionum == 18);
    pixels.assign(strip->channel[0].count, 0);
    strip->channel[0].leds = pixels.data();
    return WS2811_SUCCESS;
}
extern "C" void ws2811_fini(ws2811_t*) { finished = true; }
extern "C" ws2811_return_t ws2811_render(ws2811_t*)
{
    if (failRender)
        return WS2811_ERROR_GENERIC;
    rendered = pixels;
    return WS2811_SUCCESS;
}
extern "C" const char* ws2811_get_return_t_str(ws2811_return_t) { return "error"; }

int main()
{
    {
        auto led = CreateNeoLED(2, 18);
        led->Initialize();
        led->SetPixel(1, led_red);
        led->Blink_ms(1, 1);
        assert(rendered[0] == 0 && rendered[1] == scale_color(led_red));
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        led->DoWork();
        assert(rendered[1] == 0);
        led->SetPixel(led_all, led_green);
        led->Show();
        assert(rendered[0] == scale_color(led_green) && rendered[1] == rendered[0]);
    }
    assert(finished && rendered[0] == 0 && rendered[1] == 0);
    {
        failInit = true;
        auto led = CreateNeoLED(1, 18);
        bool caught = false;
        try { led->Initialize(); }
        catch (const std::runtime_error&) { caught = true; }
        assert(caught);
        failInit = false;
    }
    {
        auto led = CreateNeoLED(1, 18);
        led->Initialize();
        failRender = true;
        bool caught = false;
        try { led->Show(); }
        catch (const std::runtime_error&) { caught = true; }
        assert(caught);
        failRender = false;
    }
    {
        auto led = CreateGPIOLED(22);
        led->Initialize();
        assert(gpioState == 0);
        led->SetPixel(0, led_green);
        assert(gpioState == 1);
        led->Blink_ms(0, 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        led->DoWork();
        assert(gpioState == 0);
    }
}

#ifdef NDEBUG
#undef NDEBUG
#endif

#include "hardware/pi/io.h"

#include <cassert>
#include <cerrno>
#include <cstdarg>
#include <cstring>
#include <stdexcept>
#include <string>

#include <gpiod.h>
#include <linux/spi/spidev.h>

struct gpiod_chip {};
struct gpiod_line_settings {};
struct gpiod_line_config {};
struct gpiod_request_config {};
struct gpiod_line_request {};

namespace
{
gpiod_chip chip;
gpiod_line_settings settings;
gpiod_line_config config;
gpiod_request_config requestConfig;
gpiod_line_request request;
gpiod_line_direction direction;
gpiod_line_bias bias;
gpiod_line_value value;
unsigned offset;
int released = 0;
int closed = 0;
bool failRequest = false;
bool failIoctl = false;
bool shortWrite = false;
std::string spiPath;
unsigned spiMode = 0;
unsigned spiSpeed = 0;

template<typename F>
void expectFailure(F action)
{
    bool caught = false;
    try { action(); }
    catch (const std::runtime_error&) { caught = true; }
    assert(caught);
}
}

extern "C" {
gpiod_chip* gpiod_chip_open(const char*) { return &chip; }
void gpiod_chip_close(gpiod_chip*) {}
gpiod_line_settings* gpiod_line_settings_new() { return &settings; }
void gpiod_line_settings_free(gpiod_line_settings*) {}
gpiod_line_config* gpiod_line_config_new() { return &config; }
void gpiod_line_config_free(gpiod_line_config*) {}
gpiod_request_config* gpiod_request_config_new() { return &requestConfig; }
void gpiod_request_config_free(gpiod_request_config*) {}
void gpiod_request_config_set_consumer(gpiod_request_config*, const char* name) { assert(std::strcmp(name, "gps_tft") == 0); }
int gpiod_line_settings_set_direction(gpiod_line_settings*, gpiod_line_direction d) { direction = d; return 0; }
int gpiod_line_settings_set_bias(gpiod_line_settings*, gpiod_line_bias b) { bias = b; return 0; }
int gpiod_line_settings_set_output_value(gpiod_line_settings*, gpiod_line_value v) { value = v; return 0; }
int gpiod_line_config_add_line_settings(gpiod_line_config*, const unsigned* pins, size_t count, gpiod_line_settings*)
{
    assert(count == 1);
    offset = *pins;
    return 0;
}
gpiod_line_request* gpiod_chip_request_lines(gpiod_chip*, gpiod_request_config*, gpiod_line_config*)
{
    if (failRequest) { errno = EBUSY; return nullptr; }
    return &request;
}
void gpiod_line_request_release(gpiod_line_request*) { ++released; }
gpiod_line_value gpiod_line_request_get_value(gpiod_line_request*, unsigned pin) { assert(pin == offset); return value; }
int gpiod_line_request_set_value(gpiod_line_request*, unsigned pin, gpiod_line_value v) { assert(pin == offset); value = v; return 0; }

int __wrap_open(const char* path, int, ...) { spiPath = path; return 42; }
int __wrap_close(int fd) { assert(fd == 42); ++closed; return 0; }
ssize_t __wrap_write(int fd, const void*, size_t length)
{
    assert(fd == 42);
    return shortWrite ? static_cast<ssize_t>(length - 1) : static_cast<ssize_t>(length);
}
int __wrap_ioctl(int fd, unsigned long command, ...)
{
    assert(fd == 42);
    va_list args;
    va_start(args, command);
    void* arg = va_arg(args, void*);
    va_end(args);
    if (failIoctl) { errno = EIO; return -1; }
    if (command == SPI_IOC_WR_MODE)
        spiMode = *static_cast<uint8_t*>(arg);
    else if (command == SPI_IOC_WR_MAX_SPEED_HZ)
        spiSpeed = *static_cast<uint32_t*>(arg);
    else if (command == SPI_IOC_MESSAGE(1))
    {
        auto* transfer = static_cast<spi_ioc_transfer*>(arg);
        assert(transfer->speed_hz == spiSpeed && transfer->bits_per_word == 8);
        return static_cast<int>(transfer->len);
    }
    return 0;
}
}

int main()
{
    {
        PiGpio gpio(25, PiGpio::Direction::Output, true);
        assert(offset == 25 && direction == GPIOD_LINE_DIRECTION_OUTPUT && value == GPIOD_LINE_VALUE_ACTIVE);
        gpio.Write(false);
        assert(value == GPIOD_LINE_VALUE_INACTIVE);
    }
    assert(released == 1);
    {
        PiGpio gpio(17, PiGpio::Direction::InputPullUp);
        assert(offset == 17 && direction == GPIOD_LINE_DIRECTION_INPUT && bias == GPIOD_LINE_BIAS_PULL_UP);
        value = GPIOD_LINE_VALUE_ACTIVE;
        assert(gpio.Read());
        value = GPIOD_LINE_VALUE_ERROR;
        expectFailure([&] { gpio.Read(); });
    }
    failRequest = true;
    expectFailure([] { PiGpio gpio(17, PiGpio::Direction::InputPullUp); });
    assert(released == 2);

    uint8_t data[3] {};
    {
        PiSpi spi(1, 2000000, 0, true);
        assert(spiPath == "/dev/spidev1.1" && spiMode == 0 && spiSpeed == 2000000);
        spi.Transfer(data, data, sizeof(data));
        spi.Write(data, sizeof(data));
        shortWrite = true;
        expectFailure([&] { spi.Write(data, sizeof(data)); });
    }
    assert(closed == 1);
    {
        PiSpi spi(0, 30000000, 3);
        assert(spiPath == "/dev/spidev0.0" && spiMode == 3 && spiSpeed == 30000000);
        failIoctl = true;
        expectFailure([&] { spi.Transfer(data, data, sizeof(data)); });
        failIoctl = false;
    }
    assert(closed == 2);
    failIoctl = true;
    expectFailure([] { PiSpi spi(0, 9000000, 3); });
    assert(spiPath == "/dev/spidev0.0" && closed == 3);
}

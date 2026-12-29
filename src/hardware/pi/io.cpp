#include "io.h"

#include <cerrno>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

#include <fcntl.h>
#include <gpiod.h>
#include <linux/spi/spidev.h>
#include <sys/ioctl.h>
#include <unistd.h>

#ifndef GPS_TFT_GPIO_CHIP
#define GPS_TFT_GPIO_CHIP "/dev/gpiochip0"
#endif

namespace
{
std::runtime_error ioError(const std::string& operation)
{
    return std::runtime_error(operation + ": " + std::strerror(errno));
}
}

PiGpio::PiGpio(unsigned pin, Direction direction, bool initialValue) : m_pin(pin)
{
    using Chip = std::unique_ptr<gpiod_chip, decltype(&gpiod_chip_close)>;
    using Settings = std::unique_ptr<gpiod_line_settings, decltype(&gpiod_line_settings_free)>;
    using Config = std::unique_ptr<gpiod_line_config, decltype(&gpiod_line_config_free)>;
    using RequestConfig = std::unique_ptr<gpiod_request_config, decltype(&gpiod_request_config_free)>;
    Chip chip(gpiod_chip_open(GPS_TFT_GPIO_CHIP), gpiod_chip_close);
    if (!chip)
        throw ioError("Opening GPIO chip " GPS_TFT_GPIO_CHIP);
    Settings settings(gpiod_line_settings_new(), gpiod_line_settings_free);
    Config config(gpiod_line_config_new(), gpiod_line_config_free);
    RequestConfig requestConfig(gpiod_request_config_new(), gpiod_request_config_free);
    if (!settings || !config || !requestConfig)
        throw ioError("Allocating GPIO configuration");
    const bool output = direction == Direction::Output;
    if (gpiod_line_settings_set_direction(settings.get(), output ? GPIOD_LINE_DIRECTION_OUTPUT : GPIOD_LINE_DIRECTION_INPUT) < 0 ||
        (output ? gpiod_line_settings_set_output_value(settings.get(), initialValue ? GPIOD_LINE_VALUE_ACTIVE : GPIOD_LINE_VALUE_INACTIVE)
                : gpiod_line_settings_set_bias(settings.get(), GPIOD_LINE_BIAS_PULL_UP)) < 0 ||
        gpiod_line_config_add_line_settings(config.get(), &m_pin, 1, settings.get()) < 0)
        throw ioError("Configuring GPIO " + std::to_string(pin));
    gpiod_request_config_set_consumer(requestConfig.get(), "gps_tft");
    m_request = gpiod_chip_request_lines(chip.get(), requestConfig.get(), config.get());
    if (!m_request)
        throw ioError("Requesting GPIO " + std::to_string(pin));
}

PiGpio::~PiGpio()
{
    if (m_request)
        gpiod_line_request_release(m_request);
}

bool PiGpio::Read() const
{
    auto value = gpiod_line_request_get_value(m_request, m_pin);
    if (value == GPIOD_LINE_VALUE_ERROR)
        throw ioError("Reading GPIO " + std::to_string(m_pin));
    return value == GPIOD_LINE_VALUE_ACTIVE;
}

void PiGpio::Write(bool value)
{
    if (gpiod_line_request_set_value(m_request, m_pin, value ? GPIOD_LINE_VALUE_ACTIVE : GPIOD_LINE_VALUE_INACTIVE) < 0)
        throw ioError("Writing GPIO " + std::to_string(m_pin));
}

PiSpi::PiSpi(unsigned channel, unsigned speed, unsigned mode, bool auxiliary) : m_speed(speed)
{
    const std::string path = "/dev/spidev" + std::to_string(auxiliary ? 1 : 0) + "." + std::to_string(channel);
    m_fd = open(path.c_str(), O_RDWR | O_CLOEXEC);
    if (m_fd < 0)
        throw ioError("Opening SPI " + path);
    uint8_t spiMode = static_cast<uint8_t>(mode);
    uint8_t bits = 8;
    if (ioctl(m_fd, SPI_IOC_WR_MODE, &spiMode) < 0 ||
        ioctl(m_fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
        ioctl(m_fd, SPI_IOC_WR_MAX_SPEED_HZ, &m_speed) < 0)
    {
        auto error = ioError("Configuring SPI " + path);
        close(m_fd);
        m_fd = -1;
        throw error;
    }
}

PiSpi::~PiSpi()
{
    if (m_fd >= 0)
        close(m_fd);
}

void PiSpi::Write(const uint8_t* data, size_t length)
{
    const auto sent = write(m_fd, data, length);
    if (sent < 0)
        throw ioError("Writing SPI");
    if (static_cast<size_t>(sent) != length)
        throw std::runtime_error("Short SPI write: " + std::to_string(sent) + " of " + std::to_string(length));
}

void PiSpi::Transfer(const uint8_t* tx, uint8_t* rx, size_t length)
{
    if (length > UINT32_MAX)
        throw std::invalid_argument("SPI transfer too large");
    spi_ioc_transfer transfer {};
    transfer.tx_buf = reinterpret_cast<uintptr_t>(tx);
    transfer.rx_buf = reinterpret_cast<uintptr_t>(rx);
    transfer.len = static_cast<uint32_t>(length);
    transfer.speed_hz = m_speed;
    transfer.bits_per_word = 8;
    const int result = ioctl(m_fd, SPI_IOC_MESSAGE(1), &transfer);
    if (result < 0)
        throw ioError("Transferring SPI");
    if (static_cast<size_t>(result) != length)
        throw std::runtime_error("Short SPI transfer: " + std::to_string(result) + " of " + std::to_string(length));
}

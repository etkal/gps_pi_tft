#pragma once

#include <cstddef>
#include <cstdint>

struct gpiod_line_request;

class PiGpio
{
public:
    enum class Direction { InputPullUp, Output };

    PiGpio(unsigned pin, Direction direction, bool initialValue = false);
    ~PiGpio();
    PiGpio(const PiGpio&) = delete;
    PiGpio& operator=(const PiGpio&) = delete;

    bool Read() const;
    void Write(bool value);

private:
    unsigned m_pin;
    gpiod_line_request* m_request {nullptr};
};

class PiSpi
{
public:
    PiSpi(unsigned channel, unsigned speed, unsigned mode, bool auxiliary = false);
    ~PiSpi();
    PiSpi(const PiSpi&) = delete;
    PiSpi& operator=(const PiSpi&) = delete;

    void Write(const uint8_t* data, size_t length);
    void Transfer(const uint8_t* tx, uint8_t* rx, size_t length);

private:
    int m_fd {-1};
    unsigned m_speed;
};

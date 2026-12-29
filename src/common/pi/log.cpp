/*
 * Logging utilities for Raspberry Pi.
 *
 * Copyright (c) 2026 Erik Tkal
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "log.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <thread>

namespace
{
std::mutex logMutex;

std::string timestamp()
{
    using namespace std::chrono;
    const auto now = system_clock::now();
    const auto seconds = system_clock::to_time_t(now);
    std::tm localTime {};
    std::ostringstream result;
    result << std::setfill('0');
    if (seconds >= 1700000000 && localtime_r(&seconds, &localTime))
    {
        const auto ms = duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000;
        result << std::setw(2) << localTime.tm_hour << ':' << std::setw(2) << localTime.tm_min << ':'
               << std::setw(2) << localTime.tm_sec << '.' << std::setw(3) << ms;
    }
    else
    {
        const auto totalMs = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
        const auto totalSeconds = totalMs / 1000;
        result << "UP " << std::setw(2) << totalSeconds / 3600 << ':' << std::setw(2) << (totalSeconds / 60) % 60
               << ':' << std::setw(2) << totalSeconds % 60 << '.' << std::setw(3) << totalMs % 1000;
    }
    return result.str();
}

void logInfo(const std::string& message)
{
    std::ostringstream output;
    output << '<' << std::this_thread::get_id() << ">[" << timestamp() << "] " << message << '\n';
    const auto line = output.str();
    std::lock_guard<std::mutex> lock(logMutex);
    if (std::fwrite(line.data(), 1, line.size(), stdout) != line.size())
    {
        std::fputs("Failed to write log message\n", stderr);
    }
}
}

void LogInfo(const std::string& message)
{
    logInfo(message);
}

void LogInfoD([[maybe_unused]] const std::string& message)
{
#if !defined(NDEBUG)
    logInfo(message);
#endif
}

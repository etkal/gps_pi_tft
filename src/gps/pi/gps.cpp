/*
 * GPS_Pi class - Raspberry Pi platform implementation
 *
 * POSIX UART transport for the platform-independent GPS parser
 *
 * Copyright (c) 2023-2025 Erik Tkal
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

#include "gps.h"

#include <chrono>
#include <stdio.h>
#include <string.h>

#include <fcntl.h>   // Contains file controls like O_RDWR
#include <errno.h>   // Error integer and strerror() function
#include <termios.h> // Contains POSIX terminal control definitions
#include <unistd.h>  // write(), read(), close()

// Static members for RX
char GPS_Pi::sm_szBuffer[GPS_BUFSIZE];
size_t GPS_Pi::sm_iHead      = 0;
size_t GPS_Pi::sm_iNext      = 0;
size_t GPS_Pi::sm_nSentences = 0;

GPS_Pi::GPS_Pi(const char* szDevice)
    : m_strDevice(szDevice),
      m_serialPort(-1),
      m_bRunning(false)
{
}

GPS_Pi::~GPS_Pi()
{
    if (m_serialPort >= 0)
    {
        close(m_serialPort);
    }
}

int GPS_Pi::Initialize()
{
    // Open the GPS serial port
    m_serialPort = open(m_strDevice.c_str(), O_RDWR | O_NOCTTY);

    // Check for errors
    if (m_serialPort < 0)
    {
        printf("Error %i from open: %s\n", errno, strerror(errno));
        return -1;
    }

    // Configure serial port settings
    struct termios tty;
    if (tcgetattr(m_serialPort, &tty) != 0)
    {
        printf("Error %i from tcgetattr: %s\n", errno, strerror(errno));
        close(m_serialPort);
        m_serialPort = -1;
        return -1;
    }

    cfsetispeed(&tty, B9600); // Set input baud rate
    cfsetospeed(&tty, B9600); // Set output baud rate

    tty.c_cflag &= ~PARENB; // No parity
    tty.c_cflag &= ~CSTOPB; // One stop bit
    tty.c_cflag &= ~CSIZE;  // Clear data size bits
    tty.c_cflag |= CS8;     // 8 data bits

    tty.c_cflag &= ~CRTSCTS;       // Disable hardware flow control
    tty.c_cflag |= CREAD | CLOCAL; // Enable receiver, ignore modem control lines

    tty.c_lflag &= ~ICANON; // Disable canonical mode (raw input)
    tty.c_lflag &= ~ECHO;   // Disable echo
    tty.c_lflag &= ~ECHOE;  // Disable erasure
    tty.c_lflag &= ~ECHONL; // Disable new-line echo

    tty.c_iflag &= ~(IXON | IXOFF | IXANY);                                      // Disable software flow control
    tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL); // Disable special handling of received bytes

    tty.c_oflag &= ~OPOST; // Prevent special interpretation of output bytes
    tty.c_oflag &= ~ONLCR; // Prevent conversion of newline to carriage return/newline

    tty.c_cc[VTIME] = 0;
    tty.c_cc[VMIN]  = 0; // Minimum number of characters to read

    if (tcsetattr(m_serialPort, TCSANOW, &tty) != 0)
    {
        printf("Error %i from tcsetattr: %s\n", errno, strerror(errno));
        close(m_serialPort);
        m_serialPort = -1;
        return -1;
    }
    return 0;
}

void GPS_Pi::Start()
{
    {
        std::lock_guard<std::mutex> lock(m_mtxRunning);
        m_bRunning = true;
    }
}

void GPS_Pi::Stop()
{
    {
        std::lock_guard<std::mutex> lock(m_mtxRunning);
        m_bRunning = false;
    }
}

bool GPS_Pi::IsRunning() const
{
    std::lock_guard<std::mutex> lock(m_mtxRunning);
    return m_bRunning;
}

void GPS_Pi::DoWork()
{
    if (!IsRunning())
        return;

    std::string strSentence;
    static bool bSentAntennaCommands = false;

    receiveData();

    // Read sentences from GPS device
    while (getSentence(strSentence))
    {
        auto now = std::chrono::steady_clock::now().time_since_epoch();
        auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
        bool bValidSentenceRead = m_parser.ProcessSentence(strSentence, static_cast<std::uint64_t>(nowMs));

        if (!bSentAntennaCommands && bValidSentenceRead)
        {
            printf("Sending antenna commands\n");
            // Write commands to enable reporting external vs internal antenna.  We wait
            // until some data is received to ensure the GPS has finished initializing.
            std::string strPGCMD("$PGCMD,33,1*6C\r\n"); // Enable antenna output for PA6H
            std::string strCDCMD("$CDCMD,33,1*7C\r\n"); // Enable antenna output for PA1616S
            write(m_serialPort, strPGCMD.c_str(), strPGCMD.size());
            write(m_serialPort, strCDCMD.c_str(), strCDCMD.size());
            bSentAntennaCommands = true;
        }
    }

    m_parser.DispatchPending();
}

void GPS_Pi::receiveData()
{
    char read_buf[1024];
    auto num_bytes = read(m_serialPort, &read_buf, sizeof(read_buf));

    if (num_bytes < 0)
    {
        if (errno != EINTR && errno != EAGAIN)
            fprintf(stderr, "GPS serial read failed: %s\n", strerror(errno));
        return;
    }
    if (num_bytes == 0)
    {
        return;
    }

    for (auto i = 0; i < num_bytes; ++i)
    {
        auto ch                 = read_buf[i];
        sm_szBuffer[sm_iNext++] = ch;
        sm_iNext %= GPS_BUFSIZE;
        if (ch == '\n')
        {
            sm_szBuffer[sm_iNext++] = '\0';
            sm_iNext %= GPS_BUFSIZE;
            sm_nSentences += 1;
        }
    }
}

bool GPS_Pi::getSentence(std::string& strSentence)
{
    bool bFound = false;
    if (sm_nSentences > 0)
    {
        strSentence.clear();
        for (size_t i = sm_iHead; '\0' != sm_szBuffer[i]; i = (i + 1) % GPS_BUFSIZE)
        {
            strSentence += sm_szBuffer[i];
        }
        sm_iHead = (sm_iHead + strSentence.length() + 1) % GPS_BUFSIZE;
        sm_nSentences -= 1;
        bFound = true;
    }

    return bFound;
}

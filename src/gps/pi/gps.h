/*
 * GPS_Pi class - Raspberry Pi platform implementation
 *
 * POSIX UART transport for the platform-independent GPS parser
 *
 * (c) 2023-2025 Erik Tkal
 *
 */

#pragma once

#include <string>
#include <memory>
#include <mutex>

#include "common/async_task.h"
#include "gps_parser.h"

auto constexpr GPS_BUFSIZE            = 4096; // Circular buffer size

class GPS_Pi : public IAsyncTask
{
public:
    typedef std::shared_ptr<GPS_Pi> Shared;

    GPS_Pi(const char* szDevice);
    ~GPS_Pi();

    void SetSentenceCallback(void* pCtx, sentenceCallback pCB) { m_parser.SetSentenceCallback(pCtx, pCB); }
    void SetGpsDataCallback(void* pCtx, gpsDataCallback pCB) { m_parser.SetGpsDataCallback(pCtx, pCB); }
    int  Initialize();
    
    // IAsyncTask interface
    void Start() override;
    void Stop() override;
    bool IsRunning() const override;
    void DoWork() override;

private:
    void receiveData();

    std::string m_strDevice;
    int m_serialPort;
    bool m_bRunning;
    mutable std::mutex m_mtxRunning;

    // RX buffer management
    static char sm_szBuffer[GPS_BUFSIZE];
    static size_t sm_iHead;
    static size_t sm_iNext;
    static size_t sm_nSentences;
    static bool getSentence(std::string& strSentence);

    GPSParser m_parser;
};

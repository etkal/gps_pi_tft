/*
 * Platform-independent NMEA sentence processing.
 *
 * (c) 2023-2026 Erik Tkal
 */

#pragma once

#include "gps_data.h"

#include <cstdint>
#include <string>

class GPSParser
{
public:
    void SetSentenceCallback(void* pCtx, sentenceCallback pCB);
    void SetGpsDataCallback(void* pCtx, gpsDataCallback pCB);
    // nowMs must use the same monotonic clock for every sentence.
    bool ProcessSentence(std::string strSentence, std::uint64_t nowMs);
    // Call after processing a batch to send any pending GPS data update.
    void DispatchPending();

private:
    bool validateSentence(std::string& strSentence);
    std::string checkSum(const std::string& strSentence);
    std::string convertToDegrees(std::string strRaw, int width);

    bool m_bGSVInProgress {false};
    std::string m_strNumGSV;
    std::uint64_t m_nSatListTime {0};
    bool m_bSendGpsData {false};
    GPSData::Shared m_spGPSData;
    SatList m_mSatListIncoming;
    SatList m_mSatListPersistent;
    sentenceCallback m_pSentenceCallBack {nullptr};
    void* m_pSentenceCtx {nullptr};
    gpsDataCallback m_pGpsDataCallback {nullptr};
    void* m_pGpsDataCtx {nullptr};
};

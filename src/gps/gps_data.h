/*
 * Platform-independent GPS data and satellite information.
 *
 * (c) 2023-2026 Erik Tkal
 */

#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

class SatInfo
{
public:
    SatInfo(unsigned int num = 0, unsigned int el = 0, unsigned int az = 0, unsigned int rssi = 0, bool hasSky = true)
        : m_num(num), m_el(el), m_az(az), m_rssi(rssi), m_hasSky(hasSky)
    {
    }

    unsigned int m_num;
    unsigned int m_el;
    unsigned int m_az;
    unsigned int m_rssi;
    bool m_hasSky; // false when elevation/azimuth are not yet known
};

using SatList = std::map<unsigned int, SatInfo>;
using UsedList = std::vector<unsigned int>;

class GPSData
{
public:
    using Shared = std::shared_ptr<GPSData>;

    bool bHasPosition {false};
    bool bExternalAntenna {false};
    std::string strLatitude;
    std::string strLongitude;
    std::string strAltitude;
    std::string strAltitudeFeet;
    std::string strNumSats;
    std::string strGPSTimeRaw;
    std::string strGPSDateRaw;
    std::string strGPSTime;
    std::string strMode3D;
    std::string strSpeed;
    std::string strSpeedKts;
    std::string strSpeedKph;
    std::string strSpeedMph;
    SatList mSatList;
    UsedList vUsedList;
};

using sentenceCallback = void (*)(void* pCtx, std::string strSentence);
using gpsDataCallback = void (*)(void* pCtx, GPSData::Shared spGPSData);

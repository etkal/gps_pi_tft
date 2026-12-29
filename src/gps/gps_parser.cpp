/*
 * Platform-independent GPS sentence parser
 *
 * Provides NMEA-0183 sentence parsing and satellite tracking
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

#include "gps_parser.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <vector>

typedef enum eSentenceType
{
    kGPGGA,
    kGPGSA,
    kGPGSV,
    kGPRMC,
    kGPVTG,
    kPGTOP,
    kPCD,
} eSentenceType;

static std::map<std::string, eSentenceType> g_SentenceTypeMap = {
    {"$GPGGA", kGPGGA},
    {"$GPGSA", kGPGSA},
    {"$GPGSV", kGPGSV},
    {"$GPRMC", kGPRMC},
    {"$GPVTG", kGPVTG},
    {"$PGTOP", kPGTOP},
    {"$PCD",   kPCD  },
};

static bool isNumber(const std::string& value)
{
    if (value.empty())
        return false;
    char* end = nullptr;
    errno = 0;
    const double number = std::strtod(value.c_str(), &end);
    return end != value.c_str() && *end == '\0' && errno != ERANGE && std::isfinite(number);
}

static bool isCoordinate(const std::string& value, int maxDegrees)
{
    if (!isNumber(value))
        return false;
    const double raw = std::strtod(value.c_str(), nullptr);
    if (raw < 0 || raw > maxDegrees * 100.0)
        return false;
    return raw - std::floor(raw / 100.0) * 100.0 < 60.0;
}

static std::string formatDouble(double value, const char* unit)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(value < 100.0 ? 1 : 0);
    out << value << unit;
    return out.str();
}

void GPSParser::SetSentenceCallback(void* pCtx, sentenceCallback pCB)
{
    m_pSentenceCtx      = pCtx;
    m_pSentenceCallBack = pCB;
}

void GPSParser::SetGpsDataCallback(void* pCtx, gpsDataCallback pCB)
{
    m_pGpsDataCtx      = pCtx;
    m_pGpsDataCallback = pCB;
}

void GPSParser::DispatchPending()
{
    if (m_bSendGpsData)
    {
        m_bSendGpsData = false;
        if (m_pGpsDataCallback)
            m_pGpsDataCallback(m_pGpsDataCtx, m_spGPSData);
    }
}

bool GPSParser::ProcessSentence(std::string strSentence, std::uint64_t nowMs)
{
    // Validate the string
    if (!validateSentence(strSentence))
    {
        return false;
    }
    printf("%s\n", strSentence.c_str());

    if (NULL != m_pSentenceCallBack)
    {
        (*m_pSentenceCallBack)(m_pSentenceCtx, strSentence);
    }

    if (!m_spGPSData)
    {
        // Guarantee we have an object to update
        m_spGPSData           = std::make_shared<GPSData>();
        m_spGPSData->mSatList = m_mSatListPersistent; // restore any previous data
    }

    std::vector<std::string> vElems;
    std::stringstream s_stream(strSentence);
    while (s_stream.good())
    {
        std::string substr;
        getline(s_stream, substr, ','); // get first string delimited by comma
        vElems.push_back(substr);
    }
    if (!strSentence.empty() && strSentence.back() == ',')
        vElems.emplace_back();

    if (nowMs >= m_nSatListTime && nowMs - m_nSatListTime > 30000)
    {
        if (!m_spGPSData->mSatList.empty())
        {
            printf("Clearing vectors\n");
            m_spGPSData->mSatList.clear();
            m_spGPSData->vUsedList.clear();
        }
    }

    if (vElems.size() == 0)
    {
        printf("No elements found\n");
        return false;
    }

    if (g_SentenceTypeMap.find(vElems[0]) == g_SentenceTypeMap.end())
    {
        // printf("Ignoring %s\n", vElems[0].c_str());
        return false;
    }

    auto type = g_SentenceTypeMap.at(vElems[0]);

    size_t minimumFields = 0;
    switch (type)
    {
    case kGPGGA: minimumFields = 10; break;
    case kGPGSA: minimumFields = 15; break;
    case kGPGSV: minimumFields = 4; break;
    case kGPRMC: minimumFields = 8; break;
    case kPGTOP:
    case kPCD: minimumFields = 3; break;
    case kGPVTG: break;
    }
    if (vElems.size() < minimumFields)
    {
        fprintf(stderr, "Incomplete GPS sentence: %s\n", vElems[0].c_str());
        return false;
    }

    if ((type == kGPGGA && !vElems[9].empty() && !isNumber(vElems[9])) ||
        (type == kGPRMC && vElems[2] == "A" &&
         ((!vElems[3].empty() && !isCoordinate(vElems[3], 90)) ||
          (!vElems[5].empty() && !isCoordinate(vElems[5], 180)) ||
          (!vElems[7].empty() && !isNumber(vElems[7])))))
    {
        fprintf(stderr, "Invalid numeric field in GPS sentence: %s\n", vElems[0].c_str());
        return false;
    }

    if (m_bGSVInProgress && type != kGPGSV) // Did not complete
    {
        m_bGSVInProgress = false;
        m_mSatListIncoming.clear();
    }

    switch (type)
    {
    case kGPGGA: // Global Positioning System Fix Data
    {
        m_bSendGpsData = true;
        if (vElems[1].size() >= 6)
        {
            const auto& t = vElems[1];
            m_spGPSData->strGPSTimeRaw = t;
            m_spGPSData->strGPSTime = t.substr(0, 2) + ":" + t.substr(2, 2) + ":" + t.substr(4, 2) + "Z";
        }
        else
        {
            m_spGPSData->strGPSTimeRaw.clear();
            m_spGPSData->strGPSTime.clear();
        }
        if (!vElems[7].empty())
        {
            m_spGPSData->strNumSats = "Sat: " + vElems[7];
        }
        else
        {
            m_spGPSData->strNumSats.clear();
        }
        if (!vElems[9].empty())
        {
            double dMeters = std::stod(vElems[9].c_str());
            std::stringstream oss;
            if (dMeters < 1000.0)
            {
                oss << std::fixed << std::setfill(' ') << std::setprecision(1) << dMeters << "m";
            }
            else
            {
                oss << std::setfill(' ') << std::setprecision(0) << dMeters << "m";
            }
            m_spGPSData->strAltitude = oss.str();
            m_spGPSData->strAltitudeFeet = formatDouble(dMeters * 3.28084, " f");
        }
        else
        {
            m_spGPSData->strAltitude.clear();
            m_spGPSData->strAltitudeFeet.clear();
        }
        break;
    }
    case kGPGSA: // GPS DOP and active satellites
    {
        m_spGPSData->vUsedList.clear();
        m_spGPSData->strMode3D = vElems[2] + "D";
        if (vElems[2] == "1")
        {
            m_spGPSData->strMode3D = "";
        }
        for (int i = 3; i < 15; ++i)
        {
            if (!vElems[i].empty())
            {
                unsigned int satNum = atoi(vElems[i].c_str());
                if (satNum != 0)
                {
                    m_spGPSData->vUsedList.push_back(satNum);
                }
            }
            else
            {
                break;
            }
        }
        break;
    }
    case kGPGSV: // GPS Satellites in view
    {
        // Multipart, clear any previous data and re-gather
        if (vElems[2] == "1")
        {
            m_mSatListIncoming.clear();
            m_strNumGSV      = vElems[1];
            m_bGSVInProgress = true;
        }
        int nNumSatsInGSV = std::min(4, atoi(vElems[3].c_str()) - 4 * (atoi(vElems[2].c_str()) - 1));
        if (nNumSatsInGSV < 0 || vElems.size() < static_cast<size_t>(4 + 4 * nNumSatsInGSV))
        {
            fprintf(stderr, "Incomplete GPS satellite sentence\n");
            m_bGSVInProgress = false;
            m_mSatListIncoming.clear();
            return false;
        }
        if (m_bGSVInProgress)
        {
            for (int i = 4; i < 4 + 4 * nNumSatsInGSV; i += 4)
            {
                if (!vElems[i].empty())
                {
                    const bool hasSky = !vElems[i + 1].empty() && !vElems[i + 2].empty();
                    unsigned int num  = atoi(vElems[i].c_str());
                    unsigned int el   = atoi(vElems[i + 1].c_str());
                    unsigned int az   = atoi(vElems[i + 2].c_str());
                    unsigned int rssi = vElems[i + 3].empty() ? 0 : atoi(vElems[i + 3].c_str());
                    m_mSatListIncoming.emplace(std::make_pair(num, SatInfo(num, el, az, rssi, hasSky)));
                }
            }
            if (vElems[2] == m_strNumGSV) // Last one received
            {
                m_bGSVInProgress      = false;
                m_nSatListTime        = nowMs;
                m_spGPSData->mSatList = m_mSatListIncoming;
                m_mSatListPersistent  = m_spGPSData->mSatList; // Persist the list
            }
        }
        break;
    }
    case kGPRMC: // Recommended minimum specific GPS/Transit data
    {
        const bool hadPosition = m_spGPSData->bHasPosition;
        if (vElems[1].size() >= 6)
        {
            std::string& t          = vElems[1];
            if (t != m_spGPSData->strGPSTimeRaw)
                m_bSendGpsData = true;
            m_spGPSData->strGPSTimeRaw = t;
            m_spGPSData->strGPSTime = t.substr(0, 2) + ":" + t.substr(2, 2) + ":" + t.substr(4, 2) + "Z";
        }
        else
        {
            m_spGPSData->strGPSTime = "";
            m_spGPSData->strGPSTimeRaw.clear();
        }
        m_spGPSData->strGPSDateRaw = vElems.size() > 9 ? vElems[9] : "";
        if (vElems[2] == "A")
        {
            if (!vElems[3].empty() && !vElems[4].empty() && !vElems[5].empty() && !vElems[6].empty())
            {
                m_spGPSData->bHasPosition = true;
                m_spGPSData->strLatitude  = convertToDegrees(vElems[3], 7) + vElems[4];
                m_spGPSData->strLongitude = convertToDegrees(vElems[5], 8) + vElems[6];
            }
            else
            {
                m_spGPSData->bHasPosition = false;
                m_spGPSData->strLatitude.clear();
                m_spGPSData->strLongitude.clear();
            }
            if (m_spGPSData->bHasPosition && !vElems[7].empty())
            {
                double dKnots = std::stod(vElems[7].c_str());
                double dMph   = dKnots * 1.15078;
                std::stringstream oss;
                if (dMph < 10.0)
                {
                    oss << std::fixed << std::setfill(' ') << std::setprecision(1) << dMph << "mph";
                }
                else
                {
                    oss << std::setfill(' ') << std::setprecision(0) << dMph << "mph";
                }
                m_spGPSData->strSpeed = oss.str();
                m_spGPSData->strSpeedKts = formatDouble(dKnots, " kts");
                m_spGPSData->strSpeedKph = formatDouble(dKnots * 1.852, " kph");
                m_spGPSData->strSpeedMph = formatDouble(dMph, " mph");
            }
        }
        else
        {
            m_spGPSData->bHasPosition = false;
            m_spGPSData->strLatitude.clear();
            m_spGPSData->strLongitude.clear();
        }
        if (!m_spGPSData->bHasPosition || vElems[7].empty())
        {
            m_spGPSData->strSpeed.clear();
            m_spGPSData->strSpeedKts.clear();
            m_spGPSData->strSpeedKph.clear();
            m_spGPSData->strSpeedMph.clear();
        }
        if (hadPosition != m_spGPSData->bHasPosition)
            m_bSendGpsData = true;
        break;
    }
    case kPGTOP: // PA6H External antenna info
    {
        if (vElems[2] == "2")
        {
            m_spGPSData->bExternalAntenna = false;
        }
        if (vElems[2] == "3")
        {
            m_spGPSData->bExternalAntenna = true;
        }
        break;
    }
    case kPCD: // PA1616S External antenna info
    {
        if (vElems[2] == "1")
        {
            m_spGPSData->bExternalAntenna = false;
        }
        if (vElems[2] == "2")
        {
            m_spGPSData->bExternalAntenna = true;
        }
        break;
    }
    default:
        break;
    }
    return true;
}

bool GPSParser::validateSentence(std::string& strSentence)
{
    // Validate format and remove checksum and CRLF
    size_t nLen = strSentence.size();
    if (nLen < 1 || strSentence[0] != '$')
    {
        return false;
    }
    if (nLen < 6 || strSentence.substr(nLen - 2, 2) != "\r\n" || strSentence[nLen - 5] != '*')
    {
        return false;
    }
    std::string specifiedCheck  = strSentence.substr(nLen - 4, 2);
    std::string calculatedCheck = checkSum(strSentence.substr(1, nLen - 6));
    if (calculatedCheck != specifiedCheck)
    {
        return false;
    }

    strSentence = strSentence.substr(0, nLen - 5);

    return true;
}

std::string GPSParser::checkSum(const std::string& strSentence)
{
    uint8_t check = 0;
    for (const char& c : strSentence)
    {
        check ^= (uint8_t)c;
    }
    std::stringstream oss;
    oss << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << (unsigned int)check;
    return oss.str();
}

std::string GPSParser::convertToDegrees(std::string strRaw, int width)
{
    // Convert (D)DDMM.mmmm to decimal degrees
    double dRawAsDouble = stod(strRaw);
    int firstdigits     = int(dRawAsDouble / 100);
    double nexttwodigits = dRawAsDouble - double(firstdigits * 100);
    double converted    = double(firstdigits) + nexttwodigits / 60.0;
    std::stringstream oss;
    oss << std::fixed << std::setw(width) << std::setfill(' ') << std::setprecision(4) << converted;
    return oss.str();
}


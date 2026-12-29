#ifdef NDEBUG
#undef NDEBUG
#endif

#include "gps/gps_parser.h"

#include <cassert>
#include <cstdio>
#include <string>

struct Result
{
    GPSData::Shared data;
    int dataCalls = 0;
    int sentenceCalls = 0;
};

static void onData(void* context, GPSData::Shared data)
{
    auto& result = *static_cast<Result*>(context);
    result.data = data;
    ++result.dataCalls;
}

static void onSentence(void* context, std::string)
{
    ++static_cast<Result*>(context)->sentenceCalls;
}

static std::string sentence(const std::string& body)
{
    unsigned char checksum = 0;
    for (char c : body)
        checksum ^= static_cast<unsigned char>(c);
    char suffix[8];
    std::snprintf(suffix, sizeof(suffix), "*%02X\r\n", checksum);
    return "$" + body + suffix;
}

int main()
{
    GPSParser parser;
    Result result;
    parser.SetGpsDataCallback(&result, onData);
    parser.SetSentenceCallback(&result, onSentence);

    assert(!parser.ProcessSentence("$GPGGA,1*00\r\n", 0));
    parser.DispatchPending();
    assert(result.sentenceCalls == 0 && result.dataCalls == 0);

    assert(parser.ProcessSentence(sentence("GPGSV,1,1,01,03,45,120,40"), 1000));
    assert(parser.ProcessSentence(sentence("GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M"), 1000));
    assert(result.sentenceCalls == 2 && result.dataCalls == 0);
    parser.DispatchPending();
    assert(result.dataCalls == 1 && result.data->mSatList.size() == 1);
    assert(result.data->strAltitudeFeet == "1789 f");

    assert(parser.ProcessSentence(sentence("GPGSV,1,1,01,20,,,13"), 1000));
    assert(parser.ProcessSentence(sentence("GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M"), 1000));
    parser.DispatchPending();
    assert(result.data->mSatList.size() == 1 && !result.data->mSatList.at(20).m_hasSky);
    assert(result.data->mSatList.at(20).m_rssi == 13);
    assert(parser.ProcessSentence(sentence("GPGSV,1,1,01,03,45,120,40"), 1000));
    assert(parser.ProcessSentence(sentence("GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M"), 1000));
    parser.DispatchPending();

    assert(parser.ProcessSentence(sentence("GPGGA,123520,4807.038,N,01131.000,E,1,08,0.9,545.4,M"), 31000));
    parser.DispatchPending();
    assert(result.data->mSatList.size() == 1);
    assert(parser.ProcessSentence(sentence("GPGGA,123521,4807.038,N,01131.000,E,1,08,0.9,545.4,M"), 31001));
    parser.DispatchPending();
    assert(result.data->mSatList.empty());

    GPSParser other;
    Result otherResult;
    other.SetGpsDataCallback(&otherResult, onData);
    assert(other.ProcessSentence(sentence("GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394"), 1));
    other.DispatchPending();
    assert(otherResult.data && otherResult.data->bHasPosition);
    assert(result.data->strGPSDateRaw.empty());
}

#ifdef NDEBUG
#undef NDEBUG
#endif

#include "gps/pi/gps.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <string>
#include <unistd.h>

static GPSData::Shared result;
static int dataCallbacks = 0;
static void onData(void*, GPSData::Shared data) { result = data; ++dataCallbacks; }

static void sendSentence(int master, const std::string& body)
{
    unsigned char checksum = 0;
    for (char c : body)
        checksum ^= static_cast<unsigned char>(c);
    char suffix[8];
    std::snprintf(suffix, sizeof(suffix), "*%02X\r\n", checksum);
    const std::string sentence = "$" + body + suffix;
    assert(write(master, sentence.data(), sentence.size()) == static_cast<ssize_t>(sentence.size()));
}

static void pump(GPS_Pi& gps)
{
    for (int i = 0; i < 10; ++i)
    {
        gps.DoWork();
        usleep(1000);
    }
}

int main()
{
    int master = posix_openpt(O_RDWR | O_NOCTTY);
    assert(master >= 0);
    assert(grantpt(master) == 0 && unlockpt(master) == 0);
    const char* path = ptsname(master);
    assert(path);
    {
        GPS_Pi gps(path);
        assert(gps.Initialize() == 0);
        gps.SetGpsDataCallback(nullptr, onData);
        gps.Start();
        const std::string sentences =
            "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n"
            "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47\r\n";
        assert(write(master, sentences.data(), sentences.size()) == static_cast<ssize_t>(sentences.size()));
        for (int i = 0; i < 50 && !result; ++i)
        {
            gps.DoWork();
            usleep(1000);
        }
        assert(result && result->bHasPosition);
        assert(result->strLatitude.find("48.1173N") != std::string::npos);
        assert(result->strLongitude.find("11.5167E") != std::string::npos);
        assert(result->strAltitude == "545.4m");
        assert(result->strAltitudeFeet == "1789 f");
        assert(result->strGPSTimeRaw == "123519");
        assert(result->strGPSDateRaw == "230394");
        assert(result->strSpeedKts == "22.4 kts");
        assert(result->strSpeedKph == "41.5 kph");
        assert(result->strSpeedMph == "25.8 mph");
        const std::string incomplete = "$GPGGA,1*4B\r\n";
        assert(write(master, incomplete.data(), incomplete.size()) == static_cast<ssize_t>(incomplete.size()));
        pump(gps);
        assert(dataCallbacks == 1);
        sendSentence(master, "GPRMC,123520,A,invalid,N,01131.000,E,1.0,0,230394");
        pump(gps);
        assert(dataCallbacks == 1);
        assert(result->strLatitude.find("48.1173N") != std::string::npos);

        sendSentence(master, "GPRMC,123520,A,1e100,N,01131.000,E,1.0,0,230394");
        pump(gps);
        assert(dataCallbacks == 1);

        sendSentence(master, "GPRMC,123519,V,,,,,,,230394");
        pump(gps);
        assert(dataCallbacks == 2);
        assert(!result->bHasPosition);
        assert(result->strLatitude.empty() && result->strLongitude.empty());
        assert(result->strSpeed.empty() && result->strSpeedKts.empty());
        assert(result->strSpeedKph.empty() && result->strSpeedMph.empty());

        sendSentence(master, "GPRMC,123520,V,,,,,,,230394");
        pump(gps);
        assert(dataCallbacks == 3);
        assert(result->strGPSTime == "12:35:20Z");

        sendSentence(master, "GPGGA,123520,,,,,,,,");
        pump(gps);
        assert(result->strAltitude.empty() && result->strAltitudeFeet.empty());
        assert(result->strNumSats.empty());
        gps.Stop();
    }
    close(master);
}

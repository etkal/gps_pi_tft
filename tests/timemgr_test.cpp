#ifdef NDEBUG
#undef NDEBUG
#endif

#include "common/timemgr.h"

#include <cassert>
#include <cstdlib>
#include <ctime>

int main()
{
    assert(setenv("TZ", "America/New_York", 1) == 0);
    tzset();
    TimeMgr::InitializeSingleton();
    assert(!TimeMgr::SetTimeFromNtp());
    assert(!TimeMgr::AttemptNtpTimeSync());

    std::tm local {};
    assert(TimeMgr::LocalTimeFromGps("065959", "100324", local));
    assert(local.tm_hour == 1 && local.tm_min == 59 && local.tm_sec == 59);
    assert(TimeMgr::LocalTimeFromGps("070000", "100324", local));
    assert(local.tm_hour == 3 && local.tm_min == 0);
    assert(!TimeMgr::LocalTimeFromGps("250000", "100324", local));
    assert(!TimeMgr::LocalTimeFromGps("120000", "300224", local));
    assert(!TimeMgr::LocalTimeFromGps("120000", "", local));

    assert(setenv("TZ", "Asia/Kolkata", 1) == 0);
    tzset();
    assert(TimeMgr::LocalTimeFromGps("203000", "311223", local));
    assert(local.tm_year == 124 && local.tm_mon == 0 && local.tm_mday == 1);
    assert(local.tm_hour == 2 && local.tm_min == 0);
    assert(TimeMgr::TimeZoneOffsetHours() == 5.5f);
    const std::time_t now = std::time(nullptr);
    assert(localtime_r(&now, &local));
    char date[16] {};
    assert(std::strftime(date, sizeof(date), "%Y-%m-%d", &local) > 0);
    assert(TimeMgr::FormatCurrentDate() == date);

    TimeMgr::SetTimeZoneName("America/New_York");
    assert(TimeMgr::LocalTimeFromGps("120000", "010724", local));
    assert(local.tm_hour == 8);
    assert(TimeMgr::LocalTimeFromGps("120000", "010124", local));
    assert(local.tm_hour == 7);
    TimeMgr::SetTimeZoneName("Not/A_Zone");
    assert(!TimeMgr::LocalTimeFromGps("120000", "010124", local));
}

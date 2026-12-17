#include "lunar/Holidays.h"
#include "lunar/HolidayCache.h"
#include "lunar/LunarConverter.h"

#include <windows.h>

namespace {

struct LunarHolidayDef {
    int month;
    int day;
    const wchar_t* name;
    bool isHoliday;
};

constexpr LunarHolidayDef lunarFestivals[] = {
    {1, 1, L"春节", true},
    {1, 2, L"初二", true},
    {1, 15, L"元宵节", false},
    {2, 2, L"龙抬头", false},
    {5, 5, L"端午节", true},
    {7, 7, L"七夕节", false},
    {7, 15, L"中元节", false},
    {8, 15, L"中秋节", true},
    {9, 9, L"重阳节", false},
    {12, 8, L"腊八节", false},
    {12, 23, L"小年", false},
    {12, 0, L"除夕", true},  // 0 表示该月最后一天，可能为廿九或三十
};

int festivalDay(int year, const LunarHolidayDef& festival)
{
    return festival.day ? festival.day : LunarConverter::daysInLunarMonth(year, festival.month);
}

std::wstring separateHolidayNames(std::wstring names)
{
    std::wstring result;
    for (const wchar_t character : names) {
        if (character == L'、' || character == L'，' || character == L',') {
            result += L"\r\n";
        } else {
            result += character;
        }
    }
    return result;
}

} // namespace

std::vector<Holiday> Holidays::holidaysForDate(int year, int month, int day)
{
    std::vector<Holiday> result;

    auto solar = solarHolidays(year, month, day);
    result.insert(result.end(), solar.begin(), solar.end());

    // 农历节日
    LunarDate lunar = LunarConverter::solarToLunar(year, month, day);
    if (lunar.year > 0 && !lunar.isLeapMonth) {
        auto lunarH = lunarHolidays(lunar.year, lunar.month, lunar.day);
        result.insert(result.end(), lunarH.begin(), lunarH.end());
    }

    return result;
}

std::vector<Holiday> Holidays::holidaysForMonth(int year, int month)
{
    std::vector<Holiday> result;
    int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))) {
        daysInMonth[1] = 29;
    }
    for (int d = 1; d <= daysInMonth[month - 1]; d++) {
        auto h = holidaysForDate(year, month, d);
        result.insert(result.end(), h.begin(), h.end());
    }
    return result;
}

std::wstring Holidays::holidayName(int year, int month, int day)
{
    auto holidays = holidaysForDate(year, month, day);
    if (holidays.empty()) return L"";

    std::wstring names;
    for (const auto& holiday : holidays) {
        if (!names.empty()) names += L"\r\n";
        names += holiday.name;
    }
    return names;
}

std::wstring Holidays::statutoryHolidayName(int year, int month, int day)
{
    const StatutoryHolidayInfo cachedHoliday = HolidayCache::instance().holidayForDate(year, month, day);
    if (cachedHoliday.isKnown) {
        return cachedHoliday.isOffDay ? separateHolidayNames(cachedHoliday.name) : L"";
    }

    // 网络缓存首次建立前的离线后备，确保 2026 年仍可正确显示。
    // 放假安排每年不同。新增年份时，请按国务院办公厅发布的节假日安排更新这里。
    struct StatutoryHolidayRange {
        int startDate;
        int endDate;
        const wchar_t* name;
    };

    static const StatutoryHolidayRange ranges[] = {
        // 2026 年节假日放假日期；调休上班日不在此列表中。
        {20260101, 20260103, L"元旦"},
        {20260215, 20260223, L"春节"},
        {20260404, 20260406, L"清明节"},
        {20260501, 20260505, L"劳动节"},
        {20260619, 20260621, L"端午节"},
        {20260925, 20260927, L"中秋节"},
        {20261001, 20261007, L"国庆节"},
    };

    const int date = year * 10000 + month * 100 + day;
    for (const auto& range : ranges) {
        if (date >= range.startDate && date <= range.endDate) {
            return range.name;
        }
    }
    return L"";
}

bool Holidays::isStatutoryHolidayStart(int year, int month, int day)
{
    const std::wstring holidayName = statutoryHolidayName(year, month, day);
    if (holidayName.empty()) return false;

    SYSTEMTIME current = {};
    current.wYear = static_cast<WORD>(year);
    current.wMonth = static_cast<WORD>(month);
    current.wDay = static_cast<WORD>(day);

    FILETIME currentFileTime = {};
    if (!SystemTimeToFileTime(&current, &currentFileTime)) return true;

    ULARGE_INTEGER timestamp = {};
    timestamp.LowPart = currentFileTime.dwLowDateTime;
    timestamp.HighPart = currentFileTime.dwHighDateTime;
    constexpr ULONGLONG kTicksPerDay = 24ULL * 60 * 60 * 10000000ULL;
    if (timestamp.QuadPart < kTicksPerDay) return true;
    timestamp.QuadPart -= kTicksPerDay;

    FILETIME previousFileTime = {};
    previousFileTime.dwLowDateTime = timestamp.LowPart;
    previousFileTime.dwHighDateTime = timestamp.HighPart;
    SYSTEMTIME previous = {};
    if (!FileTimeToSystemTime(&previousFileTime, &previous)) return true;

    return holidayName != statutoryHolidayName(previous.wYear, previous.wMonth, previous.wDay);
}

std::vector<Holiday> Holidays::solarHolidays(int year, int month, int day)
{
    std::vector<Holiday> result;

    // 阳历固定节日
    struct SolarHolidayDef {
        int month;
        int day;
        const wchar_t* name;
        bool isHoliday;
    };

    static SolarHolidayDef defs[] = {
        {1, 1, L"元旦", true},
        {2, 14, L"情人节", false},
        {3, 8, L"妇女节", false},
        {3, 12, L"植树节", false},
        {4, 1, L"愚人节", false},
        {5, 1, L"劳动节", true},
        {5, 4, L"青年节", false},
        {6, 1, L"儿童节", false},
        {7, 1, L"建党节", false},
        {8, 1, L"建军节", false},
        {9, 10, L"教师节", false},
        {10, 1, L"国庆节", true},
        {10, 31, L"万圣节", false},
        {11, 11, L"光棍节", false},
        {12, 24, L"平安夜", false},
        {12, 25, L"圣诞节", false},
    };

    for (const auto& d : defs) {
        if (d.month == month && d.day == day) {
            Holiday h;
            h.name = d.name;
            h.year = year;
            h.month = month;
            h.day = day;
            h.isLunar = false;
            h.isHoliday = d.isHoliday;
            result.push_back(h);
        }
    }

    // 母亲节（5月第二个周日）
    if (month == 5) {
        int weekday = getDayOfWeek(year, 5, 1);
        int secondSunday = 1 + ((7 - weekday) % 7) + 7;
        if (day == secondSunday) {
            Holiday h;
            h.name = L"母亲节";
            h.year = year; h.month = 5; h.day = day;
            h.isLunar = false; h.isHoliday = false;
            result.push_back(h);
        }
    }

    // 父亲节（6月第三个周日）
    if (month == 6) {
        int weekday = getDayOfWeek(year, 6, 1);
        int thirdSunday = 1 + ((7 - weekday) % 7) + 14;
        if (day == thirdSunday) {
            Holiday h;
            h.name = L"父亲节";
            h.year = year; h.month = 6; h.day = day;
            h.isLunar = false; h.isHoliday = false;
            result.push_back(h);
        }
    }

    return result;
}

std::vector<Holiday> Holidays::lunarHolidays(int lunarYear, int lunarMonth, int lunarDay)
{
    std::vector<Holiday> result;

    for (const auto& d : lunarFestivals) {
        if (d.month == lunarMonth && festivalDay(lunarYear, d) == lunarDay) {
            Holiday h;
            h.name = d.name;
            h.year = lunarYear;
            h.month = lunarMonth;
            h.day = lunarDay;
            h.isLunar = true;
            h.isHoliday = d.isHoliday;
            result.push_back(h);
        }
    }

    return result;
}

Holiday Holidays::nextLunarHoliday(int year, int month, int day)
{
    const auto lunar = LunarConverter::solarToLunar(year, month, day);
    if (!lunar.year) return {};
    for (int y = lunar.year; y <= lunar.year + 1 && y <= 2100; ++y) {
        for (const auto& festival : lunarFestivals) {
            if (y == lunar.year && festival.month < lunar.month) continue;
            const int d = festivalDay(y, festival);
            if (y == lunar.year && festival.month == lunar.month && (lunar.isLeapMonth || d <= lunar.day)) continue;
            Holiday next{};
            LunarConverter::lunarToSolar(y, festival.month, d, false, next.year, next.month, next.day);
            if (next.year > 2100) return {};
            next.name = festival.name;
            next.isLunar = true;
            next.isHoliday = festival.isHoliday;
            return next;
        }
    }
    return {};
}

int Holidays::getDayOfWeek(int year, int month, int day)
{
    // Zeller's formula
    if (month < 3) { month += 12; year--; }
    int c = year / 100;
    int y = year % 100;
    int w = (y + y / 4 + c / 4 - 2 * c + 26 * (month + 1) / 10 + day - 1) % 7;
    return (w + 7) % 7; // 0=Sunday
}

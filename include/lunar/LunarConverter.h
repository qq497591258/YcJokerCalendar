#ifndef LUNARCONVERTER_H
#define LUNARCONVERTER_H

#include <string>

struct LunarDate {
    int year;
    int month;
    int day;
    bool isLeapMonth = false;
    int monthDays = 0;  // 含闰月在内，当前月实际天数
    std::wstring yearGanZhi;    // 天干地支年
    std::wstring monthGanZhi;   // 天干地支月
    std::wstring dayGanZhi;     // 天干地支日
    std::wstring animalYear;    // 生肖年
};

class LunarConverter
{
public:
    static LunarDate solarToLunar(int year, int month, int day);
    static void lunarToSolar(int lunarYear, int lunarMonth, int lunarDay, bool isLeapMonth, int& outYear, int& outMonth, int& outDay);
    static std::wstring lunarDateString(const LunarDate& lunar);
    static std::wstring lunarDayString(int day);
    static std::wstring lunarMonthString(int month);
    static std::wstring ganZhiYear(int lunarYear);
    static std::wstring animalYear(int lunarYear);

    static int daysInLunarMonth(int year, int month);
    static long long daysBetween(int y1, int m1, int d1, int y2, int m2, int d2);
    static void addDaysToDate(int year, int month, int day, int daysToAdd, int& outYear, int& outMonth, int& outDay);

    // 公开访问
    static const wchar_t* lunarMonthNames[];
    static const wchar_t* lunarDayNames[];

private:
    static const unsigned int lunarInfo[];
    static const wchar_t* ganNames[];
    static const wchar_t* zhiNames[];
    static const wchar_t* animalNames[];

    static int daysInLunarYear(int year);
    static bool isLeapMonth(int year, int month);
    static int leapMonth(int year);
    static int daysInLeapMonth(int year);
};

#endif // LUNARCONVERTER_H

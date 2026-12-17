#ifndef HOLIDAYS_H
#define HOLIDAYS_H

#include <string>
#include <vector>

class HolidayCache;

struct Holiday {
    std::wstring name;
    int year;
    int month;
    int day;
    bool isLunar;   // true = 按农历日期
    bool isHoliday; // true = 假日, false = 纪念日
};

class Holidays
{
public:
    static std::vector<Holiday> holidaysForDate(int year, int month, int day);
    static std::vector<Holiday> holidaysForMonth(int year, int month);
    static std::wstring holidayName(int year, int month, int day);
    // 返回下一个传统节日的公历日期；超出历表范围时名称为空。
    static Holiday nextLunarHoliday(int year, int month, int day);
    // 优先读取本地缓存；空字符串表示非放假日。
    static std::wstring statutoryHolidayName(int year, int month, int day);
    static bool isStatutoryHolidayStart(int year, int month, int day);

private:
    static std::vector<Holiday> solarHolidays(int year, int month, int day);
    static std::vector<Holiday> lunarHolidays(int lunarYear, int lunarMonth, int lunarDay);
    static int getDayOfWeek(int year, int month, int day);
};

#endif // HOLIDAYS_H

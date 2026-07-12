#ifndef HOLIDAYS_H
#define HOLIDAYS_H

#include <string>
#include <vector>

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

private:
    static std::vector<Holiday> solarHolidays(int year, int month, int day);
    static std::vector<Holiday> lunarHolidays(int lunarYear, int lunarMonth, int lunarDay);
    static int getDayOfWeek(int year, int month, int day);
};

#endif // HOLIDAYS_H

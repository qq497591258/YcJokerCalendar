#include "lunar/Holidays.h"
#include "lunar/LunarConverter.h"

QList<Holiday> Holidays::holidaysForDate(const QDate &date)
{
    QList<Holiday> result;

    // 公历节日
    result.append(solarHolidays(date.year(), date.month(), date.day()));

    // 农历节日
    LunarDate lunar = LunarConverter::solarToLunar(date);
    result.append(lunarHolidays(lunar.year, lunar.month, lunar.day));

    return result;
}

QList<Holiday> Holidays::holidaysForMonth(int year, int month)
{
    QList<Holiday> result;
    QDate date(year, month, 1);

    for (int day = 1; day <= date.daysInMonth(); ++day) {
        QDate d(year, month, day);
        auto holidays = holidaysForDate(d);
        for (auto &h : holidays) {
            h.date = d;
            result.append(h);
        }
    }

    return result;
}

QString Holidays::holidayName(const QDate &date)
{
    auto holidays = holidaysForDate(date);
    if (holidays.isEmpty()) return QString();
    return holidays.first().name;
}

QList<Holiday> Holidays::solarHolidays(int year, int month, int day)
{
    Q_UNUSED(year)
    QList<Holiday> result;

    auto addHoliday = [&](int m, int d, const QString &name, bool isHol) {
        if (month == m && day == d) {
            Holiday h;
            h.name = name;
            h.isLunar = false;
            h.isHoliday = isHol;
            result.append(h);
        }
    };

    // 公历节日
    addHoliday(1,  1,  "元旦",     true);
    addHoliday(2,  14, "情人节",   false);
    addHoliday(3,  8,  "妇女节",   false);
    addHoliday(3,  12, "植树节",   false);
    addHoliday(4,  1,  "愚人节",   false);
    addHoliday(5,  1,  "劳动节",   true);
    addHoliday(5,  4,  "青年节",   false);
    addHoliday(6,  1,  "儿童节",   false);
    addHoliday(7,  1,  "建党节",   false);
    addHoliday(8,  1,  "建军节",   false);
    addHoliday(9,  10, "教师节",   false);
    addHoliday(10, 1,  "国庆节",   true);
    addHoliday(12, 25, "圣诞节",   false);

    return result;
}

QList<Holiday> Holidays::lunarHolidays(int lunarYear, int lunarMonth, int lunarDay)
{
    Q_UNUSED(lunarYear)
    QList<Holiday> result;

    auto addHoliday = [&](int m, int d, const QString &name, bool isHol) {
        if (lunarMonth == m && lunarDay == d) {
            Holiday h;
            h.name = name;
            h.isLunar = true;
            h.isHoliday = isHol;
            result.append(h);
        }
    };

    // 农历传统节日
    addHoliday(1,  1,  "春节",     true);
    addHoliday(1,  15, "元宵节",   false);
    addHoliday(2,  2,  "龙抬头",   false);
    addHoliday(5,  5,  "端午节",   true);
    addHoliday(7,  7,  "七夕节",   false);
    addHoliday(7,  15, "中元节",   false);
    addHoliday(8,  15, "中秋节",   true);
    addHoliday(9,  9,  "重阳节",   false);
    addHoliday(12, 8,  "腊八节",   false);
    addHoliday(12, 23, "小年",     false);
    addHoliday(12, 30, "除夕",     true);  // 可能是29

    return result;
}

#ifndef LUNARCONVERTER_H
#define LUNARCONVERTER_H

#include <QDate>
#include <QString>

struct LunarDate {
    int year;
    int month;
    int day;
    bool isLeapMonth = false;
    QString yearGanZhi;    // 天干地支年
    QString monthGanZhi;   // 天干地支月
    QString dayGanZhi;     // 天干地支日
    QString animalYear;    // 生肖年
};

class LunarConverter
{
public:
    static LunarDate solarToLunar(const QDate &solarDate);
    static QDate lunarToSolar(int year, int month, int day, bool isLeapMonth = false);
    static QString lunarDateString(const LunarDate &lunar);
    static QString ganZhiYear(int lunarYear);
    static QString animalYear(int lunarYear);

    // 公开访问（CalendarWidget 需要直接访问月名/日名数组）
    static const QString lunarMonthNames[];
    static const QString lunarDayNames[];

private:
    // 农历数据表 (1900-2100)
    static const unsigned int lunarInfo[];
    static const QString ganNames[];
    static const QString zhiNames[];
    static const QString animalNames[];

    static int daysInLunarYear(int year);
    static int daysInLunarMonth(int year, int month);
    static bool isLeapMonth(int year, int month);
    static int leapMonth(int year);
    static int daysInLeapMonth(int year);
};

#endif // LUNARCONVERTER_H

#ifndef HOLIDAYS_H
#define HOLIDAYS_H

#include <QDate>
#include <QString>
#include <QList>

struct Holiday {
    QString name;
    QDate date;
    bool isLunar;   // true = 按农历日期
    bool isHoliday; // true = 假日, false = 纪念日
};

class Holidays
{
public:
    static QList<Holiday> holidaysForDate(const QDate &date);
    static QList<Holiday> holidaysForMonth(int year, int month);
    static QString holidayName(const QDate &date);

private:
    static QList<Holiday> solarHolidays(int year, int month, int day);
    static QList<Holiday> lunarHolidays(int lunarYear, int lunarMonth, int lunarDay);
};

#endif // HOLIDAYS_H

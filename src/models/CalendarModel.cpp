#include "models/CalendarModel.h"

CalendarModel::CalendarModel(QObject *parent)
    : QObject(parent)
{
}

QList<Event> CalendarModel::eventsForDate(const QDate &date) const
{
    Q_UNUSED(date)
    // 后续连接 EventDao 实现
    return {};
}

QList<Event> CalendarModel::eventsForMonth(int year, int month) const
{
    Q_UNUSED(year)
    Q_UNUSED(month)
    return {};
}

bool CalendarModel::hasEventsOnDate(const QDate &date) const
{
    Q_UNUSED(date)
    return false;
}

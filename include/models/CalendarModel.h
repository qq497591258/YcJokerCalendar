#ifndef CALENDARMODEL_H
#define CALENDARMODEL_H

#include <QObject>
#include <QDate>
#include <QList>
#include "models/Event.h"

class CalendarModel : public QObject
{
    Q_OBJECT

public:
    explicit CalendarModel(QObject *parent = nullptr);

    QList<Event> eventsForDate(const QDate &date) const;
    QList<Event> eventsForMonth(int year, int month) const;
    bool hasEventsOnDate(const QDate &date) const;

signals:
    void eventsChanged();
};

#endif // CALENDARMODEL_H

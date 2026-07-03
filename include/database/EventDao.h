#ifndef EVENTDAO_H
#define EVENTDAO_H

#include <QObject>
#include <QList>
#include <QDate>
#include "models/Event.h"

class EventDao : public QObject
{
    Q_OBJECT

public:
    explicit EventDao(QObject *parent = nullptr);

    QList<Event> getAllEvents();
    Event getEventById(int id);
    QList<Event> getEventsByDate(const QDate &date);
    QList<Event> getEventsByMonth(int year, int month);
    QList<Event> getUpcomingEvents(int limit = 10);

    int insertEvent(const Event &event);
    bool updateEvent(const Event &event);
    bool deleteEvent(int id);
};

#endif // EVENTDAO_H

#ifndef EVENTDAO_H
#define EVENTDAO_H

#include <vector>
#include <string>
#include "models/Event.h"

struct sqlite3;

class EventDao
{
public:
    EventDao();
    ~EventDao();

    std::vector<Event> getAllEvents();
    Event getEventById(int id);
    std::vector<Event> getEventsByDate(int year, int month, int day);
    std::vector<Event> getEventsByMonth(int year, int month);
    std::vector<Event> getUpcomingEvents(int limit = 10);

    int insertEvent(const Event& event);
    bool updateEvent(const Event& event);
    bool deleteEvent(int id);

private:
    Event eventFromStmt(struct sqlite3_stmt* stmt);
};

#endif // EVENTDAO_H

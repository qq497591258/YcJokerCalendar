#include "database/EventDao.h"
#include "database/DatabaseManager.h"
#include "models/Event.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QDebug>

EventDao::EventDao(QObject *parent)
    : QObject(parent)
{
}

QList<Event> EventDao::getAllEvents()
{
    QList<Event> events;
    QSqlQuery query("SELECT * FROM events ORDER BY date, time");

    while (query.next()) {
        Event e;
        e.id = query.value("id").toInt();
        e.title = query.value("title").toString();
        e.description = query.value("description").toString();
        e.date = QDate::fromString(query.value("date").toString(), "yyyy-MM-dd");
        e.time = QTime::fromString(query.value("time").toString(), "HH:mm");
        e.reminderMinutes = query.value("reminder_minutes").toInt();
        e.repeatRule = query.value("repeat_rule").toString();
        e.colorTag = query.value("color_tag").toString();
        e.createdAt = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODate);
        e.updatedAt = QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODate);
        events.append(e);
    }

    return events;
}

Event EventDao::getEventById(int id)
{
    Event e;
    QSqlQuery query;
    query.prepare("SELECT * FROM events WHERE id = ?");
    query.addBindValue(id);

    if (query.exec() && query.next()) {
        e.id = query.value("id").toInt();
        e.title = query.value("title").toString();
        e.description = query.value("description").toString();
        e.date = QDate::fromString(query.value("date").toString(), "yyyy-MM-dd");
        e.time = QTime::fromString(query.value("time").toString(), "HH:mm");
        e.reminderMinutes = query.value("reminder_minutes").toInt();
        e.repeatRule = query.value("repeat_rule").toString();
        e.colorTag = query.value("color_tag").toString();
        e.createdAt = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODate);
        e.updatedAt = QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODate);
    }

    return e;
}

QList<Event> EventDao::getEventsByDate(const QDate &date)
{
    QList<Event> events;
    QSqlQuery query;
    query.prepare("SELECT * FROM events WHERE date = ? ORDER BY time");
    query.addBindValue(date.toString("yyyy-MM-dd"));

    if (query.exec()) {
        while (query.next()) {
            Event e;
            e.id = query.value("id").toInt();
            e.title = query.value("title").toString();
            e.description = query.value("description").toString();
            e.date = QDate::fromString(query.value("date").toString(), "yyyy-MM-dd");
            e.time = QTime::fromString(query.value("time").toString(), "HH:mm");
            e.reminderMinutes = query.value("reminder_minutes").toInt();
            e.repeatRule = query.value("repeat_rule").toString();
            e.colorTag = query.value("color_tag").toString();
            e.createdAt = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODate);
            e.updatedAt = QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODate);
            events.append(e);
        }
    }

    return events;
}

QList<Event> EventDao::getEventsByMonth(int year, int month)
{
    QList<Event> events;
    QString pattern = QString("%1-%2-__").arg(year).arg(month, 2, 10, QChar('0'));

    QSqlQuery query;
    query.prepare("SELECT * FROM events WHERE date LIKE ? ORDER BY date, time");
    query.addBindValue(pattern);

    if (query.exec()) {
        while (query.next()) {
            Event e;
            e.id = query.value("id").toInt();
            e.title = query.value("title").toString();
            e.description = query.value("description").toString();
            e.date = QDate::fromString(query.value("date").toString(), "yyyy-MM-dd");
            e.time = QTime::fromString(query.value("time").toString(), "HH:mm");
            e.reminderMinutes = query.value("reminder_minutes").toInt();
            e.repeatRule = query.value("repeat_rule").toString();
            e.colorTag = query.value("color_tag").toString();
            e.createdAt = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODate);
            e.updatedAt = QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODate);
            events.append(e);
        }
    }

    return events;
}

QList<Event> EventDao::getUpcomingEvents(int limit)
{
    QList<Event> events;
    QString today = QDate::currentDate().toString("yyyy-MM-dd");

    QSqlQuery query;
    query.prepare("SELECT * FROM events WHERE date >= ? ORDER BY date, time LIMIT ?");
    query.addBindValue(today);
    query.addBindValue(limit);

    if (query.exec()) {
        while (query.next()) {
            Event e;
            e.id = query.value("id").toInt();
            e.title = query.value("title").toString();
            e.description = query.value("description").toString();
            e.date = QDate::fromString(query.value("date").toString(), "yyyy-MM-dd");
            e.time = QTime::fromString(query.value("time").toString(), "HH:mm");
            e.reminderMinutes = query.value("reminder_minutes").toInt();
            e.repeatRule = query.value("repeat_rule").toString();
            e.colorTag = query.value("color_tag").toString();
            e.createdAt = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODate);
            e.updatedAt = QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODate);
            events.append(e);
        }
    }

    return events;
}

int EventDao::insertEvent(const Event &event)
{
    QSqlQuery query;
    query.prepare(
        "INSERT INTO events (title, description, date, time, reminder_minutes, repeat_rule, color_tag) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)"
    );
    query.addBindValue(event.title);
    query.addBindValue(event.description);
    query.addBindValue(event.date.toString("yyyy-MM-dd"));
    query.addBindValue(event.time.toString("HH:mm"));
    query.addBindValue(event.reminderMinutes);
    query.addBindValue(event.repeatRule);
    query.addBindValue(event.colorTag);

    if (query.exec()) {
        return query.lastInsertId().toInt();
    }

    qWarning() << "Insert event failed:" << query.lastError().text();
    return -1;
}

bool EventDao::updateEvent(const Event &event)
{
    QSqlQuery query;
    query.prepare(
        "UPDATE events SET title=?, description=?, date=?, time=?, "
        "reminder_minutes=?, repeat_rule=?, color_tag=?, "
        "updated_at=datetime('now','localtime') WHERE id=?"
    );
    query.addBindValue(event.title);
    query.addBindValue(event.description);
    query.addBindValue(event.date.toString("yyyy-MM-dd"));
    query.addBindValue(event.time.toString("HH:mm"));
    query.addBindValue(event.reminderMinutes);
    query.addBindValue(event.repeatRule);
    query.addBindValue(event.colorTag);
    query.addBindValue(event.id);

    if (!query.exec()) {
        qWarning() << "Update event failed:" << query.lastError().text();
        return false;
    }

    return true;
}

bool EventDao::deleteEvent(int id)
{
    QSqlQuery query;
    query.prepare("DELETE FROM events WHERE id = ?");
    query.addBindValue(id);

    if (!query.exec()) {
        qWarning() << "Delete event failed:" << query.lastError().text();
        return false;
    }

    return true;
}

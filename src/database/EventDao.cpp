#include "database/EventDao.h"
#include "database/DatabaseManager.h"
#include <sqlite3.h>
#include <cstring>
#include <string>

// 宽字符串转窄字符串（仅适用于 ASCII 内容）
static std::string w2a(const std::wstring& ws)
{
    std::string s;
    s.reserve(ws.size());
    for (wchar_t wc : ws)
        s.push_back(static_cast<char>(wc & 0x7F));
    return s;
}

EventDao::EventDao()
{
}

EventDao::~EventDao()
{
}

std::vector<Event> EventDao::getAllEvents()
{
    std::vector<Event> events;
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return events;

    const char* sql = "SELECT id, title, description, year, month, day, hour, minute, "
                      "reminder_minutes, repeat_rule, color_tag FROM events ORDER BY year, month, day, hour, minute";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return events;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Event e;
        e.id = sqlite3_column_int(stmt, 0);
        const wchar_t* title = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 1));
        if (title) e.title = title;
        const wchar_t* desc = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 2));
        if (desc) e.description = desc;
        e.year = sqlite3_column_int(stmt, 3);
        e.month = sqlite3_column_int(stmt, 4);
        e.day = sqlite3_column_int(stmt, 5);
        e.hour = sqlite3_column_int(stmt, 6);
        e.minute = sqlite3_column_int(stmt, 7);
        e.reminderMinutes = sqlite3_column_int(stmt, 8);
        const char* repeat = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        if (repeat) {
            int len = strlen(repeat);
            e.repeatRule = std::wstring(repeat, repeat + len);
        }
        const char* color = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        if (color) {
            int len = strlen(color);
            e.colorTag = std::wstring(color, color + len);
        }
        events.push_back(e);
    }
    sqlite3_finalize(stmt);
    return events;
}

std::vector<Event> EventDao::getEventsByDate(int year, int month, int day)
{
    std::vector<Event> events;
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return events;

    const char* sql = "SELECT id, title, description, year, month, day, hour, minute, "
                      "reminder_minutes, repeat_rule, color_tag FROM events "
                      "WHERE year=? AND month=? AND day=? ORDER BY hour, minute";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return events;

    sqlite3_bind_int(stmt, 1, year);
    sqlite3_bind_int(stmt, 2, month);
    sqlite3_bind_int(stmt, 3, day);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Event e;
        e.id = sqlite3_column_int(stmt, 0);
        const wchar_t* title = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 1));
        if (title) e.title = title;
        const wchar_t* desc = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 2));
        if (desc) e.description = desc;
        e.year = sqlite3_column_int(stmt, 3);
        e.month = sqlite3_column_int(stmt, 4);
        e.day = sqlite3_column_int(stmt, 5);
        e.hour = sqlite3_column_int(stmt, 6);
        e.minute = sqlite3_column_int(stmt, 7);
        e.reminderMinutes = sqlite3_column_int(stmt, 8);
        const char* repeat = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        if (repeat) {
            int len = strlen(repeat);
            e.repeatRule = std::wstring(repeat, repeat + len);
        }
        const char* color = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        if (color) {
            int len = strlen(color);
            e.colorTag = std::wstring(color, color + len);
        }
        events.push_back(e);
    }
    sqlite3_finalize(stmt);
    return events;
}

std::vector<Event> EventDao::getEventsByMonth(int year, int month)
{
    std::vector<Event> events;
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return events;

    const char* sql = "SELECT id, title, description, year, month, day, hour, minute, "
                      "reminder_minutes, repeat_rule, color_tag FROM events "
                      "WHERE year=? AND month=? ORDER BY day, hour, minute";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return events;

    sqlite3_bind_int(stmt, 1, year);
    sqlite3_bind_int(stmt, 2, month);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Event e;
        e.id = sqlite3_column_int(stmt, 0);
        const wchar_t* title = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 1));
        if (title) e.title = title;
        const wchar_t* desc = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 2));
        if (desc) e.description = desc;
        e.year = sqlite3_column_int(stmt, 3);
        e.month = sqlite3_column_int(stmt, 4);
        e.day = sqlite3_column_int(stmt, 5);
        e.hour = sqlite3_column_int(stmt, 6);
        e.minute = sqlite3_column_int(stmt, 7);
        e.reminderMinutes = sqlite3_column_int(stmt, 8);
        const char* repeat = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        if (repeat) {
            int len = strlen(repeat);
            e.repeatRule = std::wstring(repeat, repeat + len);
        }
        const char* color = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        if (color) {
            int len = strlen(color);
            e.colorTag = std::wstring(color, color + len);
        }
        events.push_back(e);
    }
    sqlite3_finalize(stmt);
    return events;
}

int EventDao::insertEvent(const Event& event)
{
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return -1;

    const char* sql = "INSERT INTO events (title, description, year, month, day, hour, minute, "
                      "reminder_minutes, repeat_rule, color_tag) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return -1;

    sqlite3_bind_text16(stmt, 1, event.title.c_str(), (int)event.title.size() * sizeof(wchar_t), SQLITE_TRANSIENT);
    sqlite3_bind_text16(stmt, 2, event.description.c_str(), (int)event.description.size() * sizeof(wchar_t), SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, event.year);
    sqlite3_bind_int(stmt, 4, event.month);
    sqlite3_bind_int(stmt, 5, event.day);
    sqlite3_bind_int(stmt, 6, event.hour);
    sqlite3_bind_int(stmt, 7, event.minute);
    sqlite3_bind_int(stmt, 8, event.reminderMinutes);
    sqlite3_bind_text(stmt, 9, w2a(event.repeatRule).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 10, w2a(event.colorTag).c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE) {
        return static_cast<int>(sqlite3_last_insert_rowid(db));
    }
    return -1;
}

bool EventDao::updateEvent(const Event& event)
{
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return false;

    const char* sql = "UPDATE events SET title=?, description=?, year=?, month=?, day=?, "
                      "hour=?, minute=?, reminder_minutes=?, repeat_rule=?, color_tag=?, "
                      "updated_at=datetime('now','localtime') WHERE id=?";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

    sqlite3_bind_text16(stmt, 1, event.title.c_str(), (int)event.title.size() * sizeof(wchar_t), SQLITE_TRANSIENT);
    sqlite3_bind_text16(stmt, 2, event.description.c_str(), (int)event.description.size() * sizeof(wchar_t), SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, event.year);
    sqlite3_bind_int(stmt, 4, event.month);
    sqlite3_bind_int(stmt, 5, event.day);
    sqlite3_bind_int(stmt, 6, event.hour);
    sqlite3_bind_int(stmt, 7, event.minute);
    sqlite3_bind_int(stmt, 8, event.reminderMinutes);
    sqlite3_bind_text(stmt, 9, w2a(event.repeatRule).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 10, w2a(event.colorTag).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 11, event.id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

bool EventDao::deleteEvent(int eventId)
{
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return false;

    const char* sql = "DELETE FROM events WHERE id=?";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

    sqlite3_bind_int(stmt, 1, eventId);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

Event EventDao::getEventById(int eventId)
{
    Event e;
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return e;

    const char* sql = "SELECT id, title, description, year, month, day, hour, minute, "
                      "reminder_minutes, repeat_rule, color_tag FROM events WHERE id=?";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return e;

    sqlite3_bind_int(stmt, 1, eventId);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        e.id = sqlite3_column_int(stmt, 0);
        const wchar_t* title = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 1));
        if (title) e.title = title;
        const wchar_t* desc = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 2));
        if (desc) e.description = desc;
        e.year = sqlite3_column_int(stmt, 3);
        e.month = sqlite3_column_int(stmt, 4);
        e.day = sqlite3_column_int(stmt, 5);
        e.hour = sqlite3_column_int(stmt, 6);
        e.minute = sqlite3_column_int(stmt, 7);
        e.reminderMinutes = sqlite3_column_int(stmt, 8);
        const char* repeat = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        if (repeat) {
            int len = strlen(repeat);
            e.repeatRule = std::wstring(repeat, repeat + len);
        }
        const char* color = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        if (color) {
            int len = strlen(color);
            e.colorTag = std::wstring(color, color + len);
        }
    }
    sqlite3_finalize(stmt);
    return e;
}

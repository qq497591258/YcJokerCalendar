#include "ui/NoteWidget.h"
#include "database/DatabaseManager.h"
#include "models/Event.h"
#include <sqlite3.h>

NoteControl::NoteControl(SettingsManager* settings)
    : m_settings(settings)
{
}

NoteControl::~NoteControl()
{
}

void NoteControl::setDate(int year, int month, int day)
{
    m_year = year;
    m_month = month;
    m_day = day;
    loadNote();
}

void NoteControl::loadNote()
{
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return;

    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT content FROM notes WHERE year=? AND month=? AND day=?";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return;

    sqlite3_bind_int(stmt, 1, m_year);
    sqlite3_bind_int(stmt, 2, m_month);
    sqlite3_bind_int(stmt, 3, m_day);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const wchar_t* text = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 0));
        if (text) {
            m_noteText = text;
        }
    }
    sqlite3_finalize(stmt);
}

void NoteControl::saveNote(const std::wstring& text)
{
    m_noteText = text;
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return;

    sqlite3_stmt* stmt = nullptr;
    const char* sql = "INSERT OR REPLACE INTO notes (year, month, day, content) VALUES (?, ?, ?, ?)";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return;

    sqlite3_bind_int(stmt, 1, m_year);
    sqlite3_bind_int(stmt, 2, m_month);
    sqlite3_bind_int(stmt, 3, m_day);
    sqlite3_bind_text16(stmt, 4, m_noteText.c_str(), (int)m_noteText.size() * sizeof(wchar_t), SQLITE_TRANSIENT);

    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::wstring NoteControl::getNoteText() const
{
    return m_noteText;
}

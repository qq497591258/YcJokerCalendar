#include "database/DatabaseManager.h"
#include <sqlite3.h>
#include <windows.h>
#include <shlwapi.h>
#include <cstring>

DatabaseManager& DatabaseManager::instance()
{
    static DatabaseManager s_instance;
    return s_instance;
}

DatabaseManager::DatabaseManager()
    : m_db(nullptr)
{
}

DatabaseManager::~DatabaseManager()
{
    close();
}

bool DatabaseManager::initialize()
{
    // 数据库路径 - 放在 exe 同目录下
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    PathRemoveFileSpecW(path);
    m_dbPath = std::wstring(path) + L"\\ycjoker.db";

    int rc = sqlite3_open16(m_dbPath.c_str(), &m_db);
    if (rc != SQLITE_OK) {
        close();
        return false;
    }

    // 启用外键约束
    sqlite3_exec(m_db, "PRAGMA foreign_keys = ON", nullptr, nullptr, nullptr);

    // 启用 WAL 模式提升并发性能
    sqlite3_exec(m_db, "PRAGMA journal_mode = WAL", nullptr, nullptr, nullptr);

    return createTables();
}

void DatabaseManager::close()
{
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
}

sqlite3* DatabaseManager::getDatabase()
{
    return m_db;
}

bool DatabaseManager::createTables()
{
    const char* createEventsSql =
        "CREATE TABLE IF NOT EXISTS events ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  title TEXT NOT NULL,"
        "  description TEXT DEFAULT '',"
        "  year INTEGER NOT NULL,"
        "  month INTEGER NOT NULL,"
        "  day INTEGER NOT NULL,"
        "  hour INTEGER DEFAULT -1,"
        "  minute INTEGER DEFAULT -1,"
        "  reminder_minutes INTEGER DEFAULT 0,"
        "  repeat_rule TEXT DEFAULT 'none',"
        "  color_tag TEXT DEFAULT 'default',"
        "  created_at TEXT DEFAULT (datetime('now','localtime')),"
        "  updated_at TEXT DEFAULT (datetime('now','localtime'))"
        ")";

    char* errMsg = nullptr;
    int rc = sqlite3_exec(m_db, createEventsSql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        sqlite3_free(errMsg);
        return false;
    }

    const char* createNotesSql =
        "CREATE TABLE IF NOT EXISTS notes ("
        "  year INTEGER NOT NULL,"
        "  month INTEGER NOT NULL,"
        "  day INTEGER NOT NULL,"
        "  content TEXT DEFAULT '',"
        "  updated_at TEXT DEFAULT (datetime('now','localtime')),"
        "  PRIMARY KEY (year, month, day)"
        ")";

    rc = sqlite3_exec(m_db, createNotesSql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        sqlite3_free(errMsg);
        return false;
    }

    const char* createStatutoryHolidaysSql =
        "CREATE TABLE IF NOT EXISTS statutory_holidays ("
        "  date INTEGER PRIMARY KEY,"
        "  name TEXT NOT NULL,"
        "  is_off_day INTEGER NOT NULL"
        ")";
    rc = sqlite3_exec(m_db, createStatutoryHolidaysSql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        sqlite3_free(errMsg);
        return false;
    }

    const char* createHolidaySyncYearsSql =
        "CREATE TABLE IF NOT EXISTS holiday_sync_years ("
        "  year INTEGER PRIMARY KEY,"
        "  synced_at TEXT NOT NULL"
        ")";
    rc = sqlite3_exec(m_db, createHolidaySyncYearsSql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        sqlite3_free(errMsg);
        return false;
    }

    return migrate();
}

bool DatabaseManager::migrate()
{
    // 检查 events 表是否有 year 列，如果没有则迁移
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(m_db, "PRAGMA table_info(events)", -1, &stmt, nullptr);
    if (rc != SQLITE_OK) return true;

    bool hasYearColumn = false;
    bool hasDateColumn = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* colName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        if (colName) {
            if (strcmp(colName, "year") == 0) hasYearColumn = true;
            if (strcmp(colName, "date") == 0) hasDateColumn = true;
        }
    }
    sqlite3_finalize(stmt);

    // 如果有旧的 date 列但没有 year 列，需要迁移
    if (hasDateColumn && !hasYearColumn) {
        sqlite3_exec(m_db,
            "ALTER TABLE events ADD COLUMN year INTEGER DEFAULT 0;"
            "ALTER TABLE events ADD COLUMN month INTEGER DEFAULT 0;"
            "ALTER TABLE events ADD COLUMN day INTEGER DEFAULT 0;"
            "ALTER TABLE events ADD COLUMN hour INTEGER DEFAULT -1;"
            "ALTER TABLE events ADD COLUMN minute INTEGER DEFAULT -1;",
            nullptr, nullptr, nullptr);

        // 从 date 列解析并更新
        sqlite3_exec(m_db,
            "UPDATE events SET year = CAST(substr(date, 1, 4) AS INTEGER), "
            "month = CAST(substr(date, 6, 2) AS INTEGER), "
            "day = CAST(substr(date, 9, 2) AS INTEGER) "
            "WHERE year = 0 AND date IS NOT NULL",
            nullptr, nullptr, nullptr);
    }

    return true;
}

#include "database/DatabaseManager.h"
#include <sqlite3.h>
#include <windows.h>
#include <shlwapi.h>
#include <cstring>

namespace {

std::string WideToUtf8(const std::wstring& text)
{
    if (text.empty()) return "";
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(),
                                          static_cast<int>(text.size()),
                                          nullptr, 0, nullptr, nullptr);
    std::string utf8(length, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        utf8.data(), length, nullptr, nullptr);
    return utf8;
}

bool fileExists(const std::wstring& path)
{
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool executeSql(sqlite3* db, const char* sql)
{
    char* errMsg = nullptr;
    const int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
    if (rc == SQLITE_OK) return true;
    sqlite3_free(errMsg);
    return false;
}

bool scalarInt(sqlite3* db, const char* sql, int& outValue)
{
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK) {
        return false;
    }

    bool ok = false;
    if (sqlite3_step(statement) == SQLITE_ROW) {
        outValue = sqlite3_column_int(statement, 0);
        ok = true;
    }
    sqlite3_finalize(statement);
    return ok;
}

bool tableExists(sqlite3* db, const char* tableName)
{
    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "SELECT 1 FROM sqlite_master WHERE type='table' AND name = ? LIMIT 1";
    if (sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK) return false;

    sqlite3_bind_text(statement, 1, tableName, -1, SQLITE_TRANSIENT);
    const bool exists = sqlite3_step(statement) == SQLITE_ROW;
    sqlite3_finalize(statement);
    return exists;
}

bool hasSeededHolidayData(sqlite3* db)
{
    if (!tableExists(db, "statutory_holidays") || !tableExists(db, "holiday_sync_years")) {
        return false;
    }

    int holidayCount = 0;
    int syncCount = 0;
    if (!scalarInt(db, "SELECT COUNT(*) FROM statutory_holidays", holidayCount)) return false;
    if (!scalarInt(db, "SELECT COUNT(*) FROM holiday_sync_years", syncCount)) return false;
    return holidayCount > 0 && syncCount > 0;
}

std::string escapeSqlSingleQuotes(const std::string& text)
{
    std::string escaped;
    escaped.reserve(text.size() * 2);
    for (char ch : text) {
        if (ch == '\'') escaped.push_back('\'');
        escaped.push_back(ch);
    }
    return escaped;
}

bool ensureSeedHolidayData(sqlite3* db, const std::wstring& seedDbPath)
{
    if (!fileExists(seedDbPath) || hasSeededHolidayData(db)) {
        return true;
    }

    const std::string seedDbUtf8 = WideToUtf8(seedDbPath);
    const std::string escapedSeedDb = escapeSqlSingleQuotes(seedDbUtf8);
    if (!executeSql(db, ("ATTACH DATABASE '" + escapedSeedDb + "' AS seed_db").c_str())) {
        return false;
    }

    const bool ok = executeSql(db,
        "BEGIN IMMEDIATE;"
        "INSERT INTO statutory_holidays(date, name, is_off_day) "
        "SELECT date, name, is_off_day FROM seed_db.statutory_holidays "
        "ON CONFLICT(date) DO UPDATE SET name=excluded.name, is_off_day=excluded.is_off_day;"
        "INSERT INTO holiday_sync_years(year, synced_at) "
        "SELECT year, synced_at FROM seed_db.holiday_sync_years "
        "ON CONFLICT(year) DO UPDATE SET synced_at=excluded.synced_at;"
        "COMMIT;"
        "DETACH DATABASE seed_db;") &&
        hasSeededHolidayData(db);
    if (!ok) {
        sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
        sqlite3_exec(db, "DETACH DATABASE seed_db", nullptr, nullptr, nullptr);
        return false;
    }
    return true;
}

bool ensureDatabaseInitializedFromSeed(const std::wstring& dbPath, const std::wstring& seedDbPath)
{
    if (!fileExists(seedDbPath)) return false;
    if (fileExists(dbPath)) {
        return true;
    }

    return CopyFileW(seedDbPath.c_str(), dbPath.c_str(), FALSE) != FALSE;
}

bool restoreDatabaseFromSeed(const std::wstring& dbPath, const std::wstring& seedDbPath)
{
    if (!fileExists(seedDbPath)) return false;
    return CopyFileW(seedDbPath.c_str(), dbPath.c_str(), FALSE) != FALSE;
}

bool ensureDatabaseFile(const std::wstring& dbPath, const std::wstring& seedDbPath)
{
    if (fileExists(dbPath)) {
        return true;
    }
    return ensureDatabaseInitializedFromSeed(dbPath, seedDbPath);
}

} // namespace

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
    const std::wstring seedDbPath = std::wstring(path) + L"\\ycjoker_seed.db";
    ensureDatabaseFile(m_dbPath, seedDbPath);

    int rc = sqlite3_open16(m_dbPath.c_str(), &m_db);
    if (rc != SQLITE_OK) {
        close();
        if (!restoreDatabaseFromSeed(m_dbPath, seedDbPath) ||
            sqlite3_open16(m_dbPath.c_str(), &m_db) != SQLITE_OK) {
            return false;
        }
    }

    // 启用外键约束
    sqlite3_exec(m_db, "PRAGMA foreign_keys = ON", nullptr, nullptr, nullptr);

    // 启用 WAL 模式提升并发性能
    sqlite3_exec(m_db, "PRAGMA journal_mode = WAL", nullptr, nullptr, nullptr);

    if (!createTables()) {
        close();
        return false;
    }

    ensureSeedHolidayData(m_db, seedDbPath);

    return true;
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

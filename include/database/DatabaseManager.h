#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <string>
#include <windows.h>

struct sqlite3;

class DatabaseManager
{
public:
    static DatabaseManager& instance();

    bool initialize();
    void close();
    sqlite3* getDatabase();

private:
    DatabaseManager();
    ~DatabaseManager();
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    bool createTables();
    bool migrate();

    std::wstring m_dbPath;
    sqlite3* m_db = nullptr;
};

#endif // DATABASEMANAGER_H

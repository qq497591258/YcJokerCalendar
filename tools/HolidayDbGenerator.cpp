#include <sqlite3.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <string>

namespace {

bool execute(sqlite3* database, const char* sql)
{
    char* error = nullptr;
    const int result = sqlite3_exec(database, sql, nullptr, nullptr, &error);
    if (result == SQLITE_OK) return true;

    std::cerr << "SQLite error: " << (error ? error : "unknown error") << '\n';
    sqlite3_free(error);
    return false;
}

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

bool importYear(sqlite3* database, const std::filesystem::path& path, int& entryCount)
{
    const std::string json = readFile(path);
    const std::regex dayPattern(
        R"json("name"\s*:\s*"([^"]*)"\s*,\s*"date"\s*:\s*"(\d{4})-(\d{2})-(\d{2})"\s*,\s*"isOffDay"\s*:\s*(true|false))json");

    sqlite3_stmt* statement = nullptr;
    const char* insertSql =
        "INSERT INTO statutory_holidays(date, name, is_off_day) VALUES (?, ?, ?) "
        "ON CONFLICT(date) DO UPDATE SET name=excluded.name, is_off_day=excluded.is_off_day";
    if (sqlite3_prepare_v2(database, insertSql, -1, &statement, nullptr) != SQLITE_OK) return false;

    int yearEntries = 0;
    for (std::sregex_iterator it(json.begin(), json.end(), dayPattern), end; it != end; ++it) {
        const int date = std::stoi((*it)[2].str()) * 10000 +
                         std::stoi((*it)[3].str()) * 100 +
                         std::stoi((*it)[4].str());
        const std::string name = (*it)[1].str();
        const bool isOffDay = (*it)[5].str() == "true";

        sqlite3_bind_int(statement, 1, date);
        sqlite3_bind_text(statement, 2, name.c_str(), static_cast<int>(name.size()), SQLITE_TRANSIENT);
        sqlite3_bind_int(statement, 3, isOffDay ? 1 : 0);
        if (sqlite3_step(statement) != SQLITE_DONE) {
            sqlite3_finalize(statement);
            return false;
        }
        sqlite3_reset(statement);
        sqlite3_clear_bindings(statement);
        ++yearEntries;
    }
    sqlite3_finalize(statement);

    if (yearEntries == 0) return true;

    const int year = std::stoi(path.stem().string());
    if (sqlite3_prepare_v2(database,
                           "INSERT OR REPLACE INTO holiday_sync_years(year, synced_at) VALUES (?, 'seed')",
                           -1, &statement, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int(statement, 1, year);
    const bool success = sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    entryCount += yearEntries;
    return success;
}

} // namespace

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 3) {
        std::cerr << "Usage: YcJokerHolidayDbGenerator <output-db> <holiday-data-directory>\n";
        return 1;
    }

    const std::filesystem::path outputPath(argv[1]);
    const std::filesystem::path dataDirectory(argv[2]);
    std::error_code error;
    std::filesystem::create_directories(outputPath.parent_path(), error);
    std::filesystem::remove(outputPath, error);
    std::filesystem::remove(outputPath.wstring() + L"-wal", error);
    std::filesystem::remove(outputPath.wstring() + L"-shm", error);

    sqlite3* database = nullptr;
    if (sqlite3_open16(outputPath.c_str(), &database) != SQLITE_OK) {
        std::cerr << "Cannot create holiday database.\n";
        sqlite3_close(database);
        return 1;
    }

    const bool initialized =
        execute(database, "PRAGMA journal_mode=DELETE") &&
        execute(database, "BEGIN IMMEDIATE") &&
        execute(database,
                "CREATE TABLE statutory_holidays ("
                "date INTEGER PRIMARY KEY, name TEXT NOT NULL, is_off_day INTEGER NOT NULL)") &&
        execute(database,
                "CREATE TABLE holiday_sync_years ("
                "year INTEGER PRIMARY KEY, synced_at TEXT NOT NULL)");
    if (!initialized) {
        sqlite3_close(database);
        return 1;
    }

    int entryCount = 0;
    bool success = true;
    for (const auto& entry : std::filesystem::directory_iterator(dataDirectory)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        success = importYear(database, entry.path(), entryCount);
        if (!success) break;
    }

    if (!execute(database, success ? "COMMIT" : "ROLLBACK")) success = false;
    sqlite3_close(database);

    if (!success || entryCount == 0) {
        std::filesystem::remove(outputPath, error);
        return 1;
    }

    std::cout << "Generated holiday database with " << entryCount << " entries.\n";
    return 0;
}
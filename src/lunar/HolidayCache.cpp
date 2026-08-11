#include "lunar/HolidayCache.h"
#include "database/DatabaseManager.h"

#include <windows.h>
#include <wininet.h>
#include <winhttp.h>
#include <sqlite3.h>

#include <map>
#include <regex>
#include <thread>
#include <vector>

namespace {

constexpr wchar_t kApiHost[] = L"api.jiejiariapi.com";
constexpr int kFirstHistoricalHolidayYear = 2007;
std::wstring Utf8ToWide(const std::string& text)
{
    if (text.empty()) return L"";
    int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), length);
    return result;
}

std::string WideToUtf8(const std::wstring& text)
{
    if (text.empty()) return "";
    int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(length, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), length, nullptr, nullptr);
    return result;
}

bool DownloadUtf8(const std::wstring& path, std::string& response)
{
    DWORD connectionFlags = 0;
    if (!InternetGetConnectedState(&connectionFlags, 0)) return false;

    HINTERNET session = WinHttpOpen(L"YcJokerCalendar/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;

    WinHttpSetTimeouts(session, 3000, 3000, 5000, 5000);
    HINTERNET connection = WinHttpConnect(session, kApiHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection) {
        WinHttpCloseHandle(session);
        return false;
    }

    HINTERNET request = WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr,
                                           WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           WINHTTP_FLAG_SECURE);
    if (!request) {
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return false;
    }

    bool ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
              WinHttpReceiveResponse(request, nullptr);
    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    ok = ok && WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                   WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize,
                                   WINHTTP_NO_HEADER_INDEX) && statusCode == 200;

    while (ok) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) {
            ok = false;
            break;
        }
        if (available == 0) break;

        std::vector<char> chunk(available);
        DWORD read = 0;
        if (!WinHttpReadData(request, chunk.data(), available, &read)) {
            ok = false;
            break;
        }
        response.append(chunk.data(), read);
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return ok;
}

int DateKey(const std::string& isoDate)
{
    if (isoDate.size() != 10) return 0;
    return std::stoi(isoDate.substr(0, 4)) * 10000 +
           std::stoi(isoDate.substr(5, 2)) * 100 + std::stoi(isoDate.substr(8, 2));
}

} // namespace

HolidayCache& HolidayCache::instance()
{
    static HolidayCache cache;
    return cache;
}

void HolidayCache::initialize()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized) return;
    m_initialized = true;
    removeLegacyEncryptedCache();
    std::thread([this]() {
        refreshRequiredYears();
        refreshHistoricalYears();
    }).detach();
}

StatutoryHolidayInfo HolidayCache::holidayForDate(int year, int month, int day) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return {};

    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT name, is_off_day FROM statutory_holidays WHERE date = ?";
    if (sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK) return {};
    sqlite3_bind_int(statement, 1, year * 10000 + month * 100 + day);

    StatutoryHolidayInfo info;
    if (sqlite3_step(statement) == SQLITE_ROW) {
        const wchar_t* name = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(statement, 0));
        if (name) info.name = name;
        info.isOffDay = sqlite3_column_int(statement, 1) != 0;
        info.isKnown = true;
    }
    sqlite3_finalize(statement);
    return info;
}

bool HolidayCache::downloadYear(int year)
{
    std::string response;
    if (!DownloadUtf8(L"/v1/holidays/" + std::to_wstring(year), response)) return false;

    const std::regex entryPattern(R"json("(\d{4}-\d{2}-\d{2})"\s*:\s*\{[^{}]*?"name"\s*:\s*"([^"]*)"\s*,\s*"isOffDay"\s*:\s*(true|false))json");
    std::map<int, StatutoryHolidayInfo> downloaded;
    for (std::sregex_iterator it(response.begin(), response.end(), entryPattern), end; it != end; ++it) {
        const int key = DateKey((*it)[1].str());
        if (key != 0) downloaded[key] = {Utf8ToWide((*it)[2].str()), (*it)[3].str() == "true", true};
    }
    if (downloaded.empty()) return false;

    std::lock_guard<std::mutex> lock(m_mutex);
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db || sqlite3_exec(db, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) != SQLITE_OK) return false;

    sqlite3_stmt* statement = nullptr;
    const char* insertSql =
        "INSERT INTO statutory_holidays(date, name, is_off_day) VALUES (?, ?, ?) "
        "ON CONFLICT(date) DO UPDATE SET name=excluded.name, is_off_day=excluded.is_off_day";
    bool success = sqlite3_prepare_v2(db, insertSql, -1, &statement, nullptr) == SQLITE_OK;
    for (const auto& [date, info] : downloaded) {
        if (!success) break;
        sqlite3_bind_int(statement, 1, date);
        sqlite3_bind_text16(statement, 2, info.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(statement, 3, info.isOffDay ? 1 : 0);
        success = sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_reset(statement);
        sqlite3_clear_bindings(statement);
    }
    sqlite3_finalize(statement);

    if (success) {
        const char* syncSql = "INSERT OR REPLACE INTO holiday_sync_years(year, synced_at) VALUES (?, datetime('now','localtime'))";
        success = sqlite3_prepare_v2(db, syncSql, -1, &statement, nullptr) == SQLITE_OK;
        if (success) {
            sqlite3_bind_int(statement, 1, year);
            success = sqlite3_step(statement) == SQLITE_DONE;
        }
        sqlite3_finalize(statement);
    }
    sqlite3_exec(db, success ? "COMMIT" : "ROLLBACK", nullptr, nullptr, nullptr);
    return success;
}

bool HolidayCache::isYearDownloaded(int year) const
{
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return false;

    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT 1 FROM holiday_sync_years WHERE year = ?", -1, &statement, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int(statement, 1, year);
    const bool downloaded = sqlite3_step(statement) == SQLITE_ROW;
    sqlite3_finalize(statement);
    return downloaded;
}

void HolidayCache::removeLegacyEncryptedCache() const
{
    wchar_t localAppData[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH) != 0) {
        DeleteFileW((std::wstring(localAppData) + L"\\YcJokerCalendar\\holiday-cache.bin").c_str());
    }
}

void HolidayCache::refreshRequiredYears()
{
    SYSTEMTIME now = {};
    GetLocalTime(&now);

    if (!isYearDownloaded(now.wYear)) {
        downloadYear(now.wYear);
    }
    if (now.wMonth == 12 && !isYearDownloaded(now.wYear + 1)) {
        downloadYear(now.wYear + 1);
    }
}

void HolidayCache::refreshHistoricalYears()
{
    SYSTEMTIME now = {};
    GetLocalTime(&now);

    for (int year = kFirstHistoricalHolidayYear; year < now.wYear; ++year) {
        if (isYearDownloaded(year)) continue;
        if (!downloadYear(year)) {
            continue;
        }

        // 历史补齐仅在首次缺失时运行，间隔请求以减少触发服务端限流的概率。
        Sleep(300);
    }
    }

#ifndef HOLIDAYCACHE_H
#define HOLIDAYCACHE_H

#include <mutex>
#include <string>

struct StatutoryHolidayInfo {
    std::wstring name;
    bool isOffDay = false;
    bool isKnown = false;
};

class HolidayCache
{
public:
    static HolidayCache& instance();

    // 启动时校验当年数据；每年 12 月额外校验下一年数据。
    void initialize();
    StatutoryHolidayInfo holidayForDate(int year, int month, int day) const;

private:
    HolidayCache() = default;

    bool downloadYear(int year);
    bool isYearDownloaded(int year) const;
    void refreshRequiredYears();
    void refreshHistoricalYears();
    void removeLegacyEncryptedCache() const;

    mutable std::mutex m_mutex;
    bool m_initialized = false;
};

#endif // HOLIDAYCACHE_H
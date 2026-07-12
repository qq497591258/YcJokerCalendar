#ifndef EVENT_H
#define EVENT_H

#include <string>
#include <ctime>

struct Event
{
    int id = -1;
    std::wstring title;
    std::wstring description;
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = -1;          // -1 = 无时间
    int minute = 0;
    int reminderMinutes = 0;       // 0 = 无提醒
    std::wstring repeatRule;       // L"none"/L"daily"/L"weekly"/L"monthly"/L"yearly"
    std::wstring colorTag;         // 颜色标签名
    std::wstring createdAt;
    std::wstring updatedAt;

    // 日期字符串 (yyyy-MM-dd)
    std::wstring dateString() const {
        wchar_t buf[16];
        swprintf_s(buf, L"%04d-%02d-%02d", year, month, day);
        return buf;
    }

    // 时间字符串 (HH:mm)
    std::wstring timeString() const {
        if (hour < 0) return L"";
        wchar_t buf[8];
        swprintf_s(buf, L"%02d:%02d", hour, minute);
        return buf;
    }

    static Event fromDateString(const std::wstring& dateStr) {
        Event e;
        if (dateStr.size() >= 10) {
            e.year = std::stoi(dateStr.substr(0, 4));
            e.month = std::stoi(dateStr.substr(5, 2));
            e.day = std::stoi(dateStr.substr(8, 2));
        }
        return e;
    }
};

#endif // EVENT_H

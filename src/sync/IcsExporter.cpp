#include "sync/IcsExporter.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>

// 宽字符串转窄字符串（仅适用于 ASCII 内容）
static std::string w2a(const std::wstring& ws)
{
    std::string s;
    s.reserve(ws.size());
    for (wchar_t wc : ws)
        s.push_back(static_cast<char>(wc & 0x7F));
    return s;
}

IcsExporter::IcsExporter()
{
}

bool IcsExporter::exportToFile(const std::wstring& filePath, const std::vector<Event>& events)
{
    std::string data = exportToData(events);
    if (data.empty() && !events.empty()) return false;

    std::ofstream file(filePath, std::ios::binary);
    if (!file.is_open()) return false;

    file.write(data.c_str(), data.size());
    return true;
}

std::string IcsExporter::exportToData(const std::vector<Event>& events)
{
    std::ostringstream ss;

    ss << "BEGIN:VCALENDAR\r\n";
    ss << "VERSION:2.0\r\n";
    ss << "PRODID:-//YcJokerCalendar//CN\r\n";
    ss << "CALSCALE:GREGORIAN\r\n";
    ss << "METHOD:PUBLISH\r\n";

    for (const auto& event : events) {
        ss << "BEGIN:VEVENT\r\n";

        // UID
        ss << "UID:" << event.id << "@ycjoker\r\n";

        // Summary (title)
        std::string title = w2a(event.title);
        ss << "SUMMARY:" << title << "\r\n";

        // Description
        if (!event.description.empty()) {
            std::string desc = w2a(event.description);
            ss << "DESCRIPTION:" << desc << "\r\n";
        }

        // DTSTART
        char dtStart[32] = {};
        if (event.hour >= 0) {
            snprintf(dtStart, sizeof(dtStart), "%04d%02d%02dT%02d%02d00",
                     event.year, event.month, event.day, event.hour, event.minute);
        } else {
            snprintf(dtStart, sizeof(dtStart), "%04d%02d%02d",
                     event.year, event.month, event.day);
        }
        ss << "DTSTART:" << dtStart << "\r\n";

        // DTEND (same day, +1 hour if time is set)
        char dtEnd[32] = {};
        if (event.hour >= 0) {
            int endHour = event.hour + 1;
            int endDay = event.day, endMonth = event.month, endYear = event.year;
            if (endHour >= 24) {
                endHour = 0;
                // Simple next day - doesn't handle month boundaries perfectly
                endDay++;
            }
            snprintf(dtEnd, sizeof(dtEnd), "%04d%02d%02dT%02d%02d00",
                     endYear, endMonth, endDay, endHour, event.minute);
        } else {
            snprintf(dtEnd, sizeof(dtEnd), "%04d%02d%02d",
                     event.year, event.month, event.day);
        }
        ss << "DTEND:" << dtEnd << "\r\n";

        // RRULE
        if (!event.repeatRule.empty() && event.repeatRule != L"none") {
            std::string rule = w2a(event.repeatRule);
            if (rule == "daily") {
                ss << "RRULE:FREQ=DAILY\r\n";
            } else if (rule == "weekly") {
                ss << "RRULE:FREQ=WEEKLY\r\n";
            } else if (rule == "monthly") {
                ss << "RRULE:FREQ=MONTHLY\r\n";
            } else if (rule == "yearly") {
                ss << "RRULE:FREQ=YEARLY\r\n";
            }
        }

        // Reminder
        if (event.reminderMinutes > 0) {
            ss << "BEGIN:VALARM\r\n";
            ss << "TRIGGER:-PT" << event.reminderMinutes << "M\r\n";
            ss << "ACTION:DISPLAY\r\n";
            ss << "DESCRIPTION:Reminder\r\n";
            ss << "END:VALARM\r\n";
        }

        ss << "END:VEVENT\r\n";
    }

    ss << "END:VCALENDAR\r\n";
    return ss.str();
}

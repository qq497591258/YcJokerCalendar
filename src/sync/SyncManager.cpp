#include "sync/SyncManager.h"
#include "sync/IcsParser.h"
#include "sync/IcsExporter.h"
#include "database/EventDao.h"
#include "database/DatabaseManager.h"
#include "models/Event.h"

SyncManager::SyncManager()
{
}

bool SyncManager::importIcs(const std::wstring& filePath)
{
    if (onSyncStarted) onSyncStarted();

    IcsParser parser;
    auto icsEvents = parser.parseFile(filePath);

    if (icsEvents.empty()) {
        if (onSyncFinished) onSyncFinished(false, L"没有找到可导入的事件");
        return false;
    }

    EventDao dao;
    int imported = 0;

    for (const auto& ics : icsEvents) {
        Event event;
        event.title = ics.summary;
        event.description = ics.description;

        // Parse DTSTART: YYYYMMDD or YYYYMMDDTHHMMSS
        if (!ics.dtStart.empty()) {
            if (ics.dtStart.size() >= 8) {
                event.year = std::stoi(ics.dtStart.substr(0, 4));
                event.month = std::stoi(ics.dtStart.substr(4, 2));
                event.day = std::stoi(ics.dtStart.substr(6, 2));
            }
            if (ics.dtStart.size() >= 15 && ics.dtStart[8] == L'T') {
                event.hour = std::stoi(ics.dtStart.substr(9, 2));
                event.minute = std::stoi(ics.dtStart.substr(11, 2));
            }
        }

        // Parse RRULE
        if (!ics.rrule.empty()) {
            if (ics.rrule.find(L"DAILY") != std::wstring::npos) {
                event.repeatRule = L"daily";
            } else if (ics.rrule.find(L"WEEKLY") != std::wstring::npos) {
                event.repeatRule = L"weekly";
            } else if (ics.rrule.find(L"MONTHLY") != std::wstring::npos) {
                event.repeatRule = L"monthly";
            } else if (ics.rrule.find(L"YEARLY") != std::wstring::npos) {
                event.repeatRule = L"yearly";
            }
        }

        dao.insertEvent(event);
        imported++;

        if (onSyncProgress) onSyncProgress((int)(imported * 100 / icsEvents.size()));
    }

    if (onSyncFinished) onSyncFinished(true, L"成功导入 " + std::to_wstring(imported) + L" 个事件");
    return true;
}

bool SyncManager::exportIcs(const std::wstring& filePath)
{
    if (onSyncStarted) onSyncStarted();

    EventDao dao;
    auto events = dao.getAllEvents();

    IcsExporter exporter;
    bool ok = exporter.exportToFile(filePath, events);

    if (onSyncFinished) {
        if (ok) {
            onSyncFinished(true, L"成功导出 " + std::to_wstring(events.size()) + L" 个事件");
        } else {
            onSyncFinished(false, L"导出失败");
        }
    }

    return ok;
}

bool SyncManager::syncWithCalDAV(const std::wstring& url, const std::wstring& username, const std::wstring& password)
{
    // CalDAV sync is not yet implemented
    if (onSyncStarted) onSyncStarted();
    if (onSyncFinished) onSyncFinished(false, L"CalDAV 同步功能尚未实现");
    return false;
}

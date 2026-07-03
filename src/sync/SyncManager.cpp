#include "sync/SyncManager.h"
#include "sync/IcsParser.h"
#include "sync/IcsExporter.h"
#include "database/EventDao.h"
#include "models/Event.h"

SyncManager::SyncManager(QObject *parent)
    : QObject(parent)
{
}

bool SyncManager::importIcs(const QString &filePath)
{
    emit syncStarted();

    IcsParser parser;
    QList<IcsEvent> icsEvents = parser.parseFile(filePath);

    if (icsEvents.isEmpty()) {
        emit syncFinished(false, tr("未找到可导入的事件"));
        return false;
    }

    EventDao dao;
    int imported = 0;
    for (const auto &ics : icsEvents) {
        Event event;
        event.title = ics.summary;
        event.description = ics.description;

        // 解析日期
        if (ics.dtStart.length() >= 8) {
            event.date = QDate::fromString(ics.dtStart.left(8), "yyyyMMdd");
        }
        if (ics.dtStart.length() >= 15) {
            event.time = QTime::fromString(ics.dtStart.mid(9, 6), "HHmmss");
        }

        // 解析重复规则
        if (ics.rrule.contains("DAILY"))   event.repeatRule = "daily";
        else if (ics.rrule.contains("WEEKLY"))  event.repeatRule = "weekly";
        else if (ics.rrule.contains("MONTHLY")) event.repeatRule = "monthly";
        else if (ics.rrule.contains("YEARLY"))  event.repeatRule = "yearly";

        if (dao.insertEvent(event) >= 0) {
            imported++;
        }
    }

    emit syncFinished(true, tr("成功导入 %1 个事件").arg(imported));
    return true;
}

bool SyncManager::exportIcs(const QString &filePath)
{
    emit syncStarted();

    EventDao dao;
    QList<Event> events = dao.getAllEvents();

    IcsExporter exporter;
    if (exporter.exportToFile(filePath, events)) {
        emit syncFinished(true, tr("成功导出 %1 个事件").arg(events.size()));
        return true;
    }

    emit syncFinished(false, tr("导出失败"));
    return false;
}

bool SyncManager::syncWithCalDAV(const QString &url, const QString &username, const QString &password)
{
    Q_UNUSED(url)
    Q_UNUSED(username)
    Q_UNUSED(password)
    // CalDAV 同步后续实现
    emit syncFinished(false, tr("CalDAV 同步暂未实现"));
    return false;
}

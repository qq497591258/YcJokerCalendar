#include "sync/IcsExporter.h"
#include "models/Event.h"

#include <QFile>
#include <QTextStream>

IcsExporter::IcsExporter(QObject *parent)
    : QObject(parent)
{
}

bool IcsExporter::exportToFile(const QString &filePath, const QList<Event> &events)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "Cannot open file for writing:" << filePath;
        return false;
    }

    file.write(exportToData(events));
    return true;
}

QByteArray IcsExporter::exportToData(const QList<Event> &events)
{
    QByteArray data;
    QTextStream stream(&data);
    stream.setEncoding(QStringConverter::Utf8);

    // ICS 文件头
    stream << "BEGIN:VCALENDAR\r\n";
    stream << "VERSION:2.0\r\n";
    stream << "PRODID:-//WinCal//WinCal Calendar//CN\r\n";
    stream << "CALSCALE:GREGORIAN\r\n";
    stream << "METHOD:PUBLISH\r\n";

    for (const auto &event : events) {
        stream << "BEGIN:VEVENT\r\n";

        // UID
        stream << "UID:" << QString::number(event.id) << "@wincal\r\n";

        // 摘要
        QString summary = event.title;
        summary.replace("\\", "\\\\");
        summary.replace(",", "\\,");
        summary.replace(";", "\\;");
        summary.replace("\n", "\\n");
        stream << "SUMMARY:" << summary << "\r\n";

        // 描述
        if (!event.description.isEmpty()) {
            QString desc = event.description;
            desc.replace("\\", "\\\\");
            desc.replace(",", "\\,");
            desc.replace(";", "\\;");
            desc.replace("\n", "\\n");
            stream << "DESCRIPTION:" << desc << "\r\n";
        }

        // 日期时间
        QString dtStart = event.date.toString("yyyyMMdd");
        if (event.time.isValid()) {
            dtStart += "T" + event.time.toString("HHmmss");
        }
        stream << "DTSTART:" << dtStart << "\r\n";

        // 重复规则
        if (event.repeatRule != "none" && !event.repeatRule.isEmpty()) {
            QString rrule;
            if (event.repeatRule == "daily")   rrule = "FREQ=DAILY";
            if (event.repeatRule == "weekly")  rrule = "FREQ=WEEKLY";
            if (event.repeatRule == "monthly") rrule = "FREQ=MONTHLY";
            if (event.repeatRule == "yearly")  rrule = "FREQ=YEARLY";
            if (!rrule.isEmpty()) {
                stream << "RRULE:" << rrule << "\r\n";
            }
        }

        stream << "END:VEVENT\r\n";
    }

    stream << "END:VCALENDAR\r\n";
    stream.flush();

    return data;
}

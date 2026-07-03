#include "sync/IcsParser.h"

#include <QFile>
#include <QTextStream>
#include <QDebug>

IcsParser::IcsParser(QObject *parent)
    : QObject(parent)
{
}

QList<IcsEvent> IcsParser::parseFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Cannot open ICS file:" << filePath;
        return {};
    }

    return parseData(file.readAll());
}

QList<IcsEvent> IcsParser::parseData(const QByteArray &data)
{
    QList<IcsEvent> events;
    QTextStream stream(data);
    stream.setEncoding(QStringConverter::Utf8);

    IcsEvent currentEvent;
    bool inEvent = false;

    while (!stream.atEnd()) {
        QString line = stream.readLine().trimmed();

        // 处理续行（以空格或制表符开头）
        while (line.startsWith(' ') || line.startsWith('\t')) {
            // 续行，暂不处理
            line = stream.readLine().trimmed();
        }

        if (line == "BEGIN:VEVENT") {
            inEvent = true;
            currentEvent = IcsEvent();
        } else if (line == "END:VEVENT") {
            inEvent = false;
            if (!currentEvent.summary.isEmpty()) {
                events.append(currentEvent);
            }
        } else if (inEvent) {
            int colonPos = line.indexOf(':');
            if (colonPos < 0) continue;

            QString key = line.left(colonPos);
            QString value = line.mid(colonPos + 1);

            // 去掉参数（如 DTSTART;VALUE=DATE:20240101）
            int semiPos = key.indexOf(';');
            if (semiPos > 0) {
                key = key.left(semiPos);
            }

            if (key == "SUMMARY") {
                currentEvent.summary = decodeIcsValue(key, value);
            } else if (key == "DESCRIPTION") {
                currentEvent.description = decodeIcsValue(key, value);
            } else if (key == "DTSTART") {
                currentEvent.dtStart = value;
            } else if (key == "DTEND") {
                currentEvent.dtEnd = value;
            } else if (key == "RRULE") {
                currentEvent.rrule = value;
            } else if (key == "UID") {
                currentEvent.uid = value;
            }
        }
    }

    return events;
}

QString IcsParser::decodeIcsValue(const QString &key, const QString &value)
{
    Q_UNUSED(key)
    // 简化实现：处理基本转义
    QString result = value;
    result.replace("\\n", "\n");
    result.replace("\\N", "\n");
    result.replace("\\,", ",");
    result.replace("\\;", ";");
    result.replace("\\\\", "\\");
    return result;
}

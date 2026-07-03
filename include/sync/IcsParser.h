#ifndef ICSPARSER_H
#define ICSPARSER_H

#include <QObject>
#include <QList>
#include <QString>
#include "models/Event.h"
struct IcsEvent {
    QString summary;
    QString description;
    QString dtStart;
    QString dtEnd;
    QString rrule;
    QString uid;
};

class IcsParser : public QObject
{
    Q_OBJECT

public:
    explicit IcsParser(QObject *parent = nullptr);

    QList<IcsEvent> parseFile(const QString &filePath);
    QList<IcsEvent> parseData(const QByteArray &data);

private:
    QString decodeIcsValue(const QString &key, const QString &value);
};

#endif // ICSPARSER_H

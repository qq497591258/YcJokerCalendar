#ifndef ICSEXPORTER_H
#define ICSEXPORTER_H

#include <QObject>
#include <QList>
#include "models/Event.h"

class IcsExporter : public QObject
{
    Q_OBJECT

public:
    explicit IcsExporter(QObject *parent = nullptr);

    bool exportToFile(const QString &filePath, const QList<Event> &events);
    QByteArray exportToData(const QList<Event> &events);
};

#endif // ICSEXPORTER_H

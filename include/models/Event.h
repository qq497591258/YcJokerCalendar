#ifndef EVENT_H
#define EVENT_H

#include <QString>
#include <QDateTime>
#include <QColor>

struct Event
{
    int id = -1;
    QString title;
    QString description;
    QDate date;
    QTime time;
    int reminderMinutes = 0;       // 0 = 无提醒
    QString repeatRule;             // "none"/"daily"/"weekly"/"monthly"/"yearly"
    QString colorTag;               // 颜色标签名
    QDateTime createdAt;
    QDateTime updatedAt;
};

#endif // EVENT_H

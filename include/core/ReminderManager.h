#ifndef REMINDERMANAGER_H
#define REMINDERMANAGER_H

#include <QObject>
#include <QTimer>
#include <QDateTime>
#include <QList>
#include <QSet>
#include "models/Event.h"

class ReminderManager : public QObject
{
    Q_OBJECT

public:
    explicit ReminderManager(QObject *parent = nullptr);

    void start();
    void stop();
    void checkReminders();

signals:
    void reminderTriggered(const Event &event);
    void reminderDismissed(int eventId);

private slots:
    void onCheckTimer();

private:
    void loadUpcomingEvents();
    void showNotification(const Event &event);

    QTimer *m_checkTimer = nullptr;
    QList<Event> m_upcomingEvents;
    QSet<int> m_notifiedEventIds;  // 已通知的事件ID（避免重复通知）
};

#endif // REMINDERMANAGER_H

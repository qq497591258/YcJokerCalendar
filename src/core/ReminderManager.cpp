#include "core/ReminderManager.h"
#include "database/EventDao.h"
#include "models/Event.h"
#include "core/SettingsManager.h"

#include <QSystemTrayIcon>
#include <QApplication>
#include <QDebug>

ReminderManager::ReminderManager(QObject *parent)
    : QObject(parent)
{
    // 每分钟检查一次提醒
    m_checkTimer = new QTimer(this);
    m_checkTimer->setInterval(60000);
    connect(m_checkTimer, &QTimer::timeout, this, &ReminderManager::onCheckTimer);
}

void ReminderManager::start()
{
    m_checkTimer->start();
    checkReminders();
}

void ReminderManager::stop()
{
    m_checkTimer->stop();
}

void ReminderManager::checkReminders()
{
    loadUpcomingEvents();
}

void ReminderManager::onCheckTimer()
{
    checkReminders();
}

void ReminderManager::loadUpcomingEvents()
{
    QDateTime now = QDateTime::currentDateTime();

    EventDao dao;
    QList<Event> allEvents = dao.getAllEvents();

    for (const auto &event : allEvents) {
        if (event.reminderMinutes <= 0) continue;
        if (m_notifiedEventIds.contains(event.id)) continue;
        if (!event.time.isValid()) continue;

        // 计算事件时间
        QDateTime eventTime(event.date, event.time);
        QDateTime reminderTime = eventTime.addSecs(-event.reminderMinutes * 60);

        // 在提醒时间窗口内（前后2分钟）
        qint64 diffSecs = qAbs(reminderTime.secsTo(now));
        if (diffSecs <= 120) { // 2分钟窗口
            showNotification(event);
            m_notifiedEventIds.insert(event.id);
            emit reminderTriggered(event);
        }
    }

    // 清理过期的已通知ID（超过1天的）
    QDate yesterday = now.date().addDays(-1);
    QMutableSetIterator<int> it(m_notifiedEventIds);
    while (it.hasNext()) {
        Event e = dao.getEventById(it.next());
        if (e.id < 0 || e.date < yesterday) {
            it.remove();
        }
    }
}

void ReminderManager::showNotification(const Event &event)
{
    // 使用系统托盘通知
    auto *trayIcon = qApp->findChild<QSystemTrayIcon*>();
    if (trayIcon) {
        QString title = tr("WinCal 提醒");
        QString message = event.title;
        if (event.time.isValid()) {
            message += "\n" + event.time.toString("HH:mm");
        }
        trayIcon->showMessage(title, message,
                              QSystemTrayIcon::Information, 5000);
    }

    // 播放提示音（使用系统默认蜂鸣）
    QApplication::beep();

    qDebug() << "Reminder triggered for:" << event.title;
}

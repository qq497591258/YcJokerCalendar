#ifndef REMINDERMANAGER_H
#define REMINDERMANAGER_H

#include <windows.h>
#include <vector>
#include <set>
#include <functional>
#include <string>
#include "models/Event.h"

#define REMINDER_TIMER_ID 10001

class ReminderManager
{
public:
    ReminderManager();
    ~ReminderManager();

    void start(HWND hwndOwner = nullptr);
    void stop();
    void checkReminders();
    void handleTimerEvent();

    std::function<void(const std::wstring& title, const std::wstring& msg)> onReminderTriggered;

private:
    void loadUpcomingEvents();
    void showReminder(const Event& event);

    HWND m_hwndTimer = nullptr;
    UINT_PTR m_timerId = 0;
    bool m_running = false;
    std::vector<Event> m_upcomingEvents;
    std::set<int> m_notifiedEventIds;
};

#endif // REMINDERMANAGER_H

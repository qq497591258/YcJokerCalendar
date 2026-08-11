#include "core/ReminderManager.h"
#include "database/EventDao.h"
#include "models/Event.h"
#include "core/SettingsManager.h"

#include <windows.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <ctime>
#include <algorithm>

ReminderManager::ReminderManager()
    : m_hwndTimer(nullptr)
    , m_timerId(0)
    , m_running(false)
{
}

ReminderManager::~ReminderManager()
{
    stop();
}

void ReminderManager::start(HWND hwndOwner)
{
    if (m_running) return;
    m_hwndTimer = hwndOwner;
    m_timerId = SetTimer(m_hwndTimer, REMINDER_TIMER_ID, 60000, nullptr);

    // 兜底：若传入窗口不可用，使用当前线程消息队列接收 WM_TIMER。
    if (!m_timerId && !IsWindow(hwndOwner)) {
        m_hwndTimer = nullptr;
        m_timerId = SetTimer(nullptr, REMINDER_TIMER_ID, 60000, nullptr);
    }

    if (!m_timerId) return;

    m_running = true;
    checkReminders();
}

void ReminderManager::stop()
{
    if (m_running && m_timerId) {
        if (m_hwndTimer && IsWindow(m_hwndTimer)) {
            KillTimer(m_hwndTimer, m_timerId);
        } else {
            KillTimer(nullptr, m_timerId);
        }
        m_timerId = 0;
    }
    m_running = false;
    m_hwndTimer = nullptr;
}

void ReminderManager::checkReminders()
{
    loadUpcomingEvents();
}

void ReminderManager::handleTimerEvent()
{
    checkReminders();
}

void ReminderManager::loadUpcomingEvents()
{
    SYSTEMTIME st;
    GetLocalTime(&st);

    struct tm nowTm = {};
    nowTm.tm_year = st.wYear - 1900;
    nowTm.tm_mon = st.wMonth - 1;
    nowTm.tm_mday = st.wDay;
    nowTm.tm_hour = st.wHour;
    nowTm.tm_min = st.wMinute;
    nowTm.tm_sec = st.wSecond;
    time_t nowTime = mktime(&nowTm);

    EventDao dao;
    auto allEvents = dao.getAllEvents();

    for (const auto& event : allEvents) {
        if (event.reminderMinutes <= 0) continue;
        if (m_notifiedEventIds.count(event.id) > 0) continue;
        if (event.hour < 0 || event.minute < 0) continue;

        struct tm eventTm = {};
        eventTm.tm_year = event.year - 1900;
        eventTm.tm_mon = event.month - 1;
        eventTm.tm_mday = event.day;
        eventTm.tm_hour = event.hour;
        eventTm.tm_min = event.minute;
        eventTm.tm_sec = 0;
        time_t eventTime = mktime(&eventTm);

        time_t reminderTime = eventTime - event.reminderMinutes * 60;
        double diffSec = difftime(nowTime, reminderTime);

        if (diffSec >= 0 && diffSec < 120) {
            m_notifiedEventIds.insert(event.id);
            showReminder(event);
        }
    }
}

void ReminderManager::showReminder(const Event& event)
{
    std::wstring title = L"YC知岁日历 - 提醒";
    std::wstring msg = event.title;
    if (event.hour >= 0) {
        msg += L"\n时间: " + event.timeString();
    }
    if (!event.description.empty()) {
        msg += L"\n" + event.description;
    }

    // Use a notification callback
    if (onReminderTriggered) {
        onReminderTriggered(title, msg);
    } else {
        MessageBoxW(nullptr, msg.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
    }

    if (SettingsManager::instance().reminderSoundEnabled()) {
        PlaySoundW(L"SystemAsterisk", nullptr, SND_ALIAS | SND_ASYNC | SND_SYSTEM);
    }
}

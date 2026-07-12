#include "ui/EventListWidget.h"
#include "core/SettingsManager.h"
#include "database/EventDao.h"
#include "database/DatabaseManager.h"

EventListControl::EventListControl(SettingsManager* settings)
    : m_settings(settings)
{
}

EventListControl::~EventListControl()
{
}

void EventListControl::setDate(int year, int month, int day)
{
    m_year = year;
    m_month = month;
    m_day = day;
    refreshEvents();
}

void EventListControl::refreshEvents()
{
    EventDao dao;
    m_events = dao.getEventsByDate(m_year, m_month, m_day);
}

std::wstring EventListControl::getEventListText() const
{
    std::wstring text;
    for (const auto& e : m_events) {
        if (!text.empty()) text += L"\n";
        if (e.hour >= 0) {
            text += e.timeString() + L" ";
        }
        text += e.title;
    }
    if (text.empty()) text = L"暂无事件";
    return text;
}

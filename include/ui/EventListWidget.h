#ifndef EVENTLISTCONTROL_H
#define EVENTLISTCONTROL_H

#include <string>
#include <vector>
#include <functional>
#include "models/Event.h"

class SettingsManager;

// EventListControl - 事件列表（由 MainWindow 管理）
class EventListControl
{
public:
    EventListControl(SettingsManager* settings);
    ~EventListControl();

    void setDate(int year, int month, int day);
    void refreshEvents();

    std::function<void(int year, int month, int day)> onAddEventRequested;
    std::function<void(int eventId)> onEditEventRequested;
    std::function<void(int eventId)> onDeleteEventRequested;

    // 获取格式化后的事件列表文本
    std::wstring getEventListText() const;

private:
    SettingsManager* m_settings = nullptr;
    int m_year = 0;
    int m_month = 0;
    int m_day = 0;
    std::vector<Event> m_events;
};

#endif // EVENTLISTCONTROL_H

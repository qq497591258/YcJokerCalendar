#include "ui/EventDialog.h"
#include "core/SettingsManager.h"
#include "database/EventDao.h"
#include "models/Event.h"

#include <algorithm>
#include <cctype>
#include <windows.h>
#include <cwchar>

EventDialog::EventDialog(SettingsManager* settings, HWND parent)
    : m_settings(settings)
{
}

EventDialog::~EventDialog()
{
}

DuiLib::CDuiString EventDialog::GetSkinFolder()
{
    return L"skin\\";
}

DuiLib::CDuiString EventDialog::GetSkinFile()
{
    return L"event_dialog.xml";
}

LPCTSTR EventDialog::GetWindowClassName() const
{
    return L"YcJokerEventDialog";
}

void EventDialog::InitWindow()
{
    m_pTitleEdit = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"EventTitleEdit"));
    m_pDateEdit = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"EventDateEdit"));
    m_pTimeEdit = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"EventTimeEdit"));
    m_pReminderCombo = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"EventReminderCombo"));
    m_pDescEdit = static_cast<DuiLib::CRichEditUI*>(m_PaintManager.FindControl(L"EventDescEdit"));
    m_pDeleteBtn = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"DeleteBtn"));

    if (m_isEdit) {
        if (m_pTitleEdit) m_pTitleEdit->SetText(m_event.title.c_str());
        if (m_pDateEdit) m_pDateEdit->SetText(m_event.dateString().c_str());
        if (m_pTimeEdit) {
            if (m_event.hour >= 0) {
                m_pTimeEdit->SetText(m_event.timeString().c_str());
            } else {
                m_pTimeEdit->SetText(L"");
            }
        }
        if (m_pDescEdit) m_pDescEdit->SetText(m_event.description.c_str());
        if (m_pDeleteBtn) m_pDeleteBtn->SetVisible(true);
    } else {
        if (m_pDateEdit) m_pDateEdit->SetText(m_event.dateString().c_str());
        if (m_pTimeEdit) m_pTimeEdit->SetText(L"");
        if (m_settings) m_event.reminderMinutes = m_settings->defaultReminderMinutes();
    }

    setReminderComboSelection();
}

void EventDialog::Notify(DuiLib::TNotifyUI& msg)
{
    if (msg.sType == DUI_MSGTYPE_CLICK) {
        DuiLib::CDuiString senderName = msg.pSender->GetName();
        if (senderName == L"SaveBtn") {
            saveEvent();
        } else if (senderName == L"CancelBtn" || senderName == L"CloseBtn") {
            Close();
        } else if (senderName == L"DeleteBtn") {
            deleteEvent();
        }
    }
}

void EventDialog::setNewEvent(int year, int month, int day)
{
    m_isEdit = false;
    m_event = Event();
    m_event.year = year;
    m_event.month = month;
    m_event.day = day;
    m_event.hour = -1;
    m_event.minute = 0;
    m_event.reminderMinutes = m_settings ? m_settings->defaultReminderMinutes() : 0;
    m_event.repeatRule = L"none";
}

void EventDialog::setEditEvent(const Event& event)
{
    m_isEdit = true;
    m_event = event;
}

void EventDialog::saveEvent()
{
    if (m_pTitleEdit) {
        m_event.title = m_pTitleEdit->GetText().GetData();
    }
    if (m_pDescEdit) {
        m_event.description = m_pDescEdit->GetText().GetData();
    }

    if (m_pDateEdit) {
        int year = m_event.year;
        int month = m_event.month;
        int day = m_event.day;
        const std::wstring dateText = m_pDateEdit->GetText().GetData();
        if (parseDateFromText(dateText, year, month, day)) {
            m_event.year = year;
            m_event.month = month;
            m_event.day = day;
        }
    }

    if (m_pTimeEdit) {
        const std::wstring timeText = m_pTimeEdit->GetText().GetData();
        const int totalMinutes = parseTimeMinutes(timeText, -1);
        if (totalMinutes < 0 || timeText.empty()) {
            m_event.hour = -1;
            m_event.minute = 0;
        } else {
            m_event.hour = totalMinutes / 60;
            m_event.minute = totalMinutes % 60;
        }
    }

    m_event.reminderMinutes = parseReminderMinutesFromCombo();

    if (m_event.repeatRule.empty()) {
        m_event.repeatRule = L"none";
    }

    EventDao dao;
    if (m_isEdit && m_event.id > 0) {
        dao.updateEvent(m_event);
    } else {
        dao.insertEvent(m_event);
    }

    if (onEventSaved) onEventSaved();
    Close();
}

void EventDialog::deleteEvent()
{
    if (m_isEdit && m_event.id > 0) {
        EventDao dao;
        dao.deleteEvent(m_event.id);
        if (onEventSaved) onEventSaved();
    }
    Close();
}

void EventDialog::setReminderComboSelection()
{
    if (!m_pReminderCombo) return;

    int idx = 0;
    if (m_event.reminderMinutes <= 0) {
        idx = 0;
    } else if (m_event.reminderMinutes <= 5) {
        idx = 1;
    } else if (m_event.reminderMinutes <= 15) {
        idx = 2;
    } else if (m_event.reminderMinutes <= 30) {
        idx = 3;
    } else {
        idx = 4;
    }
    m_pReminderCombo->SelectItem(idx);
}

int EventDialog::parseReminderMinutesFromCombo() const
{
    if (!m_pReminderCombo) return 0;
    const int sel = m_pReminderCombo->GetCurSel();
    switch (sel) {
    case 1:
        return 5;
    case 2:
        return 15;
    case 3:
        return 30;
    case 4:
        return 60;
    default:
        return 0;
    }
}

int EventDialog::parseTimeMinutes(const std::wstring& text, int fallback)
{
    if (text.empty()) return fallback;

    int hour = 0;
    int minute = 0;
    if (swscanf_s(text.c_str(), L"%d:%d", &hour, &minute) == 2) {
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return fallback;
        return hour * 60 + minute;
    }

    if (parseIntValue(text, hour) && hour >= 0 && hour <= 23) {
        return hour * 60;
    }

    return fallback;
}

bool EventDialog::parseIntValue(const std::wstring& text, int& outValue)
{
    std::wstring valueText = text;
    valueText.erase(0, valueText.find_first_not_of(L" \t\r\n"));
    valueText.erase(valueText.find_last_not_of(L" \t\r\n") + 1);

    if (valueText.empty()) return false;

    wchar_t* endPtr = nullptr;
    long long temp = wcstoll(valueText.c_str(), &endPtr, 10);
    if (!endPtr || endPtr == valueText.c_str()) return false;

    while (*endPtr != L'\0' && iswspace(*endPtr)) {
        ++endPtr;
    }
    if (*endPtr != L'\0') return false;

    outValue = static_cast<int>(temp);
    return true;
}

bool EventDialog::parseDateFromText(const std::wstring& text, int& year, int& month, int& day)
{
    if (text.size() < 8) return false;
    if (swscanf_s(text.c_str(), L"%d-%d-%d", &year, &month, &day) != 3) {
        if (swscanf_s(text.c_str(), L"%d/%d/%d", &year, &month, &day) != 3) {
            return false;
        }
    }
    if (year < 1900 || year > 9999 || month < 1 || month > 12 || day < 1 || day > 31) {
        return false;
    }
    return true;
}

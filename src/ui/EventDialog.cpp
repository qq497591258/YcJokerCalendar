#include "ui/EventDialog.h"
#include "core/SettingsManager.h"
#include "database/EventDao.h"
#include "models/Event.h"

#include <windows.h>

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
    m_pTitleEdit = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"EventTitle"));
    m_pDateEdit = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"EventDate"));
    m_pTimeEdit = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"EventTime"));
    m_pReminderCombo = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"ReminderCombo"));
    m_pRepeatCombo = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"RepeatCombo"));
    m_pDescEdit = static_cast<DuiLib::CRichEditUI*>(m_PaintManager.FindControl(L"EventDesc"));
    m_pDeleteBtn = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"DeleteBtn"));

    if (m_isEdit) {
        if (m_pTitleEdit) m_pTitleEdit->SetText(m_event.title.c_str());
        if (m_pDateEdit) m_pDateEdit->SetText(m_event.dateString().c_str());
        if (m_pTimeEdit) m_pTimeEdit->SetText(m_event.timeString().c_str());
        if (m_pDescEdit) m_pDescEdit->SetText(m_event.description.c_str());
        if (m_pDeleteBtn) m_pDeleteBtn->SetVisible(true);
    } else {
        if (m_pDateEdit) m_pDateEdit->SetText(m_event.dateString().c_str());
    }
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
    m_event.year = year;
    m_event.month = month;
    m_event.day = day;
}

void EventDialog::setEditEvent(const Event& event)
{
    m_isEdit = true;
    m_event = event;
}

void EventDialog::saveEvent()
{
    if (m_pTitleEdit) m_event.title = m_pTitleEdit->GetText();
    if (m_pTimeEdit) {
        auto timeStr = m_pTimeEdit->GetText();
        if (!timeStr.IsEmpty()) {
            swscanf_s(timeStr.GetData(), L"%d:%d", &m_event.hour, &m_event.minute);
        }
    }
    if (m_pDescEdit) m_event.description = m_pDescEdit->GetText();

    EventDao dao;
    if (m_isEdit) {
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

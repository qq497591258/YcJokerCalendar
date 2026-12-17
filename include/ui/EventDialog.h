#ifndef EVENTDIALOG_H
#define EVENTDIALOG_H

#include <UIlib.h>
#include <string>
#include <functional>
#include "models/Event.h"

class SettingsManager;

class EventDialog : public DuiLib::WindowImplBase
{
public:
    EventDialog(SettingsManager* settings, HWND parent);
    ~EventDialog();

    void setNewEvent(int year, int month, int day);
    void setEditEvent(const Event& event);

    std::function<void()> onEventSaved;

protected:
    virtual DuiLib::CDuiString GetSkinFolder() override;
    virtual DuiLib::CDuiString GetSkinFile() override;
    virtual LPCTSTR GetWindowClassName() const override;
    virtual void InitWindow() override;
    virtual void Notify(DuiLib::TNotifyUI& msg) override;

private:
    void updateSummary();
    void saveEvent();
    void deleteEvent();

    void setReminderComboSelection();
    int parseReminderMinutesFromCombo() const;
    int parseTimeMinutes(const std::wstring& text, int fallback);
    bool parseIntValue(const std::wstring& text, int& outValue);
    bool parseDateFromText(const std::wstring& text, int& year, int& month, int& day);

    SettingsManager* m_settings = nullptr;
    Event m_event;
    bool m_isEdit = false;

    DuiLib::CEditUI* m_pTitleEdit = nullptr;
    DuiLib::CEditUI* m_pDateEdit = nullptr;
    DuiLib::CEditUI* m_pTimeEdit = nullptr;
    DuiLib::CComboUI* m_pReminderCombo = nullptr;
    DuiLib::CRichEditUI* m_pDescEdit = nullptr;
    DuiLib::CButtonUI* m_pDeleteBtn = nullptr;
};

#endif // EVENTDIALOG_H

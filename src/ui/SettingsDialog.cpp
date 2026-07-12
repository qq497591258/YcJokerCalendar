#include "ui/SettingsDialog.h"
#include "core/SettingsManager.h"

#include <windows.h>

SettingsDialog::SettingsDialog(SettingsManager* settings)
    : m_settings(settings)
{
}

SettingsDialog::~SettingsDialog()
{
}

DuiLib::CDuiString SettingsDialog::GetSkinFolder()
{
    return L"skin\\";
}

DuiLib::CDuiString SettingsDialog::GetSkinFile()
{
    return L"settings_dialog.xml";
}

LPCTSTR SettingsDialog::GetWindowClassName() const
{
    return L"YcJokerSettingsDialog";
}

void SettingsDialog::InitWindow()
{
    m_pTabLayout = static_cast<DuiLib::CTabLayoutUI*>(m_PaintManager.FindControl(L"SettingsTabLayout"));
    m_pCalendarTab = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"CalendarTabBtn"));
    m_pAppearanceTab = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"AppearanceTabBtn"));
    m_pSystemTab = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"SystemTabBtn"));
    m_pReminderTab = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"ReminderTabBtn"));
    m_pFormatTab = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"FormatTabBtn"));
    m_pHookTab = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"HookTabBtn"));

    loadSettings();
}

void SettingsDialog::Notify(DuiLib::TNotifyUI& msg)
{
    if (msg.sType == DUI_MSGTYPE_CLICK) {
        DuiLib::CDuiString senderName = msg.pSender->GetName();
        if (senderName == L"CloseBtn") {
            Close();
        } else if (senderName == L"SaveBtn") {
            saveSettings();
            Close();
        } else if (senderName == L"ApplyBtn") {
            saveSettings();
        } else if (senderName == L"CalendarTabBtn") {
            if (m_pTabLayout) m_pTabLayout->SelectItem(0);
        } else if (senderName == L"AppearanceTabBtn") {
            if (m_pTabLayout) m_pTabLayout->SelectItem(1);
        } else if (senderName == L"SystemTabBtn") {
            if (m_pTabLayout) m_pTabLayout->SelectItem(2);
        } else if (senderName == L"ReminderTabBtn") {
            if (m_pTabLayout) m_pTabLayout->SelectItem(3);
        } else if (senderName == L"FormatTabBtn") {
            if (m_pTabLayout) m_pTabLayout->SelectItem(4);
        } else if (senderName == L"HookTabBtn") {
            if (m_pTabLayout) m_pTabLayout->SelectItem(5);
        } else if (senderName == L"InjectBtn") {
            if (onInjectRequested) onInjectRequested();
        } else if (senderName == L"UninjectBtn") {
            if (onUninjectRequested) onUninjectRequested();
        }
    }
}

void SettingsDialog::loadSettings()
{
    if (!m_settings) return;

    // Calendar settings
    auto pFirstDay = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"FirstDayCombo"));
    if (pFirstDay) {
        int firstDay = m_settings->getInt(L"Calendar", L"FirstDayOfWeek", 0);
        pFirstDay->SelectItem(firstDay);
    }

    auto pShowLunar = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowLunarCheck"));
    if (pShowLunar) {
        pShowLunar->Selected(m_settings->getBool(L"Calendar", L"ShowLunar", true));
    }

    auto pShowHolidays = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowHolidaysCheck"));
    if (pShowHolidays) {
        pShowHolidays->Selected(m_settings->getBool(L"Calendar", L"ShowHolidays", true));
    }

    // System settings
    auto pAutoStart = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"AutoStartCheck"));
    if (pAutoStart) {
        pAutoStart->Selected(m_settings->getBool(L"System", L"AutoStart", false));
    }

    auto pMinimizeToTray = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"MinimizeToTrayCheck"));
    if (pMinimizeToTray) {
        pMinimizeToTray->Selected(m_settings->getBool(L"System", L"MinimizeToTray", true));
    }

    // Hook settings
    auto pEnableHook = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"EnableHookCheck"));
    if (pEnableHook) {
        pEnableHook->Selected(m_settings->getBool(L"Hook", L"Enabled", true));
    }
}

void SettingsDialog::saveSettings()
{
    if (!m_settings) return;

    auto pFirstDay = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"FirstDayCombo"));
    if (pFirstDay) {
        m_settings->setInt(L"Calendar", L"FirstDayOfWeek", pFirstDay->GetCurSel());
    }

    auto pShowLunar = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowLunarCheck"));
    if (pShowLunar) {
        m_settings->setBool(L"Calendar", L"ShowLunar", pShowLunar->IsSelected());
    }

    auto pShowHolidays = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowHolidaysCheck"));
    if (pShowHolidays) {
        m_settings->setBool(L"Calendar", L"ShowHolidays", pShowHolidays->IsSelected());
    }

    auto pAutoStart = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"AutoStartCheck"));
    if (pAutoStart) {
        m_settings->setBool(L"System", L"AutoStart", pAutoStart->IsSelected());
    }

    auto pMinimizeToTray = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"MinimizeToTrayCheck"));
    if (pMinimizeToTray) {
        m_settings->setBool(L"System", L"MinimizeToTray", pMinimizeToTray->IsSelected());
    }

    auto pEnableHook = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"EnableHookCheck"));
    if (pEnableHook) {
        m_settings->setBool(L"Hook", L"Enabled", pEnableHook->IsSelected());
    }

    if (onSettingsChanged) onSettingsChanged();
}

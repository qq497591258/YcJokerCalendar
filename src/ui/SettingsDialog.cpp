#include "ui/SettingsDialog.h"
#include "core/SettingsManager.h"
#include "utils/DateTimeFormatter.h"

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
    switchTab(0);
}

void SettingsDialog::Notify(DuiLib::TNotifyUI& msg)
{
    if (msg.sType == DUI_MSGTYPE_TEXTCHANGED) {
        DuiLib::CDuiString senderName = msg.pSender->GetName();
        if (senderName == L"TimeTemplateEdit" || senderName == L"DateTemplateEdit" ||
            senderName == L"LunarTemplateEdit") {
            updateFormatPreview();
        }
        return;
    }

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
            switchTab(0);
        } else if (senderName == L"AppearanceTabBtn") {
            switchTab(1);
        } else if (senderName == L"SystemTabBtn") {
            switchTab(2);
        } else if (senderName == L"ReminderTabBtn") {
            switchTab(3);
        } else if (senderName == L"FormatTabBtn") {
            switchTab(4);
        } else if (senderName == L"HookTabBtn") {
            switchTab(5);
        } else if (senderName == L"InjectBtn") {
            if (onInjectRequested) onInjectRequested();
        } else if (senderName == L"UninjectBtn") {
            if (onUninjectRequested) onUninjectRequested();
        }
    }
}

void SettingsDialog::switchTab(int index)
{
    if (!m_pTabLayout) return;
    m_pTabLayout->SelectItem(index);

    // 选中态样式：主色高亮
    auto setActive = [](DuiLib::CButtonUI* btn) {
        if (!btn) return;
        btn->SetTextColor(0xFF1E293B);
        btn->SetHotTextColor(0xFF0F172A);
        btn->SetPushedTextColor(0xFF0F172A);
        btn->SetBkColor(0xFFE2E8F0);
        btn->SetHotBkColor(0xFFDBEAFE);
    };
    // 非选中态样式：清晰中性底
    auto setInactive = [](DuiLib::CButtonUI* btn) {
        if (!btn) return;
        btn->SetTextColor(0xFF6B7280);
        btn->SetHotTextColor(0xFF334155);
        btn->SetPushedTextColor(0xFF111827);
        btn->SetBkColor(0x00FFFFFF);
        btn->SetHotBkColor(0xFFF8FAFC);
    };

    DuiLib::CButtonUI* tabs[] = { m_pCalendarTab, m_pAppearanceTab, m_pSystemTab,
                                   m_pReminderTab, m_pFormatTab, m_pHookTab };
    for (int i = 0; i < 6; i++) {
        if (i == index)
            setActive(tabs[i]);
        else
            setInactive(tabs[i]);
    }
}

void SettingsDialog::loadSettings()
{
    if (!m_settings) return;

    // Calendar settings
    auto pFirstDay = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"FirstDayCombo"));
    if (pFirstDay) {
        int firstDay = m_settings->getInt(L"Calendar", L"FirstDayOfWeek", 1);
        pFirstDay->SelectItem(firstDay == 7 ? 1 : 0);
    }

    auto pTheme = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"ThemeCombo"));
    if (pTheme) {
        const std::wstring theme = m_settings->theme();
        int themeIndex = 0;
        if (theme == L"dark") {
            themeIndex = 1;
        } else if (theme == L"system") {
            themeIndex = 2;
        }
        pTheme->SelectItem(themeIndex);
    }

    auto pOpacity = static_cast<DuiLib::CSliderUI*>(m_PaintManager.FindControl(L"OpacitySlider"));
    if (pOpacity) {
        pOpacity->SetValue(m_settings->uiOpacity());
    }

    auto pShowLunar = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowLunarCheck"));
    if (pShowLunar) {
        pShowLunar->Selected(m_settings->getBool(L"Calendar", L"ShowLunar", true));
    }

    auto pShowHolidays = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowHolidaysCheck"));
    if (pShowHolidays) {
        pShowHolidays->Selected(m_settings->getBool(L"Calendar", L"ShowHolidays", true));
    }

    auto pLunarCompactMode = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"LunarCompactModeCheck"));
    if (pLunarCompactMode) {
        pLunarCompactMode->Selected(m_settings->getBool(L"Lunar", L"CompactMode", false));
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

    auto pHotkey = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"HotkeyEdit"));
    if (pHotkey) {
        pHotkey->SetText(m_settings->hotkeySequence().c_str());
    }

    auto pDefaultReminder = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"DefaultReminderCombo"));
    if (pDefaultReminder) {
        const int defaultReminder = m_settings->defaultReminderMinutes();
        int reminderIndex = 0;
        if (defaultReminder == 5) {
            reminderIndex = 1;
        } else if (defaultReminder == 15) {
            reminderIndex = 2;
        } else if (defaultReminder == 30) {
            reminderIndex = 3;
        } else if (defaultReminder == 60) {
            reminderIndex = 4;
        }
        pDefaultReminder->SelectItem(reminderIndex);
    }

    auto pReminderSound = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ReminderSoundCheck"));
    if (pReminderSound) {
        pReminderSound->Selected(m_settings->reminderSoundEnabled());
    }

    // Hook settings
    auto pEnableHook = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"EnableHookCheck"));
    if (pEnableHook) {
        pEnableHook->Selected(m_settings->getBool(L"Hook", L"Enabled", true));
    }

    auto pHookForceSecond = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"HookForceSecondCheck"));
    if (pHookForceSecond) {
        pHookForceSecond->Selected(m_settings->hookForceSecond());
    }

    // Format templates
    auto pTimeTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"TimeTemplateEdit"));
    if (pTimeTmpl) {
        pTimeTmpl->SetText(m_settings->timeLineTemplate().c_str());
    }

    auto pDateTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"DateTemplateEdit"));
    if (pDateTmpl) {
        pDateTmpl->SetText(m_settings->dateLineTemplate().c_str());
    }

    auto pLunarTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"LunarTemplateEdit"));
    if (pLunarTmpl) {
        pLunarTmpl->SetText(m_settings->lunarLineTemplate().c_str());
    }

    auto pTooltipTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"TooltipTemplateEdit"));
    if (pTooltipTmpl) {
        pTooltipTmpl->SetText(m_settings->tooltipTemplate().c_str());
    }

    updateFormatPreview();
}

void SettingsDialog::updateFormatPreview()
{
    SYSTEMTIME st;
    GetLocalTime(&st);

    auto formatEdit = [this, &st](const wchar_t* name) {
        auto edit = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(name));
        if (!edit) return std::wstring();
        return DateTimeFormatter::format(edit->GetText().GetData(), st.wYear, st.wMonth, st.wDay,
                                         st.wHour, st.wMinute, st.wSecond);
    };
    auto setPreviewText = [this](const wchar_t* name, const std::wstring& text) {
        auto label = static_cast<DuiLib::CLabelUI*>(m_PaintManager.FindControl(name));
        if (label) label->SetText(text.c_str());
    };

    const std::wstring timeText = formatEdit(L"TimeTemplateEdit");
    const std::wstring dateText = formatEdit(L"DateTemplateEdit");
    const std::wstring lunarText = formatEdit(L"LunarTemplateEdit");

    setPreviewText(L"CalendarPreviewTime", timeText);
    setPreviewText(L"CalendarPreviewDate", dateText);
    setPreviewText(L"CalendarPreviewLunar", lunarText);
    setPreviewText(L"ClockPreviewTime", timeText);
    setPreviewText(L"ClockPreviewDate", dateText);
}

void SettingsDialog::saveSettings()
{
    if (!m_settings) return;

    auto pFirstDay = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"FirstDayCombo"));
    if (pFirstDay) {
        m_settings->setInt(L"Calendar", L"FirstDayOfWeek", pFirstDay->GetCurSel() == 1 ? 7 : 1);
    }

    auto pTheme = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"ThemeCombo"));
    if (pTheme) {
        const int selected = pTheme->GetCurSel();
        if (selected == 1) {
            m_settings->setTheme(L"dark");
        } else if (selected == 2) {
            m_settings->setTheme(L"system");
        } else {
            m_settings->setTheme(L"light");
        }
    }

    auto pOpacity = static_cast<DuiLib::CSliderUI*>(m_PaintManager.FindControl(L"OpacitySlider"));
    if (pOpacity) {
        m_settings->setUIOpacity(pOpacity->GetValue());
    }

    auto pShowLunar = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowLunarCheck"));
    if (pShowLunar) {
        m_settings->setBool(L"Calendar", L"ShowLunar", pShowLunar->IsSelected());
    }

    auto pShowHolidays = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ShowHolidaysCheck"));
    if (pShowHolidays) {
        m_settings->setBool(L"Calendar", L"ShowHolidays", pShowHolidays->IsSelected());
    }

    auto pLunarCompactMode = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"LunarCompactModeCheck"));
    if (pLunarCompactMode) {
        m_settings->setBool(L"Lunar", L"CompactMode", pLunarCompactMode->IsSelected());
    }

    auto pAutoStart = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"AutoStartCheck"));
    if (pAutoStart) {
        m_settings->setBool(L"System", L"AutoStart", pAutoStart->IsSelected());
    }

    auto pMinimizeToTray = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"MinimizeToTrayCheck"));
    if (pMinimizeToTray) {
        m_settings->setBool(L"System", L"MinimizeToTray", pMinimizeToTray->IsSelected());
    }

    auto pHotkey = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"HotkeyEdit"));
    if (pHotkey) {
        const auto hotkeyText = pHotkey->GetText().GetData();
        if (hotkeyText) {
            m_settings->setHotkeySequence(hotkeyText);
        }
    }

    auto pDefaultReminder = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"DefaultReminderCombo"));
    if (pDefaultReminder) {
        const int selected = pDefaultReminder->GetCurSel();
        int minutes = 0;
        if (selected == 1) {
            minutes = 5;
        } else if (selected == 2) {
            minutes = 15;
        } else if (selected == 3) {
            minutes = 30;
        } else if (selected == 4) {
            minutes = 60;
        }
        m_settings->setDefaultReminderMinutes(minutes);
    }

    auto pReminderSound = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ReminderSoundCheck"));
    if (pReminderSound) {
        m_settings->setReminderSoundEnabled(pReminderSound->IsSelected());
    }

    auto pEnableHook = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"EnableHookCheck"));
    if (pEnableHook) {
        m_settings->setBool(L"Hook", L"Enabled", pEnableHook->IsSelected());
    }

    auto pHookForceSecond = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"HookForceSecondCheck"));
    if (pHookForceSecond) {
        m_settings->setHookForceSecond(pHookForceSecond->IsSelected());
    }

    // Format templates
    auto pTimeTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"TimeTemplateEdit"));
    if (pTimeTmpl) {
        m_settings->setTimeLineTemplate(pTimeTmpl->GetText().GetData());
    }

    auto pDateTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"DateTemplateEdit"));
    if (pDateTmpl) {
        m_settings->setDateLineTemplate(pDateTmpl->GetText().GetData());
    }

    auto pLunarTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"LunarTemplateEdit"));
    if (pLunarTmpl) {
        m_settings->setLunarLineTemplate(pLunarTmpl->GetText().GetData());
    }

    auto pTooltipTmpl = static_cast<DuiLib::CEditUI*>(m_PaintManager.FindControl(L"TooltipTemplateEdit"));
    if (pTooltipTmpl) {
        m_settings->setTooltipTemplate(pTooltipTmpl->GetText().GetData());
    }

    if (onSettingsChanged) onSettingsChanged();
}

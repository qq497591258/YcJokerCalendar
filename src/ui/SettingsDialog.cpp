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

    // 选中态样式：蓝底白字
    auto setActive = [](DuiLib::CButtonUI* btn) {
        if (!btn) return;
        btn->SetTextColor(0xFFFFFFFF);
        btn->SetHotTextColor(0xFFFFFFFF);
        btn->SetPushedTextColor(0xFFFFFFFF);
        btn->SetBkColor(0xFF4488F0);
        btn->SetHotBkColor(0xFF3377E0);
    };
    // 非选中态样式：灰底深字
    auto setInactive = [](DuiLib::CButtonUI* btn) {
        if (!btn) return;
        btn->SetTextColor(0xFF666666);
        btn->SetHotTextColor(0xFF333333);
        btn->SetPushedTextColor(0xFF1A1A1A);
        btn->SetBkColor(0xFFF0F0F0);
        btn->SetHotBkColor(0xFFE8E8E8);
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

    // Format templates
    auto defaults = DateTimeFormatter::defaultTemplates();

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

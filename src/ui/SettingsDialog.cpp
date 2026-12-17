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
    if (msg.sType == DUI_MSGTYPE_VALUECHANGED && msg.pSender == m_PaintManager.FindControl(L"OpacitySlider")) {
        updateOpacityLabel();
        return;
    }
    if ((msg.sType == DUI_MSGTYPE_SELECTCHANGED && msg.pSender == m_PaintManager.FindControl(L"ClockShowLunarCheck")) ||
        (msg.sType == DUI_MSGTYPE_TIMER && msg.pSender == m_PaintManager.FindControl(L"ClockPreviewTime"))) {
        updateFormatPreview();
        return;
    }
    if (msg.sType == DUI_MSGTYPE_TEXTCHANGED) {
        DuiLib::CDuiString senderName = msg.pSender->GetName();
        if (senderName == L"TimeTemplateEdit" || senderName == L"DateTemplateEdit" ||
            senderName == L"LunarTemplateEdit" || senderName == L"TooltipTemplateEdit") {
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

LRESULT SettingsDialog::OnNcHitTest(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    POINT pt;
    pt.x = GET_X_LPARAM(lParam);
    pt.y = GET_Y_LPARAM(lParam);
    ::ScreenToClient(GetHWND(), &pt);

    RECT rcClient;
    ::GetClientRect(GetHWND(), &rcClient);

    // 顶部标题栏区域可拖拽（避免干扰内容编辑区）
    if (pt.x >= 0 && pt.x <= rcClient.right && pt.y >= 0 && pt.y <= 38) {
        // 不拦截关闭按钮点击区域，保留右上角关闭行为
        auto* closeBtn = m_PaintManager.FindControl(L"CloseBtn");
        const RECT closeRect = closeBtn ? closeBtn->GetPos() : RECT{};
        if (!::PtInRect(&closeRect, pt)) {
            bHandled = TRUE;
            return HTCAPTION;
        }
    }

    bHandled = FALSE;
    return 0;
}

void SettingsDialog::switchTab(int index)
{
    if (!m_pTabLayout || index < 0 || index >= 6 || index >= m_pTabLayout->GetCount()) return;
    m_pTabLayout->SelectItem(index);
    if (auto* clock = m_PaintManager.FindControl(L"ClockPreviewTime")) {
        constexpr UINT previewTimer = 1;
        m_PaintManager.KillTimer(clock, previewTimer);
        if (index == 4) {
            updateFormatPreview();
            m_PaintManager.SetTimer(clock, previewTimer, 1000);
        }
    }

    DuiLib::CButtonUI* tabs[] = { m_pCalendarTab, m_pAppearanceTab, m_pSystemTab,
                                   m_pReminderTab, m_pFormatTab, m_pHookTab };
    for (int i = 0; i < 6; ++i) {
        auto* button = tabs[i];
        if (!button) continue;
        button->SetTextColor(i == index ? 0xFF244CA7 : 0xFF425C80);
        button->SetHotTextColor(0xFF244CA7);
        button->SetPushedTextColor(0xFF19335D);
        button->SetBkColor(i == index ? 0xFFFFFFFF : 0xFFEFF3F9);
        button->SetHotBkColor(i == index ? 0xFFFFFFFF : 0xFFE1EAF9);
    }
    if (auto* title = m_PaintManager.FindControl(L"PageTitle")) {
        if (tabs[index]) title->SetText(tabs[index]->GetText());
    }
    if (auto* description = m_PaintManager.FindControl(L"PageDescription")) {
        description->SetText(m_pTabLayout->GetItemAt(index)->GetUserData());
    }
}

void SettingsDialog::updateOpacityLabel()
{
    auto* slider = static_cast<DuiLib::CSliderUI*>(m_PaintManager.FindControl(L"OpacitySlider"));
    auto* value = m_PaintManager.FindControl(L"OpacityValue");
    if (slider && value) value->SetText((std::to_wstring(slider->GetValue()) + L"%").c_str());
}

void SettingsDialog::loadSettings()
{
    if (!m_settings || !m_pTabLayout) return;

    // Calendar settings
    auto pFirstDay = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"FirstDayCombo"));
    if (pFirstDay) {
        int firstDay = m_settings->getInt(L"Calendar", L"FirstDayOfWeek", 1);
        // DuiLib 的下拉框拒绝选中隐藏页中的条目，初始化时先显示对应页。
        m_pTabLayout->SelectItem(0);
        pFirstDay->SelectItem(firstDay == 7 ? 1 : 0, false, false);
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
        m_pTabLayout->SelectItem(1);
        pTheme->SelectItem(themeIndex, false, false);
    }

    auto pOpacity = static_cast<DuiLib::CSliderUI*>(m_PaintManager.FindControl(L"OpacitySlider"));
    if (pOpacity) {
        pOpacity->SetValue(m_settings->uiOpacity());
        updateOpacityLabel();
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
        m_pTabLayout->SelectItem(3);
        pDefaultReminder->SelectItem(reminderIndex, false, false);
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
    if (auto* check = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ClockShowLunarCheck"))) {
        check->Selected(m_settings->clockShowLunar(), false);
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
        auto tooltip = m_settings->tooltipTemplate();
        for (auto& ch : tooltip) {
            if (ch == L'\r' || ch == L'\n') ch = L' ';
        }
        m_originalTooltipText = tooltip;
        pTooltipTmpl->SetText(tooltip.c_str());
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
    auto* check = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ClockShowLunarCheck"));
    const bool showLunar = check && check->IsSelected() && !lunarText.empty();
    if (auto* line = m_PaintManager.FindControl(L"ClockPreviewLunar")) {
        line->SetText(showLunar ? lunarText.c_str() : L"");
        line->SetVisible(showLunar);
    }
    if (auto* time = m_PaintManager.FindControl(L"ClockPreviewTime"))
        time->SetFixedHeight(showLunar ? 28 : 40);
    setPreviewText(L"TooltipPreview", formatEdit(L"TooltipTemplateEdit"));
}

void SettingsDialog::saveSettings()
{
    if (!m_settings) return;

    auto pFirstDay = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"FirstDayCombo"));
    if (pFirstDay) {
        m_settings->setInt(L"Calendar", L"FirstDayOfWeek", pFirstDay->GetCurSel() == 1 ? 7 : 1);
    }

    auto pTheme = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"ThemeCombo"));
    if (pTheme && pTheme->GetCurSel() >= 0) {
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
        const auto hotkeyText = pHotkey->GetText();
        m_settings->setHotkeySequence(hotkeyText.GetData());
    }

    auto pDefaultReminder = static_cast<DuiLib::CComboUI*>(m_PaintManager.FindControl(L"DefaultReminderCombo"));
    if (pDefaultReminder && pDefaultReminder->GetCurSel() >= 0) {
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
    if (auto* check = static_cast<DuiLib::CCheckBoxUI*>(m_PaintManager.FindControl(L"ClockShowLunarCheck"))) {
        m_settings->setClockShowLunar(check->IsSelected());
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
        const std::wstring text = pTooltipTmpl->GetText().GetData();
        if (text != m_originalTooltipText) {
            m_settings->setTooltipTemplate(text);
            m_originalTooltipText = text;
        }
    }

    if (onSettingsChanged) onSettingsChanged();
}

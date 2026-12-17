#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <UIlib.h>
#include <string>
#include <functional>

class SettingsManager;

class SettingsDialog : public DuiLib::WindowImplBase
{
public:
    SettingsDialog(SettingsManager* settings);
    ~SettingsDialog();

    std::function<void()> onSettingsChanged;
    std::function<void()> onInjectRequested;
    std::function<void()> onUninjectRequested;

protected:
    virtual DuiLib::CDuiString GetSkinFolder() override;
    virtual DuiLib::CDuiString GetSkinFile() override;
    virtual LPCTSTR GetWindowClassName() const override;
    virtual void InitWindow() override;
    virtual void Notify(DuiLib::TNotifyUI& msg) override;
    virtual LRESULT OnNcHitTest(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) override;

private:
    void loadSettings();
    void saveSettings();
    void switchTab(int index);
    void updateFormatPreview();
    void updateOpacityLabel();

    SettingsManager* m_settings = nullptr;
    std::wstring m_originalTooltipText;

    // Tab 控件
    DuiLib::CTabLayoutUI* m_pTabLayout = nullptr;
    DuiLib::CButtonUI* m_pCalendarTab = nullptr;
    DuiLib::CButtonUI* m_pAppearanceTab = nullptr;
    DuiLib::CButtonUI* m_pSystemTab = nullptr;
    DuiLib::CButtonUI* m_pReminderTab = nullptr;
    DuiLib::CButtonUI* m_pFormatTab = nullptr;
    DuiLib::CButtonUI* m_pHookTab = nullptr;
};

#endif // SETTINGSDIALOG_H

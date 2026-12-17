#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <string>
#include <windows.h>
#include <functional>

class SettingsManager
{
public:
    static SettingsManager& instance();

    // 通用 INI 读写
    std::wstring getString(const wchar_t* section, const wchar_t* key, const std::wstring& defaultValue = L"");
    int getInt(const wchar_t* section, const wchar_t* key, int defaultValue = 0);
    bool getBool(const wchar_t* section, const wchar_t* key, bool defaultValue = false);
    double getDouble(const wchar_t* section, const wchar_t* key, double defaultValue = 0.0);

    void setString(const wchar_t* section, const wchar_t* key, const std::wstring& value);
    void setInt(const wchar_t* section, const wchar_t* key, int value);
    void setBool(const wchar_t* section, const wchar_t* key, bool value);
    void setDouble(const wchar_t* section, const wchar_t* key, double value);

    void removeKey(const wchar_t* section, const wchar_t* key);
    void removeSection(const wchar_t* section);

    // 便捷属性访问
    std::wstring language() const;
    void setLanguage(const std::wstring& lang);

    int firstDayOfWeek() const;
    void setFirstDayOfWeek(int day);

    bool showLunar() const;
    void setShowLunar(bool show);

    bool showHolidays() const;
    void setShowHolidays(bool show);

    bool minimizeToTray() const;
    void setMinimizeToTray(bool enabled);

    int uiOpacity() const;
    void setUIOpacity(int opacity);

    std::wstring theme() const;
    void setTheme(const std::wstring& theme);

    std::wstring hotkeySequence() const;
    void setHotkeySequence(const std::wstring& seq);

    bool autoStart() const;
    void setAutoStart(bool enabled);

    int defaultReminderMinutes() const;
    void setDefaultReminderMinutes(int minutes);

    bool reminderSoundEnabled() const;
    void setReminderSoundEnabled(bool enabled);

    bool hookEnabled() const;
    void setHookEnabled(bool enabled);

    bool hookForceSecond() const;
    void setHookForceSecond(bool enabled);
    bool clockShowLunar() const;
    void setClockShowLunar(bool enabled);
    std::wstring clockDateTemplate() const;

    std::wstring timeLineTemplate() const;
    void setTimeLineTemplate(const std::wstring& tmpl);
    std::wstring dateLineTemplate() const;
    void setDateLineTemplate(const std::wstring& tmpl);
    std::wstring lunarLineTemplate() const;
    void setLunarLineTemplate(const std::wstring& tmpl);
    std::wstring tooltipTemplate() const;
    void setTooltipTemplate(const std::wstring& tmpl);

    // 设置变更通知
    std::function<void()> onSettingsChanged;

private:
    SettingsManager();
    ~SettingsManager();
    SettingsManager(const SettingsManager&) = delete;
    SettingsManager& operator=(const SettingsManager&) = delete;

    std::wstring m_iniPath;
};

#endif // SETTINGSMANAGER_H

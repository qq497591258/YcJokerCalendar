#include "core/SettingsManager.h"
#include <windows.h>
#include <shlwapi.h>
#include <algorithm>

SettingsManager& SettingsManager::instance()
{
    static SettingsManager s_instance;
    return s_instance;
}

SettingsManager::SettingsManager()
{
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    PathRemoveFileSpecW(path);
    m_iniPath = std::wstring(path) + L"\\settings.ini";
}

SettingsManager::~SettingsManager()
{
}

std::wstring SettingsManager::getString(const wchar_t* section, const wchar_t* key, const std::wstring& defaultValue)
{
    wchar_t buf[1024] = {0};
    GetPrivateProfileStringW(section, key, defaultValue.c_str(), buf, 1024, m_iniPath.c_str());
    return std::wstring(buf);
}

int SettingsManager::getInt(const wchar_t* section, const wchar_t* key, int defaultValue)
{
    return GetPrivateProfileIntW(section, key, defaultValue, m_iniPath.c_str());
}

bool SettingsManager::getBool(const wchar_t* section, const wchar_t* key, bool defaultValue)
{
    int val = GetPrivateProfileIntW(section, key, defaultValue ? 1 : 0, m_iniPath.c_str());
    return val != 0;
}

double SettingsManager::getDouble(const wchar_t* section, const wchar_t* key, double defaultValue)
{
    wchar_t defaultStr[64] = {0};
    swprintf_s(defaultStr, L"%.6f", defaultValue);
    std::wstring val = getString(section, key, defaultStr);
    return _wtof(val.c_str());
}

void SettingsManager::setString(const wchar_t* section, const wchar_t* key, const std::wstring& value)
{
    WritePrivateProfileStringW(section, key, value.c_str(), m_iniPath.c_str());
}

void SettingsManager::setInt(const wchar_t* section, const wchar_t* key, int value)
{
    wchar_t buf[32] = {0};
    swprintf_s(buf, L"%d", value);
    WritePrivateProfileStringW(section, key, buf, m_iniPath.c_str());
}

void SettingsManager::setBool(const wchar_t* section, const wchar_t* key, bool value)
{
    WritePrivateProfileStringW(section, key, value ? L"1" : L"0", m_iniPath.c_str());
}

void SettingsManager::setDouble(const wchar_t* section, const wchar_t* key, double value)
{
    wchar_t buf[64] = {0};
    swprintf_s(buf, L"%.6f", value);
    WritePrivateProfileStringW(section, key, buf, m_iniPath.c_str());
}

void SettingsManager::removeKey(const wchar_t* section, const wchar_t* key)
{
    WritePrivateProfileStringW(section, key, nullptr, m_iniPath.c_str());
}

void SettingsManager::removeSection(const wchar_t* section)
{
    WritePrivateProfileStringW(section, nullptr, nullptr, m_iniPath.c_str());
}

// 便捷属性访问
std::wstring SettingsManager::language() const
{
    return const_cast<SettingsManager*>(this)->getString(L"General", L"Language", L"zh_CN");
}

void SettingsManager::setLanguage(const std::wstring& lang)
{
    setString(L"General", L"Language", lang);
}

int SettingsManager::firstDayOfWeek() const
{
    return const_cast<SettingsManager*>(this)->getInt(L"Calendar", L"FirstDayOfWeek", 1);
}

void SettingsManager::setFirstDayOfWeek(int day)
{
    setInt(L"Calendar", L"FirstDayOfWeek", day);
}

bool SettingsManager::showLunar() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"Calendar", L"ShowLunar", true);
}

void SettingsManager::setShowLunar(bool show)
{
    setBool(L"Calendar", L"ShowLunar", show);
}

bool SettingsManager::showHolidays() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"Calendar", L"ShowHolidays", true);
}

void SettingsManager::setShowHolidays(bool show)
{
    setBool(L"Calendar", L"ShowHolidays", show);
}

bool SettingsManager::minimizeToTray() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"System", L"MinimizeToTray", true);
}

void SettingsManager::setMinimizeToTray(bool enabled)
{
    setBool(L"System", L"MinimizeToTray", enabled);
}

int SettingsManager::uiOpacity() const
{
    return const_cast<SettingsManager*>(this)->getInt(L"Appearance", L"Opacity", 100);
}

void SettingsManager::setUIOpacity(int opacity)
{
    int clamped = max(50, min(100, opacity));
    setInt(L"Appearance", L"Opacity", clamped);
}

std::wstring SettingsManager::theme() const
{
    return const_cast<SettingsManager*>(this)->getString(L"Appearance", L"Theme", L"light");
}

void SettingsManager::setTheme(const std::wstring& theme)
{
    setString(L"Appearance", L"Theme", theme);
}

std::wstring SettingsManager::hotkeySequence() const
{
    return const_cast<SettingsManager*>(this)->getString(L"System", L"Hotkey", L"Ctrl+Alt+D");
}

void SettingsManager::setHotkeySequence(const std::wstring& seq)
{
    setString(L"System", L"Hotkey", seq);
}

bool SettingsManager::autoStart() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"System", L"AutoStart", false);
}

void SettingsManager::setAutoStart(bool enabled)
{
    setBool(L"System", L"AutoStart", enabled);
}

int SettingsManager::defaultReminderMinutes() const
{
    return const_cast<SettingsManager*>(this)->getInt(L"Reminder", L"DefaultMinutes", 15);
}

void SettingsManager::setDefaultReminderMinutes(int minutes)
{
    setInt(L"Reminder", L"DefaultMinutes", minutes);
}

bool SettingsManager::reminderSoundEnabled() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"Reminder", L"Sound", true);
}

void SettingsManager::setReminderSoundEnabled(bool enabled)
{
    setBool(L"Reminder", L"Sound", enabled);
}

bool SettingsManager::hookEnabled() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"Hook", L"Enabled", true);
}

void SettingsManager::setHookEnabled(bool enabled)
{
    setBool(L"Hook", L"Enabled", enabled);
}

bool SettingsManager::hookForceSecond() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"Hook", L"ForceSecond", false);
}

void SettingsManager::setHookForceSecond(bool enabled)
{
    setBool(L"Hook", L"ForceSecond", enabled);
}

bool SettingsManager::clockShowLunar() const
{
    return const_cast<SettingsManager*>(this)->getBool(L"Hook", L"ShowLunar", false);
}

void SettingsManager::setClockShowLunar(bool enabled)
{
    setBool(L"Hook", L"ShowLunar", enabled);
}

std::wstring SettingsManager::clockDateTemplate() const
{
    auto date = dateLineTemplate();
    if (clockShowLunar()) {
        const auto lunar = lunarLineTemplate();
        if (!lunar.empty()) {
            if (!date.empty()) date += L'\n';
            date += lunar;
        }
    }
    return date;
}

std::wstring SettingsManager::timeLineTemplate() const
{
    return const_cast<SettingsManager*>(this)->getString(L"Format", L"TimeLine", L"%time%");
}

void SettingsManager::setTimeLineTemplate(const std::wstring& tmpl)
{
    setString(L"Format", L"TimeLine", tmpl);
}

std::wstring SettingsManager::dateLineTemplate() const
{
    return const_cast<SettingsManager*>(this)->getString(L"Format", L"DateLine", L"%date% %weekday%");
}

void SettingsManager::setDateLineTemplate(const std::wstring& tmpl)
{
    setString(L"Format", L"DateLine", tmpl);
}

std::wstring SettingsManager::lunarLineTemplate() const
{
    return const_cast<SettingsManager*>(this)->getString(L"Format", L"LunarLine", L"%lunar_date%");
}

void SettingsManager::setLunarLineTemplate(const std::wstring& tmpl)
{
    setString(L"Format", L"LunarLine", tmpl);
}

std::wstring SettingsManager::tooltipTemplate() const
{
    return const_cast<SettingsManager*>(this)->getString(L"Format", L"Tooltip", L"%date% %time%\n%lunar_date%");
}

void SettingsManager::setTooltipTemplate(const std::wstring& tmpl)
{
    setString(L"Format", L"Tooltip", tmpl);
}

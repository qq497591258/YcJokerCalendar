#include "utils/AutoStart.h"
#include <windows.h>

AutoStart::AutoStart()
{
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    m_appPath = std::wstring(L"\"") + path + L"\"";
    m_regKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
}

bool AutoStart::isEnabled() const
{
    HKEY hKey = nullptr;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, m_regKey.c_str(), 0, KEY_READ, &hKey);
    if (rc != ERROR_SUCCESS) return false;

    wchar_t value[MAX_PATH] = {0};
    DWORD size = sizeof(value);
    rc = RegQueryValueExW(hKey, L"YcJokerCalendar", nullptr, nullptr, (LPBYTE)value, &size);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS) return false;

    return m_appPath == std::wstring(value);
}

bool AutoStart::setEnabled(bool enabled)
{
    HKEY hKey = nullptr;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, m_regKey.c_str(), 0, KEY_WRITE, &hKey);
    if (rc != ERROR_SUCCESS) return false;

    if (enabled) {
        rc = RegSetValueExW(hKey, L"YcJokerCalendar", 0, REG_SZ,
                           (const BYTE*)m_appPath.c_str(),
                           (DWORD)((m_appPath.size() + 1) * sizeof(wchar_t)));
    } else {
        rc = RegDeleteValueW(hKey, L"YcJokerCalendar");
    }

    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS;
}

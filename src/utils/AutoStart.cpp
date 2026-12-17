#include "utils/AutoStart.h"
#include <windows.h>
#include <cwctype>
#include <string>

namespace {

std::wstring ExtractExecutableFromCommand(const std::wstring& command)
{
    size_t index = 0;
    while (index < command.size() && iswspace(command[index])) {
        ++index;
    }
    if (index >= command.size()) return {};

    if (command[index] == L'\"') {
        ++index;
        const size_t end = command.find(L'\"', index);
        if (end == std::wstring::npos) return {};
        return command.substr(index, end - index);
    }

    size_t end = index;
    while (end < command.size() && !iswspace(command[end])) {
        ++end;
    }
    return command.substr(index, end - index);
}

}

AutoStart::AutoStart()
{
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    m_exePath = path;
    m_appPath = std::wstring(L"\"") + m_exePath + L"\"";
    m_runCommand = m_appPath + L" --autostart";
    m_regKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
}

bool AutoStart::isEnabled() const
{
    HKEY hKey = nullptr;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, m_regKey.c_str(), 0, KEY_READ, &hKey);
    if (rc != ERROR_SUCCESS) return false;

    wchar_t value[1024] = {0};
    DWORD size = sizeof(value);
    rc = RegQueryValueExW(hKey, L"YcJokerCalendar", nullptr, nullptr, (LPBYTE)value, &size);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS) return false;
    size_t end = 0;
    while (end < (size / sizeof(wchar_t)) && value[end] != L'\0') ++end;
    const std::wstring valueString(value, end);

    const std::wstring exeFromCommand = ExtractExecutableFromCommand(valueString);
    if (exeFromCommand.empty()) return false;

    return _wcsicmp(exeFromCommand.c_str(), m_exePath.c_str()) == 0;
}

bool AutoStart::setEnabled(bool enabled)
{
    HKEY hKey = nullptr;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, m_regKey.c_str(), 0, KEY_WRITE, &hKey);
    if (rc != ERROR_SUCCESS) return false;

    if (enabled) {
        rc = RegSetValueExW(hKey, L"YcJokerCalendar", 0, REG_SZ,
                           (const BYTE*)m_runCommand.c_str(),
                           (DWORD)((m_runCommand.size() + 1) * sizeof(wchar_t)));
    } else {
        rc = RegDeleteValueW(hKey, L"YcJokerCalendar");
        if (rc == ERROR_FILE_NOT_FOUND) rc = ERROR_SUCCESS;
    }

    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS;
}

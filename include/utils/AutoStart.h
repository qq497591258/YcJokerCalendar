#ifndef AUTOSTART_H
#define AUTOSTART_H

#include <string>

class AutoStart
{
public:
    AutoStart();

    bool isEnabled() const;
    bool setEnabled(bool enabled);

private:
    std::wstring m_appPath;
    std::wstring m_runCommand;
    std::wstring m_exePath;
    std::wstring m_regKey;
};

#endif // AUTOSTART_H

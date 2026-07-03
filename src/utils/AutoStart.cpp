#include "utils/AutoStart.h"

#include <QCoreApplication>
#include <QSettings>

AutoStart::AutoStart(QObject *parent)
    : QObject(parent)
    , m_appPath(QCoreApplication::applicationFilePath().replace('/', '\\'))
    , m_regKey("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run")
{
}

bool AutoStart::isEnabled() const
{
#ifdef Q_OS_WIN
    QSettings settings(m_regKey, QSettings::NativeFormat);
    return settings.contains("WinCal") &&
           settings.value("WinCal").toString() == m_appPath;
#else
    return false;
#endif
}

bool AutoStart::setEnabled(bool enabled)
{
#ifdef Q_OS_WIN
    QSettings settings(m_regKey, QSettings::NativeFormat);
    if (enabled) {
        settings.setValue("WinCal", m_appPath);
    } else {
        settings.remove("WinCal");
    }
    settings.sync();
    return settings.status() == QSettings::NoError;
#else
    Q_UNUSED(enabled)
    return false;
#endif
}

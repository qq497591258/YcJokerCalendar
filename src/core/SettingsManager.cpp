#include "core/SettingsManager.h"

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
    , m_settings("WinCal", "WinCal")
{
}

QString SettingsManager::language() const
{
    return m_settings.value("General/Language", "zh_CN").toString();
}

void SettingsManager::setLanguage(const QString &lang)
{
    m_settings.setValue("General/Language", lang);
    emit settingsChanged();
}

int SettingsManager::firstDayOfWeek() const
{
    return m_settings.value("Calendar/FirstDayOfWeek", 1).toInt(); // Qt::Monday
}

void SettingsManager::setFirstDayOfWeek(int day)
{
    m_settings.setValue("Calendar/FirstDayOfWeek", day);
    emit settingsChanged();
}

QString SettingsManager::dateFormat() const
{
    return m_settings.value("Calendar/DateFormat", "yyyy-MM-dd").toString();
}

void SettingsManager::setDateFormat(const QString &format)
{
    m_settings.setValue("Calendar/DateFormat", format);
    emit settingsChanged();
}

QString SettingsManager::theme() const
{
    return m_settings.value("Appearance/Theme", "system").toString();
}

void SettingsManager::setTheme(const QString &theme)
{
    m_settings.setValue("Appearance/Theme", theme);
    emit settingsChanged();
}

QColor SettingsManager::accentColor() const
{
    return m_settings.value("Appearance/AccentColor", QColor("#0078D4")).value<QColor>();
}

void SettingsManager::setAccentColor(const QColor &color)
{
    m_settings.setValue("Appearance/AccentColor", color);
    emit settingsChanged();
}

int SettingsManager::windowOpacity() const
{
    return m_settings.value("Appearance/WindowOpacity", 95).toInt();
}

void SettingsManager::setWindowOpacity(int opacity)
{
    m_settings.setValue("Appearance/WindowOpacity", opacity);
    emit settingsChanged();
}

QString SettingsManager::hotkeySequence() const
{
    return m_settings.value("Hotkey/Sequence", "Win+C").toString();
}

void SettingsManager::setHotkeySequence(const QString &seq)
{
    m_settings.setValue("Hotkey/Sequence", seq);
    emit settingsChanged();
}

bool SettingsManager::autoStart() const
{
    return m_settings.value("System/AutoStart", false).toBool();
}

void SettingsManager::setAutoStart(bool enabled)
{
    m_settings.setValue("System/AutoStart", enabled);
    emit settingsChanged();
}

bool SettingsManager::startMinimized() const
{
    return m_settings.value("System/StartMinimized", true).toBool();
}

void SettingsManager::setStartMinimized(bool enabled)
{
    m_settings.setValue("System/StartMinimized", enabled);
    emit settingsChanged();
}

int SettingsManager::defaultReminderMinutes() const
{
    return m_settings.value("Reminder/DefaultMinutes", 15).toInt();
}

void SettingsManager::setDefaultReminderMinutes(int minutes)
{
    m_settings.setValue("Reminder/DefaultMinutes", minutes);
    emit settingsChanged();
}

bool SettingsManager::reminderSoundEnabled() const
{
    return m_settings.value("Reminder/SoundEnabled", true).toBool();
}

void SettingsManager::setReminderSoundEnabled(bool enabled)
{
    m_settings.setValue("Reminder/SoundEnabled", enabled);
    emit settingsChanged();
}

#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QSettings>
#include <QColor>

class SettingsManager : public QObject
{
    Q_OBJECT

public:
    explicit SettingsManager(QObject *parent = nullptr);

    // 通用
    QString language() const;
    void setLanguage(const QString &lang);

    // 日历
    int firstDayOfWeek() const;       // Qt::Monday=1, Qt::Sunday=7
    void setFirstDayOfWeek(int day);
    QString dateFormat() const;
    void setDateFormat(const QString &format);

    // 外观
    QString theme() const;             // "light" / "dark" / "system"
    void setTheme(const QString &theme);
    QColor accentColor() const;
    void setAccentColor(const QColor &color);
    int windowOpacity() const;         // 0-100
    void setWindowOpacity(int opacity);

    // 热键
    QString hotkeySequence() const;
    void setHotkeySequence(const QString &seq);

    // 系统
    bool autoStart() const;
    void setAutoStart(bool enabled);
    bool startMinimized() const;
    void setStartMinimized(bool enabled);

    // 提醒
    int defaultReminderMinutes() const;
    void setDefaultReminderMinutes(int minutes);
    bool reminderSoundEnabled() const;
    void setReminderSoundEnabled(bool enabled);

signals:
    void settingsChanged();

private:
    QSettings m_settings;
};

#endif // SETTINGSMANAGER_H

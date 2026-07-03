#ifndef APPCORE_H
#define APPCORE_H

#include <QObject>

class MainWindow;
class TrayIcon;
class SettingsManager;
class DatabaseManager;
class GlobalHotkey;
class ReminderManager;

class AppCore : public QObject
{
    Q_OBJECT

public:
    explicit AppCore(QObject *parent = nullptr);
    ~AppCore();

    bool initialize();

private slots:
    void onTrayActivated();
    void onHotkeyPressed();
    void onShowSettings();

private:
    MainWindow *m_mainWindow = nullptr;
    TrayIcon *m_trayIcon = nullptr;
    SettingsManager *m_settings = nullptr;
    DatabaseManager *m_dbManager = nullptr;
    GlobalHotkey *m_hotkey = nullptr;
    ReminderManager *m_reminderManager = nullptr;
};

#endif // APPCORE_H

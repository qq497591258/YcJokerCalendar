#ifndef APPCORE_H
#define APPCORE_H

#include <windows.h>
#include <functional>

class MainWindow;
class TrayIcon;
class SettingsManager;
class DatabaseManager;
class GlobalHotkey;
class ReminderManager;
class HookManager;

class AppCore
{
public:
    AppCore();
    ~AppCore();

    bool initialize();
    void run(bool startHidden = false);

    // 信号回调
    std::function<void()> onHotkeyPressed;
    std::function<void()> onShowWindowRequested;
    std::function<void()> onClockClicked;
    std::function<void()> onClockRightClicked;

    MainWindow* mainWindow() const { return m_mainWindow; }
    SettingsManager* settings() const { return m_settings; }
    DatabaseManager* dbManager() const;  // 在 .cpp 中实现
    HookManager* hookManager() const { return m_hookManager; }

private:
    void shutdownApplication();
    void showClockContextMenu();
    void onTrayActivated();
    void onShowSettings();
    void restoreHookIfNeeded();

    MainWindow *m_mainWindow = nullptr;
    TrayIcon *m_trayIcon = nullptr;
    SettingsManager *m_settings = nullptr;
    DatabaseManager *m_dbManager = nullptr;  // 不再使用，保留兼容
    GlobalHotkey *m_hotkey = nullptr;
    ReminderManager *m_reminderManager = nullptr;
    HookManager *m_hookManager = nullptr;

    bool m_isShuttingDown = false;
    UINT m_taskbarCreatedMsg = 0;
    HWND m_lastTaskbar = nullptr;

    HWND m_hwndMsg = nullptr;  // 消息窗口句柄（用于接收 WM_HOTKEY 等）
    static LRESULT CALLBACK MsgWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    static AppCore* s_instance;
};

#endif // APPCORE_H

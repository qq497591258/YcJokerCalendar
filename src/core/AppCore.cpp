#include "core/AppCore.h"
#include "ui/MainWindow.h"
#include "ui/TrayIcon.h"
#include "ui/SettingsDialog.h"
#include "ui/EventDialog.h"
#include "lunar/HolidayCache.h"
#include "core/SettingsManager.h"
#include "core/ReminderManager.h"
#include "database/DatabaseManager.h"
#include "utils/GlobalHotkey.h"
#include "utils/AutoStart.h"
#include "utils/HookManager.h"

#include <windows.h>
#include <commctrl.h>
#include <wtsapi32.h>
#include <cstdio>
#include <string>
#include <TlHelp32.h>

namespace {
constexpr UINT WM_SHOW_CLOCK_CONTEXT_MENU = WM_APP + 1;
constexpr UINT WM_CANCEL_CLOCK_CONTEXT_MENU = WM_APP + 2;
constexpr UINT TASKBAR_RECOVERY_TIMER_ID = WM_APP + 10;
constexpr UINT TASKBAR_RECOVERY_INTERVAL_MS = 15000;
void RefreshTaskbarClock();

void RunInjectorCommand(const wchar_t* command)
{
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(exePath, L'\\');
    if (!lastSlash) return;
    *lastSlash = L'\0';

    std::wstring injectorPath = exePath;
    injectorPath += L"\\YcJokerInjector.exe";

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"open";
    sei.lpFile = injectorPath.c_str();
    sei.lpParameters = command;
    sei.nShow = SW_HIDE;
    if (ShellExecuteExW(&sei) && sei.hProcess) {
        WaitForSingleObject(sei.hProcess, 5000);
        CloseHandle(sei.hProcess);
    }
}

bool IsExplorerHookDllLoaded()
{
    constexpr wchar_t kHookDllName[] = L"YcJokerHook.dll";
    DWORD explorerPid = 0;
    HANDLE processSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (processSnapshot == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(processSnapshot, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"explorer.exe") == 0) {
                explorerPid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(processSnapshot, &pe));
    }
    CloseHandle(processSnapshot);
    if (explorerPid == 0) return false;

    HANDLE moduleSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, explorerPid);
    if (moduleSnapshot == INVALID_HANDLE_VALUE) return false;

    MODULEENTRY32W me = {};
    me.dwSize = sizeof(me);
    bool loaded = false;
    if (Module32FirstW(moduleSnapshot, &me)) {
        do {
            if (_wcsicmp(me.szModule, kHookDllName) == 0 || _wcsicmp(me.szExePath, kHookDllName) == 0) {
                loaded = true;
                break;
            }
        } while (Module32NextW(moduleSnapshot, &me));
    }
    CloseHandle(moduleSnapshot);
    return loaded;
}

void NudgeTaskbarClockRefresh()
{
    HWND hShellTray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!hShellTray) return;

    HWND hTrayNotify = FindWindowExW(hShellTray, nullptr, L"TrayNotifyWnd", nullptr);

    RefreshTaskbarClock();
    SendMessageTimeoutW(hShellTray, WM_SETTINGCHANGE, 0,
                        reinterpret_cast<LPARAM>(L"TraySettings"),
                        SMTO_ABORTIFHUNG, 200, nullptr);
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                        reinterpret_cast<LPARAM>(L"TraySettings"),
                        SMTO_ABORTIFHUNG, 200, nullptr);

    if (hTrayNotify) {
        SendMessageTimeoutW(hTrayNotify, WM_SETTINGCHANGE, 0,
                            reinterpret_cast<LPARAM>(L"TraySettings"),
                            SMTO_ABORTIFHUNG, 200, nullptr);
        InvalidateRect(hTrayNotify, nullptr, TRUE);
        UpdateWindow(hTrayNotify);
    }

    InvalidateRect(hShellTray, nullptr, TRUE);
    UpdateWindow(hShellTray);
    RedrawWindow(hShellTray, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
}

bool EnsureHookUninstalled()
{
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (!IsExplorerHookDllLoaded()) return true;
        RunInjectorCommand(L"uninstall");
        for (int waitTick = 0; waitTick < 8; ++waitTick) {
            if (!IsExplorerHookDllLoaded()) return true;
            Sleep(150);
            RefreshTaskbarClock();
        }
    }

    return !IsExplorerHookDllLoaded();
}

void RefreshTaskbarClock()
{
    constexpr wchar_t kRefreshValueName[] = L"_temp_ycjoker_taskbar-clock-refresh";
    HKEY timeDateKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Control Panel\\TimeDate\\AdditionalClocks",
                      0,
                      KEY_WRITE,
                      &timeDateKey) != ERROR_SUCCESS) {
        return;
    }

    RegSetValueExW(timeDateKey, kRefreshValueName, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(L""), sizeof(wchar_t));
    RegDeleteValueW(timeDateKey, kRefreshValueName);
    RegCloseKey(timeDateKey);
}
}

#define WM_TRAYICON_MSG (WM_USER + 100)

AppCore* AppCore::s_instance = nullptr;

DatabaseManager* AppCore::dbManager() const {
    return &DatabaseManager::instance();
}

// 调试日志
static void AppLog(const char* msg) {
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    std::wstring logPath = tempPath;
    logPath += L"YcJokerApp_debug.log";
    FILE* f = _wfopen(logPath.c_str(), L"a");
    if (f) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        fprintf(f, "%02d:%02d:%02d.%03d %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
        fclose(f);
    }
}

AppCore::AppCore()
{
    s_instance = this;
}

AppCore::~AppCore()
{
    s_instance = nullptr;
}

void AppCore::restoreHookIfNeeded()
{
    if (!m_settings || !m_hookManager) {
        return;
    }
    if (!m_settings->hookEnabled()) {
        return;
    }
    if (!m_hwndMsg || !IsWindow(m_hwndMsg)) {
        return;
    }

    AppLog("[AppCore] restoreHookIfNeeded start");
    m_hookManager->disableHook();
    m_hookManager->uninject();
    const bool injected = m_hookManager->inject();
    if (!injected) {
        AppLog("[AppCore] restoreHookIfNeeded: inject failed");
        return;
    }

    m_hookManager->writeConfig(m_settings);
    m_hookManager->updateConfig();
    NudgeTaskbarClockRefresh();
    AppLog("[AppCore] restoreHookIfNeeded end");
}

LRESULT CALLBACK AppCore::MsgWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    static ULONGLONG lastLeftClickTick = 0;
    static ULONGLONG lastRightClickTick = 0;

    if (s_instance) {
        if (uMsg == WM_TIMER && wParam == REMINDER_TIMER_ID) {
            if (s_instance->m_reminderManager) {
                s_instance->m_reminderManager->handleTimerEvent();
            }
            return 0;
        }
        if (uMsg == WM_TIMER && wParam == TASKBAR_RECOVERY_TIMER_ID) {
            s_instance->restoreHookIfNeeded();
            return 0;
        }
        if (s_instance->m_taskbarCreatedMsg != 0 && uMsg == s_instance->m_taskbarCreatedMsg) {
            AppLog("[MsgWndProc] TaskbarCreated received");
            s_instance->restoreHookIfNeeded();
            return 0;
        }
        if (uMsg == WM_WTSSESSION_CHANGE) {
            if (wParam == WTS_SESSION_UNLOCK || wParam == WTS_SESSION_LOGON) {
                AppLog("[MsgWndProc] WTS session changed and unlock/logon received");
                s_instance->restoreHookIfNeeded();
            }
            return 0;
        }

        // WM_HOTKEY
        if (uMsg == WM_HOTKEY) {
            AppLog("[MsgWndProc] WM_HOTKEY received");
            if (s_instance->onHotkeyPressed) {
                s_instance->onHotkeyPressed();
            }
            return 0;
        }

        if (uMsg == WM_SHOW_CLOCK_CONTEXT_MENU) {
            s_instance->showClockContextMenu();
            return 0;
        }

        if (uMsg == TrayIcon::kMenuCommandMessage) {
            AppLog(("[MsgWndProc] tray menu command id=" + std::to_string(wParam)).c_str());
            switch (wParam) {
            case TrayIcon::ID_SHOW:
                s_instance->onTrayActivated();
                break;
            case TrayIcon::ID_SETTINGS:
                s_instance->onShowSettings();
                break;
            case TrayIcon::ID_ABOUT:
                if (s_instance->m_trayIcon && s_instance->m_trayIcon->onAboutClicked) {
                    s_instance->m_trayIcon->onAboutClicked();
                }
                break;
            case TrayIcon::ID_EXIT:
                s_instance->shutdownApplication();
                break;
            default:
                break;
            }
            return 0;
        }

        if (uMsg == WM_CANCEL_CLOCK_CONTEXT_MENU) {
            AppLog("[MsgWndProc] Cancelling clock context menu");
            EndMenu();
            if (wParam == WM_LBUTTONDOWN) {
                PostMessageW(hWnd, WM_USER + 100, 0, 0);
            } else if (wParam == WM_RBUTTONDOWN) {
                PostMessageW(hWnd, WM_USER + 101, 0, 0);
            }
            return 0;
        }

        // 托盘图标消息(LOWORD(lParam) 为 WM_xxx)与时钟点击消息(LOWORD(lParam)==0)同号，需要按 lParam 区分
        if (uMsg == WM_TRAYICON_MSG) {
            if (lParam != 0 && s_instance->m_trayIcon) {
                s_instance->m_trayIcon->handleMessage(uMsg, wParam, lParam);
                return 0;
            }
        }

        // WH_MOUSE_LL 钩子发来的点击消息
        if (uMsg == WM_USER + 100) {
            if (lParam != 0 && s_instance->m_trayIcon) {
                s_instance->m_trayIcon->handleMessage(uMsg, wParam, lParam);
                return 0;
            }
            ULONGLONG now = GetTickCount64();
            if (now - lastLeftClickTick < 120) return 0;
            lastLeftClickTick = now;
            AppLog("[MsgWndProc] Clock left click received");
            if (s_instance->m_hookManager && s_instance->m_hookManager->onClockClicked) {
                s_instance->m_hookManager->onClockClicked();
            }
            return 0;
        }
        if (uMsg == WM_USER + 101) {
            ULONGLONG now = GetTickCount64();
            if (now - lastRightClickTick < 120) return 0;
            lastRightClickTick = now;
            AppLog("[MsgWndProc] Clock right click received");
            if (s_instance->m_hookManager && s_instance->m_hookManager->onClockRightClicked) {
                s_instance->m_hookManager->onClockRightClicked();
            }
            return 0;
        }
        if (uMsg == WM_USER + 102) {
            if (s_instance->m_hookManager && s_instance->m_hookManager->onCalendarPopup) {
                s_instance->m_hookManager->onCalendarPopup();
            }
            return 0;
        }

        // 自定义消息
        static UINT WM_YCJOKER_SHOW = RegisterWindowMessageW(L"YcJokerCalendar_ShowWindow");
        if (uMsg == WM_YCJOKER_SHOW) {
            AppLog("[MsgWndProc] YCJOKER_WM_SHOW received");
            if (s_instance->onShowWindowRequested) {
                s_instance->onShowWindowRequested();
            }
            return 0;
        }

    }

    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

bool AppCore::initialize()
{
    // 创建隐藏的消息窗口（用于接收 WM_HOTKEY 等）
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = MsgWndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = L"YcJokerMsgWnd";
    RegisterClassExW(&wc);

    m_hwndMsg = CreateWindowExW(0, L"YcJokerMsgWnd", L"YcJokerMsgWnd", 0,
                                 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandle(nullptr), nullptr);
    if (m_hwndMsg) {
        m_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
        if (!WTSRegisterSessionNotification(m_hwndMsg, NOTIFY_FOR_THIS_SESSION)) {
            AppLog("[AppCore] WTSRegisterSessionNotification failed");
        }
        SetTimer(m_hwndMsg, TASKBAR_RECOVERY_TIMER_ID, TASKBAR_RECOVERY_INTERVAL_MS, nullptr);
    }

    // 初始化设置管理器
    m_settings = &SettingsManager::instance();

    // 初始化数据库
    DatabaseManager::instance().initialize();

    // 启动时在后台校验当年节假日；12 月额外校验下一年数据。
    HolidayCache::instance().initialize();

    // 创建主窗口
    m_mainWindow = new MainWindow(m_settings);
    m_mainWindow->onDateSelected = [this](int year, int month, int day) {
        EventDialog dialog(m_settings, m_mainWindow->GetHWND());
        dialog.setNewEvent(year, month, day);
        dialog.onEventSaved = [this]() {
            if (m_mainWindow) {
                m_mainWindow->refreshCurrentDate();
            }
        };
        dialog.Create(m_mainWindow->GetHWND(), L"新建日程",
                      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                      WS_EX_TOOLWINDOW);
        dialog.CenterWindow();
        dialog.ShowModal();
    };

    // 创建菜单宿主并显示托盘图标
    m_trayIcon = new TrayIcon();
    if (!m_trayIcon->create(m_hwndMsg, GetModuleHandle(nullptr), 1)) {
        AppLog("[AppCore] create tray icon failed");
    } else if (!m_trayIcon->show()) {
        AppLog("[AppCore] show tray icon failed");
    }

    // 创建全局热键
    m_hotkey = new GlobalHotkey();
    std::wstring hotkeySeq = m_settings->hotkeySequence();
    if (!m_hotkey->registerHotkey(hotkeySeq, m_hwndMsg)) {
        AppLog("[AppCore] Failed to register hotkey");
    }

    // 创建提醒管理器
    m_reminderManager = new ReminderManager();
    m_reminderManager->start(m_hwndMsg);

    // 创建 Hook 管理器
    m_hookManager = new HookManager();
    m_hookManager->m_hwndMsg = m_hwndMsg;
    m_hookManager->initialize();
    m_hookManager->writeConfig(m_settings);

    // 应用开机自启设置
    AutoStart autoStart;
    if (m_settings->autoStart() && !autoStart.isEnabled()) {
        autoStart.setEnabled(true);
    } else if (!m_settings->autoStart() && autoStart.isEnabled()) {
        autoStart.setEnabled(false);
    }

    // 应用主题设置
    m_mainWindow->applySettings();

    // === 信号连接 ===

    // 托盘
    m_trayIcon->onShowClicked = [this]() { onTrayActivated(); };
    m_trayIcon->onSettingsClicked = [this]() { onShowSettings(); };
    m_trayIcon->onExitClicked = [this]() { shutdownApplication(); };
    m_trayIcon->onMenuActiveChanged = [this](bool active) {
        if (m_hookManager) m_hookManager->setMenuActive(active);
    };

    // 热键
    onHotkeyPressed = [this]() {
        AppLog("[AppCore] Hotkey pressed! Calling toggleVisibility");
        m_mainWindow->toggleVisibility();
    };

    // 自定义消息
    onShowWindowRequested = [this]() {
        AppLog("[AppCore] showWindowRequested");
        m_mainWindow->toggleVisibility();
    };

    // 时钟点击 - 立即响应，无延迟（子类化方案已天然防抖）
    m_hookManager->onClockClicked = [this]() {
        AppLog("[AppCore] clockClicked received");

        bool isRightClick = m_hookManager->consumeRightClick();
        if (isRightClick) {
            if (::IsWindowVisible(m_mainWindow->GetHWND())) {
                m_mainWindow->ShowWindow(false);
            }
            if (m_trayIcon) {
                m_trayIcon->showContextMenu();
            }
            return;
        }

        // 左键：立即切换窗口状态（不再延迟，子类化检测是同步的）
        bool visible = ::IsWindowVisible(m_mainWindow->GetHWND()) != FALSE;
        AppLog(visible ? "[AppCore] Hiding window" : "[AppCore] Showing window");
        m_mainWindow->toggleVisibility();
        AppLog("[AppCore] toggleVisibility done");
    };

    m_hookManager->onClockRightClicked = [this]() {
        AppLog("[AppCore] clockRightClicked received");
        PostMessageW(m_hwndMsg, WM_SHOW_CLOCK_CONTEXT_MENU, 0, 0);
    };

    // 日历弹窗检测 - Windows 日历面板出现时触发
    // 只在窗口不可见时显示窗口，不隐藏已显示的窗口
    m_hookManager->onCalendarPopup = [this]() {
        AppLog("[AppCore] calendarPopup received");
        if (!::IsWindowVisible(m_mainWindow->GetHWND())) {
            AppLog("[AppCore] Window not visible, showing...");
            m_mainWindow->showAtTrayPosition();
        } else {
            AppLog("[AppCore] Window already visible, resetting auto-hide timer");
            // 窗口已可见，但 Windows 日历弹窗抢走了焦点
            // 重新设置 m_firstShow 以防止 OnKillFocus 自动隐藏
            m_mainWindow->resetAutoHide();
        }
    };

    // 设置变更
    m_settings->onSettingsChanged = [this]() {
        m_hotkey->unregisterHotkey();
        m_hotkey->registerHotkey(m_settings->hotkeySequence(), m_hwndMsg);
        m_mainWindow->applySettings();
        AutoStart autoStart;
        autoStart.setEnabled(m_settings->autoStart());
        if (m_hookManager) {
            m_hookManager->writeConfig(m_settings);
            m_hookManager->updateConfig();
        }
    };

    return true;
}

void AppCore::run()
{
    // duilib 主窗口创建
    HWND hWnd = m_mainWindow->Create(nullptr, L"YC知岁日历",
                         WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                         WS_EX_TOOLWINDOW | WS_EX_TOPMOST);

    if (!hWnd || !IsWindow(hWnd)) {
        MessageBoxW(nullptr, L"主窗口创建失败，请检查 skin 目录是否存在", L"错误", MB_OK | MB_ICONERROR);
        return;
    }

    // 首次显示窗口（定位到托盘区域附近）
    m_mainWindow->showAtTrayPosition();

    // 运行消息循环
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void AppCore::shutdownApplication()
{
    if (m_isShuttingDown) {
        return;
    }
    m_isShuttingDown = true;

    AppLog("[AppCore] shutdownApplication begin");
    if (m_trayIcon) {
        m_trayIcon->hide();
    }
    if (m_hwndMsg && ::IsWindow(m_hwndMsg)) {
        KillTimer(m_hwndMsg, TASKBAR_RECOVERY_TIMER_ID);
        WTSUnRegisterSessionNotification(m_hwndMsg);
        AppLog("[AppCore] shutdownApplication: recovery timer and session notifications stopped");
    }
    if (m_hookManager) {
        m_hookManager->disableHook();
        m_hookManager->uninject();
    }

    RefreshTaskbarClock();
    Sleep(150);
    EnsureHookUninstalled();
    NudgeTaskbarClockRefresh();
    if (!EnsureHookUninstalled()) {
        RefreshTaskbarClock();
        Sleep(250);
        RunInjectorCommand(L"uninstall");
        Sleep(150);
        EnsureHookUninstalled();
        NudgeTaskbarClockRefresh();
    }

    if (m_mainWindow && ::IsWindow(m_mainWindow->GetHWND())) {
        m_mainWindow->ShowWindow(false);
        ::DestroyWindow(m_mainWindow->GetHWND());
    }
    if (m_hwndMsg && ::IsWindow(m_hwndMsg)) {
        ::DestroyWindow(m_hwndMsg);
        m_hwndMsg = nullptr;
    }
    AppLog("[AppCore] shutdownApplication end");
    PostQuitMessage(0);
}

void AppCore::showClockContextMenu()
{
    if (::IsWindowVisible(m_mainWindow->GetHWND())) {
        m_mainWindow->ShowWindow(false);
    }
    if (m_trayIcon) {
        AppLog("[AppCore] showing context menu for clock right click");
        m_trayIcon->showContextMenu();
    }
}

void AppCore::onTrayActivated()
{
    m_mainWindow->toggleVisibility();
}

void AppCore::onShowSettings()
{
    SettingsDialog dialog(m_settings);
    dialog.Create(m_mainWindow->GetHWND(), L"设置",
                  WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                  WS_EX_TOOLWINDOW);
    dialog.CenterWindow();
    
    // 连接设置变更回调
    dialog.onSettingsChanged = [this]() {
        if (m_settings->onSettingsChanged) {
            m_settings->onSettingsChanged();
        }
    };
    
    // 连接注入/卸载回调
    dialog.onInjectRequested = [this]() {
        if (m_hookManager) {
            if (!m_hookManager->isInjected()) {
                m_hookManager->inject();
            }
            m_hookManager->updateConfig();
        }
    };
    dialog.onUninjectRequested = [this]() {
        if (m_hookManager) {
            m_hookManager->disableHook();
            RunInjectorCommand(L"uninstall");
            m_hookManager->uninject();
        }
    };
    
    dialog.ShowModal();
}

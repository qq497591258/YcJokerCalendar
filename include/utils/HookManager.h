#ifndef HOOKMANAGER_H
#define HOOKMANAGER_H

#include <windows.h>
#include <thread>
#include <atomic>
#include <functional>

class SettingsManager;

/**
 * HookManager - 管理 YcJokerHook DLL 的注入和配置
 * 纯 Win32 实现，不依赖 Qt
 */
class HookManager
{
public:
    HookManager();
    ~HookManager();

    bool isInjected() const;
    bool isSharedMemCreated() const;

    void initialize();
    bool consumeRightClick();
    void disableHook();
    void setMenuActive(bool active);
    bool isMenuActive() const;
    bool isClockAreaRefreshRunning() const;

    bool inject();
    bool uninject();
    void updateConfig();
    void writeConfig(const SettingsManager* settings);

    std::function<void()> onClockClicked;
    std::function<void()> onClockRightClicked;
    std::function<void()> onCalendarPopup;

    // 右键点击标志（由 WH_MOUSE_LL 钩子设置）
    std::atomic<int> m_rightClickPending{0};
    std::atomic<int> m_rightClickTime{0};

    // App 端 WH_MOUSE_LL 钩子状态（public 供回调函数访问）
    HHOOK m_hMouseLLHook = nullptr;
    std::atomic<bool> m_mouseRunning{false};
    DWORD m_lastClickTime = 0;
    HWND m_hwndMsg = nullptr;  // 消息窗口句柄（用于 PostMessage）

private:
    bool createSharedMem();
    void closeSharedMem();
    void startPipeListener();
    void stopPipeListener();
    void startEventListener();
    void stopEventListener();
    void startMouseHook();
    void stopMouseHook();

    HANDLE m_hSharedMem = nullptr;
    void* m_pConfig = nullptr;
    bool m_injected = false;

    std::thread m_pipeThread;
    std::atomic<bool> m_pipeRunning{false};
    HANDLE m_hPipeInstance = nullptr;

    std::thread m_eventThread;
    std::atomic<bool> m_eventRunning{false};

    std::thread m_mouseThread;
    std::atomic<bool> m_menuActive{false};

    std::thread m_clockAreaThread;
    std::atomic<bool> m_clockAreaRunning{false};
};

#endif // HOOKMANAGER_H

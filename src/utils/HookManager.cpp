#include "utils/HookManager.h"
#include "YcJokerHook.h"
#include "core/SettingsManager.h"
#include <windows.h>
#include <oleacc.h>
#include <UIAutomation.h>
#include <shlwapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <string>
#include <cstdio>
#include <thread>
#include <atomic>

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

// Shared memory name for hook DLL communication
#define SHARED_MEM_NAME L"YcJokerHookConfig"
#define PIPE_NAME L"\\\\.\\pipe\\YcJokerPipe"
#define CLICK_DEBOUNCE_MS 150
#define YCJOKER_CLOCK_AREA_WIDTH 200

HookManager::HookManager()
{
}

HookManager::~HookManager()
{
    stopPipeListener();
    stopEventListener();
    stopMouseHook();
    closeSharedMem();
    uninject();
}

bool HookManager::isInjected() const
{
    return m_injected;
}

bool HookManager::isSharedMemCreated() const
{
    return m_hSharedMem != nullptr;
}

void HookManager::initialize()
{
    createSharedMem();
    startPipeListener();
    startMouseHook();

    // 自动注入 Hook DLL 到 explorer.exe
    if (!inject()) {
        // 注入失败（可能需要管理员权限），记录日志但不阻止启动
        AppLog("[HookManager] inject() failed - may need admin privileges");
    } else {
        AppLog("[HookManager] inject() succeeded - DLL injected into explorer.exe");
    }
}

bool HookManager::consumeRightClick()
{
    int expected = 1;
    if (m_rightClickPending.compare_exchange_strong(expected, 0)) {
        return true;
    }
    return false;
}

void HookManager::disableHook()
{
    // Write disable flag to shared memory
    if (m_pConfig) {
        PYCJOKER_HOOK_CONFIG pCfg = static_cast<PYCJOKER_HOOK_CONFIG>(m_pConfig);
        pCfg->dwFlags &= ~YCJOKER_FLAG_ENABLED;
        ++pCfg->dwVersion;
    }
}

void HookManager::setMenuActive(bool active)
{
    m_menuActive = active;
}

bool HookManager::isMenuActive() const
{
    return m_menuActive;
}

bool HookManager::isClockAreaRefreshRunning() const
{
    return m_clockAreaRunning;
}

bool HookManager::inject()
{
    if (m_injected) return true;

    // Find explorer.exe
    DWORD explorerPid = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe = {};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snapshot, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"explorer.exe") == 0) {
                    explorerPid = pe.th32ProcessID;
                    break;
                }
            } while (Process32NextW(snapshot, &pe));
        }
        CloseHandle(snapshot);
    }

    if (explorerPid == 0) return false;

    // Get DLL path
    wchar_t dllPath[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, dllPath, MAX_PATH);
    PathRemoveFileSpecW(dllPath);
    wcscat_s(dllPath, L"\\YcJokerHook.dll");

    // Inject DLL into explorer.exe
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, explorerPid);
    if (!hProcess) return false;

    void* remoteMem = VirtualAllocEx(hProcess, nullptr, (wcslen(dllPath) + 1) * sizeof(wchar_t),
                                      MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remoteMem) {
        CloseHandle(hProcess);
        return false;
    }

    WriteProcessMemory(hProcess, remoteMem, dllPath, (wcslen(dllPath) + 1) * sizeof(wchar_t), nullptr);

    HMODULE hKernel = GetModuleHandleW(L"kernel32.dll");
    FARPROC pLoadLibrary = GetProcAddress(hKernel, "LoadLibraryW");

    HANDLE hThread = CreateRemoteThread(hProcess, nullptr, 0,
                                         (LPTHREAD_START_ROUTINE)pLoadLibrary,
                                         remoteMem, 0, nullptr);

    if (hThread) {
        WaitForSingleObject(hThread, 5000);
        CloseHandle(hThread);
        m_injected = true;
    }

    VirtualFreeEx(hProcess, remoteMem, 0, MEM_RELEASE);
    CloseHandle(hProcess);

    return m_injected;
}

bool HookManager::uninject()
{
    if (!m_injected) return true;

    // Signal the hook DLL to unhook via shared memory
    if (m_pConfig) {
        PYCJOKER_HOOK_CONFIG pCfg = static_cast<PYCJOKER_HOOK_CONFIG>(m_pConfig);
        pCfg->dwFlags = 0; // clear all flags including ENABLED
        pCfg->bMenuActive = 0;
        ++pCfg->dwVersion; // bump version to trigger DLL reload
    }

    m_injected = false;
    return true;
}

void HookManager::updateConfig()
{
    if (m_pConfig) {
        PYCJOKER_HOOK_CONFIG pCfg = static_cast<PYCJOKER_HOOK_CONFIG>(m_pConfig);
        pCfg->dwFlags |= YCJOKER_FLAG_ENABLED;
        pCfg->dwVersion++; // bump version to trigger DLL reload
    }
}

void HookManager::writeConfig(const SettingsManager* settings)
{
    if (!m_pConfig || !settings) return;

    PYCJOKER_HOOK_CONFIG pCfg = static_cast<PYCJOKER_HOOK_CONFIG>(m_pConfig);
    
    // 写入模板配置
    std::wstring timeLine = settings->timeLineTemplate();
    std::wstring dateLine = settings->dateLineTemplate();
    std::wstring lunarLine = settings->lunarLineTemplate();
    std::wstring tooltipLine = settings->tooltipTemplate();
    
    wcsncpy_s(pCfg->szTimeLine, timeLine.c_str(), _TRUNCATE);
    wcsncpy_s(pCfg->szDateLine, dateLine.c_str(), _TRUNCATE);
    wcsncpy_s(pCfg->szLunarLine, lunarLine.c_str(), _TRUNCATE);
    wcsncpy_s(pCfg->szTooltipLine, tooltipLine.c_str(), _TRUNCATE);
    
    // 更新标志
    if (settings->hookEnabled()) {
        pCfg->dwFlags |= YCJOKER_FLAG_ENABLED;
    } else {
        pCfg->dwFlags &= ~YCJOKER_FLAG_ENABLED;
    }

    if (settings->hookForceSecond()) {
        pCfg->dwFlags |= YCJOKER_FLAG_FORCE_SECOND;
    } else {
        pCfg->dwFlags &= ~YCJOKER_FLAG_FORCE_SECOND;
    }

    pCfg->bMenuActive = isMenuActive() ? 1 : 0;
    
    // 版本号递增，触发 DLL 重新加载配置
    pCfg->dwVersion++;
}

bool HookManager::createSharedMem()
{
    // 创建允许所有人访问的安全描述符
    SECURITY_DESCRIPTOR sd = {};
    InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorDacl(&sd, TRUE, nullptr, FALSE);

    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = &sd;
    sa.bInheritHandle = FALSE;

    m_hSharedMem = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, 4096, SHARED_MEM_NAME);
    if (!m_hSharedMem) return false;

    m_pConfig = MapViewOfFile(m_hSharedMem, FILE_MAP_ALL_ACCESS, 0, 0, 4096);
    if (!m_pConfig) {
        CloseHandle(m_hSharedMem);
        m_hSharedMem = nullptr;
        return false;
    }

    memset(m_pConfig, 0, 4096);
    PYCJOKER_HOOK_CONFIG pCfg = static_cast<PYCJOKER_HOOK_CONFIG>(m_pConfig);
    pCfg->dwVersion = 1;
    pCfg->dwFlags = YCJOKER_FLAG_ENABLED;

    return true;
}

void HookManager::closeSharedMem()
{
    if (m_pConfig) {
        UnmapViewOfFile(m_pConfig);
        m_pConfig = nullptr;
    }
    if (m_hSharedMem) {
        CloseHandle(m_hSharedMem);
        m_hSharedMem = nullptr;
    }
}

void HookManager::startPipeListener()
{
    m_pipeRunning = true;
    m_pipeThread = std::thread([this]() {
        // 创建允许所有人访问的安全描述符（DLL 在 explorer.exe 中运行）
        SECURITY_DESCRIPTOR sd = {};
        InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION);
        SetSecurityDescriptorDacl(&sd, TRUE, nullptr, FALSE);  // NULL DACL = 允许所有访问
        
        SECURITY_ATTRIBUTES sa = {};
        sa.nLength = sizeof(sa);
        sa.lpSecurityDescriptor = &sd;
        sa.bInheritHandle = FALSE;

        while (m_pipeRunning) {
            HANDLE hPipe = CreateNamedPipeW(PIPE_NAME, PIPE_ACCESS_DUPLEX,
                                             PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                                             1, 4096, 4096, 0, &sa);
            if (hPipe == INVALID_HANDLE_VALUE) {
                Sleep(1000);
                continue;
            }

            m_hPipeInstance = hPipe;

            BOOL connected = ConnectNamedPipe(hPipe, nullptr) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
            if (!connected) {
                m_hPipeInstance = nullptr;
                CloseHandle(hPipe);
                continue;
            }

            YCJOKER_PIPE_MSG pipeMsg = {};
            DWORD bytesRead = 0;
            while (m_pipeRunning && ReadFile(hPipe, &pipeMsg, sizeof(pipeMsg), &bytesRead, nullptr)) {
                if (bytesRead >= sizeof(DWORD)) {
                    // 解析 YCJOKER_PIPE_MSG 结构体
                    if (pipeMsg.dwMsgType == YCJOKER_MSG_LEFT_CLICK) {
                        AppLog("[HookManager] Pipe: LEFT_CLICK received");
                        PostMessageW(m_hwndMsg, WM_USER + 100, 0, 0);
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_RIGHT_CLICK) {
                        AppLog("[HookManager] Pipe: RIGHT_CLICK received");
                        m_rightClickTime = GetTickCount();
                        m_rightClickPending = 1;
                        PostMessageW(m_hwndMsg, WM_USER + 101, 0, 0);
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_CALENDAR_POPUP) {
                        AppLog("[HookManager] Pipe: CALENDAR_POPUP received");
                        PostMessageW(m_hwndMsg, WM_USER + 102, 0, 0);
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_HEARTBEAT) {
                        // 心跳，忽略
                    } else {
                        char dbg[128];
                        snprintf(dbg, sizeof(dbg), "[HookManager] Pipe: unknown msg type=%lu", pipeMsg.dwMsgType);
                        AppLog(dbg);
                    }
                }
            }

            m_hPipeInstance = nullptr;
            CloseHandle(hPipe);
        }

        m_hPipeInstance = nullptr;
    });
}

void HookManager::stopPipeListener()
{
    m_pipeRunning = false;

    HANDLE hPipeInstance = m_hPipeInstance;
    if (hPipeInstance) {
        CancelIoEx(hPipeInstance, nullptr);
        DisconnectNamedPipe(hPipeInstance);
    }

    // Connect to pipe to unblock pending ConnectNamedPipe if needed
    HANDLE hPipe = CreateFileW(PIPE_NAME, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hPipe != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hPipe, "EXIT", 4, &written, nullptr);
        CloseHandle(hPipe);
    }
    if (m_pipeThread.joinable()) m_pipeThread.join();
}

void HookManager::startEventListener()
{
    // Event listener is combined with pipe listener
}

void HookManager::stopEventListener()
{
    // Combined with pipe listener
}

// 枚举任务栏子窗口，查找时钟区域
struct EnumClockData { RECT bestRect; bool found; };
static RECT g_uiaClockRect = {};
static std::atomic<LONG> g_uiaClockLeft{0};
static std::atomic<LONG> g_uiaClockTop{0};
static std::atomic<LONG> g_uiaClockRight{0};
static std::atomic<LONG> g_uiaClockBottom{0};
static std::atomic<bool> g_hasUiaClockRect{false};

static void PublishClockArea(const RECT& rect) {
    g_uiaClockLeft.store(rect.left, std::memory_order_relaxed);
    g_uiaClockTop.store(rect.top, std::memory_order_relaxed);
    g_uiaClockRight.store(rect.right, std::memory_order_relaxed);
    g_uiaClockBottom.store(rect.bottom, std::memory_order_relaxed);
    g_uiaClockRect = rect;
    g_hasUiaClockRect.store(true, std::memory_order_release);
}

static bool RefreshClockAreaFromUia(IUIAutomation* automation) {
    if (!automation) return false;

    HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!taskbar) return false;

    IUIAutomationElement* taskbarElement = nullptr;
    if (FAILED(automation->ElementFromHandle(taskbar, &taskbarElement)) || !taskbarElement) return false;

    VARIANT automationId;
    VariantInit(&automationId);
    automationId.vt = VT_BSTR;
    automationId.bstrVal = SysAllocString(L"SystemTrayIcon");

    IUIAutomationCondition* iconCondition = nullptr;
    HRESULT conditionResult = automation->CreatePropertyCondition(
        UIA_AutomationIdPropertyId, automationId, &iconCondition);
    VariantClear(&automationId);
    if (FAILED(conditionResult) || !iconCondition) {
        taskbarElement->Release();
        return false;
    }

    IUIAutomationElementArray* icons = nullptr;
    HRESULT findResult = taskbarElement->FindAll(TreeScope_Descendants, iconCondition, &icons);
    iconCondition->Release();
    taskbarElement->Release();
    if (FAILED(findResult) || !icons) return false;

    int count = 0;
    icons->get_Length(&count);
    for (int index = 0; index < count; ++index) {
        IUIAutomationElement* icon = nullptr;
        if (FAILED(icons->GetElement(index, &icon)) || !icon) continue;

        BSTR name = nullptr;
        RECT rect = {};
        const bool hasName = SUCCEEDED(icon->get_CurrentName(&name));
        const bool hasRect = SUCCEEDED(icon->get_CurrentBoundingRectangle(&rect));
        const bool isClock = hasName && name &&
            (wcsncmp(name, L"时钟", 2) == 0 || _wcsnicmp(name, L"Clock", 5) == 0);
        if (name) SysFreeString(name);
        icon->Release();

        if (isClock && hasRect && rect.right > rect.left && rect.bottom > rect.top) {
            PublishClockArea(rect);
            icons->Release();
            return true;
        }
    }

    icons->Release();
    return false;
}

static bool GetRightAlignedClockRect(HWND hTrayNotify, RECT* pRect) {
    RECT trayRect;
    if (!GetWindowRect(hTrayNotify, &trayRect)) return false;

    const int trayWidth = trayRect.right - trayRect.left;
    const int trayHeight = trayRect.bottom - trayRect.top;
    const int clockWidth = trayWidth < trayHeight * 2 ? trayWidth : trayHeight * 2;
    pRect->left = trayRect.right - clockWidth;
    pRect->top = trayRect.top;
    pRect->right = trayRect.right;
    pRect->bottom = trayRect.bottom;
    return true;
}

static BOOL CALLBACK EnumTaskbarChildren(HWND hWnd, LPARAM lParam) {
    EnumClockData* pData = reinterpret_cast<EnumClockData*>(lParam);
    wchar_t className[256] = {};
    GetClassNameW(hWnd, className, 256);
    RECT rect;
    if (GetWindowRect(hWnd, &rect)) {
        // 查找可能包含时钟的窗口（任务栏右侧的窗口）
        // 时钟通常在任务栏最右侧
        if (rect.bottom > rect.top + 20) {  // 有合理高度
            if (!pData->found || rect.right > pData->bestRect.right) {
                pData->bestRect = rect;
                pData->found = true;
            }
        }
    }
    // 递归枚举子窗口
    EnumChildWindows(hWnd, EnumTaskbarChildren, lParam);
    return TRUE;
}

// 获取时钟区域的屏幕坐标
static bool GetClockAreaRect(RECT* pRect) {
    if (!pRect) return false;

    // Win11 多显示器：任务栏可能出现在多个显示器上
    // 枚举所有 Shell_TrayWnd 和二级任务栏窗口
    HWND hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!hTaskbar) return false;

    HWND hTrayNotify = FindWindowExW(hTaskbar, nullptr, L"TrayNotifyWnd", nullptr);
    if (hTrayNotify) {
        // Win10: 尝试 TrayClockWClass
        HWND hClock = FindWindowExW(hTrayNotify, nullptr, L"TrayClockWClass", nullptr);
        if (hClock) {
            return GetWindowRect(hClock, pRect) != 0;
        }

        // Win11: 时钟在 TrayNotifyWnd 右侧
        return GetRightAlignedClockRect(hTrayNotify, pRect);
    }

    // Win11 多显示器：查找二级任务栏 (Shell_SecondaryTrayWnd)
    HWND hSecondary = FindWindowW(L"Shell_SecondaryTrayWnd", nullptr);
    while (hSecondary) {
        HWND hSecTrayNotify = FindWindowExW(hSecondary, nullptr, L"TrayNotifyWnd", nullptr);
        if (hSecTrayNotify) {
            return GetRightAlignedClockRect(hSecTrayNotify, pRect);
        }
        hSecondary = FindWindowExW(nullptr, hSecondary, L"Shell_SecondaryTrayWnd", nullptr);
    }

    // 后备：枚举所有任务栏子窗口，查找最右侧的窗口
    {
        EnumClockData enumData = {};
        EnumChildWindows(hTaskbar, EnumTaskbarChildren, reinterpret_cast<LPARAM>(&enumData));
        if (enumData.found) {
            const int windowWidth = enumData.bestRect.right - enumData.bestRect.left;
            const int windowHeight = enumData.bestRect.bottom - enumData.bestRect.top;
            const int clockWidth = windowWidth < windowHeight * 2 ? windowWidth : windowHeight * 2;
            pRect->left = enumData.bestRect.right - clockWidth;
            pRect->top = enumData.bestRect.top;
            pRect->right = enumData.bestRect.right;
            pRect->bottom = enumData.bestRect.bottom;
            return true;
        }
    }

    return false;
}

static bool IsPointInClockArea(int x, int y) {
    if (!g_hasUiaClockRect.load(std::memory_order_acquire)) return false;

    const LONG left = g_uiaClockLeft.load(std::memory_order_relaxed);
    const LONG top = g_uiaClockTop.load(std::memory_order_relaxed);
    const LONG right = g_uiaClockRight.load(std::memory_order_relaxed);
    const LONG bottom = g_uiaClockBottom.load(std::memory_order_relaxed);
    return x >= left && x < right && y >= top && y < bottom;
}

// App 端 WH_MOUSE_LL 钩子回调
static HookManager* g_pHookMgr = nullptr;

static LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && g_pHookMgr) {
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN) {
            MSLLHOOKSTRUCT* pMouse = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);
            if (IsPointInClockArea(pMouse->pt.x, pMouse->pt.y)) {
                if (g_pHookMgr->isMenuActive()) {
                    // 菜单打开期间：保留右键关闭/取消流程，左键交给菜单项处理，
                    // 避免系统菜单项被拦截导致“退出”按钮无效。
                    if (wParam == WM_RBUTTONDOWN) {
                        PostMessageW(g_pHookMgr->m_hwndMsg, WM_APP + 2, wParam, 0);
                        return 1;
                    }
                    return CallNextHookEx(nullptr, nCode, wParam, lParam);
                }
                if (wParam == WM_LBUTTONDOWN) {
                    PostMessageW(g_pHookMgr->m_hwndMsg, WM_USER + 100, 0, 0);
                } else {
                    PostMessageW(g_pHookMgr->m_hwndMsg, WM_USER + 101, 0, 0);
                }
                // 吞掉时钟区域的点击消息，阻止 Windows 弹出日历面板/右键菜单
                return 1;
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

// App 端鼠标检测线程（GetAsyncKeyState 轮询 + WH_MOUSE_LL 后备）
static void MouseHookThread(HookManager* pMgr) {
    // 尝试 WH_MOUSE_LL 钩子
    HHOOK hHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, GetModuleHandleW(nullptr), 0);
    if (hHook) {
        pMgr->m_hMouseLLHook = hHook;
        AppLog("[HookManager] WH_MOUSE_LL hook installed OK");
    } else {
        char msg[128];
        sprintf_s(msg, "[HookManager] SetWindowsHookExW(WH_MOUSE_LL) FAILED: err=%lu", GetLastError());
        AppLog(msg);
    }

    while (pMgr->m_mouseRunning) {
        // 处理消息（WH_MOUSE_LL 需要）
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto thread_exit;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        // 低级钩子通过消息泵分发鼠标事件。
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 16, QS_ALLINPUT);
    }

thread_exit:
    if (hHook) UnhookWindowsHookEx(hHook);
    pMgr->m_hMouseLLHook = nullptr;
    AppLog("[HookManager] Mouse thread exiting");
}

static void ClockAreaRefreshThread(HookManager* pMgr) {
    const bool comInitialized = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    IUIAutomation* automation = nullptr;
    if (comInitialized) {
        CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                         IID_PPV_ARGS(&automation));
    }

    RECT lastLoggedRect = {};
    bool hasLoggedRect = false;
    while (pMgr->isClockAreaRefreshRunning()) {
        if (RefreshClockAreaFromUia(automation)) {
            const RECT currentRect = g_uiaClockRect;
            if (!hasLoggedRect || memcmp(&currentRect, &lastLoggedRect, sizeof(RECT)) != 0) {
                char message[160];
                sprintf_s(message, "[HookManager] UIA clock rect=(%ld,%ld,%ld,%ld)",
                          currentRect.left, currentRect.top,
                          currentRect.right, currentRect.bottom);
                AppLog(message);
                lastLoggedRect = currentRect;
                hasLoggedRect = true;
            }
        }
        Sleep(2000);
    }

    if (automation) automation->Release();
    if (comInitialized) CoUninitialize();
}

void HookManager::startMouseHook()
{
    g_pHookMgr = this;
    m_mouseRunning = true;
    m_mouseThread = std::thread(MouseHookThread, this);
    m_clockAreaRunning = true;
    m_clockAreaThread = std::thread(ClockAreaRefreshThread, this);
    AppLog("[HookManager] Mouse hook thread started (WH_MOUSE_LL)");
}

void HookManager::stopMouseHook()
{
    m_clockAreaRunning = false;
    m_mouseRunning = false;
    if (m_hMouseLLHook) {
        PostThreadMessageW(GetThreadId(reinterpret_cast<HANDLE>(m_mouseThread.native_handle())), WM_QUIT, 0, 0);
    }
    if (m_mouseThread.joinable()) {
        m_mouseThread.join();
    }
    if (m_clockAreaThread.joinable()) {
        m_clockAreaThread.join();
    }
}

#include "utils/HookManager.h"
#include "utils/ClockClick.h"
#include "utils/ClockDiagnosticQueue.h"
#include "YcJokerHook.h"
#include "core/SettingsManager.h"
#include <windows.h>
#include <oleacc.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <unordered_map>
#include <shlwapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <string>
#include <cstdio>
#include <thread>
#include <atomic>
#include <vector>
#include <mutex>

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

void HookManager::disableHook()
{
    clockInputEnabled = false;
    m_clockDisplay.clear();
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
    if (!settings) return;
    clockInputEnabled = settings->hookEnabled();
    m_clockDisplay.configure(settings->timeLineTemplate(), settings->clockDateTemplate());
    refreshClockDisplay();
    if (!m_pConfig) return;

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
    if (clockInputEnabled) {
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
                        PostMessageW(m_hwndMsg, ClockLeft, 0, 0);
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_RIGHT_CLICK) {
                        AppLog("[HookManager] Pipe: RIGHT_CLICK received");
                        PostMessageW(m_hwndMsg, ClockRight, 0, 0);
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_CALENDAR_POPUP) {
                        AppLog("[HookManager] Pipe: CALENDAR_POPUP received");
                        // 系统面板也可能来自 Win+N，不把它当作日历点击。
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

static std::mutex g_clockRectMutex;
static std::vector<TaskbarClock::Source> g_clocks;

struct ClockInputDiagnostic {
    HWND taskbar;
    DWORD tick;
    const char* event;
    const char* result;
    const char* reason;
};

static ClockDiagnosticQueue<ClockInputDiagnostic, 128> g_clockDiagnostics;

static void FlushClockDiagnostics() {
    // 由应用线程定时处理，单次工作量有上限。
    ClockInputDiagnostic entry{};
    for (int i = 0; i < 128 && g_clockDiagnostics.pop(entry); ++i) {
        char message[192];
        sprintf_s(message, "[ClockInput] bar=%p tick=%lu event=%s result=%s reason=%s",
                  static_cast<void*>(entry.taskbar), entry.tick, entry.event, entry.result, entry.reason);
        AppLog(message);
    }
    if (const unsigned dropped = g_clockDiagnostics.takeDropped()) {
        char message[80];
        sprintf_s(message, "[ClockInput] dropped=%u", dropped);
        AppLog(message);
    }
}

void HookManager::refreshClockDisplay()
{
    FlushClockDiagnostics();
    if (!clockInputEnabled) {
        m_clockDisplay.clear();
        return;
    }
    std::vector<TaskbarClock::Source> targets;
    {
        std::lock_guard<std::mutex> lock(g_clockRectMutex);
        targets = g_clocks;
    }
    m_clockDisplay.refresh(targets);
}

static ClockClick::Target FindClock(HWND root, TaskbarClock::Source* retained = nullptr,
                                    const char** reason = nullptr) {
    ClockClick::Target target;
    {
        std::lock_guard<std::mutex> lock(g_clockRectMutex);
        for (const auto& clock : g_clocks) {
            if (clock.taskbar == root) {
                target = clock;
                if (retained) *retained = clock;
                break;
            }
        }
    }
    if (reason) *reason = "no-clock-target";
    if (!target.taskbar) return {};
    RECT bounds{};
    if (!GetWindowRect(root, &bounds)) {
        if (reason) *reason = "taskbar-bounds-unavailable";
        return {};
    }
    if (!target.usable(root, bounds, GetTickCount64())) {
        if (reason) *reason = !EqualRect(&bounds, &target.taskbarBounds) ? "taskbar-bounds-changed" :
                              IsRectEmpty(&target.rect) ? "empty-clock-bounds" : "clock-cache-expired";
        return {};
    }
    if (reason) *reason = "clock-hit";
    return target;
}

using Microsoft::WRL::ComPtr;

// 将辅助功能名称中的“时钟”前缀和方向控制符去掉，保留实际的两行内容。
static std::wstring ReadClockText(IUIAutomationElement* clock) {
    BSTR name = nullptr;
    if (!clock || FAILED(clock->get_CurrentName(&name)) || !name) return {};
    std::wstring text(name);
    SysFreeString(name);
    if (text.compare(0, 2, L"时钟") == 0) text.erase(0, 2);
    else if (_wcsnicmp(text.c_str(), L"Clock", 5) == 0) text.erase(0, 5);
    else return {};
    text.erase(std::remove_if(text.begin(), text.end(), [](wchar_t ch) {
        return ch == L'\r' || ch == L'\u200e' || ch == L'\u200f';
    }), text.end());
    text.erase(0, text.find_first_not_of(L" \t"));
    return text;
}

static bool ReadClockBounds(IUIAutomationElement* clock, const RECT& bounds, RECT* rect) {
    BOOL offscreen = TRUE;
    RECT measured{};
    return clock && SUCCEEDED(clock->get_CurrentIsOffscreen(&offscreen)) && !offscreen &&
           SUCCEEDED(clock->get_CurrentBoundingRectangle(&measured)) &&
           IntersectRect(rect, &bounds, &measured);
}

// 仅在刷新线程持有 UIA 对象。优先读取上一次已确认的时钟，失效才重新搜索整条任务栏。
static bool RefreshClockAreaFromUia(IUIAutomation* automation, HWND taskbar, const RECT& bounds,
                                    ComPtr<IUIAutomationElement>& clock, RECT* rect) {
    if (ReadClockBounds(clock.Get(), bounds, rect)) return true;
    if (!automation) return false;
    ComPtr<IUIAutomationElement> taskbarElement;
    if (FAILED(automation->ElementFromHandle(taskbar, &taskbarElement)) || !taskbarElement) return false;

    VARIANT id{};
    id.vt = VT_BSTR;
    id.bstrVal = SysAllocString(L"SystemTrayIcon");
    ComPtr<IUIAutomationCondition> condition;
    const HRESULT result = automation->CreatePropertyCondition(UIA_AutomationIdPropertyId, id, &condition);
    VariantClear(&id);
    if (FAILED(result) || !condition) return false;

    ComPtr<IUIAutomationElementArray> icons;
    if (FAILED(taskbarElement->FindAll(TreeScope_Descendants, condition.Get(), &icons)) || !icons) return false;
    int count = 0;
    icons->get_Length(&count);
    for (int i = 0; i < count; ++i) {
        ComPtr<IUIAutomationElement> icon;
        if (FAILED(icons->GetElement(i, &icon)) || !icon) continue;
        BSTR name = nullptr;
        const bool isClock = SUCCEEDED(icon->get_CurrentName(&name)) && name &&
            (wcsncmp(name, L"时钟", 2) == 0 || _wcsnicmp(name, L"Clock", 5) == 0);
        SysFreeString(name);
        if (isClock && ReadClockBounds(icon.Get(), bounds, rect)) {
            clock = icon;
            return true;
        }
    }
    return false;
}

// 仅接受系统提供的时钟控件，不根据任务栏位置推测点击区域。
static bool GetNativeClockRect(HWND taskbar, RECT* rect) {
    HWND tray = FindWindowExW(taskbar, nullptr, L"TrayNotifyWnd", nullptr);
    if (!tray) return false;
    HWND clock = FindWindowExW(tray, nullptr, L"TrayClockWClass", nullptr);
    return clock && IsWindowVisible(clock) && GetWindowRect(clock, rect) && !IsRectEmpty(rect);
}

// 同一按键的按下和抬起必须归同一方处理；连点合并只影响应用动作。
static thread_local HookManager* g_pHookMgr = nullptr;
static thread_local ClockClick g_click;

static bool IsTaskbarWindow(HWND root) {
    wchar_t name[32]{};
    return root && GetClassNameW(root, name, _countof(name)) &&
           (wcscmp(name, L"Shell_TrayWnd") == 0 || wcscmp(name, L"Shell_SecondaryTrayWnd") == 0);
}

static LRESULT CALLBACK LowLevelMouseProc(int code, WPARAM msg, LPARAM data) {
    const bool down = msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN;
    const bool up = msg == WM_LBUTTONUP || msg == WM_RBUTTONUP;
    if (code != HC_ACTION || !g_pHookMgr || (!down && !up)) {
        return CallNextHookEx(nullptr, code, msg, data);
    }

    auto& manager = *g_pHookMgr;
    const auto& mouse = *reinterpret_cast<const MSLLHOOKSTRUCT*>(data);
    const bool right = msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP;
    const bool enabled = manager.clockInputEnabled && manager.m_hwndMsg;
    const HWND capturedBar = up ? g_click.capturedTaskbar(right) : nullptr;
    if (up && !capturedBar) return CallNextHookEx(nullptr, code, msg, data);
    const char* event = down ? (right ? "right-down" : "left-down") : (right ? "right-up" : "left-up");
    // 菜单项或其他遮挡窗口的根句柄不同，正常交给原窗口处理。
    const HWND root = (enabled || down) ? GetAncestor(WindowFromPoint(mouse.pt), GA_ROOT) : nullptr;
    if (!enabled && down) {
        if (IsTaskbarWindow(root)) g_clockDiagnostics.push({root, mouse.time, event, "pass", "input-disabled"});
        return CallNextHookEx(nullptr, code, msg, data);
    }
    const bool menu = manager.isMenuActive();
    ClockClick::Target target;
    const char* reason = "captured-release";
    if (down) {
        target = FindClock(root, nullptr, &reason);
        if (!target.taskbar && g_click.canContinue(right, root, mouse.pt, menu, mouse.time)) {
            RECT bounds{};
            if (GetWindowRect(root, &bounds)) target = g_click.continuation(bounds, GetTickCount64());
            if (target.taskbar) reason = "burst-continuation";
        }
        if (target.taskbar && !PtInRect(&target.rect, mouse.pt)) reason = "outside-clock-bounds";
    }
    const auto result = down
        ? g_click.down(right, root, mouse.pt, target, menu, mouse.time)
        : g_click.up(right, root, mouse.pt, menu, mouse.time);

    using Result = ClockClick::Result;
    if (result == Result::Pass) {
        // 只记录任务栏，不采集其他窗口的点击、文本或坐标。
        if (down && (target.taskbar || IsTaskbarWindow(root))) {
            g_clockDiagnostics.push({root, mouse.time, event, "pass", reason});
        }
        return CallNextHookEx(nullptr, code, msg, data);
    }

    const char* action = "consume";
    UINT message = 0;
    switch (result) {
    case Result::Pass: break;
    case Result::Consume:
        if (up) reason = root != capturedBar ? "release-root-changed" : "release-without-action";
        break;
    case Result::Toggle: action = "toggle"; message = HookManager::ClockLeft; break;
    case Result::Menu: action = "menu"; message = HookManager::ClockRight; break;
    case Result::Dismiss: action = "dismiss"; message = HookManager::CancelClockMenu; break;
    }
    if (message && !PostMessageW(manager.m_hwndMsg, message, 0, 0)) reason = "post-failed";
    g_clockDiagnostics.push({down ? root : capturedBar, mouse.time, event, action, reason});
    return 1;
}

static void MouseHookThread(HookManager* pMgr) {
    g_pHookMgr = pMgr;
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
    const bool comInitialized = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    IUIAutomation* automation = nullptr;
    if (comInitialized) {
        CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                         IID_PPV_ARGS(&automation));
    }

    std::unordered_map<HWND, ComPtr<IUIAutomationElement>> elements;
    std::vector<TaskbarClock::Source> latestRects;
    unsigned retries = 0;
    std::unordered_map<HWND, std::string> lastBars;
    int lastFresh = -1, lastRetained = -1;
    size_t lastCount = 0;
    while (pMgr->isClockAreaRefreshRunning()) {
        latestRects.clear();
        std::vector<HWND> taskbars;
        HWND hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (hTaskbar) taskbars.push_back(hTaskbar);
        HWND hSecondary = FindWindowW(L"Shell_SecondaryTrayWnd", nullptr);
        while (hSecondary) {
            taskbars.push_back(hSecondary);
            hSecondary = FindWindowExW(nullptr, hSecondary, L"Shell_SecondaryTrayWnd", nullptr);
        }

        for (auto it = elements.begin(); it != elements.end();) {
            if (std::find(taskbars.begin(), taskbars.end(), it->first) == taskbars.end()) {
                it = elements.erase(it);
            } else ++it;
        }
        std::unordered_map<HWND, std::string> bars;
        const auto recordBar = [&](HWND tb, const char* state, const RECT& clock) {
            MONITORINFO monitor{};
            monitor.cbSize = sizeof(monitor);
            const bool hasMonitor = GetMonitorInfoW(MonitorFromWindow(tb, MONITOR_DEFAULTTONULL), &monitor) != FALSE;
            char message[240];
            sprintf_s(message, "[ClockLocate] bar=%p role=%s monitor=%s origin=(%ld,%ld) state=%s clock=(%ld,%ld,%ld,%ld)",
                      static_cast<void*>(tb), tb == hTaskbar ? "primary" : "secondary",
                      hasMonitor ? "known" : "unknown", monitor.rcMonitor.left, monitor.rcMonitor.top,
                      state, clock.left, clock.top, clock.right, clock.bottom);
            bars.emplace(tb, message);
        };
        int fresh = 0;
        for (HWND tb : taskbars) {
            RECT bounds{}, rect{}, clipped{};
            if (!IsWindowVisible(tb) || !GetWindowRect(tb, &bounds) || IsRectEmpty(&bounds)) {
                recordBar(tb, "taskbar-unavailable", {});
                continue;
            }
            const bool fromUia = RefreshClockAreaFromUia(automation, tb, bounds, elements[tb], &rect);
            if ((fromUia || GetNativeClockRect(tb, &rect)) && IntersectRect(&clipped, &bounds, &rect)) {
                TaskbarClock::Source source{{tb, clipped, bounds, GetTickCount64()}};
                if (fromUia) {
                    GetLocalTime(&source.sampledAt);
                    source.nativeText = ReadClockText(elements[tb].Get());
                }
                latestRects.push_back(std::move(source));
                recordBar(tb, fromUia ? "fresh-uia" : "fresh-win32", clipped);
                ++fresh;
            } else {
                // 保留上次校验过的文字和边界，避免定位短暂中断时出现重复绘制。
                TaskbarClock::Source previous;
                const char* failure = nullptr;
                if (FindClock(tb, &previous, &failure).taskbar) {
                    recordBar(tb, "retained", previous.rect);
                    latestRects.push_back(std::move(previous));
                } else {
                    recordBar(tb, failure, {});
                }
            }
        }
        const int retained = static_cast<int>(latestRects.size()) - fresh;
        {
            std::lock_guard<std::mutex> lock(g_clockRectMutex);
            g_clocks.swap(latestRects);
        }
        for (const auto& [tb, message] : bars) {
            const auto old = lastBars.find(tb);
            if (old == lastBars.end() || old->second != message) AppLog(message.c_str());
        }
        for (const auto& [tb, message] : lastBars) {
            if (bars.find(tb) != bars.end()) continue;
            char removed[96];
            sprintf_s(removed, "[ClockLocate] bar=%p state=taskbar-removed", static_cast<void*>(tb));
            AppLog(removed);
        }
        lastBars.swap(bars);
        if (fresh != lastFresh || retained != lastRetained || taskbars.size() != lastCount) {
            char message[128];
            sprintf_s(message, "[HookManager] clock rect fresh=%d retained=%d taskbars=%zu",
                      fresh, retained, taskbars.size());
            AppLog(message);
            lastFresh = fresh;
            lastRetained = retained;
            lastCount = taskbars.size();
        }
        // 连续失败时退避，不让没有时钟的副屏一直触发高频查询。
        constexpr DWORD intervals[] = {120, 300, 700, 2000};
        if (fresh == static_cast<int>(taskbars.size())) {
            retries = 0;
            Sleep(2000);
        } else {
            Sleep(intervals[retries]);
            if (retries + 1 < _countof(intervals)) ++retries;
        }
    }

    elements.clear();
    if (automation) automation->Release();
    if (comInitialized) CoUninitialize();
}

void HookManager::startMouseHook()
{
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
    FlushClockDiagnostics();
    if (m_clockAreaThread.joinable()) {
        m_clockAreaThread.join();
    }
}

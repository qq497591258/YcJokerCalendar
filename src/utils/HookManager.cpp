#include "utils/HookManager.h"
#include "YcJokerHook.h"
#include "core/SettingsManager.h"
#include <windows.h>
#include <shlwapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <string>
#include <cstdio>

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
    }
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
        pCfg->dwVersion = 2; // unhook signal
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

            BOOL connected = ConnectNamedPipe(hPipe, nullptr) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
            if (!connected) {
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
                        if (onClockClicked) onClockClicked();
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_RIGHT_CLICK) {
                        AppLog("[HookManager] Pipe: RIGHT_CLICK received");
                        m_rightClickTime = GetTickCount();
                        m_rightClickPending = 1;
                        if (onClockRightClicked) onClockRightClicked();
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_CALENDAR_POPUP) {
                        AppLog("[HookManager] Pipe: CALENDAR_POPUP received");
                        // 日历弹窗出现 - 使用单独回调，不触发 onClockClicked
                        if (onCalendarPopup) onCalendarPopup();
                    } else if (pipeMsg.dwMsgType == YCJOKER_MSG_HEARTBEAT) {
                        // 心跳，忽略
                    } else {
                        char dbg[128];
                        snprintf(dbg, sizeof(dbg), "[HookManager] Pipe: unknown msg type=%lu", pipeMsg.dwMsgType);
                        AppLog(dbg);
                    }
                }
            }

            CloseHandle(hPipe);
        }
    });
}

void HookManager::stopPipeListener()
{
    m_pipeRunning = false;
    // Connect to pipe to unblock the listener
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

void HookManager::startMouseHook()
{
    // WH_MOUSE_LL hook for right-click detection on taskbar clock
    // This runs in the same thread as the message loop
    // For now, we rely on the pipe messages from the injected DLL
}

void HookManager::stopMouseHook()
{
    if (m_hMouseHook) {
        UnhookWindowsHookEx(m_hMouseHook);
        m_hMouseHook = nullptr;
    }
}

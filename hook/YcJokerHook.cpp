/**
 * YcJokerHook.cpp - 任务栏时钟 Hook DLL 实现
 *
 * 核心逻辑：
 * 1. DllMain (DLL_PROCESS_ATTACH) 时初始化 MinHook 并安装 Hook
 * 2. Hook GetTimeFormatEx → 返回自定义时间字符串
 * 3. Hook GetDateFormatEx → 返回自定义日期字符串
 * 4. Hook GetLocalTime → 修改 wSecond 强制每秒刷新
 * 5. 子类化任务栏时钟窗口，拦截点击消息通知 YcJokerCalendar
 * 6. 通过共享内存读取 YcJokerCalendar 主程序写入的模板配置
 * 7. 通过命名事件通知 YcJokerCalendar 时钟区域被点击
 */

#include "YcJokerHook.h"
#include "../3rdparty/minhook/include/MinHook.h"

#include <datetimeapi.h>
#include <winnls.h>
#include <windowsx.h>
#include <string>
#include <mutex>
#include <shared_mutex>
#include <commctrl.h>
#include <vector>
#include <algorithm>
#include <objidl.h>
#include <gdiplus.h>

// ============================================================
// 原始函数指针类型定义
// ============================================================

typedef int (WINAPI *PFN_GetTimeFormatEx)(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        DWORD    dwFlags,
    _In_opt_    const SYSTEMTIME *lpTime,
    _In_opt_    LPCWSTR  lpFormat,
    _Out_writes_opt_(cchTime) LPWSTR lpTimeStr,
    _In_        int      cchTime
);

typedef int (WINAPI *PFN_GetDateFormatEx)(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        DWORD    dwFlags,
    _In_opt_    const SYSTEMTIME *lpDate,
    _In_opt_    LPCWSTR  lpFormat,
    _Out_writes_opt_(cchDate) LPWSTR lpDateStr,
    _In_        int      cchDate,
    _In_opt_    LPCWSTR  lpCalendar
);

typedef void (WINAPI *PFN_GetLocalTime)(
    _Out_ LPSYSTEMTIME lpSystemTime
);

typedef int (WINAPI *PFN_GetLocaleInfoEx)(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        LCTYPE  LCType,
    _Out_writes_opt_(cchData) LPWSTR lpLCData,
    _In_        int     cchData
);

typedef int (WINAPI *PFN_GetCalendarInfoEx)(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        CALID   Calendar,
    _In_opt_    LPCWSTR lpReserved,
    _Out_writes_opt_(cchData) LPWSTR lpCalData,
    _In_        int     cchData,
    _Out_opt_   LPDWORD lpCalData2
);

// ============================================================
// 全局变量
// ============================================================

static PFN_GetTimeFormatEx  g_OriginalGetTimeFormatEx = nullptr;
static PFN_GetDateFormatEx  g_OriginalGetDateFormatEx = nullptr;
static PFN_GetLocalTime     g_OriginalGetLocalTime    = nullptr;
static PFN_GetLocaleInfoEx  g_OriginalGetLocaleInfoEx = nullptr;
static PFN_GetCalendarInfoEx g_OriginalGetCalendarInfoEx = nullptr;

static HANDLE               g_hSharedMem = nullptr;
static PYCJOKER_HOOK_CONFIG g_pConfig = nullptr;

static YCJOKER_HOOK_CONFIG  g_CachedConfig = {};
static DWORD                g_CachedVersion = 0;
static std::shared_mutex    g_ConfigMutex;

// Win11 时钟自绘 - 使用独立覆盖窗口
// 子类化 WM_PAINT 在 Win11 上无效，因为 XAML 渲染层会覆盖
// 改为创建一个 WS_EX_LAYERED | WS_EX_TRANSPARENT 的覆盖窗口
static HWND    g_hClockOverlayWnd = nullptr;
static WNDPROC g_OriginalTrayNotifyProc = nullptr;
static UINT    g_nClockTimerId = 0;
static bool    g_bClockSubclassed = false;
static ULONG_PTR g_gdiplusToken = 0;
static bool      g_gdiplusInitialized = false;

static bool g_HooksInstalled = false;
static HMODULE g_hModule = nullptr;  // DLL 模块句柄

// Win11 低级鼠标钩子（Win11 XAML 任务栏不传递标准窗口鼠标消息，需要 LL 钩子）
static HHOOK g_hMouseLLHook = nullptr;

// 调试日志：使用 OutputDebugString，可通过 DebugView 查看
// 文件日志仅在 _DEBUG 模式下启用
static void DebugLog(const WCHAR* msg) {
    OutputDebugStringW(msg);
    // 始终写文件日志（调试用，后续可关闭）
    static HANDLE hFile = INVALID_HANDLE_VALUE;
    if (hFile == INVALID_HANDLE_VALUE) {
        WCHAR path[MAX_PATH];
        GetTempPathW(MAX_PATH, path);
        wcscat_s(path, L"YcJokerHook_debug.log");
        hFile = CreateFileW(path,
            GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(hFile, msg, (DWORD)(wcslen(msg) * sizeof(WCHAR)), &written, nullptr);
        FlushFileBuffers(hFile);
    }
}

// ============================================================
// 进程间通信：兼容事件通知，并通过命名管道传递带坐标的点击消息。
// ============================================================

// 命名事件（保留兼容，同时通过管道发送消息）
static HANDLE  g_hClickEvent = nullptr;
static HANDLE  g_hRightClickEvent = nullptr;

// 命名信号量 - 点击事件同步
static HANDLE  g_hClickSemaphore = nullptr;

// 命名管道 - DLL → App 双向通信
static HANDLE  g_hPipe = nullptr;
static volatile bool g_pipeConnected = false;
static HANDLE  g_hPipeThread = nullptr;
static volatile bool g_pipeThreadRunning = false;

// 防抖：上次触发点击事件的时间戳（毫秒）
static volatile DWORD g_lastClickEventTick = 0;
#define CLICK_DEBOUNCE_MS 150

// 系统日历/通知面板仅作为时钟左键的兜底确认，不能独立触发日历。
static volatile DWORD g_lastClockLeftClickTick = 0;
#define CALENDAR_POPUP_CONFIRM_WINDOW_MS 1000

// 日历弹窗检测状态
static volatile bool g_calendarPopupDetected = false;
static HWND g_hLastCalendarPopup = nullptr;
static HWINEVENTHOOK g_hCalendarWinEventHook = nullptr;

static void ReportCalendarPopupIfVisible(HWND hwnd);

// ============================================================
// 管道通信 - SendPipeThreadProc 负责维持 DLL 到主程序的连接。
// ============================================================

// 尝试连接到 App 的命名管道
static bool ConnectToPipe() {
    if (g_hPipe && g_hPipe != INVALID_HANDLE_VALUE) {
        CloseHandle(g_hPipe);
        g_hPipe = nullptr;
    }
    
    // 等待管道可用（App 端创建管道后才能连接）
    DWORD waitStart = GetTickCount();
    if (!WaitNamedPipeW(YCJOKER_PIPE_NAME, 2000)) {
        DWORD err = GetLastError();
        WCHAR dbg[256];
        swprintf_s(dbg, L"[Pipe] WaitNamedPipe FAILED: err=%d elapsed=%lu\n", err, GetTickCount() - waitStart);
        DebugLog(dbg);
        return false;
    }
    
    WCHAR dbg[256];
    swprintf_s(dbg, L"[Pipe] WaitNamedPipe OK, connecting... elapsed=%lu\n", GetTickCount() - waitStart);
    DebugLog(dbg);
    
    g_hPipe = CreateFileW(
        YCJOKER_PIPE_NAME,
        GENERIC_READ | GENERIC_WRITE,
        0, nullptr, OPEN_EXISTING, 0, nullptr);
    
    if (g_hPipe == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        WCHAR dbg2[256];
        swprintf_s(dbg2, L"[Pipe] CreateFile FAILED: err=%d\n", err);
        DebugLog(dbg2);
        g_hPipe = nullptr;
        return false;
    }
    
    // 设置管道模式为消息模式
    DWORD dwMode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(g_hPipe, &dwMode, nullptr, nullptr);
    
    g_pipeConnected = true;
    DebugLog(L"[Pipe] Connected to App pipe\n");
    return true;
}

// 通过管道发送消息给 App
static bool SendPipeMessage(PYCJOKER_PIPE_MSG pMsg) {
    if (!g_pipeConnected || !g_hPipe) {
        return false;
    }
    
    DWORD bytesWritten = 0;
    BOOL ok = WriteFile(g_hPipe, pMsg, sizeof(YCJOKER_PIPE_MSG), &bytesWritten, nullptr);
    if (!ok || bytesWritten != sizeof(YCJOKER_PIPE_MSG)) {
        WCHAR dbg[128];
        swprintf_s(dbg, L"[Pipe] WriteFile failed: ok=%d written=%lu err=%d\n", ok, bytesWritten, GetLastError());
        DebugLog(dbg);
        g_pipeConnected = false;
        if (g_hPipe) { CloseHandle(g_hPipe); g_hPipe = nullptr; }
        return false;
    }
    
    WCHAR dbg[128];
    swprintf_s(dbg, L"[Pipe] Sent msg type=%lu\n", pMsg->dwMsgType);
    DebugLog(dbg);
    return true;
}

// 管道发送线程 - 维持与 App 的管道连接
static DWORD WINAPI SendPipeThreadProc(LPVOID lpParam) {
    DebugLog(L"[PipeThread] Starting...\n");
    g_pipeThreadRunning = true;
    
    while (g_pipeThreadRunning) {
        if (!g_pipeConnected) {
            if (!ConnectToPipe()) {
                // 连接失败，等待重试
                Sleep(2000);
                continue;
            }
        }
        
        // 读取 App 发来的消息（非阻塞检查）
        DWORD bytesRead = 0;
        DWORD dwAvailable = 0;
        
        if (PeekNamedPipe(g_hPipe, nullptr, 0, nullptr, &dwAvailable, nullptr)) {
            if (dwAvailable > 0) {
                YCJOKER_PIPE_MSG recvMsg = {};
                if (ReadFile(g_hPipe, &recvMsg, sizeof(recvMsg), &bytesRead, nullptr)) {
                    // 处理 App 发来的消息
                    if (recvMsg.dwMsgType == YCJOKER_MSG_DISABLE) {
                        DebugLog(L"[PipeThread] Received DISABLE from App\n");
                        // 通过共享内存标志位控制，不需要额外处理
                    } else if (recvMsg.dwMsgType == YCJOKER_MSG_ENABLE) {
                        DebugLog(L"[PipeThread] Received ENABLE from App\n");
                    }
                }
            }
        }
        
        Sleep(200);  // 降低 CPU 占用（管道消息是即时的）
    }
    
    if (g_hPipe) { CloseHandle(g_hPipe); g_hPipe = nullptr; }
    g_pipeConnected = false;
    DebugLog(L"[PipeThread] Exiting...\n");
    return 0;
}

// 通知 App 时钟被点击（同时使用管道 + 事件 + 信号量）
static void NotifyClockClick(DWORD msgType, POINT pt = {}) {
    DWORD now = GetTickCount();
    
    // 防抖
    if (now - g_lastClickEventTick < CLICK_DEBOUNCE_MS) {
        WCHAR dbg[128];
        swprintf_s(dbg, L"[NotifyClockClick] Debounced: type=%lu elapsed=%lu\n", msgType, now - g_lastClickEventTick);
        DebugLog(dbg);
        return;
    }
    g_lastClickEventTick = now;
    if (msgType == YCJOKER_MSG_LEFT_CLICK) {
        g_lastClockLeftClickTick = now;
    }
    
    WCHAR dbg[256];
    swprintf_s(dbg, L"[NotifyClockClick] type=%lu pt=(%d,%d) event=%p sema=%p pipe=%d\n",
        msgType, pt.x, pt.y, g_hClickEvent, g_hClickSemaphore, (int)g_pipeConnected);
    DebugLog(dbg);
    
    // 1. 通过管道发送详细消息
    YCJOKER_PIPE_MSG msg = {};
    msg.dwMsgType = msgType;
    msg.dwTimestamp = now;
    msg.ptClick = pt;
    
    if (msgType == YCJOKER_MSG_LEFT_CLICK) {
        // 2. 触发命名事件（兼容旧版）
        if (g_hClickEvent) SetEvent(g_hClickEvent);
        // 3. 释放信号量
        if (g_hClickSemaphore) ReleaseSemaphore(g_hClickSemaphore, 1, nullptr);
    } else if (msgType == YCJOKER_MSG_RIGHT_CLICK) {
        if (g_hRightClickEvent) SetEvent(g_hRightClickEvent);
        if (g_hClickSemaphore) ReleaseSemaphore(g_hClickSemaphore, 1, nullptr);
    } else if (msgType == YCJOKER_MSG_CALENDAR_POPUP) {
        // 日历弹窗出现 - 也触发左键事件
        if (g_hClickEvent) SetEvent(g_hClickEvent);
        if (g_hClickSemaphore) ReleaseSemaphore(g_hClickSemaphore, 1, nullptr);
    }
    
    // 管道发送（异步，不阻塞）
    if (!SendPipeMessage(&msg)) {
        DebugLog(L"[NotifyClockClick] Pipe send failed, event/semaphore still sent\n");
    }
}

// ============================================================
// 农历计算（精简版，用于 DLL 内独立计算）
// ============================================================

static const unsigned int s_lunarInfo[] = {
    0x04bd8,0x04ae0,0x0a570,0x054d5,0x0d260,0x0d950,0x16554,0x056a0,0x09ad0,0x055d2,
    0x04ae0,0x0a5b6,0x0a4d0,0x0d250,0x1d255,0x0b540,0x0d6a0,0x0ada2,0x095b0,0x14977,
    0x04970,0x0a4b0,0x0b4b5,0x06a50,0x06d40,0x1ab54,0x02b60,0x09570,0x052f2,0x04970,
    0x06566,0x0d4a0,0x0ea50,0x06e95,0x05ad0,0x02b60,0x186e3,0x092e0,0x1c8d7,0x0c950,
    0x0d4a0,0x1d8a6,0x0b550,0x056a0,0x1a5b4,0x025d0,0x092d0,0x0d2b2,0x0a950,0x0b557,
    0x06ca0,0x0b550,0x15355,0x04da0,0x0a5b0,0x14573,0x052b0,0x0a9a8,0x0e950,0x06aa0,
    0x0aea6,0x0ab50,0x04b60,0x0aae4,0x0a570,0x05260,0x0f263,0x0d950,0x05b57,0x056a0,
    0x096d0,0x04dd5,0x04ad0,0x0a4d0,0x0d4d4,0x0d250,0x0d558,0x0b540,0x0b6a0,0x195a6,
    0x095b0,0x049b0,0x0a974,0x0a4b0,0x0b27a,0x06a50,0x06d40,0x0af46,0x0ab60,0x09570,
    0x04af5,0x04970,0x064b0,0x074a3,0x0ea50,0x06b58,0x05ac0,0x0ab60,0x096d5,0x092e0,
    0x0c960,0x0d954,0x0d4a0,0x0da50,0x07552,0x056a0,0x0abb7,0x025d0,0x092d0,0x0cab5,
    0x0a950,0x0b4a0,0x0baa4,0x0ad50,0x055d9,0x04ba0,0x0a5b0,0x15176,0x052b0,0x0a930,
    0x07954,0x06aa0,0x0ad50,0x05b52,0x04b60,0x0a6e6,0x0a4e0,0x0d260,0x0ea65,0x0d530,
    0x05aa0,0x076a3,0x096d0,0x04afb,0x04ad0,0x0a4d0,0x1d0b6,0x0d250,0x0d520,0x0dd45,
    0x0b5a0,0x056d0,0x055b2,0x049b0,0x0a577,0x0a4b0,0x0aa50,0x1b255,0x06d20,0x0ada0,
    0x14b63,0x09370,0x049f8,0x04970,0x064b0,0x168a6,0x0ea50,0x06b20,0x1a6c4,0x0aae0,
    0x092e0,0x0d2e3,0x0c960,0x0d557,0x0d4a0,0x0da50,0x05d55,0x056a0,0x0a6d0,0x055d4,
    0x052d0,0x0a9b8,0x0a950,0x0b4a0,0x0b6a6,0x0ad50,0x055a0,0x0aba4,0x0a5b0,0x052b0,
    0x0b273,0x06930,0x07337,0x06aa0,0x0ad50,0x14b55,0x04b60,0x0a570,0x054e4,0x0d160,
    0x0e968,0x0d520,0x0daa0,0x16aa6,0x056d0,0x04ae0,0x0a9d4,0x0a4d0,0x0d150,0x0f252,
    0x0d520
};

static const WCHAR* s_ganNames[] = {
    L"\u7532",L"\u4E59",L"\u4E19",L"\u4E01",L"\u620A",L"\u5DF1",L"\u5E9A",L"\u8F9B",L"\u58EC",L"\u7678"
};
static const WCHAR* s_zhiNames[] = {
    L"\u5B50",L"\u4E11",L"\u5BC5",L"\u536F",L"\u8FB0",L"\u5DF3",L"\u5348",L"\u672A",L"\u7533",L"\u9149",L"\u620C",L"\u4EA5"
};
static const WCHAR* s_animalNames[] = {
    L"\u9F20",L"\u725B",L"\u864E",L"\u5154",L"\u9F99",L"\u86C7",L"\u9A6C",L"\u7F8A",L"\u7334",L"\u9E21",L"\u72D7",L"\u732A"
};
static const WCHAR* s_lunarMonthNames[] = {
    L"\u6B63\u6708",L"\u4E8C\u6708",L"\u4E09\u6708",L"\u56DB\u6708",L"\u4E94\u6708",L"\u516D\u6708",
    L"\u4E03\u6708",L"\u516B\u6708",L"\u4E5D\u6708",L"\u5341\u6708",L"\u51AC\u6708",L"\u814A\u6708"
};
static const WCHAR* s_lunarDayNames[] = {
    L"\u521D\u4E00",L"\u521D\u4E8C",L"\u521D\u4E09",L"\u521D\u56DB",L"\u521D\u4E94",L"\u521D\u516D",L"\u521D\u4E03",L"\u521D\u516B",L"\u521D\u4E5D",L"\u521D\u5341",
    L"\u5341\u4E00",L"\u5341\u4E8C",L"\u5341\u4E09",L"\u5341\u56DB",L"\u5341\u4E94",L"\u5341\u516D",L"\u5341\u4E03",L"\u5341\u516B",L"\u5341\u4E5D",L"\u4E8C\u5341",
    L"\u5EFF\u4E00",L"\u5EFF\u4E8C",L"\u5EFF\u4E09",L"\u5EFF\u56DB",L"\u5EFF\u4E94",L"\u5EFF\u516D",L"\u5EFF\u4E03",L"\u5EFF\u516B",L"\u5EFF\u4E5D",L"\u4E09\u5341"
};
static const WCHAR* s_weekDays[] = {
    L"\u5468\u65E5",L"\u5468\u4E00",L"\u5468\u4E8C",L"\u5468\u4E09",L"\u5468\u56DB",L"\u5468\u4E94",L"\u5468\u516D"
};

static int LunarDaysInYear(int year) {
    int sum = 348;
    for (int i = 0x8000; i > 0x8; i >>= 1)
        sum += (s_lunarInfo[year - 1900] & i) ? 1 : 0;
    int leap = s_lunarInfo[year - 1900] & 0xf;
    if (leap) {
        sum += (s_lunarInfo[year - 1900] & 0x10000) ? 30 : 29;
    }
    return sum;
}

static int LunarDaysInMonth(int year, int month) {
    return (s_lunarInfo[year - 1900] & (0x10000 >> month)) ? 30 : 29;
}

static int LunarLeapMonth(int year) {
    return s_lunarInfo[year - 1900] & 0xf;
}

static int LunarDaysInLeapMonth(int year) {
    int leap = LunarLeapMonth(year);
    if (!leap) return 0;
    return (s_lunarInfo[year - 1900] & 0x10000) ? 30 : 29;
}

struct SimpleLunarDate {
    int year, month, day;
    bool isLeapMonth;
};

static SimpleLunarDate SolarToLunar(int solarYear, int solarMonth, int solarDay) {
    SimpleLunarDate result = {};
    SYSTEMTIME base = {};
    base.wYear = 1900; base.wMonth = 1; base.wDay = 31;
    FILETIME ftBase;
    SystemTimeToFileTime(&base, &ftBase);
    SYSTEMTIME target = {};
    target.wYear = (WORD)solarYear; target.wMonth = (WORD)solarMonth; target.wDay = (WORD)solarDay;
    FILETIME ftTarget;
    SystemTimeToFileTime(&target, &ftTarget);
    ULARGE_INTEGER ulBase, ulTarget;
    ulBase.LowPart = ftBase.dwLowDateTime; ulBase.HighPart = ftBase.dwHighDateTime;
    ulTarget.LowPart = ftTarget.dwLowDateTime; ulTarget.HighPart = ftTarget.dwHighDateTime;
    long long offset = (ulTarget.QuadPart - ulBase.QuadPart) / 10000000LL / 86400LL;
    if (offset < 0) return result;

    int lunarYear = 1900;
    int daysInYear = LunarDaysInYear(lunarYear);
    while (offset >= daysInYear) {
        offset -= daysInYear;
        lunarYear++;
        daysInYear = LunarDaysInYear(lunarYear);
    }

    int leap = LunarLeapMonth(lunarYear);
    bool isLeap = false;
    int lunarMonth = 1;

    for (int i = 1; i <= 12; i++) {
        int daysInM = LunarDaysInMonth(lunarYear, i);
        if (offset < daysInM) { lunarMonth = i; isLeap = false; break; }
        offset -= daysInM;
        if (leap == i) {
            int leapDays = LunarDaysInLeapMonth(lunarYear);
            if (offset < leapDays) { lunarMonth = i; isLeap = true; break; }
            offset -= leapDays;
        }
        if (i == 12) { lunarMonth = 12; isLeap = false; }
    }

    result.year = lunarYear;
    result.month = lunarMonth;
    result.day = (int)offset + 1;
    result.isLeapMonth = isLeap;
    return result;
}

// ============================================================
// 模板格式化
// ============================================================

static void ReplaceVar(std::wstring &str, const WCHAR* var, const WCHAR* value) {
    size_t varLen = wcslen(var);
    size_t pos;
    while ((pos = str.find(var)) != std::wstring::npos) {
        str.replace(pos, varLen, value);
    }
}

static std::wstring FormatTemplate(const WCHAR* tmpl, const SYSTEMTIME* st) {
    if (!tmpl || !st) return L"";

    std::wstring result = tmpl;
    SimpleLunarDate lunar = SolarToLunar(st->wYear, st->wMonth, st->wDay);

    {
        WCHAR buf[16] = {};
        swprintf_s(buf, L"%02d:%02d", st->wHour, st->wMinute);
        ReplaceVar(result, L"%time%", buf);
    }
    {
        int h = st->wHour % 12; if (h == 0) h = 12;
        const WCHAR* ap = st->wHour < 12 ? L"AM" : L"PM";
        WCHAR buf[16] = {};
        swprintf_s(buf, L"%d:%02d %s", h, st->wMinute, ap);
        ReplaceVar(result, L"%time12%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%02d", st->wHour);
        ReplaceVar(result, L"%time_h%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%02d", st->wMinute);
        ReplaceVar(result, L"%time_m%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%02d", st->wSecond);
        ReplaceVar(result, L"%time_s%", buf);
    }
    {
        WCHAR buf[32] = {}; swprintf_s(buf, L"%d\u5E74%d\u6708%d\u65E5", st->wYear, st->wMonth, st->wDay);
        ReplaceVar(result, L"%date%", buf);
    }
    {
        WCHAR buf[16] = {}; swprintf_s(buf, L"%d/%d", st->wMonth, st->wDay);
        ReplaceVar(result, L"%date_short%", buf);
    }
    {
        WCHAR buf[16] = {}; swprintf_s(buf, L"%04d-%02d-%02d", st->wYear, st->wMonth, st->wDay);
        ReplaceVar(result, L"%date_iso%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%d", st->wYear);
        ReplaceVar(result, L"%year%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%d", st->wMonth);
        ReplaceVar(result, L"%month%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%02d", st->wMonth);
        ReplaceVar(result, L"%month_padded%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%d", st->wDay);
        ReplaceVar(result, L"%day%", buf);
    }
    {
        WCHAR buf[8] = {}; swprintf_s(buf, L"%02d", st->wDay);
        ReplaceVar(result, L"%day_padded%", buf);
    }
    {
        int dow = st->wDayOfWeek;
        ReplaceVar(result, L"%weekday%", s_weekDays[dow]);
    }
    {
        int wn = st->wDayOfWeek == 0 ? 7 : st->wDayOfWeek;
        WCHAR buf[8] = {}; swprintf_s(buf, L"%d", wn);
        ReplaceVar(result, L"%weekday_num%", buf);
    }
    {
        std::wstring lunarStr;
        if (lunar.year > 0) {
            int ganIdx = (lunar.year - 4) % 10;
            int zhiIdx = (lunar.year - 4) % 12;
            lunarStr = s_ganNames[ganIdx];
            lunarStr += s_zhiNames[zhiIdx];
            lunarStr += L"\u5E74 ";
            if (lunar.isLeapMonth) lunarStr += L"\u95F0";
            if (lunar.month >= 1 && lunar.month <= 12)
                lunarStr += s_lunarMonthNames[lunar.month - 1];
            if (lunar.day >= 1 && lunar.day <= 30)
                lunarStr += s_lunarDayNames[lunar.day - 1];
        }
        ReplaceVar(result, L"%lunar_date%", lunarStr.c_str());
    }
    {
        std::wstring ly;
        if (lunar.year > 0) {
            int ganIdx = (lunar.year - 4) % 10;
            int zhiIdx = (lunar.year - 4) % 12;
            ly = s_ganNames[ganIdx];
            ly += s_zhiNames[zhiIdx];
            ly += L"\u5E74";
        }
        ReplaceVar(result, L"%lunar_year%", ly.c_str());
    }
    {
        std::wstring lm;
        if (lunar.isLeapMonth) lm = L"\u95F0";
        if (lunar.month >= 1 && lunar.month <= 12)
            lm += s_lunarMonthNames[lunar.month - 1];
        ReplaceVar(result, L"%lunar_month%", lm.c_str());
    }
    {
        std::wstring ld;
        if (lunar.day >= 1 && lunar.day <= 30)
            ld = s_lunarDayNames[lunar.day - 1];
        ReplaceVar(result, L"%lunar_day%", ld.c_str());
    }
    {
        std::wstring lz;
        if (lunar.year > 0) {
            int idx = (lunar.year - 4) % 12;
            lz = s_animalNames[idx];
        }
        ReplaceVar(result, L"%lunar_zodiac%", lz.c_str());
    }

    ReplaceVar(result, L"%newline%", L"\n");
    ReplaceVar(result, L"%n%", L"\n");

    return result;
}

// ============================================================
// 配置读取
// ============================================================

// 前向声明
static bool OpenSharedMemory();
static void CloseSharedMemory();

static void RefreshConfig() {
    std::unique_lock lock(g_ConfigMutex);
    // 如果共享内存尚未打开，尝试重新打开
    if (!g_pConfig) {
        bool ok = OpenSharedMemory();
        if (!ok) {
            // App 已退出，共享内存不可用
            // 自动禁用 Hook 和菜单标志，恢复 Windows 原生行为
            if (g_CachedConfig.dwFlags & YCJOKER_FLAG_ENABLED) {
                g_CachedConfig.dwFlags &= ~YCJOKER_FLAG_ENABLED;
                DebugLog(L"[RefreshConfig] Shared mem unavailable, auto-disabling hook\n");
            }
            g_CachedConfig.bMenuActive = 0;
            return;
        }
    }
    if (g_pConfig->dwVersion != g_CachedVersion) {
        memcpy(&g_CachedConfig, g_pConfig, sizeof(YCJOKER_HOOK_CONFIG));
        g_CachedVersion = g_pConfig->dwVersion;
        WCHAR dbg[512]; swprintf_s(dbg, L"[RefreshConfig] Config updated: ver=%lu flags=0x%X menuActive=%lu timeLine='%s' dateLine='%s'\n",
            g_CachedConfig.dwVersion, g_CachedConfig.dwFlags,
            g_CachedConfig.bMenuActive,
            g_CachedConfig.szTimeLine, g_CachedConfig.szDateLine);
        DebugLog(dbg);
    }
}

static bool IsHookEnabled() {
    std::shared_lock lock(g_ConfigMutex);
    return (g_CachedConfig.dwFlags & YCJOKER_FLAG_ENABLED) != 0;
}

// Win11 RefreshIcon 线程 ID 跟踪
// 新策略：不再尝试 Hook RefreshIcon 函数本身
// 而是通过调用模式自动检测 RefreshIcon 线程
// 当同一个线程连续调用 GetLocalTime → GetDateFormatEx → GetTimeFormatEx 时，
// 这就是 RefreshIcon 线程
static DWORD g_refreshIconThreadId = 0;
static bool g_refreshIconNeedToAdjustTimer = false;

// 调用模式检测
// RefreshIcon 的调用序列：GetLocalTime → GetDateFormatEx → GetTimeFormatEx
// 我们跟踪每个线程的调用状态
struct ThreadCallState {
    DWORD threadId;
    bool calledGetLocalTime;    // 第一步：GetLocalTime 被调用
    bool calledGetDateFormatEx; // 第二步：GetDateFormatEx 被调用
    DWORD lastUpdateTick;       // 最后更新时间
};
static std::vector<ThreadCallState> g_threadCallStates;
static CRITICAL_SECTION g_threadCallStateCS;

// 检查并更新线程调用状态
// 返回 true 如果检测到 RefreshIcon 调用模式
static bool UpdateThreadCallState(DWORD threadId, const char* apiName) {
    EnterCriticalSection(&g_threadCallStateCS);
    
    // 查找或创建线程状态
    ThreadCallState* state = nullptr;
    for (auto& s : g_threadCallStates) {
        if (s.threadId == threadId) {
            state = &s;
            break;
        }
    }
    if (!state) {
        g_threadCallStates.push_back({threadId, false, false, GetTickCount()});
        state = &g_threadCallStates.back();
    }
    
    // 清理超过 10 秒未更新的条目
    DWORD now = GetTickCount();
    for (auto it = g_threadCallStates.begin(); it != g_threadCallStates.end();) {
        if (now - it->lastUpdateTick > 10000 && it->threadId != threadId) {
            it = g_threadCallStates.erase(it);
        } else {
            ++it;
        }
    }
    
    state->lastUpdateTick = now;
    
    bool isRefreshIcon = false;
    
    if (strcmp(apiName, "GetLocalTime") == 0) {
        // 第一步：GetLocalTime 被调用
        state->calledGetLocalTime = true;
        state->calledGetDateFormatEx = false;  // 重置后续状态
    } else if (strcmp(apiName, "GetDateFormatEx") == 0) {
        // 第二步：GetDateFormatEx 被调用（在 GetLocalTime 之后）
        if (state->calledGetLocalTime) {
            state->calledGetDateFormatEx = true;
        }
    } else if (strcmp(apiName, "GetTimeFormatEx") == 0) {
        // 第三步：GetTimeFormatEx 被调用（在 GetDateFormatEx 之后）
        // 如果前两步都已完成，说明这是 RefreshIcon 调用链
        if (state->calledGetLocalTime && state->calledGetDateFormatEx) {
            isRefreshIcon = true;
            g_refreshIconNeedToAdjustTimer = true;
        }
        // 重置状态（一次 RefreshIcon 调用完成）
        state->calledGetLocalTime = false;
        state->calledGetDateFormatEx = false;
    }
    
    LeaveCriticalSection(&g_threadCallStateCS);
    return isRefreshIcon;
}

// ============================================================
// Hook 函数实现
// ============================================================

// 特征码扫描：在 DLL 中查找 RefreshIcon 方法
// RefreshIcon 的特征：
// 1. 函数开头通常是 sub rsp, xxx 或 push rbx 等
// 2. 内部调用 GetLocalTime, GetTimeFormatEx, GetDateFormatEx
// 3. 使用 WinRT Calendar 类
//
// 更可靠的方法：通过 PDB 符号解析
// 但我们没有 PDB，所以使用以下策略：
// 1. 扫描 DLL 的 .text 段
// 2. 查找调用 GetLocalTime 的函数
// 3. 在这些函数中查找也调用 GetTimeFormatEx 的
//
// 实际上，最简单的方法是使用 DbgHelp 的 SymFromName
// 但这需要 PDB 文件。让我尝试另一种方法：
// RefreshIcon 函数扫描已移除
// 改用调用模式检测：通过 GetLocalTime → GetDateFormatEx → GetTimeFormatEx 的调用序列
// 自动识别 RefreshIcon 线程

static int WINAPI Hooked_GetTimeFormatEx(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        DWORD    dwFlags,
    _In_opt_    const SYSTEMTIME *lpTime,
    _In_opt_    LPCWSTR  lpFormat,
    _Out_writes_opt_(cchTime) LPWSTR lpTimeStr,
    _In_        int      cchTime
) {
    RefreshConfig();

    // 调用模式检测：检查是否是 RefreshIcon 调用链
    DWORD currentTid = GetCurrentThreadId();
    bool isRefreshIcon = UpdateThreadCallState(currentTid, "GetTimeFormatEx");
    
    if (isRefreshIcon) {
        // 检测到 RefreshIcon 调用模式！
        g_refreshIconThreadId = currentTid;
    }

    // Win11: 检查 lpTime 是否是 GetLocalTime Hook 设置的 sentinel 值
    // 如果是，恢复真实时间（参考 Windhawk 方案）
    SYSTEMTIME realTime = {};
    bool usedRealTime = false;
    if (g_refreshIconThreadId == currentTid && lpTime) {
        SYSTEMTIME sentinelSystemTime;
        memset(&sentinelSystemTime, 0, sizeof(sentinelSystemTime));
        sentinelSystemTime.wSecond = 59;
        if (memcmp(lpTime, &sentinelSystemTime, sizeof(sentinelSystemTime)) == 0) {
            // 恢复真实时间用于格式化
            g_OriginalGetLocalTime(&realTime);
            lpTime = &realTime;
            usedRealTime = true;
        }
    }

    // 先调用原始函数获取原始返回值
    int originalRet = g_OriginalGetTimeFormatEx(lpLocaleName, dwFlags, lpTime, lpFormat, lpTimeStr, cchTime);
    
    // 记录原始返回值（仅前几次）
    static int logCount = 0;
    if (++logCount <= 3) {
        WCHAR dbg[512];
        swprintf_s(dbg, L"[GetTimeFormatEx] #%d tid=%lu flags=0x%X origRet=%d origStr='%s'\n",
            logCount, currentTid, dwFlags, originalRet,
            (cchTime > 0 && lpTimeStr && originalRet > 0) ? lpTimeStr : L"(null)");
        DebugLog(dbg);
    }

    // 当在 RefreshIcon 调用链中时，替换返回值
    if (isRefreshIcon && IsHookEnabled() && lpTime) {
        std::wstring formatted = FormatTemplate(g_CachedConfig.szTimeLine, lpTime);
        if (!formatted.empty()) {
            // 记录替换结果（仅前几次）
            static int replaceCount = 0;
            if (++replaceCount <= 2) {
                WCHAR dbg[512];
                swprintf_s(dbg, L"[GetTimeFormatEx] REPLACE: '%s' -> '%s'\n",
                    (cchTime > 0 && lpTimeStr && originalRet > 0) ? lpTimeStr : L"(null)",
                    formatted.c_str());
                DebugLog(dbg);
            }
            if (!cchTime) {
                return (int)formatted.size() + 1;
            }
            wcscpy_s(lpTimeStr, cchTime, formatted.c_str());
            return (int)formatted.size() + 1;
        }
    }

    return originalRet;
}

static int WINAPI Hooked_GetDateFormatEx(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        DWORD    dwFlags,
    _In_opt_    const SYSTEMTIME *lpDate,
    _In_opt_    LPCWSTR  lpFormat,
    _Out_writes_opt_(cchDate) LPWSTR lpDateStr,
    _In_        int      cchDate,
    _In_opt_    LPCWSTR  lpCalendar
) {
    RefreshConfig();

    // 调用模式检测
    DWORD currentTid = GetCurrentThreadId();
    UpdateThreadCallState(currentTid, "GetDateFormatEx");

    // Win11: 检查 lpDate 是否是 GetLocalTime Hook 设置的 sentinel 值
    // 如果是，恢复真实时间（参考 Windhawk 方案）
    if (g_refreshIconThreadId == currentTid && lpDate) {
        SYSTEMTIME sentinelSystemTime;
        memset(&sentinelSystemTime, 0, sizeof(sentinelSystemTime));
        sentinelSystemTime.wSecond = 59;
        if (memcmp(lpDate, &sentinelSystemTime, sizeof(sentinelSystemTime)) == 0) {
            // 恢复真实时间
            g_OriginalGetLocalTime(const_cast<SYSTEMTIME*>(lpDate));
        }
    }

    // 先调用原始函数获取原始返回值
    int originalRet = g_OriginalGetDateFormatEx(lpLocaleName, dwFlags, lpDate, lpFormat, lpDateStr, cchDate, lpCalendar);
    
    // 记录原始返回值（仅前几次）
    static int logCount = 0;
    if (++logCount <= 3) {
        WCHAR dbg[512];
        swprintf_s(dbg, L"[GetDateFormatEx] #%d tid=%lu flags=0x%X origRet=%d origStr='%s'\n",
            logCount, currentTid, dwFlags, originalRet,
            (cchDate > 0 && lpDateStr && originalRet > 0) ? lpDateStr : L"(null)");
        DebugLog(dbg);
    }

    // 当在 RefreshIcon 调用链中时，替换返回值
    if (g_refreshIconThreadId == currentTid && IsHookEnabled() && lpDate) {
        std::wstring formatted = FormatTemplate(g_CachedConfig.szDateLine, lpDate);
        if (!formatted.empty()) {
            // 记录替换结果（仅前几次）
            static int replaceCount = 0;
            if (++replaceCount <= 2) {
                WCHAR dbg[512];
                swprintf_s(dbg, L"[GetDateFormatEx] REPLACE: '%s' -> '%s'\n",
                    (cchDate > 0 && lpDateStr && originalRet > 0) ? lpDateStr : L"(null)",
                    formatted.c_str());
                DebugLog(dbg);
            }
            if (!cchDate) {
                return (int)formatted.size() + 1;
            }
            wcscpy_s(lpDateStr, cchDate, formatted.c_str());
            return (int)formatted.size() + 1;
        }
    }

    return originalRet;
}

static void WINAPI Hooked_GetLocalTime(_Out_ LPSYSTEMTIME lpSystemTime) {
    g_OriginalGetLocalTime(lpSystemTime);
    
    // 调用模式检测
    DWORD currentTid = GetCurrentThreadId();
    UpdateThreadCallState(currentTid, "GetLocalTime");
    
    // Win11: 如果当前线程是 RefreshIcon 线程，修改 wSecond 为 59
    // 这会让 RefreshIcon 认为需要每秒刷新（参考 Windhawk 方案）
    if (g_refreshIconThreadId == currentTid && g_refreshIconNeedToAdjustTimer) {
        g_refreshIconNeedToAdjustTimer = false;
        // 仅前几次记录
        static int adjustCount = 0;
        if (++adjustCount <= 1) {
            DebugLog(L"[GetLocalTime] Adjusting wSecond to 59 for RefreshIcon\n");
        }
        memset(lpSystemTime, 0, sizeof(*lpSystemTime));
        lpSystemTime->wSecond = 59;
    }
}

// GetLocaleInfoEx Hook - 拦截时间/日期格式查询
// Windows 11 XAML 时钟可能通过此 API 获取格式模板
static int WINAPI Hooked_GetLocaleInfoEx(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        LCTYPE  LCType,
    _Out_writes_opt_(cchData) LPWSTR lpLCData,
    _In_        int     cchData
) {
    int result = g_OriginalGetLocaleInfoEx(lpLocaleName, LCType, lpLCData, cchData);

#ifdef _DEBUG
    RefreshConfig();
    if (IsHookEnabled()) {
        // 只记录与时间/日期相关的 LCTYPE
        if (LCType == 0x0079 || LCType == 0x1003 || LCType == 0x001F || LCType == 0x0020 ||
            LCType == 0x001D || LCType == 0x001E) {
            WCHAR dbg[256]; swprintf_s(dbg, L"[GetLocaleInfoEx] LCType=0x%04X result=%d data='%s'\n",
                LCType, result, (lpLCData && result > 0) ? lpLCData : L"(null)");
            DebugLog(dbg);
        }
    }
#endif

    return result;
}

// GetCalendarInfoEx Hook - 拦截日历信息查询
static int WINAPI Hooked_GetCalendarInfoEx(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        CALID   Calendar,
    _In_opt_    LPCWSTR lpReserved,
    _Out_writes_opt_(cchData) LPWSTR lpCalData,
    _In_        int     cchData,
    _Out_opt_   LPDWORD lpCalData2
) {
    int result = g_OriginalGetCalendarInfoEx(lpLocaleName, Calendar, lpReserved, lpCalData, cchData, lpCalData2);

#ifdef _DEBUG
    RefreshConfig();
    if (IsHookEnabled()) {
        WCHAR dbg[256]; swprintf_s(dbg, L"[GetCalendarInfoEx] Calendar=%d result=%d data='%s'\n",
            Calendar, result, (lpCalData && result > 0) ? lpCalData : L"(null)");
        DebugLog(dbg);
    }
#endif

    return result;
}

// ============================================================
// 鼠标点击检测 - 子类化原生时钟窗口。
//
// 核心思路：子类化 TrayClockWClass (Win10) 或 TrayNotifyWnd (Win11)，
// 在窗口过程内部直接处理 WM_LBUTTONDOWN/WM_RBUTTONDOWN。
// 这是同步的进程内检测，零跨进程开销，响应最快。
//
// 不使用 WH_MOUSE_LL / WH_GETMESSAGE / WH_CALLWNDPROC / SetWinEventHook /
// Raw Input / GetAsyncKeyState 轮询，这些方案要么有全局性能影响，
// 要么是异步跨进程的，延迟高。
// ============================================================

// 缓存的窗口句柄（避免每次 FindWindow）
static HWND g_hCachedTaskbar = nullptr;
static HWND g_hCachedTrayNotify = nullptr;
static HWND g_hCachedClock = nullptr;  // Win10: TrayClockWClass

// 子类化相关（g_OriginalClockProc 是新增的，g_OriginalTrayNotifyProc 已在前面声明）
static WNDPROC g_OriginalClockProc = nullptr;   // TrayClockWClass 原始窗口过程
static WNDPROC g_OriginalContentBridgeProc = nullptr; // Win11 DesktopWindowContentBridge 原始窗口过程
static HWND g_hCachedContentBridge = nullptr;   // Win11 ContentBridge 窗口句柄
static bool g_bClockSubclassed2 = false;
static bool g_bTrayNotifySubclassed = false;
static bool g_bContentBridgeSubclassed = false;

// 获取时钟区域的屏幕坐标（使用缓存的窗口句柄）
static bool GetClockAreaRect(RECT *pRect) {
    if (!pRect) return false;

    // 使用缓存的句柄，失效时重新查找
    if (!g_hCachedTaskbar || !IsWindow(g_hCachedTaskbar)) {
        g_hCachedTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
        g_hCachedTrayNotify = nullptr;
        g_hCachedClock = nullptr;
    }
    if (!g_hCachedTaskbar) return false;

    // 先尝试 Windows 10 的 TrayClockWClass
    if (!g_hCachedTrayNotify || !IsWindow(g_hCachedTrayNotify)) {
        g_hCachedTrayNotify = FindWindowExW(g_hCachedTaskbar, nullptr, L"TrayNotifyWnd", nullptr);
        g_hCachedClock = nullptr;
    }
    if (g_hCachedTrayNotify) {
        if (!g_hCachedClock || !IsWindow(g_hCachedClock)) {
            g_hCachedClock = FindWindowExW(g_hCachedTrayNotify, nullptr, L"TrayClockWClass", nullptr);
        }
        if (g_hCachedClock) {
            return GetWindowRect(g_hCachedClock, pRect) != 0;
        }

        // Windows 11: 时钟在 TrayNotifyWnd 右侧
        RECT trayRect;
        if (GetWindowRect(g_hCachedTrayNotify, &trayRect)) {
            const int trayWidth = trayRect.right - trayRect.left;
            const int trayHeight = trayRect.bottom - trayRect.top;
            const int clockWidth = trayWidth < trayHeight * 2 ? trayWidth : trayHeight * 2;
            pRect->left = trayRect.right - clockWidth;
            pRect->top = trayRect.top;
            pRect->right = trayRect.right;
            pRect->bottom = trayRect.bottom;
            return true;
        }
    }

    return false;
}

// 检查点是否在时钟区域内
static bool IsPointInClockArea(int x, int y) {
    RECT clockRect;
    if (!GetClockAreaRect(&clockRect)) return false;
    return (x >= clockRect.left && x <= clockRect.right &&
            y >= clockRect.top && y <= clockRect.bottom);
}

// 枚举窗口回调 - 查找 ShellExperienceHost 的 CoreWindow
struct FindShellExpData {
    HWND hwndFound;
    RECT rect;
    bool isVisible;
};

static BOOL CALLBACK FindShellExperienceWndProc(HWND hwnd, LPARAM lParam) {
    FindShellExpData* pData = (FindShellExpData*)lParam;
    
    wchar_t className[256] = {};
    GetClassNameW(hwnd, className, 256);
    if (wcscmp(className, L"Windows.UI.Core.CoreWindow") != 0) {
        return TRUE;  // 继续枚举
    }
    
    // 检查进程名是否是 ShellExperienceHost
    DWORD procId = 0;
    GetWindowThreadProcessId(hwnd, &procId);
    
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, procId);
    if (hProcess) {
        wchar_t processName[MAX_PATH] = {};
        DWORD nameSize = MAX_PATH;
        if (QueryFullProcessImageNameW(hProcess, 0, processName, &nameSize)) {
            if (wcsstr(processName, L"ShellExperienceHost.exe") != nullptr) {
                RECT rect;
                GetWindowRect(hwnd, &rect);
                bool visible = (IsWindowVisible(hwnd) != 0);
                int width = rect.right - rect.left;
                int height = rect.bottom - rect.top;
                
                // 选择最大的可见窗口（而不是第一个）
                if (visible && width > 100 && height > 100) {
                    int curArea = (pData->rect.right - pData->rect.left) * (pData->rect.bottom - pData->rect.top);
                    int newArea = width * height;
                    if (newArea > curArea) {
                        pData->hwndFound = hwnd;
                        pData->rect = rect;
                        pData->isVisible = visible;
                    }
                }
                CloseHandle(hProcess);
                return TRUE;  // 继续枚举，找最大的窗口
            }
        }
        CloseHandle(hProcess);
    }
    
    return TRUE;  // 继续枚举
}

// 检查 Windows 日历/通知面板是否出现
// Windows 11 23H2 的日历和通知中心是同一个 ShellExperienceHost 窗口
// 点击时钟弹出的是日历+通知合并面板（高度约 1032px）
// 不再用高度区分，而是检测 ShellExperienceHost 窗口是否可见且在屏幕右半部分
static bool IsCalendarPopupVisible() {
    FindShellExpData data = {};
    EnumWindows(FindShellExperienceWndProc, (LPARAM)&data);
    
    if (!data.hwndFound) return false;
    
    int width = data.rect.right - data.rect.left;
    int height = data.rect.bottom - data.rect.top;
    
    // 日历/通知面板特征：
    // - 窗口可见（FindShellExperienceWndProc 已过滤）
    // - 宽度 > 100，高度 > 100（FindShellExperienceWndProc 已过滤）
    // - 位于屏幕右半部分
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    if (data.rect.left > screenW / 2) {
        return true;
    }
    
    return false;
}

static void CALLBACK CalendarWinEventProc(
    HWINEVENTHOOK,
    DWORD event,
    HWND hwnd,
    LONG idObject,
    LONG idChild,
    DWORD,
    DWORD) {
    if (!IsHookEnabled() || idObject != OBJID_WINDOW || idChild != CHILDID_SELF) return;

    if (event == EVENT_OBJECT_SHOW && IsCalendarPopupVisible() && !g_calendarPopupDetected) {
        ReportCalendarPopupIfVisible(hwnd);
    } else if (event == EVENT_OBJECT_HIDE && g_calendarPopupDetected &&
               (!g_hLastCalendarPopup || hwnd == g_hLastCalendarPopup)) {
        DebugLog(L"[CalendarWinEvent] Calendar popup closed\n");
        g_calendarPopupDetected = false;
        g_hLastCalendarPopup = nullptr;
    }
}

static void ReportCalendarPopupIfVisible(HWND hwnd) {
    if (!g_pipeConnected || g_calendarPopupDetected || !IsCalendarPopupVisible()) return;

    WCHAR debugMessage[128];
    swprintf_s(debugMessage, L"[CalendarWinEvent] Calendar popup appeared hwnd=%p\n", hwnd);
    DebugLog(debugMessage);
    g_calendarPopupDetected = true;
    g_hLastCalendarPopup = hwnd;
    NotifyClockClick(YCJOKER_MSG_CALENDAR_POPUP);
}

// GetAsyncKeyState 轮询回调 - 检测鼠标点击
// 在 Win11 上，子类化和 WH_MOUSE_LL 都无法接收鼠标消息
// GetAsyncKeyState 在 explorer.exe 中可以正常工作
static bool g_lastLButton = false;
static bool g_lastRButton = false;

static VOID CALLBACK MousePollTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) {
    // 切换到输入桌面（Win11 需要，否则 GetAsyncKeyState 返回 ACCESS_DENIED）
    HDESK hInputDesk = OpenInputDesktop(0, FALSE, GENERIC_READ | DESKTOP_HOOKCONTROL);
    if (hInputDesk) {
        SetThreadDesktop(hInputDesk);
        CloseDesktop(hInputDesk);
    }

    RefreshConfig();
    if (!IsHookEnabled() || g_CachedConfig.bMenuActive) {
        g_lastLButton = false;
        g_lastRButton = false;
        return;
    }

    // 检测左键按下（上升沿）
    bool lDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    if (lDown && !g_lastLButton) {
        POINT pt;
        GetCursorPos(&pt);
        bool inClock = IsPointInClockArea(pt.x, pt.y);
        if (inClock) {
            NotifyClockClick(YCJOKER_MSG_LEFT_CLICK, pt);
        }
    }
    g_lastLButton = lDown;

    // 检测右键按下（上升沿）
    bool rDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    if (rDown && !g_lastRButton) {
        POINT pt;
        GetCursorPos(&pt);
        bool inClock = IsPointInClockArea(pt.x, pt.y);
        if (inClock) {
            DebugLog(L"[MousePoll] Right click in clock area\n");
            NotifyClockClick(YCJOKER_MSG_RIGHT_CLICK, pt);
        }
    }
    g_lastRButton = rDown;
}

// 定时器回调 - 检查日历弹窗（简化版，去掉诊断日志）
static VOID CALLBACK CalendarCheckTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) {
    RefreshConfig();
    if (!IsHookEnabled()) {
        g_calendarPopupDetected = false;
        return;
    }

    bool isVisible = IsCalendarPopupVisible();
    
    if (isVisible && !g_calendarPopupDetected) {
        DebugLog(L"[CalendarCheck] Calendar popup appeared\n");
        g_calendarPopupDetected = true;
        
        // 通知 App（通过管道 + 事件 + 信号量）
        NotifyClockClick(YCJOKER_MSG_CALENDAR_POPUP);
    }
    else if (!isVisible && g_calendarPopupDetected) {
        // 日历弹窗已关闭，重置检测标志
        DebugLog(L"[CalendarCheck] Calendar popup closed, resetting detection\n");
        g_calendarPopupDetected = false;
        g_hLastCalendarPopup = nullptr;
    }
}

// ============================================================
// 子类化窗口过程 - 在原生时钟窗口内直接检测点击。
// ============================================================

// 子类化后的 TrayClockWClass 窗口过程 (Win10)
static LRESULT CALLBACK SubclassedClockProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_LBUTTONDOWN || uMsg == WM_RBUTTONDOWN) {
        RefreshConfig();
        if (IsHookEnabled() && !g_CachedConfig.bMenuActive) {
            POINT pt;
            pt.x = GET_X_LPARAM(lParam);
            pt.y = GET_Y_LPARAM(lParam);
            ClientToScreen(hwnd, &pt);

            if (uMsg == WM_LBUTTONDOWN) {
                DebugLog(L"[ClockProc] Left click detected\n");
                NotifyClockClick(YCJOKER_MSG_LEFT_CLICK, pt);
            } else {
                DebugLog(L"[ClockProc] Right click detected\n");
                NotifyClockClick(YCJOKER_MSG_RIGHT_CLICK, pt);
            }
            // 不吞原生窗口消息；主程序决定是否显示自定义日历。
        }
    }
    return CallWindowProcW(g_OriginalClockProc, hwnd, uMsg, wParam, lParam);
}

// 子类化后的 TrayNotifyWnd / ContentBridge 窗口过程
// Win10: TrayNotifyWnd 接收鼠标消息
// Win11: DesktopWindowContentBridge 不传递标准鼠标消息（用 WH_MOUSE_LL 替代）
static LRESULT CALLBACK SubclassedTrayNotifyProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    // 诊断：记录前几次收到的消息
    static volatile LONG msgCount = 0;
    LONG count = InterlockedIncrement(&msgCount);
    if (count <= 20) {
        WCHAR dbg[128];
        swprintf_s(dbg, L"[TrayNotifyProc] msg #%ld hwnd=%p uMsg=0x%X\n", count, hwnd, uMsg);
        DebugLog(dbg);
    }
    if (uMsg == WM_LBUTTONDOWN || uMsg == WM_RBUTTONDOWN ||
        uMsg == WM_NCLBUTTONDOWN || uMsg == WM_NCRBUTTONDOWN) {
        RefreshConfig();
        if (IsHookEnabled() && !g_CachedConfig.bMenuActive) {
            POINT pt;
            if (uMsg == WM_NCLBUTTONDOWN || uMsg == WM_NCRBUTTONDOWN) {
                pt.x = GET_X_LPARAM(lParam);
                pt.y = GET_Y_LPARAM(lParam);
            } else {
                pt.x = GET_X_LPARAM(lParam);
                pt.y = GET_Y_LPARAM(lParam);
                ClientToScreen(hwnd, &pt);
            }

            bool inClock = IsPointInClockArea(pt.x, pt.y);
            if (inClock) {
                if (uMsg == WM_LBUTTONDOWN || uMsg == WM_NCLBUTTONDOWN) {
                    DebugLog(L"[TrayNotifyProc] Left click in clock area\n");
                    NotifyClockClick(YCJOKER_MSG_LEFT_CLICK, pt);
                } else {
                    DebugLog(L"[TrayNotifyProc] Right click in clock area\n");
                    NotifyClockClick(YCJOKER_MSG_RIGHT_CLICK, pt);
                }
            }
        }
    }
    // 根据 hwnd 选择正确的原始窗口过程
    WNDPROC origProc = (hwnd == g_hCachedContentBridge) ? g_OriginalContentBridgeProc : g_OriginalTrayNotifyProc;
    return CallWindowProcW(origProc, hwnd, uMsg, wParam, lParam);
}

// Win11 低级鼠标钩子回调
// Win11 XAML 任务栏不传递标准窗口鼠标消息，需要 WH_MOUSE_LL 检测点击
// 性能影响极小：只在鼠标按下时检查坐标是否在时钟区域
static LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN) {
            MSLLHOOKSTRUCT* pMouse = (MSLLHOOKSTRUCT*)lParam;
            bool inClock = IsPointInClockArea(pMouse->pt.x, pMouse->pt.y);
            // 调试：记录所有鼠标按下事件
            static volatile LONG llMsgCount = 0;
            LONG count = InterlockedIncrement(&llMsgCount);
            if (count <= 30 || inClock) {
                WCHAR dbg[256];
                swprintf_s(dbg, L"[LLMouse] #%ld %s at (%d,%d) inClock=%d\n",
                    count, wParam == WM_LBUTTONDOWN ? L"LEFT" : L"RIGHT",
                    pMouse->pt.x, pMouse->pt.y, (int)inClock);
                DebugLog(dbg);
            }
            if (inClock) {
                RefreshConfig();
                if (IsHookEnabled() && !g_CachedConfig.bMenuActive) {
                    if (wParam == WM_LBUTTONDOWN) {
                        DebugLog(L"[LLMouse] -> Notifying LEFT_CLICK\n");
                        NotifyClockClick(YCJOKER_MSG_LEFT_CLICK, pMouse->pt);
                    } else {
                        DebugLog(L"[LLMouse] -> Notifying RIGHT_CLICK\n");
                        NotifyClockClick(YCJOKER_MSG_RIGHT_CLICK, pMouse->pt);
                    }
                }
            }
        }
    }
    return CallNextHookEx(g_hMouseLLHook, nCode, wParam, lParam);
}

// 安装子类化钩子
static bool InstallMouseHook() {
    if (g_bClockSubclassed2) return true;

    // 查找任务栏窗口
    HWND hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!hTaskbar) {
        DebugLog(L"[InstallMouseHook] Shell_TrayWnd not found\n");
        return false;
    }
    g_hCachedTaskbar = hTaskbar;

    HWND hTrayNotify = FindWindowExW(hTaskbar, nullptr, L"TrayNotifyWnd", nullptr);
    if (!hTrayNotify) {
        DebugLog(L"[InstallMouseHook] TrayNotifyWnd not found\n");
        return false;
    }
    g_hCachedTrayNotify = hTrayNotify;

    // Win10: 尝试子类化 TrayClockWClass
    HWND hClock = FindWindowExW(hTrayNotify, nullptr, L"TrayClockWClass", nullptr);
    if (hClock) {
        g_hCachedClock = hClock;
        g_OriginalClockProc = (WNDPROC)SetWindowLongPtrW(hClock, GWLP_WNDPROC, (LONG_PTR)SubclassedClockProc);
        if (g_OriginalClockProc) {
            g_bClockSubclassed2 = true;
            DebugLog(L"[InstallMouseHook] TrayClockWClass subclassed OK\n");
        }
        return g_bClockSubclassed2;
    }

    // Windows 11 的 XAML 任务栏由 App 端 WH_MOUSE_LL 检测；跨进程替换
    // TrayNotifyWnd/ContentBridge 的窗口过程会破坏原生通知面板的输入链。
    DebugLog(L"[InstallMouseHook] Win11 taskbar detected; using App mouse hook only\n");
    return true;
}

// 移除子类化
static void RemoveMouseHook() {
    if (g_bClockSubclassed2 && g_hCachedClock && IsWindow(g_hCachedClock)) {
        SetWindowLongPtrW(g_hCachedClock, GWLP_WNDPROC, (LONG_PTR)g_OriginalClockProc);
        g_bClockSubclassed2 = false;
        DebugLog(L"[RemoveMouseHook] TrayClockWClass unsubclassed\n");
    }
    if (g_bTrayNotifySubclassed && g_hCachedTrayNotify && IsWindow(g_hCachedTrayNotify)) {
        SetWindowLongPtrW(g_hCachedTrayNotify, GWLP_WNDPROC, (LONG_PTR)g_OriginalTrayNotifyProc);
        g_bTrayNotifySubclassed = false;
        DebugLog(L"[RemoveMouseHook] TrayNotifyWnd unsubclassed\n");
    }
    if (g_bContentBridgeSubclassed && g_hCachedContentBridge && IsWindow(g_hCachedContentBridge)) {
        SetWindowLongPtrW(g_hCachedContentBridge, GWLP_WNDPROC, (LONG_PTR)g_OriginalContentBridgeProc);
        g_bContentBridgeSubclassed = false;
        DebugLog(L"[RemoveMouseHook] DesktopWindowContentBridge unsubclassed\n");
    }
    if (g_hMouseLLHook) {
        UnhookWindowsHookEx(g_hMouseLLHook);
        g_hMouseLLHook = nullptr;
        DebugLog(L"[RemoveMouseHook] WH_MOUSE_LL removed\n");
    }
    g_OriginalClockProc = nullptr;
    g_OriginalTrayNotifyProc = nullptr;
    g_OriginalContentBridgeProc = nullptr;
}

// ============================================================
// Win11 时钟自绘 - 使用独立覆盖窗口
// ============================================================

static bool InitGdiPlus() {
    if (g_gdiplusInitialized) return true;
    Gdiplus::GdiplusStartupInput si;
    if (Gdiplus::GdiplusStartup(&g_gdiplusToken, &si, nullptr) == Gdiplus::Ok) {
        g_gdiplusInitialized = true;
        DebugLog(L"[ClockPaint] GDI+ initialized OK\n");
        return true;
    }
    DebugLog(L"[ClockPaint] GDI+ init FAILED\n");
    return false;
}

static void ShutdownGdiPlus() {
    if (g_gdiplusInitialized) {
        Gdiplus::GdiplusShutdown(g_gdiplusToken);
        g_gdiplusInitialized = false;
    }
}

// 绘制时钟文本到内存位图，然后更新分层窗口
static void UpdateClockOverlay() {
    if (!g_hClockOverlayWnd || !g_gdiplusInitialized) return;

    RefreshConfig();
    if (!IsHookEnabled()) {
        // 隐藏覆盖窗口，显示原始时钟
        ShowWindow(g_hClockOverlayWnd, SW_HIDE);
        return;
    }

    // 获取时钟区域位置
    RECT clockRect = {};
    HWND hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    HWND hTrayNotify = FindWindowExW(hTaskbar, nullptr, L"TrayNotifyWnd", nullptr);
    if (!hTrayNotify) return;
    GetWindowRect(hTrayNotify, &clockRect);
    clockRect.left = clockRect.right - YCJOKER_CLOCK_AREA_WIDTH;
    if (clockRect.left < 0) clockRect.left = 0;

    int w = clockRect.right - clockRect.left;
    int h = clockRect.bottom - clockRect.top;

    static int updateCount = 0;
    if (++updateCount <= 5) {
        WCHAR dbg[256];
        swprintf_s(dbg, L"[UpdateClockOverlay] #%d TrayNotify=%p rect=(%d,%d,%d,%d) w=%d h=%d\n",
            updateCount, hTrayNotify, clockRect.left, clockRect.top, clockRect.right, clockRect.bottom, w, h);
        DebugLog(dbg);
    }

    if (w <= 0 || h <= 0) return;

    // 获取当前时间
    SYSTEMTIME st;
    GetLocalTime(&st);

    // 格式化三行文本
    std::wstring timeText = FormatTemplate(g_CachedConfig.szTimeLine, &st);
    std::wstring dateText = FormatTemplate(g_CachedConfig.szDateLine, &st);
    std::wstring lunarText = FormatTemplate(g_CachedConfig.szLunarLine, &st);

    // 创建内存位图
    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    HBITMAP hBmp = CreateCompatibleBitmap(hdcScreen, w, h);
    HBITMAP hBmpOld = (HBITMAP)SelectObject(hdcMem, hBmp);

    // 使用 GDI+ 绘制
    {
        Gdiplus::Graphics graphics(hdcMem);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        // 深色背景
        Gdiplus::SolidBrush bgBrush(Gdiplus::Color(0xFF, 0x20, 0x20, 0x20));
        graphics.FillRectangle(&bgBrush, 0, 0, w, h);

        Gdiplus::Color textColor(0xFFFFFFFF);

        // 时间行
        if (!timeText.empty()) {
            Gdiplus::Font fontTime(L"Segoe UI", 9.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
            Gdiplus::SolidBrush brush(textColor);
            Gdiplus::StringFormat sf;
            sf.SetAlignment(Gdiplus::StringAlignmentCenter);
            sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            Gdiplus::RectF layoutRect(0, 0, (Gdiplus::REAL)w, (Gdiplus::REAL)(h * 0.4f));
            graphics.DrawString(timeText.c_str(), -1, &fontTime, layoutRect, &sf, &brush);
        }

        // 日期行
        if (!dateText.empty()) {
            Gdiplus::Font fontDate(L"Segoe UI", 7.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
            Gdiplus::SolidBrush brush(textColor);
            Gdiplus::StringFormat sf;
            sf.SetAlignment(Gdiplus::StringAlignmentCenter);
            sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            Gdiplus::RectF layoutRect(0, (Gdiplus::REAL)(h * 0.35f), (Gdiplus::REAL)w, (Gdiplus::REAL)(h * 0.35f));
            graphics.DrawString(dateText.c_str(), -1, &fontDate, layoutRect, &sf, &brush);
        }

        // 农历行
        if (!lunarText.empty()) {
            Gdiplus::Font fontLunar(L"Segoe UI", 6.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
            Gdiplus::SolidBrush brush(Gdiplus::Color(0xFFCCCCCC));
            Gdiplus::StringFormat sf;
            sf.SetAlignment(Gdiplus::StringAlignmentCenter);
            sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            Gdiplus::RectF layoutRect(0, (Gdiplus::REAL)(h * 0.65f), (Gdiplus::REAL)w, (Gdiplus::REAL)(h * 0.35f));
            graphics.DrawString(lunarText.c_str(), -1, &fontLunar, layoutRect, &sf, &brush);
        }
    }

    // 更新分层窗口
    SIZE size = {w, h};
    POINT ptSrc = {0, 0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, 0};
    UpdateLayeredWindow(g_hClockOverlayWnd, hdcScreen, nullptr, &size,
        hdcMem, &ptSrc, 0, &blend, ULW_OPAQUE);

    // 定位覆盖窗口
    SetWindowPos(g_hClockOverlayWnd, HWND_TOPMOST,
        clockRect.left, clockRect.top, w, h,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);

    // 清理
    SelectObject(hdcMem, hBmpOld);
    DeleteObject(hBmp);
    DeleteDC(hdcMem);
    ReleaseDC(nullptr, hdcScreen);
}

// 覆盖窗口过程
static LRESULT CALLBACK ClockOverlayProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_TIMER:
        if (wParam == g_nClockTimerId) {
            UpdateClockOverlay();
            return 0;
        }
        break;
    case WM_DESTROY:
        if (g_nClockTimerId) {
            KillTimer(hwnd, g_nClockTimerId);
            g_nClockTimerId = 0;
        }
        break;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

// 安装时钟覆盖窗口
// 注意：Win11 上已通过 Hook GetTimeFormatEx/GetDateFormatEx 替换时钟文本，
// 不再需要 overlay 窗口。overlay 窗口会造成黑色区域遮挡，因此禁用。
static bool InstallClockSubclass() {
    if (g_bClockSubclassed) return true;

    // Win11: Hook 方案已替代 overlay 方案，跳过 overlay 创建
    DebugLog(L"[ClockSubclass] Skipped - using Hook-based text replacement instead of overlay\n");
    g_bClockSubclassed = true;
    return true;

#if 0 // 旧 overlay 方案已禁用
    HWND hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!hTaskbar) return false;

    HWND hTrayNotify = FindWindowExW(hTaskbar, nullptr, L"TrayNotifyWnd", nullptr);
    if (!hTrayNotify) return false;

    // 检查是否有 TrayClockWClass (Win10)
    HWND hClock = FindWindowExW(hTrayNotify, nullptr, L"TrayClockWClass", nullptr);
    if (hClock) {
        DebugLog(L"[ClockSubclass] Win10 detected (TrayClockWClass found), skipping overlay\n");
        return false;
    }

    // Win11: 创建覆盖窗口
    if (!InitGdiPlus()) return false;

    // 注册窗口类
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = ClockOverlayProc;
        wc.hInstance = g_hModule;
        wc.lpszClassName = L"YcJokerClockOverlay";
        RegisterClassW(&wc);
        registered = true;
    }

    // 获取时钟区域位置
    RECT clockRect = {};
    GetWindowRect(hTrayNotify, &clockRect);
    {
        WCHAR dbg[256];
        swprintf_s(dbg, L"[ClockSubclass] TrayNotifyWnd=%p rect=(%d,%d,%d,%d)\n",
            hTrayNotify, clockRect.left, clockRect.top, clockRect.right, clockRect.bottom);
        DebugLog(dbg);
    }
    clockRect.left = clockRect.right - YCJOKER_CLOCK_AREA_WIDTH;
    if (clockRect.left < 0) clockRect.left = 0;
    int w = clockRect.right - clockRect.left;
    int h = clockRect.bottom - clockRect.top;

    // 创建分层窗口 - 覆盖在时钟区域上方
    g_hClockOverlayWnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"YcJokerClockOverlay", L"",
        WS_POPUP,
        clockRect.left, clockRect.top, w, h,
        nullptr, nullptr, g_hModule, nullptr);

    if (!g_hClockOverlayWnd) {
        WCHAR dbg[128];
        swprintf_s(dbg, L"[ClockSubclass] CreateWindowEx FAILED: %d\n", GetLastError());
        DebugLog(dbg);
        return false;
    }

    // 设置定时器每秒刷新时钟
    g_nClockTimerId = SetTimer(g_hClockOverlayWnd, 9999, 1000, nullptr);

    g_bClockSubclassed = true;

    // 立即绘制一次
    UpdateClockOverlay();

    WCHAR dbg[256];
    swprintf_s(dbg, L"[ClockSubclass] Overlay installed OK: hwnd=%p rect=(%d,%d,%d,%d) timer=%lu\n",
        g_hClockOverlayWnd, clockRect.left, clockRect.top, clockRect.right, clockRect.bottom, g_nClockTimerId);
    DebugLog(dbg);
    return true;
#endif // 旧 overlay 方案已禁用
}

// 移除时钟覆盖窗口
static void RemoveClockSubclass() {
    if (!g_bClockSubclassed) return;

    if (g_nClockTimerId && g_hClockOverlayWnd) {
        KillTimer(g_hClockOverlayWnd, g_nClockTimerId);
        g_nClockTimerId = 0;
    }

    if (g_hClockOverlayWnd) {
        DestroyWindow(g_hClockOverlayWnd);
        g_hClockOverlayWnd = nullptr;
    }

    g_bClockSubclassed = false;
    DebugLog(L"[ClockSubclass] Overlay removed\n");
}

// ============================================================
// 初始化 / 清理
// ============================================================

static bool OpenSharedMemory() {
    g_hSharedMem = OpenFileMappingW(FILE_MAP_READ, FALSE, YCJOKER_SHARED_MEM_NAME);
    if (!g_hSharedMem) {
        WCHAR dbg[256]; swprintf_s(dbg, L"[OpenSharedMem] OpenFileMapping FAILED: err=%d\n", GetLastError());
        DebugLog(dbg);
        return false;
    }
    g_pConfig = (PYCJOKER_HOOK_CONFIG)MapViewOfFile(
        g_hSharedMem, FILE_MAP_READ, 0, 0, sizeof(YCJOKER_HOOK_CONFIG));
    if (!g_pConfig) {
        WCHAR dbg[256]; swprintf_s(dbg, L"[OpenSharedMem] MapViewOfFile FAILED: err=%d\n", GetLastError());
        DebugLog(dbg);
        CloseHandle(g_hSharedMem);
        g_hSharedMem = nullptr;
        return false;
    }
    WCHAR dbg[512]; swprintf_s(dbg, L"[OpenSharedMem] OK: ver=%lu flags=0x%X timeLine='%s' dateLine='%s' lunarLine='%s'\n",
        g_pConfig->dwVersion, g_pConfig->dwFlags,
        g_pConfig->szTimeLine, g_pConfig->szDateLine, g_pConfig->szLunarLine);
    DebugLog(dbg);
    return true;
}

static void CloseSharedMemory() {
    if (g_pConfig) { UnmapViewOfFile(g_pConfig); g_pConfig = nullptr; }
    if (g_hSharedMem) { CloseHandle(g_hSharedMem); g_hSharedMem = nullptr; }
}

// Win11: 触发时钟刷新
// 参考 Windhawk 的 ApplySettingsWin11 方法
// 通过写入然后删除注册表值来触发时钟的 RefreshIcon
static void TriggerClockRefresh() {
    constexpr WCHAR kTempValueName[] = L"_temp_ycjoker_taskbar-clock-refresh";
    HKEY hSubKey;
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER,
        L"Control Panel\\TimeDate\\AdditionalClocks", 0, KEY_WRITE, &hSubKey);
    if (result == ERROR_SUCCESS) {
        RegSetValueExW(hSubKey, kTempValueName, 0, REG_SZ,
            (const BYTE*)L"", sizeof(WCHAR));
        RegDeleteValueW(hSubKey, kTempValueName);
        RegCloseKey(hSubKey);
        DebugLog(L"[TriggerClockRefresh] Registry trigger applied\n");
    } else {
        WCHAR dbg[128];
        swprintf_s(dbg, L"[TriggerClockRefresh] RegOpenKeyEx failed: %d\n", result);
        DebugLog(dbg);
    }
}

static bool InstallHooks() {
    if (g_HooksInstalled) return true;
    if (MH_Initialize() != MH_OK) return false;

    // 初始化调用模式检测的临界区
    InitializeCriticalSection(&g_threadCallStateCS);

    // 重要：必须 Hook kernelbase.dll 而非 kernel32.dll
    // Windows 10+ 中 kernel32.dll 的函数只是转发存根，
    // 真正实现在 kernelbase.dll 中。Hook kernel32.dll 不会生效。
    HMODULE hKernelBase = GetModuleHandleW(L"kernelbase.dll");
    if (!hKernelBase) {
        MH_Uninitialize(); return false;
    }

    // 使用 GetProcAddress 获取真实函数地址，避免 Hook 到存根
    auto pGetTimeFormatEx = (PFN_GetTimeFormatEx)GetProcAddress(hKernelBase, "GetTimeFormatEx");
    auto pGetDateFormatEx = (PFN_GetDateFormatEx)GetProcAddress(hKernelBase, "GetDateFormatEx");
    auto pGetLocalTime = (PFN_GetLocalTime)GetProcAddress(hKernelBase, "GetLocalTime");
    auto pGetLocaleInfoEx = (PFN_GetLocaleInfoEx)GetProcAddress(hKernelBase, "GetLocaleInfoEx");
    auto pGetCalendarInfoEx = (PFN_GetCalendarInfoEx)GetProcAddress(hKernelBase, "GetCalendarInfoEx");

    if (!pGetTimeFormatEx || !pGetDateFormatEx || !pGetLocalTime || !pGetLocaleInfoEx) {
        MH_Uninitialize(); return false;
    }

    // 写入调试信息：函数地址
    WCHAR dbg[512];
    swprintf_s(dbg, L"[InstallHooks] kernelbase=%p GetTimeFormatEx=%p GetDateFormatEx=%p GetLocalTime=%p\n",
        hKernelBase, pGetTimeFormatEx, pGetDateFormatEx, pGetLocalTime);
    DebugLog(dbg);

    MH_STATUS status;
    status = MH_CreateHook(pGetTimeFormatEx, &Hooked_GetTimeFormatEx,
        reinterpret_cast<LPVOID*>(&g_OriginalGetTimeFormatEx));
    if (status != MH_OK) {
        swprintf_s(dbg, L"[InstallHooks] MH_CreateHook GetTimeFormatEx FAILED: %d\n", status);
        DebugLog(dbg);
        MH_Uninitialize(); return false;
    }

    status = MH_CreateHook(pGetDateFormatEx, &Hooked_GetDateFormatEx,
        reinterpret_cast<LPVOID*>(&g_OriginalGetDateFormatEx));
    if (status != MH_OK) {
        swprintf_s(dbg, L"[InstallHooks] MH_CreateHook GetDateFormatEx FAILED: %d\n", status);
        DebugLog(dbg);
        MH_Uninitialize(); return false;
    }

    status = MH_CreateHook(pGetLocalTime, &Hooked_GetLocalTime,
        reinterpret_cast<LPVOID*>(&g_OriginalGetLocalTime));
    if (status != MH_OK) {
        swprintf_s(dbg, L"[InstallHooks] MH_CreateHook GetLocalTime FAILED: %d\n", status);
        DebugLog(dbg);
        MH_Uninitialize(); return false;
    }

    status = MH_CreateHook(pGetLocaleInfoEx, &Hooked_GetLocaleInfoEx,
        reinterpret_cast<LPVOID*>(&g_OriginalGetLocaleInfoEx));
    if (status != MH_OK) {
        swprintf_s(dbg, L"[InstallHooks] MH_CreateHook GetLocaleInfoEx FAILED: %d\n", status);
        DebugLog(dbg);
        MH_Uninitialize(); return false;
    }

    if (pGetCalendarInfoEx) {
        status = MH_CreateHook(pGetCalendarInfoEx, &Hooked_GetCalendarInfoEx,
            reinterpret_cast<LPVOID*>(&g_OriginalGetCalendarInfoEx));
        if (status != MH_OK) {
            swprintf_s(dbg, L"[InstallHooks] MH_CreateHook GetCalendarInfoEx FAILED: %d\n", status);
            DebugLog(dbg);
            // 非致命错误，继续
        }
    }

    status = MH_EnableHook(MH_ALL_HOOKS);
    if (status != MH_OK) {
        swprintf_s(dbg, L"[InstallHooks] MH_EnableHook FAILED: %d\n", status);
        DebugLog(dbg);
        MH_Uninitialize(); return false;
    }

    // Win11: 检测 Taskbar.View.dll / SystemTray.dll
    // 这些 DLL 包含 ClockSystemTrayIconDataModel::RefreshIcon 方法
    // 我们不再需要 Hook RefreshIcon，而是通过调用模式检测来识别 RefreshIcon 调用链
    HMODULE hSystemTray = GetModuleHandleW(L"SystemTray.dll");
    HMODULE hTaskbarView = GetModuleHandleW(L"Taskbar.View.dll");
    swprintf_s(dbg, L"[InstallHooks] SystemTray.dll=%p Taskbar.View.dll=%p\n",
        hSystemTray, hTaskbarView);
    DebugLog(dbg);

    if (hSystemTray || hTaskbarView) {
        swprintf_s(dbg, L"[InstallHooks] Found target DLL: %s - call pattern detection active\n",
            hSystemTray ? L"SystemTray.dll" : L"Taskbar.View.dll");
        DebugLog(dbg);
    } else {
        DebugLog(L"[InstallHooks] SystemTray/Taskbar.View not loaded yet, call pattern detection will activate when they load\n");
    }

#ifdef _DEBUG
    // 验证 Hook 是否生效：检查函数入口字节是否被修改
    unsigned char* pBytes = (unsigned char*)pGetTimeFormatEx;
    swprintf_s(dbg, L"[InstallHooks] GetTimeFormatEx bytes: %02X %02X %02X %02X %02X\n",
        pBytes[0], pBytes[1], pBytes[2], pBytes[3], pBytes[4]);
    DebugLog(dbg);

    if (pBytes[0] != 0xE9 && pBytes[0] != 0xFF) {
        swprintf_s(dbg, L"[InstallHooks] WARNING: Function not patched! Byte[0]=%02X\n", pBytes[0]);
        DebugLog(dbg);
    }

    // 自测：调用 GetTimeFormatEx 验证返回值
    SYSTEMTIME st; GetLocalTime(&st);
    WCHAR testBuf[64] = {};
    int testRet = GetTimeFormatEx(nullptr, 0, &st, nullptr, testBuf, 64);
    swprintf_s(dbg, L"[InstallHooks] Self-test: ret=%d buf='%s'\n", testRet, testBuf);
    DebugLog(dbg);
#endif

    g_HooksInstalled = true;

    // Win11: 触发时钟刷新
    // 参考 Windhawk 的 ApplySettingsWin11 方法
    // 通过写入然后删除注册表值来触发时钟的 RefreshIcon
    TriggerClockRefresh();

    return true;
}

static void UninstallHooks() {
    if (!g_HooksInstalled) return;
    if (g_hCalendarWinEventHook) {
        UnhookWinEvent(g_hCalendarWinEventHook);
        g_hCalendarWinEventHook = nullptr;
    }
    RemoveClockSubclass();
    ShutdownGdiPlus();
    RemoveMouseHook();
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
    DeleteCriticalSection(&g_threadCallStateCS);
    g_HooksInstalled = false;
}

// ============================================================
// DLL 入口
// ============================================================

static HANDLE g_hInitThread = nullptr;
static DWORD  g_initThreadId = 0;
static volatile LONG g_cleanupComplete = FALSE;

static DWORD WINAPI InitThreadProc(LPVOID lpParam) {
    // 在独立线程中初始化，避免 DllMain 的 Loader Lock 限制
    DebugLog(L"[InitThread] Starting initialization...\n");

    // 1. 打开共享内存
    OpenSharedMemory();

    // 2. 打开/创建命名事件（保留兼容）
    g_hClickEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE, YCJOKER_CLOCK_CLICK_EVENT);
    if (!g_hClickEvent) {
        g_hClickEvent = CreateEventW(nullptr, TRUE, FALSE, YCJOKER_CLOCK_CLICK_EVENT);
    }

    g_hRightClickEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE, YCJOKER_CLOCK_RCLICK_EVENT);
    if (!g_hRightClickEvent) {
        g_hRightClickEvent = CreateEventW(nullptr, TRUE, FALSE, YCJOKER_CLOCK_RCLICK_EVENT);
    }

    // 3. 打开或创建命名信号量，用于兼容旧版点击同步。
    g_hClickSemaphore = OpenSemaphoreW(SEMAPHORE_ALL_ACCESS, FALSE, YCJOKER_CLICK_SEMAPHORE);
    if (!g_hClickSemaphore) {
        g_hClickSemaphore = CreateSemaphoreW(nullptr, 0, 10, YCJOKER_CLICK_SEMAPHORE);
    }
    if (g_hClickSemaphore) {
        DebugLog(L"[InitThread] Click semaphore created/opened OK\n");
    } else {
        WCHAR dbg[256];
        swprintf_s(dbg, L"[InitThread] Click semaphore FAILED: %d\n", GetLastError());
        DebugLog(dbg);
    }

    // 4. 启动管道线程，持续向主程序发送事件消息。
    g_pipeThreadRunning = true;
    g_hPipeThread = CreateThread(nullptr, 0, SendPipeThreadProc, nullptr, 0, nullptr);
    if (g_hPipeThread) {
        DebugLog(L"[InitThread] Pipe thread started\n");
    } else {
        WCHAR dbg[256];
        swprintf_s(dbg, L"[InitThread] Pipe thread FAILED: %d\n", GetLastError());
        DebugLog(dbg);
    }

    // 5. 安装 API Hook
    bool hkOk = InstallHooks();
    WCHAR dbg[256]; swprintf_s(dbg, L"[InitThread] InstallHooks: %s\n", hkOk ? L"OK" : L"FAILED");
    DebugLog(dbg);

    // 6. 安装鼠标钩子
    bool mouseOk = InstallMouseHook();
    swprintf_s(dbg, L"[InitThread] InstallMouseHook: %s\n", mouseOk ? L"OK" : L"FAILED");
    DebugLog(dbg);

    // 如果鼠标钩子安装失败，在消息循环中重试（explorer 可能还没准备好）
    if (!mouseOk) {
        DebugLog(L"[InitThread] Will retry InstallMouseHook in message loop\n");
    }

    // 7. 安装时钟自绘子类化 (Win11)
    bool subclassOk = InstallClockSubclass();
    swprintf_s(dbg, L"[InitThread] InstallClockSubclass: %s\n", subclassOk ? L"OK" : L"SKIPPED");
    DebugLog(dbg);

    DebugLog(L"[InitThread] Initialization complete, entering message loop\n");

    // 创建定时器（使用 Timer Queue，不需要窗口）
    // 注意：在 explorer.exe 中 CreateWindowExW(HWND_MESSAGE) 会 ERROR_ACCESS_DENIED
    HANDLE hTimerQueue = CreateTimerQueue();
    HANDLE hMouseRetryTimer = nullptr;

    DebugLog(L"[InitThread] Calendar WinEvent hook disabled; App uses UI Automation clock bounds\n");

    // 鼠标钩子重试（如果初始安装失败）
    if (!mouseOk) {
        CreateTimerQueueTimer(&hMouseRetryTimer, hTimerQueue, [](PVOID, BOOLEAN fired) {
            static int retryCount = 0;
            if (InstallMouseHook()) {
                DebugLog(L"[InitThread] InstallMouseHook retry succeeded\n");
            } else {
                retryCount++;
                if (retryCount >= 20) {
                    DebugLog(L"[InitThread] InstallMouseHook retry gave up after 20 attempts\n");
                }
            }
        }, nullptr, 500, 500, WT_EXECUTEINTIMERTHREAD);
    }

    // 消息循环（子类化窗口过程需要消息泵）
    while (true) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto exit_loop;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        // 等待消息（子类化窗口过程需要消息泵）
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 100, QS_ALLINPUT);
    }
exit_loop:

    // 清理定时器
    if (hTimerQueue) DeleteTimerQueueEx(hTimerQueue, INVALID_HANDLE_VALUE);

    // 停止管道线程
    g_pipeThreadRunning = false;
    if (g_hPipe) { CloseHandle(g_hPipe); g_hPipe = nullptr; }
    g_pipeConnected = false;
    if (g_hPipeThread) {
        WaitForSingleObject(g_hPipeThread, 2000);
        CloseHandle(g_hPipeThread);
        g_hPipeThread = nullptr;
    }

    UninstallHooks();
    InterlockedExchange(&g_cleanupComplete, TRUE);
    DebugLog(L"[InitThread] Message loop exited\n");
    return 0;
}

extern "C" YCJOKERHOOK_API DWORD WINAPI YcJokerHook_Unload(LPVOID)
{
    if (InterlockedCompareExchange(&g_cleanupComplete, FALSE, FALSE)) {
        FreeLibraryAndExitThread(g_hModule, 0);
        return 0;
    }

    if (!g_hInitThread || !g_initThreadId) {
        return 1;
    }

    bool quitPosted = false;
    for (int attempt = 0; attempt < 100; ++attempt) {
        if (PostThreadMessageW(g_initThreadId, WM_QUIT, 0, 0)) {
            quitPosted = true;
            break;
        }
        Sleep(50);
    }
    if (!quitPosted) return 1;

    if (WaitForSingleObject(g_hInitThread, 10000) != WAIT_OBJECT_0) {
        return 2;
    }

    FreeLibraryAndExitThread(g_hModule, 0);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    switch (ul_reason_for_call) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hModule);
        g_hModule = hModule;
        g_hInitThread = CreateThread(nullptr, 0, InitThreadProc, hModule, 0, &g_initThreadId);
        if (g_hInitThread) {
            // 后台运行
        } else {
            OutputDebugStringW(L"[DllMain] CreateThread FAILED, fallback to direct init\n");
            OpenSharedMemory();
            g_hClickEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE, YCJOKER_CLOCK_CLICK_EVENT);
            if (!g_hClickEvent) {
                g_hClickEvent = CreateEventW(nullptr, TRUE, FALSE, YCJOKER_CLOCK_CLICK_EVENT);
            }
            g_hRightClickEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE, YCJOKER_CLOCK_RCLICK_EVENT);
            if (!g_hRightClickEvent) {
                g_hRightClickEvent = CreateEventW(nullptr, TRUE, FALSE, YCJOKER_CLOCK_RCLICK_EVENT);
            }
            g_hClickSemaphore = OpenSemaphoreW(SEMAPHORE_ALL_ACCESS, FALSE, YCJOKER_CLICK_SEMAPHORE);
            if (!g_hClickSemaphore) {
                g_hClickSemaphore = CreateSemaphoreW(nullptr, 0, 10, YCJOKER_CLICK_SEMAPHORE);
            }
            InstallHooks();
            InstallMouseHook();
        }
        break;

    case DLL_PROCESS_DETACH:
        UninstallHooks();
        PostThreadMessageW(g_initThreadId, WM_QUIT, 0, 0);
        if (g_hClickEvent) { CloseHandle(g_hClickEvent); g_hClickEvent = nullptr; }
        if (g_hRightClickEvent) { CloseHandle(g_hRightClickEvent); g_hRightClickEvent = nullptr; }
        if (g_hClickSemaphore) { CloseHandle(g_hClickSemaphore); g_hClickSemaphore = nullptr; }
        CloseSharedMemory();
        if (g_hInitThread) { CloseHandle(g_hInitThread); g_hInitThread = nullptr; }
        break;
    }
    return TRUE;
}

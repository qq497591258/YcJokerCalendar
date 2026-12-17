#include "core/AppCore.h"

#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>

bool IsStartupLaunchFromCommandLine()
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc <= 1) {
        if (argv) {
            LocalFree(argv);
        }
        return false;
    }

    for (int i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], L"--autostart") == 0) {
            LocalFree(argv);
            return true;
        }
    }

    LocalFree(argv);
    return false;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    const bool startHidden = IsStartupLaunchFromCommandLine();
    // 单实例检测
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"YcJokerCalendar_Instance_Check");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (startHidden) return 0;
        // 显示请求由 AppCore 的消息窗口处理。
        HWND existingWnd = FindWindowExW(HWND_MESSAGE, nullptr, L"YcJokerMsgWnd", L"YcJokerMsgWnd");
        if (existingWnd) {
            // 发送自定义消息让已有实例显示窗口
            static UINT WM_YCJOKER_SHOW = RegisterWindowMessageW(L"YcJokerCalendar_ShowWindow");
            if (WM_YCJOKER_SHOW) {
                DWORD processId = 0;
                GetWindowThreadProcessId(existingWnd, &processId);
                if (processId) AllowSetForegroundWindow(processId);
                PostMessageW(existingWnd, WM_YCJOKER_SHOW, 0, 0);
            }
        }
        return 0;
    }

    // 初始化 COM（duilib 需要）
    CoInitialize(nullptr);

    // 初始化公共控件
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(icex);
    icex.dwICC = ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_COOL_CLASSES;
    InitCommonControlsEx(&icex);

    // 初始化核心
    AppCore core;
    if (!core.initialize()) {
        CoUninitialize();
        return -1;
    }

    // 运行消息循环
    core.run(startHidden);

    CoUninitialize();
    return 0;
}

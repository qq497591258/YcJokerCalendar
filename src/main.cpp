#include "core/AppCore.h"

#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    // 单实例检测
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"YcJokerCalendar_Instance_Check");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // 已有实例运行，尝试激活它
        HWND existingWnd = FindWindow(L"YcJokerCalendarMainWnd", nullptr);
        if (existingWnd) {
            // 发送自定义消息让已有实例显示窗口
            static UINT WM_YCJOKER_SHOW = RegisterWindowMessageW(L"YcJokerCalendar_ShowWindow");
            if (WM_YCJOKER_SHOW) {
                PostMessage(existingWnd, WM_YCJOKER_SHOW, 0, 0);
            }
            SetForegroundWindow(existingWnd);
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
    core.run();

    CoUninitialize();
    return 0;
}

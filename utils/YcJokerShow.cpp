/**
 * YcJokerShow.cpp - 外部触发日历窗口显示的命令行工具
 *
 * 用法: YcJokerShow.exe
 *
 * 通过命名事件通知 YcJokerCalendar App 显示窗口。
 * 这是为了解决向日葵远程控制 GVINPUT 驱动破坏所有输入 API 的问题。
 */

#include <windows.h>
#include <stdio.h>

// 命名事件（与 YcJokerHook.h 一致）
#define YCJOKER_SHOW_WINDOW_EVENT  L"YcJokerShowWindow"

int main()
{
    // 打开或创建命名事件
    HANDLE hEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE, YCJOKER_SHOW_WINDOW_EVENT);
    if (!hEvent) {
        // 事件不存在，说明 App 没有运行
        wprintf(L"Error: Cannot open YcJokerShowWindow event (err=%lu)\n", GetLastError());
        wprintf(L"Is YcJokerCalendar running?\n");
        return 1;
    }

    // 触发事件
    SetEvent(hEvent);
    wprintf(L"OK: Show window event triggered.\n");

    CloseHandle(hEvent);
    return 0;
}

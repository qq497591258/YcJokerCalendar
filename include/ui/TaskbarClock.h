#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include "utils/ClockClick.h"

// 在应用 UI 线程绘制时钟。窗口不参与鼠标命中，也不改变系统的区域格式。
class TaskbarClock {
public:
    struct Source : ClockClick::Target {
        std::wstring nativeText;
        SYSTEMTIME sampledAt{};
    };
    ~TaskbarClock();
    void configure(const std::wstring& time, const std::wstring& date);
    void refresh(const std::vector<Source>& targets);
    void clear();

private:
    struct Overlay {
        HWND hwnd;
        COLORREF left = CLR_INVALID;
        COLORREF right = CLR_INVALID;
        bool hovered = false;
    };
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void paint(HWND hwnd, HDC dc) const;
    std::vector<Overlay> windows;
    std::wstring timeTemplate, dateTemplate, timeText, dateText;
    SYSTEMTIME last{};
    bool light = true;
};

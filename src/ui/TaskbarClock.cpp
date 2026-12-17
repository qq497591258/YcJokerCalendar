#include "ui/TaskbarClock.h"
#include "utils/DateTimeFormatter.h"
#include <algorithm>
#include <utility>

namespace {
constexpr wchar_t clockClass[] = L"YcJokerFormattedClock";

bool lightTaskbar() {
    DWORD value = 0;
    DWORD size = sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size);
    return value != 0;
}

// 只读时钟外侧、同一任务栏内的背景像素。避开顶部边框和图标中心。
COLORREF sampleEdge(HDC screen, const TaskbarClock::Source& source, LONG x) {
    const RECT& r = source.rect;
    const POINT pt{x, r.top + (r.bottom - r.top) / 12};
    if (!screen || !PtInRect(&source.taskbarBounds, pt) ||
        GetAncestor(WindowFromPoint(pt), GA_ROOT) != source.taskbar) return CLR_INVALID;
    return GetPixel(screen, pt.x, pt.y);
}

void paintBackground(HDC dc, RECT rc, COLORREF left, COLORREF right, bool hovered) {
    auto vertex = [](LONG x, LONG y, COLORREF color) {
        return TRIVERTEX{x, y, static_cast<COLOR16>(GetRValue(color) * 257),
                         static_cast<COLOR16>(GetGValue(color) * 257),
                         static_cast<COLOR16>(GetBValue(color) * 257), 0};
    };
    TRIVERTEX corners[] = {vertex(rc.left, rc.top, left), vertex(rc.right, rc.bottom, right)};
    GRADIENT_RECT fill{0, 1};
    GradientFill(dc, corners, 2, &fill, 1, GRADIENT_FILL_RECT_H);
    if (hovered) {
        auto tint = [](int a, int b) { return (a + b) * 2 / 5 + 51; };
        SetDCBrushColor(dc, RGB(tint(GetRValue(left), GetRValue(right)),
                                tint(GetGValue(left), GetGValue(right)),
                                tint(GetBValue(left), GetBValue(right))));
        const auto brush = SelectObject(dc, GetStockObject(DC_BRUSH));
        const auto pen = SelectObject(dc, GetStockObject(NULL_PEN));
        RoundRect(dc, 1, 2, rc.right - 1, rc.bottom - 2, 9, 9);
        SelectObject(dc, pen);
        SelectObject(dc, brush);
    }
}

// 日期过长时先在空格处换行（如日期和星期之间），再按实际像素宽度缩小字号。
void drawLine(HDC dc, RECT area, const std::wstring& text, int pixels) {
    if (text.empty()) return;
    for (int size = pixels; size >= 8; --size) {
        HFONT font = CreateFontW(-size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
        HGDIOBJ old = SelectObject(dc, font);
        SIZE extent{};
        GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &extent);
        const bool fits = extent.cx <= area.right - area.left && extent.cy <= area.bottom - area.top;
        if (fits || size == 8) {
            DrawTextW(dc, text.c_str(), -1, &area, DT_NOPREFIX | DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
        }
        SelectObject(dc, old);
        DeleteObject(font);
        if (fits) break;
    }
}
}

TaskbarClock::~TaskbarClock() { clear(); }

void TaskbarClock::clear() {
    for (const auto& overlay : windows) DestroyWindow(overlay.hwnd);
    windows.clear();
}

void TaskbarClock::configure(const std::wstring& time, const std::wstring& date) {
    timeTemplate = time;
    dateTemplate = date;
    last = {};
}

void TaskbarClock::refresh(const std::vector<Source>& targets) {
    if (targets.empty()) {
        clear();
        return;
    }
    SYSTEMTIME now;
    GetLocalTime(&now);
    const auto format = [](const std::wstring& tmpl, const SYSTEMTIME& at) {
        return DateTimeFormatter::format(tmpl, at.wYear, at.wMonth, at.wDay, at.wHour, at.wMinute, at.wSecond);
    };
    const bool resample = last.wSecond != now.wSecond;
    bool changed = false;
    if (last.wYear != now.wYear || last.wMonth != now.wMonth || last.wDay != now.wDay ||
        last.wHour != now.wHour || last.wMinute != now.wMinute || last.wSecond != now.wSecond) {
        last = now;
        auto time = format(timeTemplate, now);
        auto date = format(dateTemplate, now);
        const bool newLight = lightTaskbar();
        changed = time != timeText || date != dateText || light != newLight;
        timeText = std::move(time);
        dateText = std::move(date);
        light = newLight;
    }
    if (timeText.empty() && dateText.empty()) {
        clear();
        return;
    }

    // UIA 返回物理屏幕坐标。仅在定位本组件时切换 DPI 上下文。
    const auto previousDpi = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    size_t used = 0;
    for (const auto& target : targets) {
        RECT bounds{};
        // 同样的模板不再覆盖系统时钟，保留 Windows 的透明材质、分隔线和悬停效果。
        // 按采集时刻比较，避免跨分钟时 UIA 的刷新延迟造成闪烁。
        if (!target.nativeText.empty() && target.sampledAt.wYear &&
            target.nativeText == format(timeTemplate, target.sampledAt) + L"\n" + format(dateTemplate, target.sampledAt)) {
            continue;
        }
        RECT r = target.rect;
        if (r.top == target.taskbarBounds.top) ++r.top; // 露出系统任务栏的顶部分隔线
        if (IsRectEmpty(&r)) continue;
        const POINT center{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        if (!GetWindowRect(target.taskbar, &bounds) || !target.usable(target.taskbar, bounds, GetTickCount64()) ||
            GetAncestor(WindowFromPoint(center), GA_ROOT) != target.taskbar) continue;
        if (used == windows.size()) {
            WNDCLASSW wc{};
            wc.lpfnWndProc = windowProc;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpszClassName = clockClass;
            if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) continue;
            HWND window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                clockClass, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, this);
            if (!window) continue;
            SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
            windows.push_back({window});
        }
        auto& overlay = windows[used++];
        HWND window = overlay.hwnd;
        RECT old{};
        GetWindowRect(window, &old);
        const bool moved = !EqualRect(&old, &r);
        bool repaint = moved || changed;
        if (moved || resample || changed) {
            HDC screen = GetDC(nullptr);
            COLORREF left = sampleEdge(screen, target, r.left - 2);
            COLORREF right = sampleEdge(screen, target, r.right + 1);
            if (screen) ReleaseDC(nullptr, screen);
            if (left == CLR_INVALID) left = right;
            if (left == CLR_INVALID) {
                left = light ? RGB(237, 243, 251) : RGB(33, 37, 44);
            }
            if (right == CLR_INVALID) right = left;
            repaint |= left != overlay.left || right != overlay.right;
            overlay.left = left;
            overlay.right = right;
        }
        POINT cursor{};
        const bool hovered = GetCursorPos(&cursor) && PtInRect(&r, cursor) &&
                             GetAncestor(WindowFromPoint(cursor), GA_ROOT) == target.taskbar;
        repaint |= hovered != overlay.hovered;
        overlay.hovered = hovered;
        // Explorer 激活任务栏时会改变同一置顶组内的顺序，不能等到下一分钟才修正。
        bool behindTaskbar = false;
        for (HWND above = GetWindow(window, GW_HWNDPREV); above; above = GetWindow(above, GW_HWNDPREV)) {
            if (above == target.taskbar) {
                behindTaskbar = true;
                break;
            }
        }
        if (moved || behindTaskbar || !IsWindowVisible(window)) {
            SetWindowPos(window, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
            repaint = true;
        }
        if (changed || moved) SetWindowTextW(window, (timeText + L"\n" + dateText).c_str());
        if (repaint) {
            InvalidateRect(window, nullptr, FALSE);
        }
    }
    while (windows.size() > used) {
        DestroyWindow(windows.back().hwnd);
        windows.pop_back();
    }
    if (previousDpi) SetThreadDpiAwarenessContext(previousDpi);
}

LRESULT CALLBACK TaskbarClock::windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    if (msg == WM_CLOSE) return 0; // 生命周期由 refresh / clear 管理。
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        auto* clock = reinterpret_cast<TaskbarClock*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (clock) clock->paint(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void TaskbarClock::paint(HWND hwnd, HDC dc) const {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    auto it = std::find_if(windows.begin(), windows.end(), [hwnd](const Overlay& entry) {
        return entry.hwnd == hwnd;
    });
    if (it == windows.end()) return;
    paintBackground(dc, rc, it->left, it->right, it->hovered);
    const auto luma = [](COLORREF c) { return 3 * GetRValue(c) + 6 * GetGValue(c) + GetBValue(c); };
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, luma(it->left) + luma(it->right) > 2560 ? RGB(21, 32, 47) : RGB(245, 248, 253));
    const int pixels = MulDiv(12, GetDpiForWindow(hwnd), 96);
    InflateRect(&rc, -2, -1);
    std::vector<std::wstring> rows;
    for (const auto* text : {&timeText, &dateText}) {
        size_t begin = 0;
        while (begin < text->size()) {
            size_t end = text->find_first_of(L"\r\n", begin);
            if (end != begin) rows.push_back(text->substr(begin, end - begin));
            if (end == std::wstring::npos) break;
            begin = end + 1;
        }
    }
    if (rows.empty()) return;
    const int width = rc.right - rc.left;
    if (rows.size() <= 2 && !dateText.empty() && rows.back() == dateText) {
        HFONT font = CreateFontW(-pixels, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
        auto old = SelectObject(dc, font);
        SIZE extent{};
        GetTextExtentPoint32W(dc, dateText.c_str(), static_cast<int>(dateText.size()), &extent);
        SelectObject(dc, old);
        DeleteObject(font);
        const size_t split = dateText.rfind(L' ');
        if (extent.cx > width && split != std::wstring::npos && split && split + 1 < dateText.size()) {
            rows.back() = dateText.substr(0, split);
            rows.push_back(dateText.substr(split + 1));
        }
    }
    const int count = static_cast<int>(rows.size());
    for (int i = 0; i < count; ++i) {
        RECT area = rc;
        area.top += (rc.bottom - rc.top) * i / count;
        area.bottom = rc.top + (rc.bottom - rc.top) * (i + 1) / count;
        drawLine(dc, area, rows[i], pixels);
    }
}

#pragma once

#include <windows.h>
#include <cstdlib>

// 仅由鼠标消息线程访问。命中测试决定是否接管按下，不能重新决定抬起归属。
class ClockClick {
public:
    struct Target {
        HWND taskbar = nullptr;
        RECT rect{};
        RECT taskbarBounds{};
        ULONGLONG measuredAt = 0;

        // 以最后一次成功测量为准；点击和查询失败都不能延长有效期。
        bool usable(HWND root, const RECT& bounds, ULONGLONG now) const {
            constexpr ULONGLONG maxAgeMs = 8000;
            return root && root == taskbar && EqualRect(&bounds, &taskbarBounds) &&
                   now - measuredAt < maxAgeMs && !IsRectEmpty(&rect);
        }
    };
    enum class Result { Pass, Consume, Toggle, Menu, Dismiss };

    HWND capturedTaskbar(bool right) const { return presses[right].target.taskbar; }
    bool captured(bool right) const { return capturedTaskbar(right) != nullptr; }

    // 定位过期时仅保护同一点正在进行的连点。不能凭旧位置开始一次新操作。
    bool canContinue(bool right, HWND root, POINT pt, bool menu, DWORD now) const {
        return !menu && root && root == lastBar && lastButton == int(right) &&
               now - lastUp <= 600 && PtInRect(&lastTarget.rect, pt) &&
               std::abs(pt.x - anchor.x) <= 4 && std::abs(pt.y - anchor.y) <= 4;
    }

    Target continuation(const RECT& bounds, ULONGLONG now) const {
        // 即使一直连点，也不能无限延长未确认的区域。
        if (!EqualRect(&bounds, &lastTarget.taskbarBounds) || now - lastTarget.measuredAt >= 15000) return {};
        return lastTarget;
    }

    Result down(bool right, HWND root, POINT pt, Target target, bool menu, DWORD now) {
        auto& press = presses[right];
        press = {};
        if (!root || root != target.taskbar || !PtInRect(&target.rect, pt)) return Result::Pass;
        press.target = target;
        press.point = pt;
        press.menu = menu;
        press.repeat = lastButton == int(right) && lastBar == target.taskbar && now - lastUp < 180;
        return Result::Consume;
    }

    // 每次有效抬起都更新连点间隔，避免长串连点周期性触发。
    Result up(bool right, HWND root, POINT pt, bool menu, DWORD now) {
        const auto press = presses[right];
        presses[right] = {};
        if (!press.target.taskbar) return Result::Pass;
        if (root != press.target.taskbar || !PtInRect(&press.target.rect, pt)) return Result::Consume;
        // 只有新的有效测量才能更新连点锚点，防止鼠标逐步移到其他按钮。
        if (lastTarget.measuredAt != press.target.measuredAt || lastBar != root ||
            lastButton != int(right) || now - lastUp > 600 || !PtInRect(&press.target.rect, anchor)) {
            anchor = press.point;
        }
        lastTarget = menu ? Target{} : press.target;
        lastButton = int(right);
        lastBar = root;
        lastUp = now;
        if (press.repeat || menu != press.menu) return Result::Consume;
        if (menu) return Result::Dismiss;
        return right ? Result::Menu : Result::Toggle;
    }

private:
    struct Press {
        Target target;
        POINT point{};
        bool menu = false;
        bool repeat = false;
    } presses[2]{};
    Target lastTarget;
    POINT anchor{};
    HWND lastBar = nullptr;
    int lastButton = -1;
    DWORD lastUp = 0;
};

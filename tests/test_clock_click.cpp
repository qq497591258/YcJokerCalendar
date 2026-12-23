#include "utils/ClockClick.h"
#include "utils/ClockDiagnosticQueue.h"
#include <cstdio>
#include <initializer_list>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main() {
    using R = ClockClick::Result;
    const auto bar = reinterpret_cast<HWND>(1);
    const auto second = reinterpret_cast<HWND>(2);
    const auto popup = reinterpret_cast<HWND>(3);
    const ClockClick::Target clock{bar, {100, 0, 178, 48}};
    const ClockClick::Target other{second, {-78, 0, 0, 48}};
    const POINT pt{135, 22};
    // 验证诊断队列满时丢弃、按顺序读取、索引回绕，并能继续记录。
    ClockDiagnosticQueue<int, 2> queue;
    int record = 0;
    CHECK(!queue.pop(record));
    CHECK(queue.push(1) && queue.push(2));
    CHECK(!queue.push(3) && queue.takeDropped() == 1 && queue.takeDropped() == 0);
    CHECK(queue.pop(record) && record == 1);
    CHECK(queue.push(4));
    CHECK(queue.pop(record) && record == 2);
    CHECK(queue.pop(record) && record == 4 && !queue.pop(record));

    ClockClick input;
    CHECK(!input.capturedTaskbar(false));
    CHECK(input.down(false, bar, pt, clock, false, 1) == R::Consume);
    CHECK(input.capturedTaskbar(false) == bar && !input.capturedTaskbar(true));
    CHECK(input.up(false, popup, pt, false, 2) == R::Consume);
    CHECK(!input.capturedTaskbar(false));

    // 连点跨过计时器回绕，每一对消息都接管，但只触发一次。
    DWORD t = MAXDWORD - 500;
    for (int i = 0; i < 1000; ++i, t += 75) {
        CHECK(input.down(false, bar, pt, clock, false, t) == R::Consume);
        CHECK(input.up(false, bar, pt, false, t + 30) == (i == 0 ? R::Toggle : R::Consume));
    }
    t += 200;
    CHECK(input.down(false, bar, pt, clock, false, t) == R::Consume);
    CHECK(input.up(false, bar, pt, false, t + 10) == R::Toggle);
    CHECK(input.up(false, bar, pt, false, t + 11) == R::Pass);

    // 复现双屏日志中的两次主屏定位丢失：上次查询已过去 2 秒，随后缺失 3550 / 2407 ms。
    const RECT bounds{0, 0, 200, 48};
    for (DWORD gap : {3550u, 2407u}) {
        const ClockClick::Target cached{bar, clock.rect, bounds, 10000};
        ClockClick burst;
        for (DWORD elapsed = 0; elapsed < gap; elapsed += 75) {
            const DWORD now = 12000 + elapsed;
            CHECK(cached.usable(bar, bounds, now));
            CHECK(burst.down(false, bar, pt, cached, false, now) == R::Consume);
            CHECK(burst.up(false, bar, pt, false, now + 30) == (elapsed ? R::Consume : R::Toggle));
        }
        CHECK(!cached.usable(bar, bounds, 18000));
        CHECK(!cached.usable(second, bounds, 12500));
        CHECK(!cached.usable(bar, {0, 0, 180, 48}, 12500));
        CHECK(burst.down(false, bar, pt, {}, false, 18001) == R::Pass);
        CHECK(burst.up(false, bar, pt, false, 18030) == R::Pass);
    }

    // 13:08 现场：约 7.6 秒没有新测量，上一次成功查询还要早约 2 秒。
    ClockClick sequence;
    const ClockClick::Target known{bar, clock.rect, bounds, 10000};
    for (DWORD now = 12000; now < 19700; now += 380) {
        auto target = known;
        if (!known.usable(bar, bounds, now)) {
            CHECK(sequence.canContinue(false, bar, pt, false, now));
            target = sequence.continuation(bounds, now);
        }
        CHECK(sequence.down(false, bar, pt, target, false, now) == R::Consume);
        CHECK(sequence.up(false, bar, pt, false, now + 40) == R::Toggle);
    }
    CHECK(!sequence.canContinue(false, second, pt, false, 19700));
    CHECK(!sequence.canContinue(false, bar, {140, 22}, false, 19700));
    CHECK(!sequence.canContinue(false, bar, pt, true, 19700));
    CHECK(!sequence.canContinue(true, bar, pt, false, 19700));
    CHECK(!sequence.canContinue(false, bar, pt, false, 20600));
    CHECK(!sequence.continuation({0, 0, 210, 48}, 19700).taskbar);
    CHECK(!sequence.continuation(bounds, 25000).taskbar);

    // 相邻系统按钮、菜单项和从外部拖入的手势不接管。
    for (POINT p : {POINT{99, 22}, POINT{178, 22}, POINT{130, 48}}) {
        CHECK(input.down(false, bar, p, clock, false, t + 400) == R::Pass);
        CHECK(input.up(false, bar, pt, false, t + 410) == R::Pass);
    }
    CHECK(input.down(true, bar, pt, clock, false, t + 450) == R::Consume);
    CHECK(input.up(true, bar, pt, false, t + 460) == R::Menu);
    CHECK(input.down(false, popup, pt, {}, true, t + 480) == R::Pass);
    CHECK(input.up(false, popup, pt, true, t + 490) == R::Pass);
    CHECK(input.down(false, bar, pt, clock, true, t + 500) == R::Consume);
    CHECK(input.up(false, bar, pt, true, t + 520) == R::Dismiss);
    CHECK(input.down(false, bar, pt, clock, false, t + 710) == R::Consume);
    CHECK(input.up(false, bar, pt, false, t + 720) == R::Toggle);

    // 跨屏不合并；拖出、遮挡、关闭接管时仍处理原按键的抬起，但取消动作。
    CHECK(input.down(false, second, {-40, 22}, other, false, t + 730) == R::Consume);
    CHECK(input.up(false, second, {-40, 22}, false, t + 740) == R::Toggle);
    CHECK(input.down(false, bar, pt, clock, false, t + 750) == R::Consume);
    CHECK(input.up(false, bar, {99, 22}, false, t + 760) == R::Consume);
    CHECK(input.down(false, bar, pt, clock, false, t + 770) == R::Consume);
    CHECK(input.up(false, popup, pt, false, t + 780) == R::Consume);
    CHECK(input.down(false, bar, pt, clock, false, t + 790) == R::Consume);
    CHECK(input.up(false, nullptr, pt, false, t + 800) == R::Consume);
    CHECK(!input.captured(false));
    return 0;
}

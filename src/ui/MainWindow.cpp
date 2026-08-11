#include "ui/MainWindow.h"
#include "ui/CalendarControl.h"
#include "ui/DateTimeBar.h"
#include "ui/EventDialog.h"
#include "core/SettingsManager.h"
#include "database/EventDao.h"
#include "database/DatabaseManager.h"
#include "models/Event.h"
#include "utils/DateTimeFormatter.h"

#include <sqlite3.h>
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <chrono>
#include <sstream>

#pragma comment(lib, "dwmapi.lib")

namespace {

std::wstring toDateKey(int year, int month, int day)
{
    wchar_t key[16] = {};
    swprintf_s(key, L"%04d-%02d-%02d", year, month, day);
    return key;
}

std::wstring splitPipeText(const std::wstring& text, const wchar_t* prefix = L"")
{
    if (text.empty()) return L"";
    std::wstringstream out;
    size_t start = 0;
    size_t pos = 0;
    bool first = true;
    while (true) {
        pos = text.find(L"|", start);
        const std::wstring item = text.substr(start, (pos == std::wstring::npos) ? std::wstring::npos : pos - start);
        if (!item.empty()) {
            if (!first) {
                out << L"\r\n";
            }
            out << prefix << item;
            first = false;
        }
        if (pos == std::wstring::npos) break;
        start = pos + 1;
    }
    return out.str();
}

std::wstring formatSectionHeader(const std::wstring& title)
{
    return L"\r\n【" + title + L"】\r\n";
}

void appendField(std::wstringstream& out, const std::wstring& label, const std::wstring& value, bool lineBreak = true)
{
    if (value.empty()) return;
    out << label << value;
    if (lineBreak) out << L"\r\n";
}

std::wstring buildLunarInfoFromCache(int year, int month, int day, bool compactMode)
{
    sqlite3* db = DatabaseManager::instance().getDatabase();
    if (!db) return L"";

    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT ynian, yyue, yri, nyue, nri, ganzhinian, ganzhiyue, ganzhiri, xingqi, yi, ji, "
        "jieri, shengxiao, xingzuo, xiangchong, jijie, nianwuxing, yuewuxing, riwuxing, xingxiu, "
        "liuyao, shiershen, rulueri, yisilan, pengzu, taishen, jieqi, jieqimsg "
        "FROM lunar_info_cache WHERE date_key = ?";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return L"";
    }

    const auto dateKey = toDateKey(year, month, day);
    sqlite3_bind_text16(stmt, 1, dateKey.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return L"";
    }

    const auto textOrEmpty = [stmt](int col) -> std::wstring {
        const wchar_t* text = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, col));
        return text ? text : L"";
    };

    const std::wstring ynian = textOrEmpty(0);
    const std::wstring yyue = textOrEmpty(1);
    const std::wstring yri = textOrEmpty(2);
    const std::wstring nyue = textOrEmpty(3);
    const std::wstring nri = textOrEmpty(4);
    const std::wstring ganzhinian = textOrEmpty(5);
    const std::wstring ganzhiyue = textOrEmpty(6);
    const std::wstring ganzhiri = textOrEmpty(7);
    const std::wstring xingqi = textOrEmpty(8);
    const std::wstring yi = textOrEmpty(9);
    const std::wstring ji = textOrEmpty(10);
    const std::wstring jieri = textOrEmpty(11);
    const std::wstring shengxiao = textOrEmpty(12);
    const std::wstring xingzuo = textOrEmpty(13);
    const std::wstring xiangchong = textOrEmpty(14);
    const std::wstring jijie = textOrEmpty(15);
    const std::wstring nianwuxing = textOrEmpty(16);
    const std::wstring yuewuxing = textOrEmpty(17);
    const std::wstring riwuxing = textOrEmpty(18);
    const std::wstring xingxiu = textOrEmpty(19);
    const std::wstring liuyao = textOrEmpty(20);
    const std::wstring shiershen = textOrEmpty(21);
    const std::wstring rulueri = textOrEmpty(22);
    const std::wstring yisilan = textOrEmpty(23);
    const std::wstring pengzu = textOrEmpty(24);
    const std::wstring taishen = textOrEmpty(25);
    const std::wstring jieqi = textOrEmpty(26);
    const std::wstring jieqimsg = textOrEmpty(27);

    sqlite3_finalize(stmt);

    const std::wstring dateLine = L"【日期】" + dateKey;
    const std::wstring lunarLine = (nyue.empty() && nri.empty()) ? L"" : (nyue + nri);
    const std::wstring ganzhiLine = (ganzhinian.empty() && ganzhiyue.empty() && ganzhiri.empty())
        ? L"" : (ganzhinian + L" " + ganzhiyue + L" " + ganzhiri);
    const std::wstring yiText = splitPipeText(yi, L"  • ");
    const std::wstring jiText = splitPipeText(ji, L"  • ");
    const std::wstring jieriText = splitPipeText(jieri, L"  • ");
    const std::wstring xingqiText = xingqi;
    const std::wstring xingzuoText = shengxiao.empty() ? xingzuo : (shengxiao + L"（" + xingzuo + L"）");
    const std::wstring wuxingText = (nianwuxing.empty() && yuewuxing.empty() && riwuxing.empty())
        ? L"" : (L"年" + nianwuxing + L" · 月" + yuewuxing + L" · 日" + riwuxing);

    std::wstringstream out;
    out << dateLine << L"\r\n";
    if (!xingqiText.empty()) {
        out << L"星期：" << xingqiText << L"\r\n";
    }
    if (!xingzuoText.empty()) {
        out << L"生肖/星座：" << xingzuoText << L"\r\n";
    }

    if (compactMode) {
        out << formatSectionHeader(L"核心信息");
        appendField(out, L"农历：", lunarLine);
        if (!ganzhiLine.empty()) {
            out << L"干支：" << ganzhiLine << L"\r\n";
        }
        if (!jieqi.empty()) appendField(out, L"节气：", jieqi);
        if (!yiText.empty()) {
            appendField(out, L"宜：", yiText.empty() ? L"暂无" : L"\r\n" + yiText, false);
            out << L"\r\n";
        }
        if (!jiText.empty()) {
            appendField(out, L"忌：", jiText.empty() ? L"暂无" : L"\r\n" + jiText, false);
            out << L"\r\n";
        }
        if (!jieriText.empty()) {
            out << formatSectionHeader(L"节日");
            out << jieriText << L"\r\n";
        }
    } else {
        out << formatSectionHeader(L"干支历法");
        appendField(out, L"公历：", ynian + L"-" + yyue + L"-" + yri);
        appendField(out, L"农历：", lunarLine);
        appendField(out, L"干支：", ganzhiLine);
        if (!jijie.empty()) appendField(out, L"季节：", jijie);
        if (!wuxingText.empty()) appendField(out, L"五行：", wuxingText);
        if (!taishen.empty()) appendField(out, L"胎神方位：", taishen);

        out << formatSectionHeader(L"节气信息");
        appendField(out, L"节气：", jieqi);
        appendField(out, L"节气说明：", jieqimsg, false);
        if (!jieqimsg.empty()) out << L"\r\n";

        if (!jieriText.empty()) {
            out << formatSectionHeader(L"节日");
            out << jieriText << L"\r\n";
        }

        out << formatSectionHeader(L"黄历宜忌");
        appendField(out, L"宜：", yiText.empty() ? L"暂无" : L"\r\n" + yiText, false);
        out << L"\r\n";
        appendField(out, L"忌：", jiText.empty() ? L"暂无" : L"\r\n" + jiText, false);

        out << formatSectionHeader(L"星象与术数");
        appendField(out, L"星宿：", xingxiu);
        if (!liuyao.empty() || !shiershen.empty()) appendField(out, L"六曜/十二神：", liuyao + L" / " + shiershen);
        if (!xiangchong.empty()) appendField(out, L"冲煞：", xiangchong);
        if (!pengzu.empty()) appendField(out, L"彭祖：", pengzu);
        if (!rulueri.empty()) appendField(out, L"儒略日：", rulueri);
        if (!yisilan.empty()) appendField(out, L"伊斯兰历：", yisilan);
    }

    return out.str();
}

} // namespace

// Win10 SetWindowCompositionAttribute (Acrylic blur)
struct ACCENTPOLICY {
    int nAccentState;
    int nFlags;
    int nColor;
    int nAnimationId;
};
struct WINCOMPATTRDATA {
    int nAttribute;
    PVOID pData;
    ULONG ulDataSize;
};

static void EnableAcrylicBlur(HWND hwnd)
{
    // 方法1: SetWindowCompositionAttribute - ACCENT_ENABLE_BLURBEHIND
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        auto pSetWindowCompositionAttribute = reinterpret_cast<BOOL(WINAPI*)(HWND, WINCOMPATTRDATA*)>(
            GetProcAddress(hUser32, "SetWindowCompositionAttribute"));
        if (pSetWindowCompositionAttribute) {
            ACCENTPOLICY policy = {};
            policy.nAccentState = 4; // ACCENT_ENABLE_ACRYLICBLURBEHIND
            policy.nFlags = 0;
            policy.nColor = 0x01000000; // 透明，让 layered window 的 alpha 控制
            WINCOMPATTRDATA data = {};
            data.nAttribute = 19; // WCA_ACCENT_POLICY
            data.pData = &policy;
            data.ulDataSize = sizeof(policy);
            BOOL result = pSetWindowCompositionAttribute(hwnd, &data);
            wchar_t dbg[128];
            swprintf_s(dbg, 128, L"[Acrylic] BLURBEHIND result=%d\n", result);
            OutputDebugStringW(dbg);
            return;
        }
        OutputDebugStringW(L"[Acrylic] SetWindowCompositionAttribute not found\n");
    }
}

MainWindow* MainWindow::s_instance = nullptr;

MainWindow::MainWindow(SettingsManager *settings)
    : m_settings(settings)
    , m_currentTheme(L"light")
{
    s_instance = this;

    // 获取当前日期
    SYSTEMTIME st;
    GetLocalTime(&st);
    m_selectedYear = st.wYear;
    m_selectedMonth = st.wMonth;
    m_selectedDay = st.wDay;
}

MainWindow::~MainWindow()
{
    if (m_timeTimerId) {
        KillTimer(GetHWND(), m_timeTimerId);
    }
    s_instance = nullptr;
}

DuiLib::CDuiString MainWindow::GetSkinFolder()
{
    return L"skin\\";
}

DuiLib::CDuiString MainWindow::GetSkinFile()
{
    return L"main.xml";
}

LPCTSTR MainWindow::GetWindowClassName() const
{
    return L"YcJokerCalendarMainWnd";
}

DuiLib::CControlUI* MainWindow::CreateControl(LPCTSTR pstrClass)
{
    if (_tcsicmp(pstrClass, L"CalendarControl") == 0) {
        return new CalendarControl();
    }
    return nullptr;
}

void MainWindow::InitWindow()
{
    // 启用 layered 模式以支持 alpha 通道（实现半透明效果）
    m_PaintManager.SetLayered(true);
    m_PaintManager.SetLayeredOpacity(255);

    // 获取控件指针
    m_pTimeLabel = static_cast<DuiLib::CLabelUI*>(m_PaintManager.FindControl(L"TimeLabel"));
    m_pDateLabel = static_cast<DuiLib::CLabelUI*>(m_PaintManager.FindControl(L"DateLabel"));
    m_pLunarLabel = static_cast<DuiLib::CLabelUI*>(m_PaintManager.FindControl(L"LunarLabel"));
    m_pMonthYearButton = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"MonthYearButton"));
    m_pCalendarGridArea = static_cast<DuiLib::CContainerUI*>(m_PaintManager.FindControl(L"CalendarGridArea"));
    m_pMonthPicker = static_cast<DuiLib::CContainerUI*>(m_PaintManager.FindControl(L"MonthPicker"));
    m_pYearPicker = static_cast<DuiLib::CContainerUI*>(m_PaintManager.FindControl(L"YearPicker"));
    m_pPrevMonthBtn = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"PrevMonth"));
    m_pNextMonthBtn = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"NextMonth"));
    m_pTodayBtn = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"TodayButton"));
    m_pAddEventBtn = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"AddEventBtn"));
    m_pCalendarAddEventBtn = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(L"CalendarAddEventBtn"));
    m_pEventDateLabel = static_cast<DuiLib::CLabelUI*>(m_PaintManager.FindControl(L"EventDateLabel"));
    m_pEventListContent = static_cast<DuiLib::CRichEditUI*>(m_PaintManager.FindControl(L"EventListContent"));
    m_pNoteEdit = static_cast<DuiLib::CRichEditUI*>(m_PaintManager.FindControl(L"NoteEdit"));
    m_pLunarInfoContent = static_cast<DuiLib::CRichEditUI*>(m_PaintManager.FindControl(L"LunarInfoContent"));

    // 初始化显示
    updateDateTimeDisplay();
    updateCalendarDisplay();
    updateEventList();
    updateNoteContent();
    updateLunarInfoPanel();

    // 启动时间更新定时器（每秒）
    m_timeTimerId = SetTimer(GetHWND(), 1001, 1000, TimeTimerProc);

    // 初始隐藏（AppCore::run 会在创建后显式显示）
    ShowWindow(false);
}

VOID CALLBACK MainWindow::TimeTimerProc(HWND hwnd, UINT, UINT_PTR idEvent, DWORD)
{
    if (s_instance) {
        s_instance->updateDateTimeDisplay();
    }
}

void MainWindow::Notify(DuiLib::TNotifyUI& msg)
{
    if (msg.sType == DUI_MSGTYPE_CLICK) {
        if (msg.pSender == m_pPrevMonthBtn) {
            if (m_calendarPickerMode == CalendarPickerMode::Year) {
                m_yearPickerStart -= 12;
                updateCalendarDisplay();
                updateYearPicker();
            } else {
                m_selectedMonth--;
                if (m_selectedMonth < 1) { m_selectedMonth = 12; m_selectedYear--; }
                updateCalendarDisplay();
            }
        } else if (msg.pSender == m_pNextMonthBtn) {
            if (m_calendarPickerMode == CalendarPickerMode::Year) {
                m_yearPickerStart += 12;
                updateCalendarDisplay();
                updateYearPicker();
            } else {
                m_selectedMonth++;
                if (m_selectedMonth > 12) { m_selectedMonth = 1; m_selectedYear++; }
                updateCalendarDisplay();
            }
        } else if (msg.pSender == m_pMonthYearButton) {
            if (m_calendarPickerMode == CalendarPickerMode::None) {
                showMonthPicker();
            } else if (m_calendarPickerMode == CalendarPickerMode::Month) {
                showYearPicker();
            } else {
                showMonthPicker();
            }
        } else if (msg.pSender == m_pTodayBtn) {
            SYSTEMTIME st;
            GetLocalTime(&st);
            m_selectedYear = st.wYear;
            m_selectedMonth = st.wMonth;
            m_selectedDay = st.wDay;
            hideCalendarPicker();
            updateCalendarDisplay();
            updateEventList();
            updateNoteContent();
            updateLunarInfoPanel();
        } else if (msg.pSender == m_pAddEventBtn || msg.pSender == m_pCalendarAddEventBtn) {
            if (onDateSelected) {
                onDateSelected(m_selectedYear, m_selectedMonth, m_selectedDay);
            }
        } else {
            for (int month = 1; month <= 12; ++month) {
                wchar_t name[32];
                swprintf_s(name, L"MonthOption%d", month);
                if (msg.pSender == m_PaintManager.FindControl(name)) {
                    m_selectedMonth = month;
                    clampSelectedDay();
                    hideCalendarPicker();
                    updateCalendarDisplay();
                    updateEventList();
                    updateNoteContent();
                    updateLunarInfoPanel();
                    return;
                }
            }

            for (int index = 0; index < 12; ++index) {
                wchar_t name[32];
                swprintf_s(name, L"YearOption%d", index);
                if (msg.pSender == m_PaintManager.FindControl(name)) {
                    m_selectedYear = m_yearPickerStart + index;
                    clampSelectedDay();
                    showMonthPicker();
                    updateLunarInfoPanel();
                    return;
                }
            }
        }
    }
}

LRESULT MainWindow::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_USER + 100) {
        // 启用 OnKillFocus 自动隐藏
        m_firstShow = false;
        return 0;
    }
    return __super::HandleMessage(uMsg, wParam, lParam);
}

LRESULT MainWindow::OnKillFocus(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    bHandled = FALSE;
    // 首次显示时不自动隐藏
    if (m_firstShow) {
        return 0;
    }
    // 延迟隐藏，避免与托盘点击冲突
    KillTimer(GetHWND(), 1002);
    SetTimer(GetHWND(), 1002, 300, [](HWND hwnd, UINT, UINT_PTR idEvent, DWORD) {
        KillTimer(hwnd, idEvent);
        if (s_instance) {
            POINT pt;
            GetCursorPos(&pt);
            RECT rc;
            GetWindowRect(hwnd, &rc);
            if (!PtInRect(&rc, pt)) {
                s_instance->ShowWindow(false);
            }
        }
    });
    return 0;
}

LRESULT MainWindow::OnNcHitTest(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    // 只在顶部小区域允许拖拽窗口
    POINT pt;
    pt.x = GET_X_LPARAM(lParam);
    pt.y = GET_Y_LPARAM(lParam);
    ::ScreenToClient(GetHWND(), &pt);

    RECT rcClient;
    ::GetClientRect(GetHWND(), &rcClient);

    // 只在顶部 12px 区域（padding 区域）允许拖拽
    if (pt.y < 12) {
        bHandled = TRUE;
        return HTCAPTION;
    }

    bHandled = FALSE;
    return 0;
}

LRESULT MainWindow::OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    bHandled = TRUE;
    ::PostMessageW(::GetParent(GetHWND()), WM_CLOSE, 0, 0);
    ::PostQuitMessage(0);
    return 0;
}

void MainWindow::showAtTrayPosition()
{
    HWND hwnd = GetHWND();
    if (!hwnd) return;

    KillTimer(hwnd, 1002);
    KillTimer(hwnd, 1003);
    positionWindow();

    RECT rc;
    GetWindowRect(hwnd, &rc);

    // 设置 TOPMOST 并显示窗口
    SetWindowPos(hwnd, HWND_TOPMOST,
        rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
        SWP_NOSIZE | SWP_NOACTIVATE);

    // 启用 m_firstShow 保护，防止 OnKillFocus 立即隐藏
    m_firstShow = true;
    ShowWindow(true);

    // TOPMOST 已确保窗口可见，仅请求一次前台激活，避免跨线程输入绑定卡顿
    SetForegroundWindow(hwnd);

    // 短暂延迟后取消 TOPMOST 并启用自动隐藏
    SetTimer(hwnd, 1003, 500, [](HWND h, UINT, UINT_PTR id, DWORD) {
        KillTimer(h, id);
        SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        // 延迟启用 OnKillFocus 自动隐藏
        ::PostMessageW(h, WM_USER + 100, 0, 0);
    });
}

void MainWindow::toggleVisibility()
{
    HWND hwnd = GetHWND();
    if (!hwnd) return;

    KillTimer(hwnd, 1002);
    KillTimer(hwnd, 1003);
    if (::IsWindowVisible(hwnd)) {
        ShowWindow(false);
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    } else {
        showAtTrayPosition();
    }
}

void MainWindow::resetAutoHide()
{
    // 重新启用 m_firstShow 保护，防止 OnKillFocus 自动隐藏窗口
    // 在 Windows 日历弹窗抢走焦点时调用
    m_firstShow = true;
    // 1 秒后允许自动隐藏（给用户足够时间看到窗口）
    SetTimer(GetHWND(), 1003, 1000, [](HWND h, UINT, UINT_PTR id, DWORD) {
        KillTimer(h, id);
        if (s_instance) {
            s_instance->m_firstShow = false;
        }
    });
}

void MainWindow::setTheme(const std::wstring& theme)
{
    m_currentTheme = theme;
    // 更新背景色 - 通过设置主容器的背景色属性
    DuiLib::CControlUI* pRoot = m_PaintManager.GetRoot();
    if (pRoot) {
        pRoot->SetBkColor(0xFFFFFFFF);
    }
    InvalidateRect(GetHWND(), nullptr, TRUE);
}

void MainWindow::positionWindow()
{
    // 获取鼠标所在显示器
    POINT pt;
    GetCursorPos(&pt);
    HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(monitor, &mi);

    RECT rcWork = mi.rcWork;
    RECT rcWnd;
    GetWindowRect(GetHWND(), &rcWnd);
    int w = rcWnd.right - rcWnd.left;
    int h = rcWnd.bottom - rcWnd.top;

    int x = rcWork.right - w;
    int y = rcWork.bottom - h;

    SetWindowPos(GetHWND(), nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void MainWindow::updateDateTimeDisplay()
{
    SYSTEMTIME st;
    GetLocalTime(&st);

    if (m_pTimeLabel) {
        auto tmpl = m_settings->timeLineTemplate();
        if (tmpl.empty()) tmpl = L"%time%";
        auto text = DateTimeFormatter::format(tmpl, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        m_pTimeLabel->SetText(text.c_str());
    }

    if (m_pDateLabel) {
        auto tmpl = m_settings->dateLineTemplate();
        if (tmpl.empty()) tmpl = L"%date%";
        auto text = DateTimeFormatter::format(tmpl, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        m_pDateLabel->SetText(text.c_str());
    }

    if (m_pLunarLabel) {
        auto tmpl = m_settings->lunarLineTemplate();
        if (tmpl.empty()) tmpl = L"%lunar_date%";
        auto text = DateTimeFormatter::format(tmpl, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        m_pLunarLabel->SetText(text.c_str());
    }
}

void MainWindow::showMonthPicker()
{
    m_calendarPickerMode = CalendarPickerMode::Month;
    if (m_pCalendarGridArea) m_pCalendarGridArea->SetVisible(false);
    if (m_pMonthPicker) m_pMonthPicker->SetVisible(true);
    if (m_pYearPicker) m_pYearPicker->SetVisible(false);
    if (m_pPrevMonthBtn) m_pPrevMonthBtn->SetVisible(false);
    if (m_pNextMonthBtn) m_pNextMonthBtn->SetVisible(false);
    updateCalendarDisplay();
    updateMonthPicker();
}

void MainWindow::showYearPicker()
{
    m_calendarPickerMode = CalendarPickerMode::Year;
    m_yearPickerStart = m_selectedYear - 5;
    if (m_pCalendarGridArea) m_pCalendarGridArea->SetVisible(false);
    if (m_pMonthPicker) m_pMonthPicker->SetVisible(false);
    if (m_pYearPicker) m_pYearPicker->SetVisible(true);
    if (m_pPrevMonthBtn) m_pPrevMonthBtn->SetVisible(true);
    if (m_pNextMonthBtn) m_pNextMonthBtn->SetVisible(true);
    updateCalendarDisplay();
    updateYearPicker();
}

void MainWindow::hideCalendarPicker()
{
    m_calendarPickerMode = CalendarPickerMode::None;
    if (m_pCalendarGridArea) m_pCalendarGridArea->SetVisible(true);
    if (m_pMonthPicker) m_pMonthPicker->SetVisible(false);
    if (m_pYearPicker) m_pYearPicker->SetVisible(false);
    if (m_pPrevMonthBtn) m_pPrevMonthBtn->SetVisible(true);
    if (m_pNextMonthBtn) m_pNextMonthBtn->SetVisible(true);
}

void MainWindow::updateMonthPicker()
{
    for (int month = 1; month <= 12; ++month) {
        wchar_t name[32];
        swprintf_s(name, L"MonthOption%d", month);
        auto* button = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(name));
        if (!button) continue;

        const bool isSelected = month == m_selectedMonth;
        button->SetTextColor(isSelected ? 0xFFFFFFFF : 0xFF667281);
        button->SetHotTextColor(isSelected ? 0xFFFFFFFF : 0xFF4488F0);
        button->SetPushedTextColor(0xFFFFFFFF);
        button->SetBkColor(isSelected ? 0xFF4488F0 : 0xFFF5F7FA);
        button->SetHotBkColor(isSelected ? 0xFF3377E0 : 0xFFEAF3FF);
    }
}

void MainWindow::updateYearPicker()
{
    for (int index = 0; index < 12; ++index) {
        wchar_t name[32];
        wchar_t text[16];
        swprintf_s(name, L"YearOption%d", index);
        swprintf_s(text, L"%d年", m_yearPickerStart + index);
        auto* button = static_cast<DuiLib::CButtonUI*>(m_PaintManager.FindControl(name));
        if (!button) continue;

        const bool isSelected = m_yearPickerStart + index == m_selectedYear;
        button->SetText(text);
        button->SetTextColor(isSelected ? 0xFFFFFFFF : 0xFF667281);
        button->SetHotTextColor(isSelected ? 0xFFFFFFFF : 0xFF4488F0);
        button->SetPushedTextColor(0xFFFFFFFF);
        button->SetBkColor(isSelected ? 0xFF4488F0 : 0xFFF5F7FA);
        button->SetHotBkColor(isSelected ? 0xFF3377E0 : 0xFFEAF3FF);
    }
}

void MainWindow::clampSelectedDay()
{
    const bool isLeapYear = (m_selectedYear % 4 == 0 && m_selectedYear % 100 != 0) ||
                            m_selectedYear % 400 == 0;
    static const int daysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const int daysInMonth = m_selectedMonth == 2 && isLeapYear ? 29 : daysPerMonth[m_selectedMonth - 1];
    m_selectedDay = (std::min)(m_selectedDay, daysInMonth);
}

void MainWindow::updateCalendarDisplay()
{
    if (m_pMonthYearButton) {
        wchar_t buf[32];
        if (m_calendarPickerMode == CalendarPickerMode::Month) {
            swprintf_s(buf, L"%d年", m_selectedYear);
        } else if (m_calendarPickerMode == CalendarPickerMode::Year) {
            swprintf_s(buf, L"%d - %d", m_yearPickerStart, m_yearPickerStart + 11);
        } else {
            swprintf_s(buf, L"%d年%d月", m_selectedYear, m_selectedMonth);
        }
        m_pMonthYearButton->SetText(buf);
    }

    // 更新日历控件
    auto* pCal = static_cast<CalendarControl*>(m_PaintManager.FindControl(L"CalendarGrid"));
    if (pCal) {
        pCal->SetCurrentMonth(m_selectedYear, m_selectedMonth);
        pCal->SetSelectedDate(m_selectedYear, m_selectedMonth, m_selectedDay);
        if (m_settings) {
            const int firstDay = max(1, min(7, m_settings->firstDayOfWeek()));
            pCal->SetFirstDayOfWeek(firstDay);
            pCal->SetShowLunar(m_settings->showLunar());
            pCal->SetShowHolidays(m_settings->showHolidays());
        } else {
            pCal->SetFirstDayOfWeek(1);
            pCal->SetShowLunar(true);
            pCal->SetShowHolidays(true);
        }
        pCal->onDateSelected = [this](int y, int m, int d) {
            m_selectedYear = y;
            m_selectedMonth = m;
            m_selectedDay = d;
            updateEventList();
            updateNoteContent();
            updateDateTimeDisplay();
            updateLunarInfoPanel();
        };
    }
}

void MainWindow::refreshCurrentDate()
{
    updateDateTimeDisplay();
    updateCalendarDisplay();
    updateEventList();
    updateNoteContent();
    updateLunarInfoPanel();
}

void MainWindow::applySettings()
{
    if (!m_settings) return;

    int opacity = m_settings->uiOpacity();
    opacity = max(50, min(100, opacity));
    m_PaintManager.SetLayered(true);
    m_PaintManager.SetLayeredOpacity(static_cast<BYTE>(opacity * 255 / 100));
    setTheme(m_settings->theme());

    updateCalendarDisplay();
    updateDateTimeDisplay();
    updateEventList();
    updateNoteContent();
    updateLunarInfoPanel();
}

void MainWindow::updateEventList()
{
    if (m_pEventDateLabel) {
        wchar_t buf[64];
        swprintf_s(buf, L"%d月%d日 事件", m_selectedMonth, m_selectedDay);
        m_pEventDateLabel->SetText(buf);
    }

    if (m_pEventListContent) {
        EventDao dao;
        auto events = dao.getEventsByDate(m_selectedYear, m_selectedMonth, m_selectedDay);
        std::wstring text;
        for (const auto& e : events) {
            if (!text.empty()) text += L"\n";
            text += e.timeString() + L" " + e.title;
        }
        if (text.empty()) text = L"暂无事件";
        m_pEventListContent->SetText(text.c_str());
    }
}

void MainWindow::updateLunarInfoPanel()
{
    if (!m_pLunarInfoContent) return;

    const bool compactMode = m_settings ? m_settings->getBool(L"Lunar", L"CompactMode", false) : false;
    m_pLunarInfoContent->SetText(buildLunarInfoFromCache(
        m_selectedYear,
        m_selectedMonth,
        m_selectedDay,
        compactMode
    ).c_str());
}

void MainWindow::updateNoteContent()
{
    if (m_pNoteEdit) {
        sqlite3* db = DatabaseManager::instance().getDatabase();
        if (db) {
            sqlite3_stmt* stmt = nullptr;
            const char* sql = "SELECT content FROM notes WHERE year=? AND month=? AND day=?";
            if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(stmt, 1, m_selectedYear);
                sqlite3_bind_int(stmt, 2, m_selectedMonth);
                sqlite3_bind_int(stmt, 3, m_selectedDay);
                if (sqlite3_step(stmt) == SQLITE_ROW) {
                    const wchar_t* content = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(stmt, 0));
                    if (content) {
                        m_pNoteEdit->SetText(content);
                    } else {
                        m_pNoteEdit->SetText(L"");
                    }
                } else {
                    m_pNoteEdit->SetText(L"");
                }
                sqlite3_finalize(stmt);
            }
        }
    }
}

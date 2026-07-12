#include "ui/CalendarControl.h"
#include "lunar/LunarConverter.h"
#include "lunar/Holidays.h"

#include <windows.h>
#include <cmath>
#include <algorithm>

// duilib 使用 ARGB (0xAARRGGBB)，GDI 使用 COLORREF (0x00BBGGRR)
static inline COLORREF ARGB2COLORREF(DWORD argb)
{
    return RGB((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
}

CalendarControl::CalendarControl()
{
    // 初始化为当前月
    SYSTEMTIME st;
    GetLocalTime(&st);
    m_displayYear = st.wYear;
    m_displayMonth = st.wMonth;
    m_selectedYear = st.wYear;
    m_selectedMonth = st.wMonth;
    m_selectedDay = st.wDay;
}

CalendarControl::~CalendarControl()
{
}

void CalendarControl::SetSelectedDate(int year, int month, int day)
{
    m_selectedYear = year;
    m_selectedMonth = month;
    m_selectedDay = day;
    Invalidate();
}

void CalendarControl::SetCurrentMonth(int year, int month)
{
    m_displayYear = year;
    m_displayMonth = month;
    Invalidate();
}

void CalendarControl::SetEventDates(const std::set<std::wstring>& dates)
{
    m_eventDates = dates;
    Invalidate();
}

void CalendarControl::SetFirstDayOfWeek(int day)
{
    m_firstDayOfWeek = day;
    Invalidate();
}

void CalendarControl::GoToToday()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    m_displayYear = st.wYear;
    m_displayMonth = st.wMonth;
    m_selectedYear = st.wYear;
    m_selectedMonth = st.wMonth;
    m_selectedDay = st.wDay;
    Invalidate();
}

SIZE CalendarControl::EstimateSize(SIZE szAvailable)
{
    int totalHeight = m_cellHeight * m_rows;
    int cx = szAvailable.cx > 0 ? szAvailable.cx : 316;
    return {cx, totalHeight};
}

bool CalendarControl::DoPaint(HDC hDC, const RECT& rcPaint, CControlUI* pStopControl)
{
    RECT rc = m_rcItem;
    m_cellWidth = (rc.right - rc.left) / 7;

    if (rc.right <= rc.left || rc.bottom <= rc.top) {
        return true;
    }

    drawNavigation(hDC, rc);
    drawWeekdayLabels(hDC, rc);
    drawDaysGrid(hDC, rc);
    return true;
}

void CalendarControl::DoEvent(DuiLib::TEventUI& event)
{
    if (event.Type == DuiLib::UIEVENT_BUTTONDOWN || event.Type == DuiLib::UIEVENT_DBLCLICK) {
        handleCellClick(event.ptMouse);
    } else if (event.Type == DuiLib::UIEVENT_MOUSEMOVE) {
        // 更新悬停状态
        POINT pt = event.ptMouse;
        RECT rc = m_rcItem;
        int y = rc.top + m_headerHeight + m_weekdayHeight;
        int row = (pt.y - y) / m_cellHeight;
        int col = (pt.x - rc.left) / m_cellWidth;
        if (row >= 0 && row < m_rows && col >= 0 && col < 7) {
            int dy, dm, dd;
            dateForCell(row, col, dy, dm, dd);
            if (m_hoverDay != dd || m_hoverMonth != dm || m_hoverYear != dy) {
                m_hoverDay = dd;
                m_hoverMonth = dm;
                m_hoverYear = dy;
                Invalidate();
            }
        }
    } else if (event.Type == DuiLib::UIEVENT_MOUSELEAVE) {
        m_hoverDay = 0;
        Invalidate();
    }
}

void CalendarControl::drawNavigation(HDC hDC, const RECT& rect)
{
    // 导航栏由 XML 中的按钮处理，此处不绘制
}

void CalendarControl::drawWeekdayLabels(HDC hDC, const RECT& rect)
{
    // 星期标题由 XML 中的 WeekHeader 容器处理，此处不绘制
}

void CalendarControl::drawDaysGrid(HDC hDC, const RECT& rect)
{
    int startY = rect.top + m_headerHeight + m_weekdayHeight;

    HFONT hFontNormal = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HFONT hFontBold = CreateFontW(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HFONT hFontSmall = CreateFontW(10, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");

    for (int row = 0; row < m_rows; row++) {
        for (int col = 0; col < 7; col++) {
            int dy, dm, dd;
            dateForCell(row, col, dy, dm, dd);
            if (dd == 0) continue;

            RECT cellRc = cellRect(row, col);
            int cx = (cellRc.left + cellRc.right) / 2;
            int cy = (cellRc.top + cellRc.bottom) / 2;

            bool isSelected = (dy == m_selectedYear && dm == m_selectedMonth && dd == m_selectedDay);
            bool isHover = (dy == m_hoverYear && dm == m_hoverMonth && dd == m_hoverDay);
            bool isToday = false;
            SYSTEMTIME st;
            GetLocalTime(&st);
            isToday = (dy == st.wYear && dm == st.wMonth && dd == st.wDay);
            bool isOtherMonth = (dm != m_displayMonth);
            bool isWeekend = (col >= 5);

            // 绘制选中背景
            if (isSelected) {
                HBRUSH br = CreateSolidBrush(ARGB2COLORREF(m_clrSelected));
                int radius = m_cellHeight / 2 - 4;
                RECT circleRc = { cx - radius, cy - radius - 4, cx + radius, cy + radius - 4 };
                FillRect(hDC, &circleRc, br);
                DeleteObject(br);
            } else if (isHover && !isOtherMonth) {
                HBRUSH br = CreateSolidBrush(ARGB2COLORREF(m_clrHover));
                FillRect(hDC, &cellRc, br);
                DeleteObject(br);
            }

            // 绘制日期数字
            wchar_t dayText[8];
            swprintf_s(dayText, L"%d", dd);

            HFONT hOldFont = (HFONT)SelectObject(hDC, isSelected ? hFontBold : hFontNormal);
            SetBkMode(hDC, TRANSPARENT);

            if (isSelected) {
                SetTextColor(hDC, ARGB2COLORREF(m_clrSelectedText));
            } else if (isOtherMonth) {
                SetTextColor(hDC, ARGB2COLORREF(m_clrTextOther));
            } else if (isWeekend) {
                SetTextColor(hDC, ARGB2COLORREF(m_clrTextWeekend));
            } else {
                SetTextColor(hDC, ARGB2COLORREF(m_clrText));
            }

            RECT textRc = cellRc;
            textRc.bottom -= 8;  // 留空间给农历
            DrawTextW(hDC, dayText, -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // 绘制农历小字
            if (!isOtherMonth) {
                auto lunar = LunarConverter::solarToLunar(dy, dm, dd);
                std::wstring lunarText = LunarConverter::lunarDayString(lunar.day);
                // 如果是初一，显示月名
                if (lunar.day == 1) {
                    lunarText = LunarConverter::lunarMonthString(lunar.month);
                }

                // 检查节日
                auto holidayName = Holidays::holidayName(dy, dm, dd);
                if (!holidayName.empty()) {
                    lunarText = holidayName;
                }

                SelectObject(hDC, hFontSmall);
                SetTextColor(hDC, isSelected ? ARGB2COLORREF(0xFFCCCCCC) : ARGB2COLORREF(0xFF888888));
                RECT lunarRc = cellRc;
                lunarRc.top = cy + 6;
                DrawTextW(hDC, lunarText.c_str(), -1, &lunarRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }

            // 今天标记
            if (isToday && !isSelected) {
                HBRUSH br = CreateSolidBrush(ARGB2COLORREF(m_clrToday));
                RECT dotRc = { cx - 2, cellRc.bottom - 6, cx + 2, cellRc.bottom - 2 };
                FillRect(hDC, &dotRc, br);
                DeleteObject(br);
            }

            SelectObject(hDC, hOldFont);
        }
    }

    DeleteObject(hFontNormal);
    DeleteObject(hFontBold);
    DeleteObject(hFontSmall);
}

void CalendarControl::drawTodayButton(HDC hDC, const RECT& rect)
{
    // 由 XML 中的按钮处理
}

int CalendarControl::columnForDay(int dayOfWeek) const
{
    // dayOfWeek: 1=Monday ... 7=Sunday
    // 返回列索引 0-6
    if (m_firstDayOfWeek == 1) {
        // 周一开始
        return (dayOfWeek - 1) % 7;
    } else {
        // 周日开始
        return dayOfWeek % 7;
    }
}

void CalendarControl::dateForCell(int row, int col, int& outYear, int& outMonth, int& outDay) const
{
    // 计算当月第一天是星期几
    SYSTEMTIME firstDay = {};
    firstDay.wYear = m_displayYear;
    firstDay.wMonth = m_displayMonth;
    firstDay.wDay = 1;
    SYSTEMTIME result;
    SystemTimeToVariantTime(&firstDay, (double*)&result);

    // 用简单方法计算星期几
    // Zeller 公式
    int y = m_displayYear;
    int m = m_displayMonth;
    if (m < 3) { m += 12; y--; }
    int w = (1 + 2 * m + 3 * (m + 1) / 5 + y + y / 4 - y / 100 + y / 400) % 7;
    // w: 0=Sunday, 1=Monday, ..., 6=Saturday
    int firstDayOfWeek = w + 1; // 转为 1=Monday...7=Sunday
    if (firstDayOfWeek > 7) firstDayOfWeek -= 7;

    int startCol = columnForDay(firstDayOfWeek);

    // 计算该单元格对应的日期
    int daysFromStart = row * 7 + col - startCol;

    // 当月天数
    int daysInMonth[] = { 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    // 闰年
    int yr = m_displayYear;
    if ((yr % 4 == 0 && yr % 100 != 0) || yr % 400 == 0) {
        daysInMonth[2] = 29;
    }

    int day = daysFromStart + 1;
    int month = m_displayMonth;
    int year = m_displayYear;

    if (day < 1) {
        // 上月
        month--;
        if (month < 1) { month = 12; year--; }
        day = daysInMonth[month] + day;
    } else if (day > daysInMonth[m_displayMonth]) {
        // 下月
        day -= daysInMonth[m_displayMonth];
        month++;
        if (month > 12) { month = 1; year++; }
    }

    outYear = year;
    outMonth = month;
    outDay = day;
}

RECT CalendarControl::cellRect(int row, int col) const
{
    RECT rc = m_rcItem;
    int startY = rc.top + m_headerHeight + m_weekdayHeight;
    return {
        rc.left + col * m_cellWidth,
        startY + row * m_cellHeight,
        rc.left + (col + 1) * m_cellWidth,
        startY + (row + 1) * m_cellHeight
    };
}

void CalendarControl::handleCellClick(POINT pt)
{
    RECT rc = m_rcItem;
    int startY = rc.top + m_headerHeight + m_weekdayHeight;
    int row = (pt.y - startY) / m_cellHeight;
    int col = (pt.x - rc.left) / m_cellWidth;

    if (row >= 0 && row < m_rows && col >= 0 && col < 7) {
        int dy, dm, dd;
        dateForCell(row, col, dy, dm, dd);
        if (dd > 0) {
            m_selectedYear = dy;
            m_selectedMonth = dm;
            m_selectedDay = dd;

            // 如果点击了其他月份的日期，切换到该月
            if (dm != m_displayMonth) {
                m_displayYear = dy;
                m_displayMonth = dm;
            }

            if (onDateSelected) {
                onDateSelected(dy, dm, dd);
            }
            Invalidate();
        }
    }
}

void CalendarControl::handleNavClick(POINT pt)
{
    // 由 XML 按钮处理
}

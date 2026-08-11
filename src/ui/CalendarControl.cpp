#include "ui/CalendarControl.h"
#include "lunar/LunarConverter.h"
#include "lunar/Holidays.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <algorithm>
#include <mutex>

// duilib 使用 ARGB (0xAARRGGBB)，GDI 使用 COLORREF (0x00BBGGRR)
static inline COLORREF ARGB2COLORREF(DWORD argb)
{
    return RGB((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
}

static void EnsureGdiplusStarted()
{
    static std::once_flag startupFlag;
    static ULONG_PTR token = 0;
    std::call_once(startupFlag, []() {
        Gdiplus::GdiplusStartupInput startupInput;
        Gdiplus::GdiplusStartup(&token, &startupInput, nullptr);
    });
}

static Gdiplus::Color ARGB2GdiplusColor(DWORD argb)
{
    return Gdiplus::Color((argb >> 24) & 0xFF, (argb >> 16) & 0xFF,
                          (argb >> 8) & 0xFF, argb & 0xFF);
}

static void DrawAntiAliasedRoundedRect(HDC hDC, const RECT& rect, float cornerRadius,
                                      DWORD fillColor, DWORD borderColor = 0, float borderWidth = 0.0f)
{
    Gdiplus::Graphics graphics(hDC);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeNone);
    graphics.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
    graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);

    const float left = static_cast<float>(rect.left);
    const float top = static_cast<float>(rect.top);
    const float width = static_cast<float>(rect.right - rect.left);
    const float height = static_cast<float>(rect.bottom - rect.top);
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }

    const auto addRoundedRectPath = [](Gdiplus::GraphicsPath& path,
                                       float rectLeft, float rectTop, float rectWidth, float rectHeight, float radius) {
        const float halfMinWH = (rectWidth < rectHeight ? rectWidth : rectHeight) * 0.5f;
        const float effectiveRadius = (radius < 0.0f ? 0.0f : (radius > halfMinWH ? halfMinWH : radius));
        const float diameter = effectiveRadius * 2.0f;

        if (effectiveRadius <= 0.0f || rectWidth <= 0.0f || rectHeight <= 0.0f) {
            path.AddRectangle(Gdiplus::RectF(rectLeft, rectTop, rectWidth, rectHeight));
            return;
        }

        const float minSide = (rectWidth < rectHeight ? rectWidth : rectHeight);
        if (fabsf(diameter - minSide) < 0.0001f && rectWidth == rectHeight) {
            path.AddEllipse(rectLeft, rectTop, rectWidth, rectHeight);
            return;
        }

        if (diameter > rectWidth) {
            path.AddEllipse(rectLeft, rectTop, rectWidth, rectHeight);
            return;
        }

        path.AddArc(rectLeft, rectTop, diameter, diameter, 180.0f, 90.0f);
        path.AddArc(rectLeft + rectWidth - diameter, rectTop, diameter, diameter, 270.0f, 90.0f);
        path.AddArc(rectLeft + rectWidth - diameter, rectTop + rectHeight - diameter, diameter, diameter, 0.0f, 90.0f);
        path.AddArc(rectLeft, rectTop + rectHeight - diameter, diameter, diameter, 90.0f, 90.0f);
        path.CloseFigure();
    };

    const float safeBorderWidth = (borderWidth > 0.0f ? borderWidth : 0.0f);
    const float fillRadius = (cornerRadius < 0.0f ? 0.0f : cornerRadius);

    Gdiplus::GraphicsPath fillPath;
    addRoundedRectPath(fillPath, left, top, width, height, fillRadius);

    if ((fillColor >> 24) != 0) {
        Gdiplus::SolidBrush brush(ARGB2GdiplusColor(fillColor));
        graphics.FillPath(&brush, &fillPath);
    }

    if ((borderColor >> 24) != 0 && safeBorderWidth > 0.0f) {
        const float halfBorder = safeBorderWidth * 0.5f;
        const float innerLeft = left + halfBorder;
        const float innerTop = top + halfBorder;
        const float innerWidth = width - safeBorderWidth;
        const float innerHeight = height - safeBorderWidth;
        if (innerWidth <= 0.0f || innerHeight <= 0.0f) {
            return;
        }

        const float strokeRadius = fillRadius > halfBorder ? (fillRadius - halfBorder) : 0.0f;
        Gdiplus::GraphicsPath borderPath;
        addRoundedRectPath(borderPath, innerLeft, innerTop, innerWidth, innerHeight, strokeRadius);

        Gdiplus::Pen pen(ARGB2GdiplusColor(borderColor), safeBorderWidth);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        pen.SetAlignment(Gdiplus::PenAlignmentCenter);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        graphics.DrawPath(&pen, &borderPath);
    }
}

static float GetStateSelectionBorderWidth(HDC)
{
    return 2.0f;
}

CalendarControl::CalendarControl()
{
    EnsureGdiplusStarted();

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

void CalendarControl::SetShowLunar(bool show)
{
    m_showLunar = show;
    Invalidate();
}

void CalendarControl::SetShowHolidays(bool show)
{
    m_showHolidays = show;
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

    if (rc.right <= rc.left || rc.bottom <= rc.top) {
        return true;
    }

    m_cellWidth = (rc.right - rc.left) / 7;
    if (m_cellWidth <= 0 || m_cellHeight <= 0) {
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
        if (m_cellWidth <= 0 || m_cellHeight <= 0) {
            return;
        }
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

    // 日历日期数字：第一个参数是像素高度；同步调整 m_cellHeight 后可避免文字拥挤。
    HFONT hFontNormal = CreateFontW(22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    // 选中日期与普通日期字号一致，仅加粗以保持网格布局稳定。
    HFONT hFontBold = CreateFontW(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    // 日期格内的农历/节日小字：第一个参数是像素高度。
    HFONT hFontSmall = CreateFontW(17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HFONT hFontHoliday = CreateFontW(12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");

    for (int row = 0; row < m_rows; row++) {
        for (int col = 0; col < 7; col++) {
            int dy, dm, dd;
            dateForCell(row, col, dy, dm, dd);
            if (dd == 0 || dm != m_displayMonth) continue;

            RECT cellRc = cellRect(row, col);
            int cx = (cellRc.left + cellRc.right) / 2;
            int cy = (cellRc.top + cellRc.bottom) / 2;

            bool isSelected = (dy == m_selectedYear && dm == m_selectedMonth && dd == m_selectedDay);
            bool isHover = (dy == m_hoverYear && dm == m_hoverMonth && dd == m_hoverDay);
            bool isToday = false;
            SYSTEMTIME st;
            GetLocalTime(&st);
            isToday = (dy == st.wYear && dm == st.wMonth && dd == st.wDay);
            bool isWeekend = (col >= 5);
            const std::wstring statutoryHoliday = Holidays::statutoryHolidayName(dy, dm, dd);
            const bool isStatutoryHoliday = !statutoryHoliday.empty();

            // 日历格的宽高不一定相同；使用短边创建居中的圆角正方形状态背景。
            const int cellW = cellRc.right - cellRc.left;
            const int cellH = cellRc.bottom - cellRc.top;
            const int statePadding = 4;
            const int maxStateDiameter = (cellW < cellH ? cellW : cellH) - statePadding;
            const int stateDiameter = maxStateDiameter > 16 ? maxStateDiameter : 16;
            const float stateCornerRadius = (6.0f > (static_cast<float>(stateDiameter) * 0.28f)) ? 6.0f : (static_cast<float>(stateDiameter) * 0.28f);
            RECT stateRc = {
                cx - stateDiameter / 2,
                cy - stateDiameter / 2,
                cx - stateDiameter / 2 + stateDiameter,
                cy - stateDiameter / 2 + stateDiameter
            };
            constexpr DWORD kStateBorderColor = 0xFF8B95A1;
            if (isToday) {
                DrawAntiAliasedRoundedRect(hDC, stateRc, stateCornerRadius,
                                           m_clrToday,
                                           isSelected ? kStateBorderColor : 0x00000000,
                                           GetStateSelectionBorderWidth(hDC));
            } else if (isSelected) {
                DrawAntiAliasedRoundedRect(hDC, stateRc, stateCornerRadius,
                                           0x00000000, kStateBorderColor, GetStateSelectionBorderWidth(hDC));
            } else if (isHover) {
                RECT hoverRc = stateRc;
                InflateRect(&hoverRc, -1, -1);
                DrawAntiAliasedRoundedRect(hDC, hoverRc, stateCornerRadius - 1.0f, m_clrHover);
            }

            // 绘制日期数字
            wchar_t dayText[8];
            swprintf_s(dayText, L"%d", dd);

            HFONT hOldFont = (HFONT)SelectObject(hDC, isSelected ? hFontBold : hFontNormal);
            SetBkMode(hDC, TRANSPARENT);

            if (isToday) {
                SetTextColor(hDC, ARGB2COLORREF(m_clrSelectedText));
            } else if (isWeekend) {
                SetTextColor(hDC, ARGB2COLORREF(m_clrTextWeekend));
            } else {
                SetTextColor(hDC, ARGB2COLORREF(m_clrText));
            }

            RECT textRc = cellRc;
            textRc.bottom -= 12;
            DrawTextW(hDC, dayText, -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            bool shouldShowSubText = m_showLunar || m_showHolidays;
            if (shouldShowSubText) {
                // 绘制农历/节日小字
                std::wstring lunarText;
                auto lunar = LunarConverter::solarToLunar(dy, dm, dd);
                bool hasLunarSource = m_showLunar;
                if (m_showLunar) {
                    lunarText = LunarConverter::lunarDayString(lunar.day);
                    // 如果是初一，显示月名
                    if (lunar.day == 1) {
                        lunarText = LunarConverter::lunarMonthString(lunar.month);
                    }
                }

                // 检查节日
                auto holidayName = Holidays::holidayName(dy, dm, dd);
                if (m_showHolidays) {
                    if (isStatutoryHoliday && Holidays::isStatutoryHolidayStart(dy, dm, dd)) {
                        lunarText = statutoryHoliday;
                        hasLunarSource = true;
                    } else if (!holidayName.empty()) {
                        lunarText = holidayName;
                        hasLunarSource = true;
                    } else if (!m_showLunar) {
                        hasLunarSource = false;
                        lunarText.clear();
                    }
                }

                if (hasLunarSource) {
                    const bool hasMultipleHolidays = lunarText.find(L'\n') != std::wstring::npos;
                    SelectObject(hDC, hasMultipleHolidays ? hFontHoliday : hFontSmall);
                    DWORD lunarColor = holidayName.empty() ? 0xFF8B95A1 : 0xFF3D8FEF;
                    SetTextColor(hDC, isToday ? ARGB2COLORREF(0xFFFFFFFF) : ARGB2COLORREF(lunarColor));
                    RECT lunarRc = cellRc;
                    lunarRc.top = cy + 2;
                    lunarRc.bottom -= 2;
                    DrawTextW(hDC, lunarText.c_str(), -1, &lunarRc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
                }
            }

            // 法定放假日角标：今天保持白色，其他日期使用红色“休”字便于扫描。
            if (m_showHolidays && isStatutoryHoliday) {
                SelectObject(hDC, hFontHoliday);
                SetTextColor(hDC, isToday ? RGB(255, 255, 255) : RGB(226, 85, 95));
                const int markerSize = 16;
                const int markerInset = 4;
                RECT holidayRc = {
                    stateRc.right - markerSize - markerInset,
                    stateRc.top + markerInset,
                    stateRc.right - markerInset,
                    stateRc.top + markerInset + markerSize
                };
                DrawTextW(hDC, L"休", -1, &holidayRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }

            SelectObject(hDC, hOldFont);
        }
    }

    DeleteObject(hFontNormal);
    DeleteObject(hFontBold);
    DeleteObject(hFontSmall);
    DeleteObject(hFontHoliday);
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
    // 用 Zeller 公式计算星期几
    // Zeller 公式
    int y = m_displayYear;
    int m = m_displayMonth;
    if (m < 3) { m += 12; y--; }
    int w = (1 + 2 * m + 3 * (m + 1) / 5 + y + y / 4 - y / 100 + y / 400) % 7;
    // w: 0=Monday, 1=Tuesday, ..., 6=Sunday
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
    if (m_cellWidth <= 0 || m_cellHeight <= 0) {
        return;
    }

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

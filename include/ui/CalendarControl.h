#ifndef CALENDARCONTROL_H
#define CALENDARCONTROL_H

#include <UIlib.h>
#include <windows.h>
#include <string>
#include <vector>
#include <set>
#include <functional>

class SettingsManager;

// 自定义 duilib 控件：日历网格
class CalendarControl : public DuiLib::CControlUI
{
public:
    CalendarControl();
    ~CalendarControl();

    void SetSelectedDate(int year, int month, int day);
    void SetCurrentMonth(int year, int month);
    void SetEventDates(const std::set<std::wstring>& dates);
    void SetFirstDayOfWeek(int day);  // 1=Monday, 7=Sunday
    void SetShowLunar(bool show);
    void SetShowHolidays(bool show);
    void GoToToday();

    int selectedYear() const { return m_selectedYear; }
    int selectedMonth() const { return m_selectedMonth; }
    int selectedDay() const { return m_selectedDay; }

    std::function<void(int year, int month, int day)> onDateSelected;
    std::function<void(int year, int month)> onMonthChanged;

    virtual bool DoPaint(HDC hDC, const RECT& rcPaint, CControlUI* pStopControl = nullptr) override;
    virtual void DoEvent(DuiLib::TEventUI& event) override;
    virtual SIZE EstimateSize(SIZE szAvailable) override;

private:
    void drawNavigation(HDC hDC, const RECT& rect);
    void drawWeekdayLabels(HDC hDC, const RECT& rect);
    void drawDaysGrid(HDC hDC, const RECT& rect);
    void drawTodayButton(HDC hDC, const RECT& rect);

    int columnForDay(int dayOfWeek) const;
    void dateForCell(int row, int col, int& outYear, int& outMonth, int& outDay) const;
    RECT cellRect(int row, int col) const;
    void handleCellClick(POINT pt);
    void handleNavClick(POINT pt);

    int m_selectedYear = 0;
    int m_selectedMonth = 0;
    int m_selectedDay = 0;
    int m_displayYear = 0;
    int m_displayMonth = 0;
    int m_hoverDay = 0;
    int m_hoverMonth = 0;
    int m_hoverYear = 0;
    int m_firstDayOfWeek = 1;  // Monday
    bool m_showLunar = true;
    bool m_showHolidays = true;
    std::set<std::wstring> m_eventDates;

    // 布局参数：调整 m_cellHeight 后，同时将 skin/main.xml 的 CalendarGrid height 设为 m_cellHeight * 6。
    int m_headerHeight = 0;     // 导航栏由 XML 处理
    int m_weekdayHeight = 0;    // 星期标题由 XML 处理
    int m_cellHeight = 60;
    int m_cellWidth = 0;
    int m_rows = 6;
    int m_todayButtonHeight = 0;  // 今天按钮由 XML 处理

    // 颜色
    DWORD m_clrText = 0xFF1A3262;
    DWORD m_clrTextOther = 0xFFADBBD0;
    DWORD m_clrTextWeekend = 0xFFBF5163;
    DWORD m_clrSelected = 0xFF4A90F4;
    DWORD m_clrSelectedText = 0xFFFFFFFF;
    DWORD m_clrHover = 0xFFEDF3FF;
    DWORD m_clrToday = 0xFF315FC7;
    DWORD m_clrEventDot = 0xFF315FC7;
};

#endif // CALENDARCONTROL_H

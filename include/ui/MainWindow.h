#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "ui/NoteWidget.h"
#include <UIlib.h>
#include <windows.h>
#include <string>
#include <functional>

class CalendarControl;
class DateTimeBar;
class EventListControl;
class EventDialog;
class SettingsManager;

class MainWindow : public DuiLib::WindowImplBase
{
public:
    MainWindow(SettingsManager *settings);
    ~MainWindow();

    void showAtTrayPosition();
    void toggleVisibility();
    void setTheme(const std::wstring& theme);

    // 日期变更回调
    std::function<void(int year, int month, int day)> onDateSelected;
    std::function<void()> onSettingsRequested;

    // 获取当前选中日期
    int selectedYear() const { return m_selectedYear; }
    int selectedMonth() const { return m_selectedMonth; }
    int selectedDay() const { return m_selectedDay; }
    void refreshCurrentDate();
    void applySettings();

protected:
    // WindowImplBase 接口
    virtual DuiLib::CDuiString GetSkinFolder() override;
    virtual DuiLib::CDuiString GetSkinFile() override;
    virtual LPCTSTR GetWindowClassName() const override;
    virtual void InitWindow() override;
    virtual void Notify(DuiLib::TNotifyUI& msg) override;
    virtual LRESULT HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
    virtual LRESULT OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) override;
    virtual LRESULT OnKillFocus(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) override;
    virtual LRESULT OnNcHitTest(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) override;

    // 自定义控件创建
    virtual DuiLib::CControlUI* CreateControl(LPCTSTR pstrClass) override;

private:
    void positionWindow();
    void updateDateTimeDisplay();
    void updateCalendarDisplay();
    void updateEventList();
    void updateNoteContent();
    void updateLunarInfoPanel();
    void updateOverview();
    void showMonthPicker();
    void showYearPicker();
    void hideCalendarPicker();
    void updateMonthPicker();
    void updateYearPicker();
    void clampSelectedDay();

    SettingsManager *m_settings = nullptr;
    int m_selectedYear = 0;
    int m_selectedMonth = 0;
    int m_selectedDay = 0;
    int m_yearPickerStart = 0;
    enum class CalendarPickerMode { None, Month, Year };
    CalendarPickerMode m_calendarPickerMode = CalendarPickerMode::None;
    std::wstring m_currentTheme;

    // 控件指针
    DuiLib::CLabelUI *m_pTimeLabel = nullptr;
    DuiLib::CLabelUI *m_pDateLabel = nullptr;
    DuiLib::CLabelUI *m_pLunarLabel = nullptr;
    DuiLib::CButtonUI *m_pMonthYearButton = nullptr;
    DuiLib::CContainerUI *m_pCalendarGridArea = nullptr;
    DuiLib::CContainerUI *m_pMonthPicker = nullptr;
    DuiLib::CContainerUI *m_pYearPicker = nullptr;
    DuiLib::CButtonUI *m_pPrevMonthBtn = nullptr;
    DuiLib::CButtonUI *m_pNextMonthBtn = nullptr;
    DuiLib::CButtonUI *m_pTodayBtn = nullptr;
    DuiLib::CButtonUI *m_pAddEventBtn = nullptr;
    DuiLib::CButtonUI *m_pCalendarAddEventBtn = nullptr;
    DuiLib::CLabelUI *m_pEventDateLabel = nullptr;
    DuiLib::CRichEditUI *m_pEventListContent = nullptr;
    NoteControl m_note{m_settings};
    DuiLib::CRichEditUI *m_pNoteEdit = nullptr;
    DuiLib::CRichEditUI *m_pLunarInfoContent = nullptr;

    // 时间更新定时器
    UINT_PTR m_timeTimerId = 0;
    bool m_firstShow = true;  // 首次显示标志，跳过 OnKillFocus 自动隐藏
    static VOID CALLBACK TimeTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime);
    static MainWindow* s_instance;
};

#endif // MAINWINDOW_H

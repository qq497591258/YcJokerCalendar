#include "ui/DateTimeBar.h"
#include "core/SettingsManager.h"
#include "utils/DateTimeFormatter.h"
#include "lunar/LunarConverter.h"
#include "lunar/SolarTerms.h"
#include "lunar/Holidays.h"

#include <windows.h>

DateTimeBar::DateTimeBar(SettingsManager* settings)
    : m_settings(settings)
{
}

DateTimeBar::~DateTimeBar()
{
}

void DateTimeBar::setDate(int year, int month, int day)
{
    m_year = year;
    m_month = month;
    m_day = day;
}

void DateTimeBar::updateDisplay()
{
    // 由 MainWindow 直接更新 Label 控件
}

std::wstring DateTimeBar::getTimeText() const
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    auto tmpl = m_settings ? m_settings->timeLineTemplate() : L"%time%";
    if (tmpl.empty()) tmpl = L"%time%";
    return DateTimeFormatter::format(tmpl, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

std::wstring DateTimeBar::getDateText() const
{
    auto tmpl = m_settings ? m_settings->dateLineTemplate() : L"%date%";
    if (tmpl.empty()) tmpl = L"%date%";
    return DateTimeFormatter::format(tmpl, m_year, m_month, m_day);
}

std::wstring DateTimeBar::getLunarText() const
{
    auto tmpl = m_settings ? m_settings->lunarLineTemplate() : L"%lunar_date%";
    if (tmpl.empty()) tmpl = L"%lunar_date%";
    return DateTimeFormatter::format(tmpl, m_year, m_month, m_day);
}

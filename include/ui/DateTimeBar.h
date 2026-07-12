#ifndef DATETIMEBAR_H
#define DATETIMEBAR_H

#include <string>
#include <functional>

class SettingsManager;

// DateTimeBar - 日期时间显示栏（非 duilib 控件，由 MainWindow 管理）
class DateTimeBar
{
public:
    DateTimeBar(SettingsManager* settings);
    ~DateTimeBar();

    void setDate(int year, int month, int day);
    void updateDisplay();

    std::function<void()> onClicked;

    // 获取格式化后的文本
    std::wstring getTimeText() const;
    std::wstring getDateText() const;
    std::wstring getLunarText() const;

private:
    SettingsManager* m_settings = nullptr;
    int m_year = 0;
    int m_month = 0;
    int m_day = 0;
};

#endif // DATETIMEBAR_H

#include "utils/DateTimeFormatter.h"
#include "lunar/LunarConverter.h"
#include "lunar/SolarTerms.h"
#include "lunar/Holidays.h"
#include <windows.h>
#include <map>

std::wstring DateTimeFormatter::format(const std::wstring& templateStr,
                                        int year, int month, int day,
                                        int hour, int minute, int second)
{
    // Build variable map
    std::map<std::wstring, std::wstring> vars;

    // Time variables
    wchar_t buf[64] = {0};
    swprintf_s(buf, L"%02d:%02d", hour, minute);
    vars[L"时间"] = buf;
    vars[L"time"] = buf;

    swprintf_s(buf, L"%02d:%02d:%02d", hour, minute, second);
    vars[L"时间秒"] = buf;
    swprintf_s(buf, L"%d:%02d %s", hour % 12 ? hour % 12 : 12, minute, hour < 12 ? L"AM" : L"PM");
    vars[L"time12"] = buf;
    swprintf_s(buf, L"%02d", second);
    vars[L"time_s"] = buf;

    swprintf_s(buf, L"%d", hour);
    vars[L"时"] = buf;
    swprintf_s(buf, L"%02d", hour);
    vars[L"时2"] = buf;

    swprintf_s(buf, L"%d", minute);
    vars[L"分"] = buf;
    swprintf_s(buf, L"%02d", minute);
    vars[L"分2"] = buf;

    // Date variables
    swprintf_s(buf, L"%d年%d月%d日", year, month, day);
    vars[L"日期"] = buf;
    vars[L"date"] = buf;
    swprintf_s(buf, L"%d/%d", month, day);
    vars[L"date_short"] = buf;
    swprintf_s(buf, L"%04d-%02d-%02d", year, month, day);
    vars[L"date_iso"] = buf;

    swprintf_s(buf, L"%d", year);
    vars[L"年"] = buf;
    vars[L"year"] = buf;

    swprintf_s(buf, L"%d", month);
    vars[L"月"] = buf;
    vars[L"month"] = buf;

    swprintf_s(buf, L"%02d", month);
    vars[L"月2"] = buf;

    swprintf_s(buf, L"%d", day);
    vars[L"日"] = buf;
    vars[L"day"] = buf;

    swprintf_s(buf, L"%02d", day);
    vars[L"日2"] = buf;

    // Weekday
    const wchar_t* weekDays[] = {L"日", L"一", L"二", L"三", L"四", L"五", L"六"};
    SYSTEMTIME st = {};
    st.wYear = year; st.wMonth = month; st.wDay = day;
    // GetDayOfWeek using Zeller
    int m = month, y = year;
    if (m < 3) { m += 12; y--; }
    int c = y / 100;
    int yy = y % 100;
    int w = (yy + yy / 4 + c / 4 - 2 * c + 26 * (m + 1) / 10 + day - 1) % 7;
    w = (w + 7) % 7;
    vars[L"星期"] = std::wstring(L"星期") + weekDays[w];
    vars[L"weekday"] = std::wstring(L"周") + weekDays[w];

    // Lunar variables
    LunarDate lunar = LunarConverter::solarToLunar(year, month, day);
    if (lunar.year > 0) {
        vars[L"农历年"] = lunar.yearGanZhi + L"年";
        vars[L"生肖"] = lunar.animalYear;
        vars[L"农历月"] = LunarConverter::lunarMonthString(lunar.month);
        vars[L"农历日"] = LunarConverter::lunarDayString(lunar.day);
        vars[L"农历"] = LunarConverter::lunarDateString(lunar);
        vars[L"lunar_date"] = vars[L"农历"];
        if (lunar.isLeapMonth) {
            vars[L"农历月"] = L"闰" + vars[L"农历月"];
        }
    }

    // 兼容任务栏旧版模板，预览与实际显示共用同一套替换规则。
    vars[L"time_h"] = vars[L"时2"];
    vars[L"time_m"] = vars[L"分2"];
    vars[L"month_padded"] = vars[L"月2"];
    vars[L"day_padded"] = vars[L"日2"];
    vars[L"weekday_num"] = std::to_wstring(w == 0 ? 7 : w);
    vars[L"lunar_year"] = vars[L"农历年"];
    vars[L"lunar_month"] = vars[L"农历月"];
    vars[L"lunar_day"] = vars[L"农历日"];
    vars[L"lunar_zodiac"] = vars[L"生肖"];
    vars[L"newline"] = vars[L"n"] = L"\n";

    // Solar term
    std::wstring termName = SolarTerms::solarTermName(year, month, day);
    if (!termName.empty()) {
        vars[L"节气"] = termName;
    } else {
        vars[L"节气"] = L"";
    }

    // Holiday
    std::wstring holidayName = Holidays::holidayName(year, month, day);
    if (!holidayName.empty()) {
        vars[L"节日"] = holidayName;
    } else {
        vars[L"节日"] = L"";
    }

    // Replace %variable% patterns
    std::wstring result = templateStr;
    size_t pos = 0;
    while ((pos = result.find(L'%', pos)) != std::wstring::npos) {
        size_t endPos = result.find(L'%', pos + 1);
        if (endPos == std::wstring::npos) break;

        std::wstring varName = result.substr(pos + 1, endPos - pos - 1);
        auto it = vars.find(varName);
        if (it != vars.end()) {
            result.replace(pos, endPos - pos + 1, it->second);
            pos += it->second.size();
        } else {
            pos = endPos + 1;
        }
    }

    return result;
}

std::vector<DateTimeFormatter::VariableDesc> DateTimeFormatter::availableVariables()
{
    return {
        {L"时间", L"当前时间 HH:MM"},
        {L"时间秒", L"当前时间 HH:MM:SS"},
        {L"时", L"小时(不补零)"},
        {L"时2", L"小时(补零)"},
        {L"分", L"分钟(不补零)"},
        {L"分2", L"分钟(补零)"},
        {L"日期", L"完整日期 YYYY年M月D日"},
        {L"年", L"年份"},
        {L"月", L"月份(不补零)"},
        {L"月2", L"月份(补零)"},
        {L"日", L"日期(不补零)"},
        {L"日2", L"日期(补零)"},
        {L"星期", L"星期X"},
        {L"农历", L"完整农历日期"},
        {L"农历年", L"干支年"},
        {L"生肖", L"生肖"},
        {L"农历月", L"农历月份"},
        {L"农历日", L"农历日期"},
        {L"节气", L"节气名称(当天有则显示)"},
        {L"节日", L"节日名称(当天有则显示)"},
    };
}

DateTimeFormatter::DefaultTemplates DateTimeFormatter::defaultTemplates()
{
    DefaultTemplates t;
    t.timeLine = L"%时间%";
    t.dateLine = L"%年%年%月%月%日%日 %星期%";
    t.lunarLine = L"%农历% %节气%%节日%";
    t.tooltip = L"%日期% %时间%\n%农历% %节气%%节日%";
    return t;
}

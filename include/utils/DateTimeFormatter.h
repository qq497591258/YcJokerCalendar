#ifndef DATETIMEFORMATTER_H
#define DATETIMEFORMATTER_H

#include <string>
#include <vector>
#include <utility>

/**
 * 日期时间模板格式化引擎
 * 支持 %变量% 模板语法
 */
class DateTimeFormatter
{
public:
    static std::wstring format(const std::wstring& templateStr,
                               int year, int month, int day,
                               int hour = 0, int minute = 0, int second = 0);

    struct VariableDesc {
        std::wstring name;
        std::wstring description;
    };
    static std::vector<VariableDesc> availableVariables();

    struct DefaultTemplates {
        std::wstring timeLine;
        std::wstring dateLine;
        std::wstring lunarLine;
        std::wstring tooltip;
    };
    static DefaultTemplates defaultTemplates();
};

#endif // DATETIMEFORMATTER_H

#include "lunar/SolarTerms.h"
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const wchar_t* SolarTerms::termNames[] = {
    L"小寒", L"大寒", L"立春", L"雨水", L"惊蛰", L"春分",
    L"清明", L"谷雨", L"立夏", L"小满", L"芒种", L"夏至",
    L"小暑", L"大暑", L"立秋", L"处暑", L"白露", L"秋分",
    L"寒露", L"霜降", L"立冬", L"小雪", L"大雪", L"冬至"
};

// 节气对应的太阳黄经角度
static double termAngles[] = {
    285, 300, 315, 330, 345, 0,
    15, 30, 45, 60, 75, 90,
    105, 120, 135, 150, 165, 180,
    195, 210, 225, 240, 255, 270
};

std::vector<SolarTerm> SolarTerms::solarTermsForYear(int year)
{
    std::vector<SolarTerm> terms;
    for (int i = 0; i < 24; i++) {
        SolarTerm st;
        st.index = i;
        st.name = termNames[i];
        st.year = year;
        calculateTermDate(year, i, st.month, st.day);
        terms.push_back(st);
    }
    return terms;
}

int SolarTerms::firstTermDay(int year, int month)
{
    if (month < 1 || month > 12) return 0;
    int termMonth, day;
    calculateTermDate(year, (month - 1) * 2, termMonth, day);
    return day;
}

SolarTerm SolarTerms::solarTermForDate(int year, int month, int day)
{
    SolarTerm result = {};
    auto terms = solarTermsForYear(year);
    for (const auto& t : terms) {
        if (t.month == month && t.day == day) {
            return t;
        }
    }
    return result;
}

std::wstring SolarTerms::solarTermName(int year, int month, int day)
{
    auto t = solarTermForDate(year, month, day);
    return t.name;
}

void SolarTerms::calculateTermDate(int year, int termIndex, int& outMonth, int& outDay)
{
    // 使用寿星公式计算节气日期
    // Y = year % 100 (世纪内的年份)
    // D = 0.2422
    // L = Y/4 (闰年数，向下取整)
    // C = 世纪常数

    int Y = (year % 100 == 0) ? 100 : year % 100;
    int century = year / 100;

    // 20世纪和21世纪的C值
    double C;
    if (century < 20 || year == 2000) {
        // 20世纪C值表
        static double C20[] = {
            6.11, 20.84, 4.15, 19.04, 6.11, 20.84,
            5.59, 20.88, 6.318, 21.86, 6.5, 22.2,
            7.928, 23.65, 8.35, 23.95, 8.44, 23.822,
            9.098, 24.218, 8.218, 23.08, 7.9, 22.6
        };
        C = C20[termIndex];
    } else {
        // 21世纪C值表
        static double C21[] = {
            5.4055, 20.12, 3.87, 18.73, 5.63, 20.646,
            4.81, 20.1, 5.52, 21.04, 5.678, 21.37,
            7.108, 22.83, 7.5, 23.13, 7.646, 23.042,
            8.318, 23.438, 7.438, 22.36, 7.18, 21.94
        };
        C = C21[termIndex];
    }

    double D = 0.2422;
    // 当年闰日只影响三月起的节气。
    int L = termIndex < 4 ? (Y - 1) / 4 : Y / 4;

    int dayValue = (int)(Y * D + C) - L;

    // 确定月份
    outMonth = termIndex / 2 + 1;
    if (outMonth > 12) outMonth = 12;

    // 特殊年份修正
    // 小寒: 2019年1月5日→6日
    if (termIndex == 0 && year == 2019) dayValue = 6;

    outDay = dayValue;

    // 确保日期在合理范围内
    if (outDay < 1) outDay = 1;
    int maxDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (outMonth == 2 && (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))) {
        maxDays[1] = 29;
    }
    if (outDay > maxDays[outMonth - 1]) outDay = maxDays[outMonth - 1];
}

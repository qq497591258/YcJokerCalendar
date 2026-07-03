#include "lunar/SolarTerms.h"

const QString SolarTerms::termNames[] = {
    "小寒","大寒","立春","雨水","惊蛰","春分",
    "清明","谷雨","立夏","小满","芒种","夏至",
    "小暑","大暑","立秋","处暑","白露","秋分",
    "寒露","霜降","立冬","小雪","大雪","冬至"
};

QList<SolarTerm> SolarTerms::solarTermsForYear(int year)
{
    QList<SolarTerm> terms;
    for (int i = 0; i < 24; ++i) {
        SolarTerm term;
        term.name = termNames[i];
        term.date = calculateTermDate(year, i);
        term.index = i;
        terms.append(term);
    }
    return terms;
}

SolarTerm SolarTerms::solarTermForDate(const QDate &date)
{
    QList<SolarTerm> terms = solarTermsForYear(date.year());
    for (const auto &term : terms) {
        if (term.date == date) {
            return term;
        }
    }

    SolarTerm empty;
    empty.index = -1;
    return empty;
}

QString SolarTerms::solarTermName(const QDate &date)
{
    SolarTerm term = solarTermForDate(date);
    return term.index >= 0 ? term.name : QString();
}

QDate SolarTerms::calculateTermDate(int year, int termIndex)
{
    // 使用近似公式计算节气日期
    // 基于《天文算法》的简化版本
    // 精度约±1天

    // 二十节气对应的近似日期（每月2个节气）
    // 用世纪数进行修正
    int century = year / 100;
    double C; // 修正系数

    // 每个节气的修正系数 (20世纪和21世纪)
    // 格式: {20世纪C值, 21世纪C值}
    static const double termC[][2] = {
        {6.11,  5.4055},   // 小寒
        {20.84, 20.12},    // 大寒
        {4.6295, 3.87},    // 立春
        {19.4599, 18.73},  // 雨水
        {6.3826, 5.63},    // 惊蛰
        {21.4155, 20.646}, // 春分
        {5.59,  4.81},     // 清明
        {20.888, 20.1},    // 谷雨
        {6.318,  5.52},    // 立夏
        {21.86,  21.04},   // 小满
        {6.5,    5.678},   // 芒种
        {22.2,   21.37},   // 夏至
        {7.928,  7.108},   // 小暑
        {23.65,  22.83},   // 大暑
        {8.35,   7.5},     // 立秋
        {23.95,  23.13},   // 处暑
        {8.44,   7.646},   // 白露
        {23.822, 23.042},  // 秋分
        {9.098,  8.318},   // 寒露
        {24.218, 23.438},  // 霜降
        {8.218,  7.438},   // 立冬
        {23.08,  22.36},   // 小雪
        {7.9,    7.18},    // 大雪
        {22.6,   21.94},   // 冬至
    };

    int centuryIdx = (century == 20) ? 0 : 1;
    if (century < 20) centuryIdx = 0;
    if (century > 21) centuryIdx = 1;

    C = termC[termIndex][centuryIdx];

    // 节气所在月份
    int month = termIndex / 2 + 1;
    if (month > 12) month = 12;

    // Y = year % 100
    int Y = year % 100;

    // 近似日期计算
    double day = Y * 0.2422 + C - (Y / 4);

    // 特殊年份修正（已知的偏差）
    // 这里只做基础修正
    int intDay = qRound(day);

    // 边界检查
    intDay = qBound(1, intDay, 31);

    return QDate(year, month, intDay);
}

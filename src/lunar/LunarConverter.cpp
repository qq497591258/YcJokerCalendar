#include "lunar/LunarConverter.h"
#include "lunar/SolarTerms.h"

// 农历数据表 1900-2100
const unsigned int LunarConverter::lunarInfo[] = {
    0x04bd8,0x04ae0,0x0a570,0x054d5,0x0d260,0x0d950,0x16554,0x056a0,0x09ad0,0x055d2,
    0x04ae0,0x0a5b6,0x0a4d0,0x0d250,0x1d255,0x0b540,0x0d6a0,0x0ada2,0x095b0,0x14977,
    0x04970,0x0a4b0,0x0b4b5,0x06a50,0x06d40,0x1ab54,0x02b60,0x09570,0x052f2,0x04970,
    0x06566,0x0d4a0,0x0ea50,0x06e95,0x05ad0,0x02b60,0x186e3,0x092e0,0x1c8d7,0x0c950,
    0x0d4a0,0x1d8a6,0x0b550,0x056a0,0x1a5b4,0x025d0,0x092d0,0x0d2b2,0x0a950,0x0b557,
    0x06ca0,0x0b550,0x15355,0x04da0,0x0a5b0,0x14573,0x052b0,0x0a9a8,0x0e950,0x06aa0,
    0x0aea6,0x0ab50,0x04b60,0x0aae4,0x0a570,0x05260,0x0f263,0x0d950,0x05b57,0x056a0,
    0x096d0,0x04dd5,0x04ad0,0x0a4d0,0x0d4d4,0x0d250,0x0d558,0x0b540,0x0b6a0,0x195a6,
    0x095b0,0x049b0,0x0a974,0x0a4b0,0x0b27a,0x06a50,0x06d40,0x0af46,0x0ab60,0x09570,
    0x04af5,0x04970,0x064b0,0x074a3,0x0ea50,0x06b58,0x05ac0,0x0ab60,0x096d5,0x092e0,
    0x0c960,0x0d954,0x0d4a0,0x0da50,0x07552,0x056a0,0x0abb7,0x025d0,0x092d0,0x0cab5,
    0x0a950,0x0b4a0,0x0baa4,0x0ad50,0x055d9,0x04ba0,0x0a5b0,0x15176,0x052b0,0x0a930,
    0x07954,0x06aa0,0x0ad50,0x05b52,0x04b60,0x0a6e6,0x0a4e0,0x0d260,0x0ea65,0x0d530,
    0x05aa0,0x076a3,0x096d0,0x04afb,0x04ad0,0x0a4d0,0x1d0b6,0x0d250,0x0d520,0x0dd45,
    0x0b5a0,0x056d0,0x055b2,0x049b0,0x0a577,0x0a4b0,0x0aa50,0x1b255,0x06d20,0x0ada0,
    0x14b63,0x09370,0x049f8,0x04970,0x064b0,0x168a6,0x0ea50,0x06b20,0x1a6c4,0x0aae0,
    0x092e0,0x0d2e3,0x0c960,0x0d557,0x0d4a0,0x0da50,0x05d55,0x056a0,0x0a6d0,0x055d4,
    0x052d0,0x0a9b8,0x0a950,0x0b4a0,0x0b6a6,0x0ad50,0x055a0,0x0aba4,0x0a5b0,0x052b0,
    0x0b273,0x06930,0x07337,0x06aa0,0x0ad50,0x14b55,0x04b60,0x0a570,0x054e4,0x0d160,
    0x0e968,0x0d520,0x0daa0,0x16aa6,0x056d0,0x04ae0,0x0a9d4,0x0a4d0,0x0d150,0x0f252,
    0x0d520
};

const wchar_t* LunarConverter::ganNames[] = {
    L"甲",L"乙",L"丙",L"丁",L"戊",L"己",L"庚",L"辛",L"壬",L"癸"
};

const wchar_t* LunarConverter::zhiNames[] = {
    L"子",L"丑",L"寅",L"卯",L"辰",L"巳",L"午",L"未",L"申",L"酉",L"戌",L"亥"
};

const wchar_t* LunarConverter::animalNames[] = {
    L"鼠",L"牛",L"虎",L"兔",L"龙",L"蛇",L"马",L"羊",L"猴",L"鸡",L"狗",L"猪"
};

const wchar_t* LunarConverter::lunarMonthNames[] = {
    L"正月",L"二月",L"三月",L"四月",L"五月",L"六月",
    L"七月",L"八月",L"九月",L"十月",L"冬月",L"腊月"
};

const wchar_t* LunarConverter::lunarDayNames[] = {
    L"初一",L"初二",L"初三",L"初四",L"初五",L"初六",L"初七",L"初八",L"初九",L"初十",
    L"十一",L"十二",L"十三",L"十四",L"十五",L"十六",L"十七",L"十八",L"十九",L"二十",
    L"廿一",L"廿二",L"廿三",L"廿四",L"廿五",L"廿六",L"廿七",L"廿八",L"廿九",L"三十"
};

int LunarConverter::daysInLunarYear(int year)
{
    int sum = 348;
    for (int i = 0x8000; i > 0x8; i >>= 1) {
        sum += (lunarInfo[year - 1900] & i) ? 1 : 0;
    }
    return sum + daysInLeapMonth(year);
}

int LunarConverter::daysInLunarMonth(int year, int month)
{
    if (year < 1900 || year > 2100 || month < 1 || month > 12) return 0;
    return (lunarInfo[year - 1900] & (0x10000 >> month)) ? 30 : 29;
}

bool LunarConverter::isLeapMonth(int year, int month)
{
    return leapMonth(year) == month;
}

int LunarConverter::leapMonth(int year)
{
    return lunarInfo[year - 1900] & 0xf;
}

int LunarConverter::daysInLeapMonth(int year)
{
    if (leapMonth(year)) {
        return (lunarInfo[year - 1900] & 0x10000) ? 30 : 29;
    }
    return 0;
}

LunarDate LunarConverter::solarToLunar(int year, int month, int day)
{
    LunarDate lunar = {};

    if (year < 1900 || year > 2100) return lunar;

    // 以1900年1月31日（农历1900年正月初一）为基准
    // 计算从基准日期到目标日期的天数差
    int baseYear = 1900, baseMonth = 1, baseDay = 31;
    long long offset = daysBetween(baseYear, baseMonth, baseDay, year, month, day);

    if (offset < 0) return lunar;

    // 计算农历年
    int lunarYear = 1900;
    int daysInYear = daysInLunarYear(lunarYear);
    while (offset >= daysInYear) {
        offset -= daysInYear;
        lunarYear++;
        daysInYear = daysInLunarYear(lunarYear);
    }

    // 计算农历月（含闰月）
    int leap = leapMonth(lunarYear);
    bool isLeap = false;
    int lunarMonth = 1;

    for (int i = 1; i <= 12; i++) {
        int daysInM = daysInLunarMonth(lunarYear, i);
        if (offset < daysInM) {
            lunarMonth = i;
            isLeap = false;
            break;
        }
        offset -= daysInM;

        if (leap == i) {
            int leapDays = daysInLeapMonth(lunarYear);
            if (offset < leapDays) {
                lunarMonth = i;
                isLeap = true;
                break;
            }
            offset -= leapDays;
        }

        if (i == 12) {
            lunarMonth = 12;
            isLeap = false;
        }
    }

    int lunarDay = static_cast<int>(offset) + 1;

    lunar.year = lunarYear;
    lunar.month = lunarMonth;
    lunar.day = lunarDay;
    lunar.isLeapMonth = isLeap;
    lunar.monthDays = isLeap ? daysInLeapMonth(lunarYear) : daysInLunarMonth(lunarYear, lunarMonth);
    // 以公历日为单位换日；月柱在每月首个“节”的当天换月，不按农历初一切换。
    const auto cycle = [](long long index) {
        const int n = static_cast<int>((index % 60 + 60) % 60);
        return std::wstring(ganNames[n % 10]) + zhiNames[n % 12];
    };
    // 2000-01-07 为甲子日，1984 年立春起为丙寅月。
    lunar.dayGanZhi = cycle(daysBetween(2000, 1, 7, year, month, day));
    lunar.monthGanZhi = cycle((year - 1984) * 12 + month - (day < SolarTerms::firstTermDay(year, month)));
    lunar.yearGanZhi = ganZhiYear(lunarYear);
    lunar.animalYear = animalYear(lunarYear);

    return lunar;
}

void LunarConverter::lunarToSolar(int lunarYear, int lunarMonth, int lunarDay, bool isLeapMonthFlag,
                                   int& outYear, int& outMonth, int& outDay)
{
    outYear = outMonth = outDay = 0;
    if (lunarYear < 1900 || lunarYear > 2100) return;

    // 从1900年1月31日开始累加天数
    long long offset = 0;

    for (int y = 1900; y < lunarYear; y++) {
        offset += daysInLunarYear(y);
    }

    int leap = leapMonth(lunarYear);
    for (int m = 1; m < lunarMonth; m++) {
        offset += daysInLunarMonth(lunarYear, m);
        if (leap == m) {
            offset += daysInLeapMonth(lunarYear);
        }
    }

    if (isLeapMonthFlag && leap == lunarMonth) {
        offset += daysInLunarMonth(lunarYear, lunarMonth);
    }

    offset += lunarDay - 1;

    // 将 offset 转换为公历日期
    addDaysToDate(1900, 1, 31, (int)offset, outYear, outMonth, outDay);
}

std::wstring LunarConverter::lunarDateString(const LunarDate& lunar)
{
    if (lunar.year == 0) return L"";

    std::wstring result;
    result += lunar.yearGanZhi + L"年 ";
    if (lunar.isLeapMonth) {
        result += L"闰";
    }
    if (lunar.month >= 1 && lunar.month <= 12) {
        result += lunarMonthNames[lunar.month - 1];
    }
    if (lunar.day >= 1 && lunar.day <= 30) {
        result += lunarDayNames[lunar.day - 1];
    }
    return result;
}

std::wstring LunarConverter::lunarDayString(int day)
{
    if (day >= 1 && day <= 30) return lunarDayNames[day - 1];
    return L"";
}

std::wstring LunarConverter::lunarMonthString(int month)
{
    if (month >= 1 && month <= 12) return lunarMonthNames[month - 1];
    return L"";
}

std::wstring LunarConverter::ganZhiYear(int lunarYear)
{
    int ganIdx = (lunarYear - 4) % 10;
    int zhiIdx = (lunarYear - 4) % 12;
    return std::wstring(ganNames[ganIdx]) + zhiNames[zhiIdx];
}

std::wstring LunarConverter::animalYear(int lunarYear)
{
    int idx = (lunarYear - 4) % 12;
    return animalNames[idx];
}

long long LunarConverter::daysBetween(int y1, int m1, int d1, int y2, int m2, int d2)
{
    // 将日期转换为 Julian Day Number
    auto toJDN = [](int y, int m, int d) -> long long {
        long long a = (14 - m) / 12;
        long long y2 = y + 4800 - a;
        long long m2 = m + 12 * a - 3;
        return d + (153 * m2 + 2) / 5 + 365 * y2 + y2 / 4 - y2 / 100 + y2 / 400 - 32045;
    };
    return toJDN(y2, m2, d2) - toJDN(y1, m1, d1);
}

void LunarConverter::addDaysToDate(int year, int month, int day, int daysToAdd,
                                    int& outYear, int& outMonth, int& outDay)
{
    // Convert to Julian Day Number, add days, convert back
    long long a = (14 - month) / 12;
    long long y2 = year + 4800 - a;
    long long m2 = month + 12 * a - 3;
    long long jdn = day + (153 * m2 + 2) / 5 + 365 * y2 + y2 / 4 - y2 / 100 + y2 / 400 - 32045;
    jdn += daysToAdd;

    // Convert JDN back to Gregorian date
    long long f = jdn + 1401 + (((4 * jdn + 274277) / 146097) * 3) / 4 - 38;
    long long e = 4 * f + 3;
    long long g = (e % 1461) / 4;
    long long h = 5 * g + 2;
    outDay = (int)((h % 153) / 5) + 1;
    outMonth = (int)((h / 153 + 2) % 12) + 1;
    outYear = (int)(e / 1461 - 4716 + (14 - outMonth) / 12);
}

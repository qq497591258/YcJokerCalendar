#include <QTest>
#include <QDate>
#include "lunar/LunarConverter.h"
#include "lunar/SolarTerms.h"
#include "lunar/Holidays.h"

class LunarTest : public QObject
{
    Q_OBJECT

private slots:
    void testSolarToLunar();
    void testLunarToSolar();
    void testGanZhiYear();
    void testAnimalYear();
    void testSolarTerms();
    void testHolidays();
    void testKnownDates();
};

void LunarTest::testSolarToLunar()
{
    // 2024年6月24日 → 农历甲辰年 五月十九
    QDate solar(2024, 6, 24);
    LunarDate lunar = LunarConverter::solarToLunar(solar);

    QCOMPARE(lunar.year, 2024);
    QCOMPARE(lunar.month, 5);
    QCOMPARE(lunar.day, 19);
    QCOMPARE(lunar.isLeapMonth, false);
}

void LunarTest::testLunarToSolar()
{
    // 农历2024年五月十九 → 公历2024年6月24日
    QDate solar = LunarConverter::lunarToSolar(2024, 5, 19);
    QVERIFY(solar.isValid());
    QCOMPARE(solar.year(), 2024);
    QCOMPARE(solar.month(), 6);
    QCOMPARE(solar.day(), 24);
}

void LunarTest::testGanZhiYear()
{
    // 2024年 = 甲辰
    QCOMPARE(LunarConverter::ganZhiYear(2024), QString("甲辰"));
    // 2000年 = 庚辰
    QCOMPARE(LunarConverter::ganZhiYear(2000), QString("庚辰"));
    // 1900年 = 庚子
    QCOMPARE(LunarConverter::ganZhiYear(1900), QString("庚子"));
}

void LunarTest::testAnimalYear()
{
    QCOMPARE(LunarConverter::animalYear(2024), QString("龙"));
    QCOMPARE(LunarConverter::animalYear(2023), QString("兔"));
    QCOMPARE(LunarConverter::animalYear(2000), QString("龙"));
    QCOMPARE(LunarConverter::animalYear(1996), QString("鼠"));
}

void LunarTest::testSolarTerms()
{
    // 2024年应该有24个节气
    QList<SolarTerm> terms = SolarTerms::solarTermsForYear(2024);
    QCOMPARE(terms.size(), 24);

    // 第一个节气应该是小寒
    QCOMPARE(terms.first().name, QString("小寒"));
    // 最后一个节气应该是冬至
    QCOMPARE(terms.last().name, QString("冬至"));
}

void LunarTest::testHolidays()
{
    // 元旦
    QDate newYear(2024, 1, 1);
    QString name = Holidays::holidayName(newYear);
    QCOMPARE(name, QString("元旦"));

    // 国庆
    QDate national(2024, 10, 1);
    name = Holidays::holidayName(national);
    QCOMPARE(name, QString("国庆节"));
}

void LunarTest::testKnownDates()
{
    // 测试一些已知日期
    struct TestDate {
        int solarYear, solarMonth, solarDay;
        int lunarYear, lunarMonth, lunarDay;
    };

    QList<TestDate> testDates = {
        {2000, 1, 1, 1999, 11, 25},   // 2000年元旦 = 农历1999年十一月廿五
        {2024, 2, 10, 2024, 1, 1},     // 2024年春节（大年初一）
        {2024, 1, 1, 2023, 11, 20},    // 2024年元旦 = 农历2023年十一月二十
    };

    for (const auto &td : testDates) {
        QDate solar(td.solarYear, td.solarMonth, td.solarDay);
        LunarDate lunar = LunarConverter::solarToLunar(solar);
        QCOMPARE(lunar.year, td.lunarYear);
        QCOMPARE(lunar.month, td.lunarMonth);
        QCOMPARE(lunar.day, td.lunarDay);
    }
}

QTEST_MAIN(LunarTest)
#include "test_lunar.moc"

#include <QTest>
#include <QTemporaryFile>
#include "sync/IcsParser.h"
#include "sync/IcsExporter.h"
#include "models/Event.h"

class IcsTest : public QObject
{
    Q_OBJECT

private slots:
    void testParseBasicEvent();
    void testParseMultiEvent();
    void testExportEvents();
    void testRoundTrip();
};

void IcsTest::testParseBasicEvent()
{
    QByteArray icsData =
        "BEGIN:VCALENDAR\r\n"
        "VERSION:2.0\r\n"
        "BEGIN:VEVENT\r\n"
        "SUMMARY:测试事件\r\n"
        "DTSTART:20240624T100000\r\n"
        "DTEND:20240624T110000\r\n"
        "UID:test1@ycjokercalendar\r\n"
        "END:VEVENT\r\n"
        "END:VCALENDAR\r\n";

    IcsParser parser;
    QList<IcsEvent> events = parser.parseData(icsData);

    QCOMPARE(events.size(), 1);
    QCOMPARE(events[0].summary, QString("测试事件"));
    QCOMPARE(events[0].dtStart, QString("20240624T100000"));
    QCOMPARE(events[0].uid, QString("test1@ycjokercalendar"));
}

void IcsTest::testParseMultiEvent()
{
    QByteArray icsData =
        "BEGIN:VCALENDAR\r\n"
        "VERSION:2.0\r\n"
        "BEGIN:VEVENT\r\n"
        "SUMMARY:事件1\r\n"
        "DTSTART:20240624T090000\r\n"
        "UID:test1@ycjokercalendar\r\n"
        "END:VEVENT\r\n"
        "BEGIN:VEVENT\r\n"
        "SUMMARY:事件2\r\n"
        "DTSTART:20240625T140000\r\n"
        "UID:test2@ycjokercalendar\r\n"
        "END:VEVENT\r\n"
        "END:VCALENDAR\r\n";

    IcsParser parser;
    QList<IcsEvent> events = parser.parseData(icsData);

    QCOMPARE(events.size(), 2);
    QCOMPARE(events[0].summary, QString("事件1"));
    QCOMPARE(events[1].summary, QString("事件2"));
}

void IcsTest::testExportEvents()
{
    QList<Event> events;
    Event e1;
    e1.id = 1;
    e1.title = "导出事件1";
    e1.date = QDate(2024, 6, 24);
    e1.time = QTime(10, 0);
    events.append(e1);

    Event e2;
    e2.id = 2;
    e2.title = "导出事件2";
    e2.date = QDate(2024, 6, 25);
    e2.time = QTime(14, 0);
    e2.repeatRule = "weekly";
    events.append(e2);

    IcsExporter exporter;
    QByteArray data = exporter.exportToData(events);

    QVERIFY(!data.isEmpty());
    QVERIFY(data.contains("BEGIN:VCALENDAR"));
    QVERIFY(data.contains("END:VCALENDAR"));
    QVERIFY(data.contains("SUMMARY:导出事件1"));
    QVERIFY(data.contains("RRULE:FREQ=WEEKLY"));
}

void IcsTest::testRoundTrip()
{
    // 导出 → 解析 → 验证
    QList<Event> originalEvents;
    Event e;
    e.id = 1;
    e.title = "往返测试";
    e.date = QDate(2024, 12, 25);
    e.time = QTime(9, 30);
    e.description = "测试描述";
    e.repeatRule = "yearly";
    originalEvents.append(e);

    IcsExporter exporter;
    QByteArray data = exporter.exportToData(originalEvents);

    IcsParser parser;
    QList<IcsEvent> parsedEvents = parser.parseData(data);

    QCOMPARE(parsedEvents.size(), 1);
    QCOMPARE(parsedEvents[0].summary, QString("往返测试"));
    QCOMPARE(parsedEvents[0].rrule, QString("FREQ=YEARLY"));
}

QTEST_MAIN(IcsTest)
#include "test_ics.moc"

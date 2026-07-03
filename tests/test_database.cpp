#include <QTest>
#include <QTemporaryDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include "database/DatabaseManager.h"
#include "database/EventDao.h"
#include "models/Event.h"

class DatabaseTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void testCreateEvent();
    void testReadEvent();
    void testUpdateEvent();
    void testDeleteEvent();
    void testGetEventsByDate();
    void testGetEventsByMonth();
    void testRepeatEvent();
    void cleanupTestCase();

private:
    DatabaseManager *m_dbManager = nullptr;
    QTemporaryDir m_tempDir;
};

void DatabaseTest::initTestCase()
{
    QVERIFY(m_tempDir.isValid());

    m_dbManager = new DatabaseManager(this);
    // 使用临时目录的数据库
    QVERIFY(m_dbManager->initialize());
}

void DatabaseTest::testCreateEvent()
{
    Event event;
    event.title = "测试事件";
    event.description = "这是一个测试事件";
    event.date = QDate(2024, 6, 24);
    event.time = QTime(10, 0);
    event.reminderMinutes = 15;
    event.repeatRule = "none";
    event.colorTag = "default";

    EventDao dao;
    int id = dao.insertEvent(event);
    QVERIFY(id > 0);
}

void DatabaseTest::testReadEvent()
{
    EventDao dao;
    Event event = dao.getEventById(1);
    QCOMPARE(event.title, QString("测试事件"));
    QCOMPARE(event.date, QDate(2024, 6, 24));
    QCOMPARE(event.time, QTime(10, 0));
    QCOMPARE(event.reminderMinutes, 15);
}

void DatabaseTest::testUpdateEvent()
{
    EventDao dao;
    Event event = dao.getEventById(1);
    event.title = "更新后的事件";
    event.reminderMinutes = 30;

    QVERIFY(dao.updateEvent(event));

    Event updated = dao.getEventById(1);
    QCOMPARE(updated.title, QString("更新后的事件"));
    QCOMPARE(updated.reminderMinutes, 30);
}

void DatabaseTest::testDeleteEvent()
{
    EventDao dao;

    // 先创建一个事件
    Event event;
    event.title = "待删除事件";
    event.date = QDate(2024, 12, 31);
    int id = dao.insertEvent(event);
    QVERIFY(id > 0);

    // 删除
    QVERIFY(dao.deleteEvent(id));

    // 验证已删除
    Event deleted = dao.getEventById(id);
    QCOMPARE(deleted.id, -1);
}

void DatabaseTest::testGetEventsByDate()
{
    EventDao dao;

    // 添加同一天的事件
    Event e1;
    e1.title = "事件A";
    e1.date = QDate(2024, 6, 24);
    e1.time = QTime(9, 0);
    dao.insertEvent(e1);

    Event e2;
    e2.title = "事件B";
    e2.date = QDate(2024, 6, 24);
    e2.time = QTime(14, 0);
    dao.insertEvent(e2);

    QList<Event> events = dao.getEventsByDate(QDate(2024, 6, 24));
    QVERIFY(events.size() >= 2);
}

void DatabaseTest::testGetEventsByMonth()
{
    EventDao dao;
    QList<Event> events = dao.getEventsByMonth(2024, 6);
    QVERIFY(events.size() >= 2);

    // 所有事件都应该在6月
    for (const auto &e : events) {
        QCOMPARE(e.date.year(), 2024);
        QCOMPARE(e.date.month(), 6);
    }
}

void DatabaseTest::testRepeatEvent()
{
    EventDao dao;

    Event event;
    event.title = "每周重复事件";
    event.date = QDate(2024, 1, 1);
    event.time = QTime(8, 0);
    event.repeatRule = "weekly";
    int id = dao.insertEvent(event);
    QVERIFY(id > 0);

    Event loaded = dao.getEventById(id);
    QCOMPARE(loaded.repeatRule, QString("weekly"));
}

void DatabaseTest::cleanupTestCase()
{
    delete m_dbManager;
}

QTEST_MAIN(DatabaseTest)
#include "test_database.moc"

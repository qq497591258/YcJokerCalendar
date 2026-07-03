#include "database/DatabaseManager.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QStandardPaths>
#include <QDir>
#include <QDebug>

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent)
{
}

DatabaseManager::~DatabaseManager()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
}

bool DatabaseManager::initialize()
{
    // 数据库路径
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    m_dbPath = dataDir + "/wincal.db";

    m_db = QSqlDatabase::addDatabase("QSQLITE");
    m_db.setDatabaseName(m_dbPath);

    if (!m_db.open()) {
        qCritical() << "Database open failed:" << m_db.lastError().text();
        return false;
    }

    // 启用外键约束
    QSqlQuery query("PRAGMA foreign_keys = ON", m_db);

    return createTables();
}

bool DatabaseManager::createTables()
{
    QSqlQuery query(m_db);

    // 事件表
    bool ok = query.exec(
        "CREATE TABLE IF NOT EXISTS events ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  title TEXT NOT NULL,"
        "  description TEXT DEFAULT '',"
        "  date TEXT NOT NULL,"
        "  time TEXT,"
        "  reminder_minutes INTEGER DEFAULT 0,"
        "  repeat_rule TEXT DEFAULT 'none',"
        "  color_tag TEXT DEFAULT 'default',"
        "  created_at TEXT DEFAULT (datetime('now','localtime')),"
        "  updated_at TEXT DEFAULT (datetime('now','localtime'))"
        ")"
    );
    if (!ok) {
        qCritical() << "Create events table failed:" << query.lastError().text();
        return false;
    }

    // 便签表
    ok = query.exec(
        "CREATE TABLE IF NOT EXISTS notes ("
        "  date TEXT PRIMARY KEY,"
        "  content TEXT DEFAULT '',"
        "  updated_at TEXT DEFAULT (datetime('now','localtime'))"
        ")"
    );
    if (!ok) {
        qCritical() << "Create notes table failed:" << query.lastError().text();
        return false;
    }

    return migrate();
}

bool DatabaseManager::migrate()
{
    // 未来数据库迁移在此添加
    return true;
}

QSqlDatabase DatabaseManager::database() const
{
    return m_db;
}

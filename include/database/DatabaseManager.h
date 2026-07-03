#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QString>
#include <QSqlDatabase>

class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager();

    bool initialize();
    QSqlDatabase database() const;

private:
    bool createTables();
    bool migrate();

    QString m_dbPath;
    QSqlDatabase m_db;
};

#endif // DATABASEMANAGER_H

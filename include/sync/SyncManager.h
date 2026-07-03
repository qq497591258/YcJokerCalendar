#ifndef SYNCMANAGER_H
#define SYNCMANAGER_H

#include <QObject>

class SyncManager : public QObject
{
    Q_OBJECT

public:
    explicit SyncManager(QObject *parent = nullptr);

    bool importIcs(const QString &filePath);
    bool exportIcs(const QString &filePath);
    bool syncWithCalDAV(const QString &url, const QString &username, const QString &password);

signals:
    void syncStarted();
    void syncFinished(bool success, const QString &message);
    void syncProgress(int percent);
};

#endif // SYNCMANAGER_H

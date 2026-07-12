#ifndef SYNCMANAGER_H
#define SYNCMANAGER_H

#include <string>
#include <functional>

class SyncManager
{
public:
    SyncManager();

    bool importIcs(const std::wstring& filePath);
    bool exportIcs(const std::wstring& filePath);
    bool syncWithCalDAV(const std::wstring& url, const std::wstring& username, const std::wstring& password);

    std::function<void()> onSyncStarted;
    std::function<void(bool success, const std::wstring& message)> onSyncFinished;
    std::function<void(int percent)> onSyncProgress;
};

#endif // SYNCMANAGER_H

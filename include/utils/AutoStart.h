#ifndef AUTOSTART_H
#define AUTOSTART_H

#include <QObject>

class AutoStart : public QObject
{
    Q_OBJECT

public:
    explicit AutoStart(QObject *parent = nullptr);

    bool isEnabled() const;
    bool setEnabled(bool enabled);

private:
    QString m_appPath;
    QString m_regKey;
};

#endif // AUTOSTART_H

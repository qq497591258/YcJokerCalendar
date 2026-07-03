#ifndef GLOBALHOTKEY_H
#define GLOBALHOTKEY_H

#include <QObject>
#include <QAbstractNativeEventFilter>

class GlobalHotkey : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT

public:
    explicit GlobalHotkey(QObject *parent = nullptr);
    ~GlobalHotkey();

    bool registerHotkey(const QString &sequence);
    void unregisterHotkey();
    bool isRegistered() const;

signals:
    void hotkeyPressed();

protected:
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    int m_hotkeyId = 0;
    bool m_registered = false;
    quint32 m_modifiers = 0;
    quint32 m_key = 0;
};

#endif // GLOBALHOTKEY_H

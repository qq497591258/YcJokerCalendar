#include "utils/GlobalHotkey.h"

#ifdef Q_OS_WIN
#include <Windows.h>
#endif

#include <QApplication>

GlobalHotkey::GlobalHotkey(QObject *parent)
    : QObject(parent)
{
#ifdef Q_OS_WIN
    qApp->installNativeEventFilter(this);
#endif
}

GlobalHotkey::~GlobalHotkey()
{
    unregisterHotkey();
#ifdef Q_OS_WIN
    qApp->removeNativeEventFilter(this);
#endif
}

bool GlobalHotkey::registerHotkey(const QString &sequence)
{
#ifdef Q_OS_WIN
    unregisterHotkey();

    // 解析热键序列，例如 "Win+C"
    m_modifiers = MOD_NOREPEAT;
    m_key = 0;

    QStringList parts = sequence.toUpper().split('+');
    for (const auto &part : parts) {
        QString key = part.trimmed();
        if (key == "WIN" || key == "META") {
            m_modifiers |= MOD_WIN;
        } else if (key == "CTRL" || key == "CONTROL") {
            m_modifiers |= MOD_CONTROL;
        } else if (key == "ALT") {
            m_modifiers |= MOD_ALT;
        } else if (key == "SHIFT") {
            m_modifiers |= MOD_SHIFT;
        } else if (key.length() == 1) {
            m_key = VkKeyScanW(key[0].unicode()) & 0xFF;
        } else if (key == "F1")  { m_key = VK_F1; }
        else if (key == "F2")  { m_key = VK_F2; }
        else if (key == "F3")  { m_key = VK_F3; }
        else if (key == "F4")  { m_key = VK_F4; }
        else if (key == "F5")  { m_key = VK_F5; }
        else if (key == "F6")  { m_key = VK_F6; }
        else if (key == "F7")  { m_key = VK_F7; }
        else if (key == "F8")  { m_key = VK_F8; }
        else if (key == "F9")  { m_key = VK_F9; }
        else if (key == "F10") { m_key = VK_F10; }
        else if (key == "F11") { m_key = VK_F11; }
        else if (key == "F12") { m_key = VK_F12; }
    }

    if (m_key == 0) return false;

    m_hotkeyId = 1; // 使用固定ID（单热键场景）
    if (!RegisterHotKey(nullptr, m_hotkeyId, m_modifiers, m_key)) {
        qWarning() << "RegisterHotKey failed, error:" << GetLastError();
        return false;
    }

    m_registered = true;
    return true;
#else
    Q_UNUSED(sequence)
    return false;
#endif
}

void GlobalHotkey::unregisterHotkey()
{
#ifdef Q_OS_WIN
    if (m_registered) {
        UnregisterHotKey(nullptr, m_hotkeyId);
        m_registered = false;
    }
#endif
}

bool GlobalHotkey::isRegistered() const
{
    return m_registered;
}

#ifdef Q_OS_WIN
bool GlobalHotkey::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(eventType)
    Q_UNUSED(result)

    MSG *msg = static_cast<MSG*>(message);
    if (msg->message == WM_HOTKEY && msg->wParam == m_hotkeyId) {
        emit hotkeyPressed();
        return true;
    }

    return false;
}
#endif

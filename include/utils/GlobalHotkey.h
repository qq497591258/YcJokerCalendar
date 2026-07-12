#ifndef GLOBALHOTKEY_H
#define GLOBALHOTKEY_H

#include <windows.h>
#include <string>
#include <functional>

class GlobalHotkey
{
public:
    GlobalHotkey();
    ~GlobalHotkey();

    bool registerHotkey(const std::wstring& sequence, HWND hwndMsg);
    void unregisterHotkey();
    bool isRegistered() const;

    std::function<void()> onHotkeyPressed;

    // 处理 WM_HOTKEY 消息
    bool handleHotkeyMessage(WPARAM wParam);

private:
    int m_hotkeyId = 1;
    bool m_registered = false;
    UINT m_modifiers = 0;
    UINT m_key = 0;
};

#endif // GLOBALHOTKEY_H

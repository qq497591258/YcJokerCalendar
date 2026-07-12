#include "utils/GlobalHotkey.h"
#include <windows.h>

GlobalHotkey::GlobalHotkey()
    : m_hotkeyId(1)
    , m_registered(false)
    , m_modifiers(0)
    , m_key(0)
{
}

GlobalHotkey::~GlobalHotkey()
{
    unregisterHotkey();
}

bool GlobalHotkey::registerHotkey(const std::wstring& sequence, HWND hwndMsg)
{
    unregisterHotkey();

    // Parse hotkey sequence like "Ctrl+Alt+D"
    UINT modifiers = 0;
    UINT key = 0;

    std::wstring seq = sequence;
    // Convert to uppercase for comparison
    for (auto& c : seq) c = towupper(c);

    if (seq.find(L"CTRL") != std::wstring::npos) modifiers |= MOD_CONTROL;
    if (seq.find(L"ALT") != std::wstring::npos) modifiers |= MOD_ALT;
    if (seq.find(L"SHIFT") != std::wstring::npos) modifiers |= MOD_SHIFT;
    if (seq.find(L"WIN") != std::wstring::npos) modifiers |= MOD_WIN;

    // Extract the key (last part after '+')
    size_t lastPlus = seq.rfind(L'+');
    std::wstring keyStr = (lastPlus != std::wstring::npos) ? seq.substr(lastPlus + 1) : seq;

    // Trim whitespace
    while (!keyStr.empty() && keyStr.front() == L' ') keyStr.erase(keyStr.begin());
    while (!keyStr.empty() && keyStr.back() == L' ') keyStr.pop_back();

    if (keyStr.size() == 1 && keyStr[0] >= L'A' && keyStr[0] <= L'Z') {
        key = L'A' + (keyStr[0] - L'A');
    } else if (keyStr == L"F1") key = VK_F1;
    else if (keyStr == L"F2") key = VK_F2;
    else if (keyStr == L"F3") key = VK_F3;
    else if (keyStr == L"F4") key = VK_F4;
    else if (keyStr == L"F5") key = VK_F5;
    else if (keyStr == L"F6") key = VK_F6;
    else if (keyStr == L"F7") key = VK_F7;
    else if (keyStr == L"F8") key = VK_F8;
    else if (keyStr == L"F9") key = VK_F9;
    else if (keyStr == L"F10") key = VK_F10;
    else if (keyStr == L"F11") key = VK_F11;
    else if (keyStr == L"F12") key = VK_F12;
    else if (keyStr == L"SPACE") key = VK_SPACE;
    else if (keyStr == L"TAB") key = VK_TAB;
    else if (keyStr == L"ENTER") key = VK_RETURN;
    else if (keyStr == L"ESCAPE") key = VK_ESCAPE;
    else {
        return false;
    }

    if (!RegisterHotKey(hwndMsg, m_hotkeyId, modifiers, key)) {
        return false;
    }

    m_modifiers = modifiers;
    m_key = key;
    m_registered = true;
    return true;
}

void GlobalHotkey::unregisterHotkey()
{
    if (m_registered) {
        UnregisterHotKey(nullptr, m_hotkeyId);
        m_registered = false;
    }
}

bool GlobalHotkey::isRegistered() const
{
    return m_registered;
}

bool GlobalHotkey::handleHotkeyMessage(WPARAM wParam)
{
    if (wParam == m_hotkeyId) {
        if (onHotkeyPressed) onHotkeyPressed();
        return true;
    }
    return false;
}

#ifndef TRAYICON_H
#define TRAYICON_H

#include <windows.h>
#include <shellapi.h>
#include <string>
#include <functional>

class TrayIcon
{
public:
    static constexpr UINT kMenuCommandMessage = WM_APP + 103;

    enum MenuItemID {
        ID_SHOW = 1001,
        ID_SETTINGS = 1002,
        ID_ABOUT = 1003,
        ID_EXIT = 1004
    };

    TrayIcon();
    ~TrayIcon();

    bool create(HWND hwndOwner, HINSTANCE hInstance, UINT iconResourceID);
    bool show();
    bool hide();
    void setToolTip(const std::wstring& tip);
    void handleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam);
    void showContextMenu();
    void showContextMenu(HWND foregroundHwnd);

    std::function<void()> onShowClicked;
    std::function<void()> onSettingsClicked;
    std::function<void()> onAboutClicked;
    std::function<void()> onExitClicked;
    std::function<void(bool active)> onMenuActiveChanged;

private:
    HWND m_hwndOwner = nullptr;
    NOTIFYICONDATAW m_nid = {};
    HMENU m_hMenu = nullptr;
    bool m_visible = false;
};

#endif // TRAYICON_H

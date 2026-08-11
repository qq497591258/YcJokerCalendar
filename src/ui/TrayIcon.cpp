#include "ui/TrayIcon.h"
#include "YcJokerHook.h"
#include <shellapi.h>
#include <windows.h>

#define WM_TRAYICON_MSG (WM_USER + 100)

TrayIcon::TrayIcon()
    : m_hwndOwner(nullptr)
    , m_hMenu(nullptr)
    , m_visible(false)
{
    memset(&m_nid, 0, sizeof(m_nid));
    m_nid.cbSize = sizeof(NOTIFYICONDATAW);
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAYICON_MSG;
}

TrayIcon::~TrayIcon()
{
    hide();
    if (m_hMenu) DestroyMenu(m_hMenu);
}

bool TrayIcon::create(HWND hwndOwner, HINSTANCE hInstance, UINT iconResourceID)
{
    m_hwndOwner = hwndOwner;
    m_nid.hWnd = hwndOwner;
    m_nid.uID = 1;
    m_nid.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(iconResourceID));
    if (!m_nid.hIcon) {
        m_nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    }
    wcscpy_s(m_nid.szTip, L"YC知岁日历");

    // Create context menu
    m_hMenu = CreatePopupMenu();
    AppendMenuW(m_hMenu, MF_STRING, ID_SHOW, L"显示主窗口");
    AppendMenuW(m_hMenu, MF_STRING, ID_SETTINGS, L"设置");
    AppendMenuW(m_hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_hMenu, MF_STRING, ID_ABOUT, L"关于");
    AppendMenuW(m_hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_hMenu, MF_STRING, ID_EXIT, L"退出");

    return true;
}

bool TrayIcon::show()
{
    if (m_visible) return true;
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    BOOL result = Shell_NotifyIconW(NIM_ADD, &m_nid);
    m_visible = (result == TRUE);
    return m_visible;
}

bool TrayIcon::hide()
{
    if (!m_visible) return true;
    BOOL result = Shell_NotifyIconW(NIM_DELETE, &m_nid);
    m_visible = (result != TRUE);
    return !m_visible;
}

void TrayIcon::setToolTip(const std::wstring& tip)
{
    wcsncpy_s(m_nid.szTip, tip.c_str(), 127);
    m_nid.szTip[127] = L'\0';
    if (m_visible) {
        m_nid.uFlags = NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &m_nid);
    }
}

void TrayIcon::handleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg != WM_TRAYICON_MSG) return;

    switch (LOWORD(lParam)) {
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
        if (onShowClicked) onShowClicked();
        break;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        showContextMenu();
        break;
    case WM_CONTEXTMENU:
        showContextMenu();
        break;
    }
}

void TrayIcon::showContextMenu()
{
    showContextMenu(nullptr);
}

void TrayIcon::showContextMenu(HWND foregroundHwnd)
{
    if (!m_hMenu || !m_hwndOwner) return;
    if (!m_visible) {
        if (!show()) {
            return;
        }
    }

    if (onMenuActiveChanged) onMenuActiveChanged(true);

    // 通知 Hook DLL：菜单即将弹出，不要吞掉鼠标事件
    HANDLE hMap = OpenFileMappingW(FILE_MAP_WRITE, FALSE, L"YcJokerHookConfig");
    if (hMap) {
        void* pView = MapViewOfFile(hMap, FILE_MAP_WRITE, 0, 0, 0);
        if (pView) {
            PYCJOKER_HOOK_CONFIG pCfg = static_cast<PYCJOKER_HOOK_CONFIG>(pView);
            pCfg->bMenuActive = 1;
            ++pCfg->dwVersion;
            UnmapViewOfFile(pView);
        }
        CloseHandle(hMap);
    }

    POINT pt;
    GetCursorPos(&pt);
    HWND fgWindow = GetForegroundWindow();
    if (foregroundHwnd && IsWindow(foregroundHwnd)) {
        fgWindow = foregroundHwnd;
    }
    if (!fgWindow || !IsWindow(fgWindow)) {
        fgWindow = m_hwndOwner;
    }
    if (fgWindow && IsWindow(fgWindow)) {
        SetForegroundWindow(fgWindow);
    }
    HWND menuTrackOwner = m_hwndOwner;
    UINT cmd = TrackPopupMenu(m_hMenu, TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_RETURNCMD | TPM_LEFTALIGN,
        pt.x, pt.y, 0, menuTrackOwner, nullptr);
    if (m_hwndOwner) {
        PostMessageW(m_hwndOwner, WM_NULL, 0, 0);
    }

    // 通知 Hook DLL：菜单已关闭，恢复鼠标拦截
    hMap = OpenFileMappingW(FILE_MAP_WRITE, FALSE, L"YcJokerHookConfig");
    if (hMap) {
        void* pView = MapViewOfFile(hMap, FILE_MAP_WRITE, 0, 0, 0);
        if (pView) {
            PYCJOKER_HOOK_CONFIG pCfg = static_cast<PYCJOKER_HOOK_CONFIG>(pView);
            pCfg->bMenuActive = 0;
            ++pCfg->dwVersion;
            UnmapViewOfFile(pView);
        }
        CloseHandle(hMap);
    }
    if (onMenuActiveChanged) onMenuActiveChanged(false);

    if (cmd == 0) {
        return;
    }

    if (cmd == ID_EXIT) {
        if (onExitClicked) {
            onExitClicked();
        }
        if (m_hwndOwner) {
            PostMessageW(m_hwndOwner, kMenuCommandMessage, static_cast<WPARAM>(ID_EXIT), 0);
        }
        return;
    }

    bool posted = false;
    if (m_hwndOwner && IsWindow(m_hwndOwner)) {
        posted = (PostMessageW(m_hwndOwner, kMenuCommandMessage, static_cast<WPARAM>(cmd), 0) != 0);
    }
    if (posted) return;

    switch (cmd) {
    case ID_SHOW:
        if (onShowClicked) onShowClicked();
        break;
    case ID_SETTINGS:
        if (onSettingsClicked) onSettingsClicked();
        break;
    case ID_ABOUT:
        if (onAboutClicked) onAboutClicked();
        break;
    case ID_EXIT:
        if (onExitClicked) onExitClicked();
        break;
    }
}

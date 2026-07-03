#include "core/AppCore.h"
#include "ui/MainWindow.h"
#include "ui/TrayIcon.h"
#include "ui/SettingsDialog.h"
#include "core/SettingsManager.h"
#include "core/ReminderManager.h"
#include "database/DatabaseManager.h"
#include "utils/GlobalHotkey.h"
#include "utils/AutoStart.h"

#include <QApplication>
#include <QMessageBox>

AppCore::AppCore(QObject *parent)
    : QObject(parent)
{
}

AppCore::~AppCore()
{
}

bool AppCore::initialize()
{
    // 初始化设置管理器
    m_settings = new SettingsManager(this);

    // 初始化数据库
    m_dbManager = new DatabaseManager(this);
    if (!m_dbManager->initialize()) {
        QMessageBox::critical(nullptr, tr("错误"), tr("数据库初始化失败！"));
        return false;
    }

    // 创建主窗口（启动时不显示，点击托盘或热键时弹出）
    m_mainWindow = new MainWindow();

    // 创建系统托盘
    m_trayIcon = new TrayIcon(this);
    m_trayIcon->show();

    // 创建全局热键
    m_hotkey = new GlobalHotkey(this);
    if (!m_hotkey->registerHotkey(m_settings->hotkeySequence())) {
        qWarning() << "Failed to register global hotkey:" << m_settings->hotkeySequence();
    }

    // 创建提醒管理器
    m_reminderManager = new ReminderManager(this);
    m_reminderManager->start();

    // 应用开机自启设置
    AutoStart autoStart;
    if (m_settings->autoStart() && !autoStart.isEnabled()) {
        autoStart.setEnabled(true);
    } else if (!m_settings->autoStart() && autoStart.isEnabled()) {
        autoStart.setEnabled(false);
    }

    // 应用主题设置
    m_mainWindow->setTheme(m_settings->theme());

    // 信号连接 - 托盘
    connect(m_trayIcon, &TrayIcon::activated, this, &AppCore::onTrayActivated);
    connect(m_trayIcon, &TrayIcon::showCalendar, this, &AppCore::onTrayActivated);
    connect(m_trayIcon, &TrayIcon::showSettings, this, &AppCore::onShowSettings);
    connect(m_trayIcon, &TrayIcon::quitApp, qApp, &QApplication::quit);

    // 信号连接 - 热键
    connect(m_hotkey, &GlobalHotkey::hotkeyPressed, this, &AppCore::onHotkeyPressed);

    // 信号连接 - 设置变更
    connect(m_settings, &SettingsManager::settingsChanged, this, [this]() {
        // 重新注册热键
        m_hotkey->unregisterHotkey();
        m_hotkey->registerHotkey(m_settings->hotkeySequence());
        // 更新主题
        m_mainWindow->setTheme(m_settings->theme());
        // 更新自启
        AutoStart autoStart;
        autoStart.setEnabled(m_settings->autoStart());
    });

    return true;
}

void AppCore::onTrayActivated()
{
    m_mainWindow->toggleVisibility();
}

void AppCore::onHotkeyPressed()
{
    m_mainWindow->toggleVisibility();
}

void AppCore::onShowSettings()
{
    SettingsDialog dialog(m_settings, m_mainWindow);
    dialog.exec();
}

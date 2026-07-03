#include "ui/TrayIcon.h"
#include "lunar/LunarConverter.h"
#include "lunar/SolarTerms.h"
#include "lunar/Holidays.h"

#include <QMenu>
#include <QStyle>
#include <QApplication>
#include <QFile>
#include <QDate>
#include <QTime>

TrayIcon::TrayIcon(QObject *parent)
    : QObject(parent)
{
    m_trayIcon = new QSystemTrayIcon(this);

    // 尝试加载应用图标，否则使用系统默认
    QIcon appIcon;
    if (QFile::exists(":/icons/app.png")) {
        appIcon = QIcon(":/icons/app.png");
    }
    if (appIcon.isNull()) {
        // 使用系统日历图标作为后备
        appIcon = QIcon::fromTheme("calendar", QApplication::style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    }
    m_trayIcon->setIcon(appIcon);
    updateTooltip();

    setupMenu();

    connect(m_trayIcon, &QSystemTrayIcon::activated,
            this, &TrayIcon::onTrayActivated);
}

void TrayIcon::setupMenu()
{
    m_trayMenu = new QMenu();

    m_trayMenu->addAction(tr("📅 显示日历"), this, &TrayIcon::showCalendar);
    m_trayMenu->addAction(tr("⚙️ 设置"), this, &TrayIcon::showSettings);
    m_trayMenu->addSeparator();

    // 今日信息
    QString todayInfo = QDate::currentDate().toString("yyyy年M月d日");
    auto *todayAction = m_trayMenu->addAction(todayInfo);
    todayAction->setEnabled(false);

    m_trayMenu->addSeparator();
    m_trayMenu->addAction(tr("退出"), this, &TrayIcon::quitApp);

    m_trayIcon->setContextMenu(m_trayMenu);
}

void TrayIcon::show()
{
    m_trayIcon->show();
    updateTooltip();
}

void TrayIcon::hide()
{
    m_trayIcon->hide();
}

void TrayIcon::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
    case QSystemTrayIcon::Trigger:
        // 左键单击 - 切换日历窗口
        emit activated();
        break;
    case QSystemTrayIcon::DoubleClick:
        // 双击 - 也显示日历
        emit activated();
        break;
    case QSystemTrayIcon::MiddleClick:
        // 中键 - 暂无功能
        break;
    default:
        break;
    }
}

void TrayIcon::updateTooltip()
{
    QDate today = QDate::currentDate();
    static const QStringList weekDays = {
        "周日", "周一", "周二", "周三", "周四", "周五", "周六"
    };

    // 农历信息
    LunarDate lunar = LunarConverter::solarToLunar(today);
    QString lunarText = LunarConverter::lunarDateString(lunar);

    // 节气
    QString termName = SolarTerms::solarTermName(today);

    // 节日
    QString holidayName = Holidays::holidayName(today);

    // 组合 tooltip：类似 Windows 时间区域
    // 第一行：时间
    // 第二行：日期 星期
    // 第三行：农历 节气/节日
    QString tooltip = QString("%1\n%2年%3月%4日 %5")
        .arg(QTime::currentTime().toString("HH:mm"))
        .arg(today.year())
        .arg(today.month())
        .arg(today.day())
        .arg(weekDays[today.dayOfWeek() % 7]);

    QStringList extraParts;
    if (!holidayName.isEmpty()) extraParts << holidayName;
    if (!termName.isEmpty()) extraParts << termName;

    if (!extraParts.isEmpty()) {
        tooltip += "\n" + lunarText + " " + extraParts.join(" ");
    } else {
        tooltip += "\n" + lunarText;
    }

    m_trayIcon->setToolTip(tooltip);
}

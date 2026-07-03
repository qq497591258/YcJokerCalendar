#include "ui/DateTimeBar.h"
#include "lunar/LunarConverter.h"
#include "lunar/SolarTerms.h"
#include "lunar/Holidays.h"

#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QTimer>
#include <QTime>
#include <QMouseEvent>

DateTimeBar::DateTimeBar(QWidget *parent)
    : QWidget(parent)
    , m_currentDate(QDate::currentDate())
{
    setupUi();

    // 每秒更新时钟
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &DateTimeBar::updateClock);
    timer->start(1000);
    updateClock();

    // 初始加载
    setDate(m_currentDate);

    // 鼠标悬停效果
    setCursor(Qt::PointingHandCursor);
}

void DateTimeBar::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(8, 6, 8, 6);
    mainLayout->setSpacing(2);

    // 第一行：时间（大号，居中）
    m_timeLabel = new QLabel(this);
    m_timeLabel->setAlignment(Qt::AlignCenter);
    QFont timeFont = m_timeLabel->font();
    timeFont.setPointSize(20);
    timeFont.setBold(true);
    m_timeLabel->setFont(timeFont);
    mainLayout->addWidget(m_timeLabel);

    // 第二行：日期 + 星期（居中）
    m_dateLabel = new QLabel(this);
    m_dateLabel->setAlignment(Qt::AlignCenter);
    QFont dateFont = m_dateLabel->font();
    dateFont.setPointSize(9);
    m_dateLabel->setFont(dateFont);
    mainLayout->addWidget(m_dateLabel);

    // 第三行：农历 + 节气/节日（居中，小号）
    m_lunarLabel = new QLabel(this);
    m_lunarLabel->setAlignment(Qt::AlignCenter);
    QFont lunarFont = m_lunarLabel->font();
    lunarFont.setPointSize(8);
    m_lunarLabel->setFont(lunarFont);
    m_lunarLabel->setStyleSheet("color: #888888;");
    mainLayout->addWidget(m_lunarLabel);
}

void DateTimeBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit clicked();
        event->accept();
    } else {
        QWidget::mousePressEvent(event);
    }
}

void DateTimeBar::setDate(const QDate &date)
{
    m_currentDate = date;

    static const QStringList weekDays = {
        "周日", "周一", "周二", "周三", "周四", "周五", "周六"
    };

    // 格式：2026年7月3日 周四
    QString dateText = QString("%1年%2月%3日 %4")
        .arg(date.year())
        .arg(date.month())
        .arg(date.day())
        .arg(weekDays[date.dayOfWeek() % 7]);
    m_dateLabel->setText(dateText);

    updateLunarInfo(date);
}

void DateTimeBar::updateLunarInfo(const QDate &date)
{
    // 农历日期
    LunarDate lunar = LunarConverter::solarToLunar(date);
    QString lunarText = LunarConverter::lunarDateString(lunar);

    // 节气
    QString termName = SolarTerms::solarTermName(date);

    // 节日
    QString holidayName = Holidays::holidayName(date);

    // 组合显示：优先显示节日，其次节气，最后农历
    QStringList parts;
    if (!holidayName.isEmpty()) {
        parts << holidayName;
    }
    if (!termName.isEmpty()) {
        parts << termName;
    }

    if (parts.isEmpty()) {
        m_lunarLabel->setText(lunarText);
        m_lunarLabel->setStyleSheet("color: #888888;");
    } else {
        // 有节日或节气时，显示 "农历日期 | 节日/节气"
        m_lunarLabel->setText(lunarText + "  " + parts.join(" "));
        m_lunarLabel->setStyleSheet("color: #0078D4;");
    }
}

void DateTimeBar::updateClock()
{
    QTime now = QTime::currentTime();
    m_timeLabel->setText(now.toString("HH:mm"));
}

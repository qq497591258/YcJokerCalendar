#include "ui/MainWindow.h"
#include <QMouseEvent>
#include "ui/CalendarWidget.h"
#include "ui/DateTimeBar.h"
#include "ui/EventListWidget.h"
#include "ui/NoteWidget.h"
#include "ui/EventDialog.h"
#include "database/EventDao.h"
#include "models/Event.h"

#include <QVBoxLayout>
#include <QFrame>
#include <QScreen>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QApplication>
#include <QGraphicsDropShadowEffect>
#include <QWindow>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , m_selectedDate(QDate::currentDate())
    , m_currentTheme("light")
{
    // 无边框 + 置顶 + 工具窗口（不在任务栏显示）
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose, false);

    // 固定大小，考虑阴影边距
    setFixedSize(340 + SHADOW_MARGIN * 2, 520 + SHADOW_MARGIN * 2);

    setupUi();
    applyShadow();
}

void MainWindow::setupUi()
{
    // 内容区域放在阴影边距内
    auto *mainWidget = new QWidget(this);
    mainWidget->setGeometry(SHADOW_MARGIN, SHADOW_MARGIN,
                            width() - SHADOW_MARGIN * 2,
                            height() - SHADOW_MARGIN * 2);
    mainWidget->setObjectName("mainContent");

    auto *mainLayout = new QVBoxLayout(mainWidget);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(4);

    // 日期时间栏
    m_dateTimeBar = new DateTimeBar(this);
    mainLayout->addWidget(m_dateTimeBar);

    // 分隔线
    auto *separator1 = new QFrame(this);
    separator1->setFrameShape(QFrame::HLine);
    separator1->setFixedHeight(1);
    separator1->setStyleSheet("background-color: rgba(0,0,0,30);");
    mainLayout->addWidget(separator1);

    // 日历控件
    m_calendar = new CalendarWidget(this);
    mainLayout->addWidget(m_calendar, 1);

    // 分隔线
    auto *separator2 = new QFrame(this);
    separator2->setFrameShape(QFrame::HLine);
    separator2->setFixedHeight(1);
    separator2->setStyleSheet("background-color: rgba(0,0,0,30);");
    mainLayout->addWidget(separator2);

    // 事件列表
    m_eventList = new EventListWidget(this);
    mainLayout->addWidget(m_eventList);

    // 便签
    m_noteWidget = new NoteWidget(this);
    mainLayout->addWidget(m_noteWidget);

    // 信号连接
    connect(m_calendar, &CalendarWidget::dateSelected, this, &MainWindow::onDateChanged);
    connect(m_calendar, &CalendarWidget::dateSelected, m_dateTimeBar, &DateTimeBar::setDate);
    connect(m_calendar, &CalendarWidget::dateSelected, m_eventList, &EventListWidget::setDate);
    connect(m_calendar, &CalendarWidget::dateSelected, m_noteWidget, &NoteWidget::setDate);

    // 点击时间区域切换日历显示/隐藏
    connect(m_dateTimeBar, &DateTimeBar::clicked, this, &MainWindow::toggleVisibility);

    // 事件列表信号
    connect(m_eventList, &EventListWidget::addEventRequested, this, &MainWindow::onAddEventRequested);
    connect(m_eventList, &EventListWidget::eventEditRequested, this, &MainWindow::onEditEventRequested);

    // 初始化日期
    m_dateTimeBar->setDate(m_selectedDate);
    m_eventList->setDate(m_selectedDate);
    m_noteWidget->setDate(m_selectedDate);
}

void MainWindow::applyShadow()
{
    // Qt 图形阴影效果
    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(20);
    shadow->setColor(QColor(0, 0, 0, 80));
    shadow->setOffset(0, 4);
    this->setGraphicsEffect(shadow);
}

void MainWindow::showAtTrayPosition()
{
    positionWindow();
    show();
    raise();
    activateWindow();
}

void MainWindow::toggleVisibility()
{
    if (isVisible()) {
        hide();
    } else {
        showAtTrayPosition();
    }
}

void MainWindow::setTheme(const QString &theme)
{
    m_currentTheme = theme;
    updateBackground();
}

void MainWindow::onDateChanged(const QDate &date)
{
    m_selectedDate = date;
    emit dateSelected(date);
}

void MainWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // 内容区域
    QRect contentRect(SHADOW_MARGIN, SHADOW_MARGIN,
                      width() - SHADOW_MARGIN * 2,
                      height() - SHADOW_MARGIN * 2);

    // 绘制圆角背景
    QColor bgColor;
    if (m_currentTheme == "dark") {
        bgColor = QColor(32, 32, 32, 245);
    } else {
        bgColor = QColor(248, 248, 248, 248);
    }

    painter.setBrush(bgColor);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(contentRect, 12, 12);

    // 绘制边框
    QColor borderColor = (m_currentTheme == "dark")
        ? QColor(60, 60, 60, 150)
        : QColor(210, 210, 210, 200);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(borderColor, 1));
    painter.drawRoundedRect(contentRect, 12, 12);
}

void MainWindow::updateBackground()
{
    update();
    // 更新子控件样式
    QString style = (m_currentTheme == "dark")
        ? "background-color: rgba(32,32,32,0); color: #e0e0e0;"
        : "background-color: rgba(248,248,248,0); color: #1a1a1a;";
    findChild<QWidget*>("mainContent")->setStyleSheet(style);
}

bool MainWindow::event(QEvent *event)
{
    // 点击窗口外部自动关闭
    if (event->type() == QEvent::WindowDeactivate) {
        // 延迟隐藏，避免与托盘点击冲突
        QTimer::singleShot(100, this, [this]() {
            if (!underMouse()) {
                hide();
            }
        });
    }
    return QWidget::event(event);
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStartPos = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
    }
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragStartPos);
        event->accept();
    }
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    event->accept();
}

void MainWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    // 每次显示时刷新日期
    m_dateTimeBar->setDate(m_selectedDate);
    activateWindow();
}

void MainWindow::positionWindow()
{
    // 获取鼠标所在屏幕（多显示器支持）
    QScreen *screen = nullptr;
    QCursor cursor;
    for (auto *s : QGuiApplication::screens()) {
        if (s->geometry().contains(cursor.pos())) {
            screen = s;
            break;
        }
    }
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }

    QRect screenGeometry = screen->availableGeometry();

    // 定位到右下角（托盘图标上方）
    int x = screenGeometry.right() - width() + SHADOW_MARGIN;
    int y = screenGeometry.bottom() - height() + SHADOW_MARGIN;

    move(x, y);
}

void MainWindow::onAddEventRequested(const QDate &date)
{
    if (m_eventDialog) {
        m_eventDialog->close();
        m_eventDialog->deleteLater();
    }

    m_eventDialog = new EventDialog(this);
    m_eventDialog->setEventDate(date);
    connect(m_eventDialog, &EventDialog::eventSaved, this, &MainWindow::onEventSaved);

    if (m_eventDialog->exec() == QDialog::Accepted) {
        Event event;
        event.title = m_eventDialog->title();
        event.description = m_eventDialog->description();
        event.date = m_eventDialog->date();
        event.time = m_eventDialog->time();
        event.reminderMinutes = m_eventDialog->reminderMinutes();
        event.repeatRule = m_eventDialog->repeatRule();
        event.colorTag = m_eventDialog->colorTag();

        EventDao dao;
        dao.insertEvent(event);
        m_eventList->setDate(m_selectedDate);
    }

    m_eventDialog->deleteLater();
    m_eventDialog = nullptr;
}

void MainWindow::onEditEventRequested(int eventId)
{
    if (m_eventDialog) {
        m_eventDialog->close();
        m_eventDialog->deleteLater();
    }

    EventDao dao;
    Event event = dao.getEventById(eventId);
    if (event.id < 0) return;

    m_eventDialog = new EventDialog(this);
    m_eventDialog->setEventData(event);
    connect(m_eventDialog, &EventDialog::eventSaved, this, &MainWindow::onEventSaved);

    if (m_eventDialog->exec() == QDialog::Accepted) {
        event.title = m_eventDialog->title();
        event.description = m_eventDialog->description();
        event.date = m_eventDialog->date();
        event.time = m_eventDialog->time();
        event.reminderMinutes = m_eventDialog->reminderMinutes();
        event.repeatRule = m_eventDialog->repeatRule();
        event.colorTag = m_eventDialog->colorTag();

        dao.updateEvent(event);
        m_eventList->setDate(m_selectedDate);
    }

    m_eventDialog->deleteLater();
    m_eventDialog = nullptr;
}

void MainWindow::onEventSaved()
{
    m_eventList->setDate(m_selectedDate);
}

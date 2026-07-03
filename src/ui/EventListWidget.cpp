#include "ui/EventListWidget.h"
#include "models/Event.h"
#include "database/EventDao.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QMenu>
#include <QAction>
#include <QToolButton>

EventListWidget::EventListWidget(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
}

void EventListWidget::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(2, 2, 2, 2);
    mainLayout->setSpacing(2);

    // 标题行：日期 + 添加按钮
    auto *headerLayout = new QHBoxLayout();

    auto *headerLabel = new QLabel(tr("事件"), this);
    QFont headerFont = headerLabel->font();
    headerFont.setBold(true);
    headerFont.setPointSize(9);
    headerLabel->setFont(headerFont);
    headerLayout->addWidget(headerLabel);

    headerLayout->addStretch();

    auto *addBtn = new QPushButton(tr("+ 添加"), this);
    addBtn->setFixedSize(60, 22);
    addBtn->setStyleSheet(
        "QPushButton { background-color: #0078D4; color: white; border: none; "
        "border-radius: 4px; font-size: 11px; }"
        "QPushButton:hover { background-color: #106EBE; }"
    );
    connect(addBtn, &QPushButton::clicked, this, &EventListWidget::onAddClicked);
    headerLayout->addWidget(addBtn);

    mainLayout->addLayout(headerLayout);

    // 事件列表区域
    m_eventLayout = new QVBoxLayout();
    m_eventLayout->setSpacing(2);
    mainLayout->addLayout(m_eventLayout);
}

void EventListWidget::setDate(const QDate &date)
{
    if (m_date != date) {
        m_date = date;
        refreshEvents();
    }
}

void EventListWidget::refreshEvents()
{
    clearEventItems();

    if (!m_date.isValid()) return;

    EventDao dao;
    QList<Event> events = dao.getEventsByDate(m_date);

    if (events.isEmpty()) {
        auto *emptyLabel = new QLabel(tr("暂无事件"), this);
        emptyLabel->setAlignment(Qt::AlignCenter);
        emptyLabel->setStyleSheet("color: #aaa; font-size: 11px; padding: 4px;");
        m_eventLayout->addWidget(emptyLabel);
        m_eventWidgets.append(emptyLabel);
        return;
    }

    for (const auto &event : events) {
        QWidget *item = createEventItem(event);
        m_eventLayout->addWidget(item);
        m_eventWidgets.append(item);
    }
}

void EventListWidget::clearEventItems()
{
    for (auto *w : m_eventWidgets) {
        m_eventLayout->removeWidget(w);
        delete w;
    }
    m_eventWidgets.clear();
}

QWidget* EventListWidget::createEventItem(const Event &event)
{
    auto *frame = new QFrame(this);
    frame->setFrameShape(QFrame::StyledPanel);
    frame->setStyleSheet(
        "QFrame { background-color: rgba(0,120,212,8); border: 1px solid rgba(0,120,212,30); "
        "border-radius: 4px; padding: 2px; }"
    );

    auto *layout = new QHBoxLayout(frame);
    layout->setContentsMargins(6, 2, 4, 2);
    layout->setSpacing(4);

    // 颜色标签圆点
    auto *dot = new QLabel(frame);
    QString dotColor = "#0078D4";
    if (event.colorTag == "red")    dotColor = "#E81123";
    if (event.colorTag == "green")  dotColor = "#00CC6A";
    if (event.colorTag == "orange") dotColor = "#FF8C00";
    if (event.colorTag == "blue")   dotColor = "#0078D4";
    dot->setFixedSize(8, 8);
    dot->setStyleSheet(QString("background-color: %1; border-radius: 4px;").arg(dotColor));
    layout->addWidget(dot);

    // 标题
    auto *titleLabel = new QLabel(event.title, frame);
    titleLabel->setStyleSheet("font-size: 11px; border: none; background: transparent;");
    layout->addWidget(titleLabel, 1);

    // 时间
    if (event.time.isValid()) {
        auto *timeLabel = new QLabel(event.time.toString("HH:mm"), frame);
        timeLabel->setStyleSheet("font-size: 10px; color: #888; border: none; background: transparent;");
        layout->addWidget(timeLabel);
    }

    // 更多按钮（编辑/删除）
    auto *moreBtn = new QToolButton(frame);
    moreBtn->setText("⋮");
    moreBtn->setFixedSize(18, 18);
    moreBtn->setStyleSheet(
        "QToolButton { border: none; font-size: 14px; color: #888; background: transparent; }"
        "QToolButton:hover { color: #333; }"
    );

    auto *menu = new QMenu(moreBtn);
    auto *editAction = menu->addAction(tr("编辑"));
    auto *deleteAction = menu->addAction(tr("删除"));
    deleteAction->setIconText(deleteAction->text());

    int eventId = event.id;
    connect(editAction, &QAction::triggered, this, [this, eventId]() {
        onEditClicked(eventId);
    });
    connect(deleteAction, &QAction::triggered, this, [this, eventId]() {
        onDeleteClicked(eventId);
    });

    connect(moreBtn, &QToolButton::clicked, moreBtn, [menu]() {
        menu->popup(QCursor::pos());
    });

    layout->addWidget(moreBtn);

    return frame;
}

void EventListWidget::onAddClicked()
{
    emit addEventRequested(m_date);
}

void EventListWidget::onEditClicked(int eventId)
{
    emit eventEditRequested(eventId);
}

void EventListWidget::onDeleteClicked(int eventId)
{
    EventDao dao;
    dao.deleteEvent(eventId);
    refreshEvents();
}

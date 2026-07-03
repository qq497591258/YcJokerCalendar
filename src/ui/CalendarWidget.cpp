#include "ui/CalendarWidget.h"
#include "lunar/LunarConverter.h"
#include "lunar/Holidays.h"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QFontMetrics>
#include <QApplication>

CalendarWidget::CalendarWidget(QWidget *parent)
    : QWidget(parent)
    , m_selectedDate(QDate::currentDate())
    , m_currentMonth(QDate::currentDate().year(), QDate::currentDate().month(), 1)
    , m_hoverDate(QDate())
{
    setMouseTracking(true);
    setMinimumSize(300, 280);
    setFocusPolicy(Qt::StrongFocus);
}

QDate CalendarWidget::selectedDate() const
{
    return m_selectedDate;
}

QDate CalendarWidget::currentDate() const
{
    return QDate::currentDate();
}

void CalendarWidget::setSelectedDate(const QDate &date)
{
    if (m_selectedDate != date && date.isValid()) {
        m_selectedDate = date;
        m_currentMonth = QDate(date.year(), date.month(), 1);
        update();
        emit dateSelected(date);
    }
}

void CalendarWidget::goToToday()
{
    setSelectedDate(QDate::currentDate());
}

void CalendarWidget::setFirstDayOfWeek(int day)
{
    if (m_firstDayOfWeek != day) {
        m_firstDayOfWeek = day;
        update();
    }
}

void CalendarWidget::setEventDates(const QSet<QDate> &dates)
{
    m_eventDates = dates;
    update();
}

void CalendarWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    int w = width();
    m_cellWidth = w / 7;

    // 绘制导航栏
    QRect navRect(0, 0, w, m_headerHeight);
    drawNavigation(painter, navRect);

    // 绘制星期标签
    QRect weekdayRect(0, m_headerHeight, w, m_weekdayHeight);
    drawWeekdayLabels(painter, weekdayRect);

    // 绘制日期网格
    int gridTop = m_headerHeight + m_weekdayHeight;
    int gridBottom = height() - m_todayButtonHeight;
    QRect gridRect(0, gridTop, w, gridBottom - gridTop);
    drawDaysGrid(painter, gridRect);

    // 绘制"今天"按钮
    QRect todayRect(0, gridBottom, w, m_todayButtonHeight);
    drawTodayButton(painter, todayRect);
}

void CalendarWidget::drawNavigation(QPainter &painter, const QRect &rect)
{
    // 年月文本
    QFont navFont = font();
    navFont.setPointSize(11);
    navFont.setBold(true);
    painter.setFont(navFont);
    painter.setPen(QColor(30, 30, 30));

    QString monthText = QString("%1年 %2月")
        .arg(m_currentMonth.year())
        .arg(m_currentMonth.month());
    painter.drawText(rect, Qt::AlignCenter, monthText);

    // 左箭头区域（上个月）
    QRect leftArrowRect(rect.left() + 4, rect.top(), 32, rect.height());
    painter.setFont(navFont);
    bool leftHover = leftArrowRect.contains(mapFromGlobal(QCursor::pos()));
    if (leftHover) {
        painter.setPen(QColor(0, 120, 212));
    } else {
        painter.setPen(QColor(120, 120, 120));
    }
    painter.drawText(leftArrowRect, Qt::AlignCenter, "‹");

    // 右箭头区域（下个月）
    QRect rightArrowRect(rect.right() - 36, rect.top(), 32, rect.height());
    bool rightHover = rightArrowRect.contains(mapFromGlobal(QCursor::pos()));
    if (rightHover) {
        painter.setPen(QColor(0, 120, 212));
    } else {
        painter.setPen(QColor(120, 120, 120));
    }
    painter.drawText(rightArrowRect, Qt::AlignCenter, "›");
}

void CalendarWidget::drawWeekdayLabels(QPainter &painter, const QRect &rect)
{
    QFont weekFont = font();
    weekFont.setPointSize(9);
    painter.setFont(weekFont);

    QStringList weekLabels;
    if (m_firstDayOfWeek == 1) {
        weekLabels = { "一", "二", "三", "四", "五", "六", "日" };
    } else {
        weekLabels = { "日", "一", "二", "三", "四", "五", "六" };
    }

    for (int col = 0; col < 7; ++col) {
        QRect cellRect(col * m_cellWidth, rect.top(), m_cellWidth, rect.height());

        // 周末颜色
        if (col >= 5 || (m_firstDayOfWeek == 7 && col == 0)) {
            painter.setPen(QColor(200, 80, 80, 180));
        } else {
            painter.setPen(QColor(130, 130, 130));
        }

        painter.drawText(cellRect, Qt::AlignCenter, weekLabels[col]);
    }
}

void CalendarWidget::drawDaysGrid(QPainter &painter, const QRect &rect)
{
    QDate firstDay(m_currentMonth.year(), m_currentMonth.month(), 1);
    int startDayOfWeek = firstDay.dayOfWeek();
    int daysInMonth = firstDay.daysInMonth();
    QDate prevMonthDate = firstDay.addMonths(-1);
    int daysInPrevMonth = prevMonthDate.daysInMonth();
    QDate today = QDate::currentDate();

    QFont dayFont = font();
    dayFont.setPointSize(10);
    QFont lunarFont = font();
    lunarFont.setPointSize(6);

    m_cellHeight = rect.height() / m_rows;

    int cellIndex = 0;

    // === 上月日期 ===
    int prevDays = (startDayOfWeek - m_firstDayOfWeek + 7) % 7;
    for (int i = prevDays - 1; i >= 0; --i) {
        int row = cellIndex / 7;
        int col = cellIndex % 7;
        QRect cell = cellRect(row, col).translated(0, rect.top());

        int day = daysInPrevMonth - i;
        QDate cellDate(prevMonthDate.year(), prevMonthDate.month(), day);

        painter.setFont(dayFont);
        painter.setPen(QColor(190, 190, 190));
        painter.drawText(cell.adjusted(0, -2, 0, 0), Qt::AlignCenter, QString::number(day));

        cellIndex++;
    }

    // === 当月日期 ===
    for (int day = 1; day <= daysInMonth; ++day) {
        int row = cellIndex / 7;
        int col = cellIndex % 7;
        QRect cell = cellRect(row, col).translated(0, rect.top());

        QDate cellDate(m_currentMonth.year(), m_currentMonth.month(), day);
        QPoint center = cell.center();

        // 绘制选中态背景
        if (cellDate == m_selectedDate) {
            // 选中日期：蓝色圆形背景
            painter.setBrush(QColor(0, 120, 212));
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(center, 15, 15);
            painter.setFont(dayFont);
            painter.setPen(Qt::white);
        } else if (cellDate == today) {
            // 今天：浅蓝色圆形背景
            painter.setBrush(QColor(0, 120, 212, 25));
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(center, 15, 15);
            painter.setFont(dayFont);
            painter.setPen(QColor(0, 120, 212));
        } else if (cellDate == m_hoverDate && cellDate != m_selectedDate) {
            // 悬停效果
            painter.setBrush(QColor(0, 120, 212, 12));
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(center, 15, 15);
            painter.setFont(dayFont);
            if (col >= 5) {
                painter.setPen(QColor(200, 80, 80));
            } else {
                painter.setPen(QColor(30, 30, 30));
            }
        } else {
            painter.setFont(dayFont);
            // 周末颜色
            if (col >= 5) {
                painter.setPen(QColor(200, 80, 80));
            } else {
                painter.setPen(QColor(30, 30, 30));
            }
        }

        // 绘制日期数字
        painter.drawText(cell.adjusted(0, -4, 0, 2), Qt::AlignCenter, QString::number(day));

        // 绘制农历小字（仅非选中状态显示）
        if (cellDate != m_selectedDate) {
            painter.setFont(lunarFont);
            painter.setPen(QColor(150, 150, 150));

            // 检查是否有节日
            QString holidayName = Holidays::holidayName(cellDate);
            if (!holidayName.isEmpty() && holidayName.length() <= 3) {
                painter.setPen(QColor(0, 120, 212, 180));
                painter.drawText(cell.adjusted(0, 10, 0, 0), Qt::AlignCenter, holidayName);
            } else {
                // 显示农历日期
                LunarDate lunar = LunarConverter::solarToLunar(cellDate);
                QString lunarText;
                if (lunar.day == 1) {
                    // 初一显示月名
                    lunarText = LunarConverter::lunarMonthNames[qBound(0, lunar.month - 1, 11)];
                } else {
                    lunarText = LunarConverter::lunarDayNames[qBound(0, lunar.day - 1, 29)];
                    // 只显示2字
                    if (lunarText.length() > 2) {
                        lunarText = lunarText.left(2);
                    }
                }
                painter.drawText(cell.adjusted(0, 10, 0, 0), Qt::AlignCenter, lunarText);
            }
        }

        // 事件标记小圆点
        if (m_eventDates.contains(cellDate)) {
            painter.setPen(Qt::NoPen);
            if (cellDate == m_selectedDate) {
                painter.setBrush(QColor(255, 255, 255, 200));
            } else {
                painter.setBrush(QColor(0, 120, 212, 180));
            }
            painter.drawEllipse(center + QPoint(0, 17), 2, 2);
        }

        cellIndex++;
    }

    // === 下月日期 ===
    int remaining = m_rows * 7 - cellIndex;
    for (int day = 1; day <= remaining; ++day) {
        int row = cellIndex / 7;
        int col = cellIndex % 7;
        QRect cell = cellRect(row, col).translated(0, rect.top());

        painter.setFont(dayFont);
        painter.setPen(QColor(190, 190, 190));
        painter.drawText(cell.adjusted(0, -2, 0, 0), Qt::AlignCenter, QString::number(day));
        cellIndex++;
    }
}

void CalendarWidget::drawTodayButton(QPainter &painter, const QRect &rect)
{
    QDate today = QDate::currentDate();
    if (m_selectedDate == today && m_currentMonth.month() == today.month()) {
        return; // 已经在今天，不需要按钮
    }

    QFont btnFont = font();
    btnFont.setPointSize(8);
    painter.setFont(btnFont);

    QRect btnRect = rect.adjusted(width() / 2 - 36, 4, width() / 2 + 36, rect.height() - 4);
    bool hover = btnRect.contains(mapFromGlobal(QCursor::pos()));

    if (hover) {
        painter.setPen(QPen(QColor(0, 120, 212), 1));
        painter.setBrush(QColor(0, 120, 212, 15));
    } else {
        painter.setPen(QPen(QColor(160, 160, 160), 1));
        painter.setBrush(Qt::NoBrush);
    }
    painter.drawRoundedRect(btnRect, 4, 4);

    painter.setPen(hover ? QColor(0, 120, 212) : QColor(130, 130, 130));
    painter.drawText(btnRect, Qt::AlignCenter, tr("今天"));
}

void CalendarWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) return;

    QPoint pos = event->pos();

    // 导航栏点击
    if (pos.y() < m_headerHeight) {
        handleNavClick(pos);
        return;
    }

    // "今天"按钮
    int gridBottom = height() - m_todayButtonHeight;
    if (pos.y() >= gridBottom) {
        goToToday();
        return;
    }

    // 日期网格点击
    handleCellClick(pos);
}

void CalendarWidget::mouseMoveEvent(QMouseEvent *event)
{
    QPoint pos = event->pos();
    int gridTop = m_headerHeight + m_weekdayHeight;
    int gridBottom = height() - m_todayButtonHeight;

    if (pos.y() >= gridTop && pos.y() < gridBottom) {
        int row = (pos.y() - gridTop) / m_cellHeight;
        int col = pos.x() / m_cellWidth;
        if (row >= 0 && row < m_rows && col >= 0 && col < 7) {
            QDate hover = dateForCell(row, col);
            if (hover != m_hoverDate) {
                m_hoverDate = hover;
                update();
            }
        }
    } else {
        if (m_hoverDate.isValid()) {
            m_hoverDate = QDate();
            update();
        }
    }
}

void CalendarWidget::leaveEvent(QEvent *event)
{
    m_hoverDate = QDate();
    update();
    QWidget::leaveEvent(event);
}

void CalendarWidget::wheelEvent(QWheelEvent *event)
{
    if (event->angleDelta().y() > 0) {
        m_currentMonth = m_currentMonth.addMonths(-1);
    } else {
        m_currentMonth = m_currentMonth.addMonths(1);
    }
    m_hoverDate = QDate();
    update();
    emit monthChanged(m_currentMonth.year(), m_currentMonth.month());
}

void CalendarWidget::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Left:
        setSelectedDate(m_selectedDate.addDays(-1));
        break;
    case Qt::Key_Right:
        setSelectedDate(m_selectedDate.addDays(1));
        break;
    case Qt::Key_Up:
        setSelectedDate(m_selectedDate.addDays(-7));
        break;
    case Qt::Key_Down:
        setSelectedDate(m_selectedDate.addDays(7));
        break;
    case Qt::Key_Home:
        goToToday();
        break;
    case Qt::Key_PageUp:
        m_currentMonth = m_currentMonth.addMonths(-1);
        update();
        emit monthChanged(m_currentMonth.year(), m_currentMonth.month());
        break;
    case Qt::Key_PageDown:
        m_currentMonth = m_currentMonth.addMonths(1);
        update();
        emit monthChanged(m_currentMonth.year(), m_currentMonth.month());
        break;
    default:
        QWidget::keyPressEvent(event);
    }
}

int CalendarWidget::columnForDay(int dayOfWeek) const
{
    return (dayOfWeek - m_firstDayOfWeek + 7) % 7;
}

QDate CalendarWidget::dateForCell(int row, int col) const
{
    QDate firstDay(m_currentMonth.year(), m_currentMonth.month(), 1);
    int startCol = columnForDay(firstDay.dayOfWeek());
    int dayOffset = row * 7 + col - startCol + 1;
    return firstDay.addDays(dayOffset - 1);
}

QRect CalendarWidget::cellRect(int row, int col) const
{
    return QRect(col * m_cellWidth, row * m_cellHeight, m_cellWidth, m_cellHeight);
}

void CalendarWidget::handleCellClick(const QPoint &pos)
{
    int gridTop = m_headerHeight + m_weekdayHeight;
    if (pos.y() < gridTop) return;

    int row = (pos.y() - gridTop) / m_cellHeight;
    int col = pos.x() / m_cellWidth;

    if (row < 0 || row >= m_rows || col < 0 || col >= 7) return;

    QDate clickedDate = dateForCell(row, col);
    if (clickedDate.isValid()) {
        setSelectedDate(clickedDate);
        if (clickedDate.month() != m_currentMonth.month()) {
            m_currentMonth = QDate(clickedDate.year(), clickedDate.month(), 1);
            update();
        }
    }
}

void CalendarWidget::handleNavClick(const QPoint &pos)
{
    QRect leftArrowRect(4, 0, 32, m_headerHeight);
    QRect rightArrowRect(width() - 36, 0, 32, m_headerHeight);

    if (leftArrowRect.contains(pos)) {
        m_currentMonth = m_currentMonth.addMonths(-1);
        update();
        emit monthChanged(m_currentMonth.year(), m_currentMonth.month());
    } else if (rightArrowRect.contains(pos)) {
        m_currentMonth = m_currentMonth.addMonths(1);
        update();
        emit monthChanged(m_currentMonth.year(), m_currentMonth.month());
    }
}

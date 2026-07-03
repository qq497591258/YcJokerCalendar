#ifndef CALENDARWIDGET_H
#define CALENDARWIDGET_H

#include <QWidget>
#include <QDate>
#include <QSet>

class CalendarWidget : public QWidget
{
    Q_OBJECT

public:
    explicit CalendarWidget(QWidget *parent = nullptr);

    QDate selectedDate() const;
    QDate currentDate() const;
    void setSelectedDate(const QDate &date);
    void goToToday();

    void setFirstDayOfWeek(int day); // Qt::Monday=1, Qt::Sunday=7
    void setEventDates(const QSet<QDate> &dates);

signals:
    void dateSelected(const QDate &date);
    void monthChanged(int year, int month);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void drawNavigation(QPainter &painter, const QRect &rect);
    void drawWeekdayLabels(QPainter &painter, const QRect &rect);
    void drawDaysGrid(QPainter &painter, const QRect &rect);
    void drawTodayButton(QPainter &painter, const QRect &rect);

    int columnForDay(int dayOfWeek) const;
    QDate dateForCell(int row, int col) const;
    QRect cellRect(int row, int col) const;
    void handleCellClick(const QPoint &pos);
    void handleNavClick(const QPoint &pos);

    QDate m_selectedDate;
    QDate m_currentMonth;
    QDate m_hoverDate;              // 鼠标悬停日期
    int m_firstDayOfWeek = 1;       // Qt::Monday
    QSet<QDate> m_eventDates;       // 有事件的日期集合

    // 布局参数
    int m_headerHeight = 36;
    int m_weekdayHeight = 24;
    int m_cellHeight = 38;
    int m_cellWidth = 0;
    int m_rows = 6;
    int m_todayButtonHeight = 28;
};

#endif // CALENDARWIDGET_H

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>
#include <QDate>
#include <QPointer>

class CalendarWidget;
class DateTimeBar;
class EventListWidget;
class NoteWidget;
class EventDialog;
class QGraphicsDropShadowEffect;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    void showAtTrayPosition();
    void toggleVisibility();

    void setTheme(const QString &theme);

signals:
    void dateSelected(const QDate &date);
    void settingsRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool event(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void showEvent(QShowEvent *event) override;

private slots:
    void onDateChanged(const QDate &date);
    void onAddEventRequested(const QDate &date);
    void onEditEventRequested(int eventId);
    void onEventSaved();

private:
    void setupUi();
    void positionWindow();
    void applyShadow();
    void updateBackground();

    CalendarWidget *m_calendar = nullptr;
    DateTimeBar *m_dateTimeBar = nullptr;
    EventListWidget *m_eventList = nullptr;
    NoteWidget *m_noteWidget = nullptr;
    EventDialog *m_eventDialog = nullptr;
    QDate m_selectedDate;
    QString m_currentTheme;

    // 拖拽支持
    bool m_dragging = false;
    QPoint m_dragStartPos;

    // 阴影边距
    static constexpr int SHADOW_MARGIN = 8;
};

#endif // MAINWINDOW_H

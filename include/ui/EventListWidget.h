#ifndef EVENTLISTWIDGET_H
#define EVENTLISTWIDGET_H

#include <QWidget>
#include <QDate>
#include <QList>
#include <QVBoxLayout>
#include "models/Event.h"

class EventListWidget : public QWidget
{
    Q_OBJECT

public:
    explicit EventListWidget(QWidget *parent = nullptr);

    void setDate(const QDate &date);
    void refreshEvents();

signals:
    void eventEditRequested(int eventId);
    void eventDeleteRequested(int eventId);
    void addEventRequested(const QDate &date);

private slots:
    void onAddClicked();
    void onEditClicked(int eventId);
    void onDeleteClicked(int eventId);

private:
    void setupUi();
    void clearEventItems();
    QWidget* createEventItem(const Event &event);

    QDate m_date;
    QVBoxLayout *m_layout = nullptr;
    QVBoxLayout *m_eventLayout = nullptr;
    QList<QWidget*> m_eventWidgets;
};

#endif // EVENTLISTWIDGET_H

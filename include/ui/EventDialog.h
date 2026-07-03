#ifndef EVENTDIALOG_H
#define EVENTDIALOG_H

#include <QDialog>
#include <QDateTime>

class QLineEdit;
class QTextEdit;
class QDateEdit;
class QTimeEdit;
class QComboBox;
#include "models/Event.h"

class EventDialog : public QDialog
{
    Q_OBJECT

public:
    explicit EventDialog(QWidget *parent = nullptr);

    void setEventDate(const QDate &date);
    void setEventData(const Event &event);
    void setEventId(int id);

    QString title() const;
    QString description() const;
    QDate date() const;
    QTime time() const;
    int reminderMinutes() const;
    QString repeatRule() const;
    QString colorTag() const;

signals:
    void eventSaved();

private:
    void setupUi();

    QLineEdit *m_titleEdit = nullptr;
    QTextEdit *m_descEdit = nullptr;
    QDateEdit *m_dateEdit = nullptr;
    QTimeEdit *m_timeEdit = nullptr;
    QComboBox *m_reminderCombo = nullptr;
    QComboBox *m_repeatCombo = nullptr;
    QComboBox *m_colorCombo = nullptr;
    int m_eventId = -1;
};

#endif // EVENTDIALOG_H

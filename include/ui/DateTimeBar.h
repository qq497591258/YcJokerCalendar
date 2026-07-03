#ifndef DATETIMEBAR_H
#define DATETIMEBAR_H

#include <QWidget>
#include <QDate>

class QLabel;

class DateTimeBar : public QWidget
{
    Q_OBJECT

public:
    explicit DateTimeBar(QWidget *parent = nullptr);

    void setDate(const QDate &date);
    void updateLunarInfo(const QDate &date);

signals:
    void clicked();

protected:
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void updateClock();

private:
    void setupUi();

    QLabel *m_timeLabel = nullptr;
    QLabel *m_dateLabel = nullptr;
    QLabel *m_lunarLabel = nullptr;
    QDate m_currentDate;
};

#endif // DATETIMEBAR_H

#ifndef NOTEWIDGET_H
#define NOTEWIDGET_H

#include <QWidget>
#include <QDate>

class QTextEdit;

class NoteWidget : public QWidget
{
    Q_OBJECT

public:
    explicit NoteWidget(QWidget *parent = nullptr);

    void setDate(const QDate &date);
    void saveNote();

private slots:
    void onTextChanged();

private:
    void setupUi();
    void loadNote();

    QTextEdit *m_textEdit = nullptr;
    QDate m_date;
    bool m_loading = false;
};

#endif // NOTEWIDGET_H

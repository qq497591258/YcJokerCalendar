#include "ui/NoteWidget.h"
#include "database/DatabaseManager.h"

#include <QVBoxLayout>
#include <QTextEdit>
#include <QSqlQuery>
#include <QSqlError>
#include <QTimer>
#include <QDebug>

NoteWidget::NoteWidget(QWidget *parent)
    : QWidget(parent)
    , m_date(QDate::currentDate())
{
    setupUi();
}

void NoteWidget::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->setSpacing(2);

    m_textEdit = new QTextEdit(this);
    m_textEdit->setMaximumHeight(60);
    m_textEdit->setPlaceholderText(tr("📝 添加便签..."));
    m_textEdit->setFrameStyle(QFrame::NoFrame);
    m_textEdit->setStyleSheet(
        "QTextEdit { background-color: rgba(255,255,240,50); "
        "border: 1px solid rgba(200,200,180,80); border-radius: 4px; "
        "padding: 4px; font-size: 11px; }"
    );
    connect(m_textEdit, &QTextEdit::textChanged, this, &NoteWidget::onTextChanged);
    layout->addWidget(m_textEdit);
}

void NoteWidget::setDate(const QDate &date)
{
    if (m_date != date) {
        saveNote();
        m_date = date;
        loadNote();
    }
}

void NoteWidget::saveNote()
{
    if (m_loading) return;

    QString content = m_textEdit->toPlainText();
    QString dateStr = m_date.toString("yyyy-MM-dd");

    QSqlQuery query;
    query.prepare(
        "INSERT OR REPLACE INTO notes (date, content, updated_at) "
        "VALUES (?, ?, datetime('now','localtime'))"
    );
    query.addBindValue(dateStr);
    query.addBindValue(content);

    if (!query.exec()) {
        qWarning() << "Save note failed:" << query.lastError().text();
    }
}

void NoteWidget::loadNote()
{
    m_loading = true;

    QString dateStr = m_date.toString("yyyy-MM-dd");
    QSqlQuery query;
    query.prepare("SELECT content FROM notes WHERE date = ?");
    query.addBindValue(dateStr);

    m_textEdit->clear();

    if (query.exec() && query.next()) {
        m_textEdit->setPlainText(query.value(0).toString());
    }

    m_loading = false;
}

void NoteWidget::onTextChanged()
{
    if (!m_loading) {
        // 延迟自动保存（1秒后）
        static QTimer *saveTimer = nullptr;
        if (!saveTimer) {
            saveTimer = new QTimer(this);
            saveTimer->setSingleShot(true);
            saveTimer->setInterval(1000);
            connect(saveTimer, &QTimer::timeout, this, &NoteWidget::saveNote);
        }
        saveTimer->start();
    }
}

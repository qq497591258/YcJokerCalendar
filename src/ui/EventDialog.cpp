#include "ui/EventDialog.h"
#include "models/Event.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QTextEdit>
#include <QDateEdit>
#include <QTimeEdit>
#include <QPushButton>
#include <QComboBox>
#include <QDialogButtonBox>

EventDialog::EventDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi();
}

void EventDialog::setupUi()
{
    setWindowTitle(tr("新建事件"));
    setMinimumWidth(360);

    auto *mainLayout = new QVBoxLayout(this);

    auto *formLayout = new QFormLayout();
    formLayout->setSpacing(8);

    // 标题
    m_titleEdit = new QLineEdit(this);
    m_titleEdit->setPlaceholderText(tr("事件标题"));
    m_titleEdit->setMinimumHeight(28);
    formLayout->addRow(tr("标题:"), m_titleEdit);

    // 日期 + 时间
    auto *dateTimeLayout = new QHBoxLayout();
    m_dateEdit = new QDateEdit(this);
    m_dateEdit->setCalendarPopup(true);
    m_dateEdit->setDisplayFormat("yyyy-MM-dd");
    m_dateEdit->setDate(QDate::currentDate());
    dateTimeLayout->addWidget(m_dateEdit);

    m_timeEdit = new QTimeEdit(this);
    m_timeEdit->setDisplayFormat("HH:mm");
    dateTimeLayout->addWidget(m_timeEdit);
    formLayout->addRow(tr("日期:"), dateTimeLayout);

    // 提醒
    m_reminderCombo = new QComboBox(this);
    m_reminderCombo->addItem(tr("无提醒"), 0);
    m_reminderCombo->addItem(tr("5分钟前"), 5);
    m_reminderCombo->addItem(tr("15分钟前"), 15);
    m_reminderCombo->addItem(tr("30分钟前"), 30);
    m_reminderCombo->addItem(tr("1小时前"), 60);
    m_reminderCombo->addItem(tr("1天前"), 1440);
    m_reminderCombo->setCurrentIndex(2); // 默认15分钟
    formLayout->addRow(tr("提醒:"), m_reminderCombo);

    // 重复
    m_repeatCombo = new QComboBox(this);
    m_repeatCombo->addItem(tr("不重复"), "none");
    m_repeatCombo->addItem(tr("每天"), "daily");
    m_repeatCombo->addItem(tr("每周"), "weekly");
    m_repeatCombo->addItem(tr("每月"), "monthly");
    m_repeatCombo->addItem(tr("每年"), "yearly");
    formLayout->addRow(tr("重复:"), m_repeatCombo);

    // 颜色标签
    m_colorCombo = new QComboBox(this);
    m_colorCombo->addItem(tr("🔵 默认"), "default");
    m_colorCombo->addItem(tr("🔴 红色"), "red");
    m_colorCombo->addItem(tr("🔵 蓝色"), "blue");
    m_colorCombo->addItem(tr("🟢 绿色"), "green");
    m_colorCombo->addItem(tr("🟠 橙色"), "orange");
    formLayout->addRow(tr("标签:"), m_colorCombo);

    // 描述
    m_descEdit = new QTextEdit(this);
    m_descEdit->setMaximumHeight(80);
    m_descEdit->setPlaceholderText(tr("事件描述（可选）"));
    formLayout->addRow(tr("描述:"), m_descEdit);

    mainLayout->addLayout(formLayout);

    // 按钮
    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto *okBtn = buttonBox->button(QDialogButtonBox::Ok);
    auto *cancelBtn = buttonBox->button(QDialogButtonBox::Cancel);
    if (okBtn) okBtn->setText(tr("保存"));
    if (cancelBtn) cancelBtn->setText(tr("取消"));
    connect(buttonBox, &QDialogButtonBox::accepted, this, [this]() {
        if (!m_titleEdit->text().trimmed().isEmpty()) {
            accept();
        }
    });
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void EventDialog::setEventDate(const QDate &date)
{
    m_dateEdit->setDate(date);
}

void EventDialog::setEventData(const Event &event)
{
    m_eventId = event.id;
    m_titleEdit->setText(event.title);
    m_descEdit->setPlainText(event.description);
    m_dateEdit->setDate(event.date);
    if (event.time.isValid()) {
        m_timeEdit->setTime(event.time);
    }

    // 设置提醒
    for (int i = 0; i < m_reminderCombo->count(); ++i) {
        if (m_reminderCombo->itemData(i).toInt() == event.reminderMinutes) {
            m_reminderCombo->setCurrentIndex(i);
            break;
        }
    }

    // 设置重复
    for (int i = 0; i < m_repeatCombo->count(); ++i) {
        if (m_repeatCombo->itemData(i).toString() == event.repeatRule) {
            m_repeatCombo->setCurrentIndex(i);
            break;
        }
    }

    // 设置颜色
    for (int i = 0; i < m_colorCombo->count(); ++i) {
        if (m_colorCombo->itemData(i).toString() == event.colorTag) {
            m_colorCombo->setCurrentIndex(i);
            break;
        }
    }

    setWindowTitle(tr("编辑事件"));
}

void EventDialog::setEventId(int id)
{
    m_eventId = id;
    if (id >= 0) {
        setWindowTitle(tr("编辑事件"));
    }
}

QString EventDialog::title() const { return m_titleEdit->text().trimmed(); }
QString EventDialog::description() const { return m_descEdit->toPlainText(); }
QDate EventDialog::date() const { return m_dateEdit->date(); }
QTime EventDialog::time() const { return m_timeEdit->time(); }
int EventDialog::reminderMinutes() const { return m_reminderCombo->currentData().toInt(); }
QString EventDialog::repeatRule() const { return m_repeatCombo->currentData().toString(); }
QString EventDialog::colorTag() const { return m_colorCombo->currentData().toString(); }

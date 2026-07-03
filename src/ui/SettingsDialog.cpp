#include "ui/SettingsDialog.h"
#include "core/SettingsManager.h"
#include "utils/AutoStart.h"

#include <QVBoxLayout>
#include <QTabWidget>
#include <QFormLayout>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QKeyEvent>

SettingsDialog::SettingsDialog(SettingsManager *settings, QWidget *parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setupUi();
    loadSettings();
}

void SettingsDialog::setupUi()
{
    setWindowTitle(tr("⚙️ 设置"));
    setMinimumWidth(420);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *mainLayout = new QVBoxLayout(this);

    auto *tabWidget = new QTabWidget(this);

    // === 日历设置 ===
    auto *calendarTab = new QWidget();
    auto *calendarForm = new QFormLayout(calendarTab);
    calendarForm->setSpacing(10);

    m_firstDayCombo = new QComboBox();
    m_firstDayCombo->addItem(tr("周一"), 1);
    m_firstDayCombo->addItem(tr("周日"), 7);
    calendarForm->addRow(tr("每周起始日:"), m_firstDayCombo);

    m_dateFormatCombo = new QComboBox();
    m_dateFormatCombo->addItem("yyyy-MM-dd (2024-06-24)", "yyyy-MM-dd");
    m_dateFormatCombo->addItem("yyyy/MM/dd (2024/06/24)", "yyyy/MM/dd");
    m_dateFormatCombo->addItem("MM/dd/yyyy (06/24/2024)", "MM/dd/yyyy");
    m_dateFormatCombo->addItem("M月d日 (6月24日)", "M月d日");
    calendarForm->addRow(tr("日期格式:"), m_dateFormatCombo);

    tabWidget->addTab(calendarTab, tr("📅 日历"));

    // === 外观设置 ===
    auto *appearanceTab = new QWidget();
    auto *appearanceForm = new QFormLayout(appearanceTab);
    appearanceForm->setSpacing(10);

    m_themeCombo = new QComboBox();
    m_themeCombo->addItem(tr("跟随系统"), "system");
    m_themeCombo->addItem(tr("浅色模式 ☀️"), "light");
    m_themeCombo->addItem(tr("深色模式 🌙"), "dark");
    appearanceForm->addRow(tr("主题:"), m_themeCombo);

    m_opacitySpin = new QSpinBox();
    m_opacitySpin->setRange(50, 100);
    m_opacitySpin->setSuffix(" %");
    m_opacitySpin->setToolTip(tr("窗口透明度"));
    appearanceForm->addRow(tr("窗口透明度:"), m_opacitySpin);

    tabWidget->addTab(appearanceTab, tr("🎨 外观"));

    // === 系统设置 ===
    auto *systemTab = new QWidget();
    auto *systemForm = new QFormLayout(systemTab);
    systemForm->setSpacing(10);

    m_autoStartCheck = new QCheckBox(tr("开机自动启动"));
    m_autoStartCheck->setToolTip(tr("启动时自动运行 WinCal"));
    systemForm->addRow(m_autoStartCheck);

    m_startMinimizedCheck = new QCheckBox(tr("启动时最小化到托盘"));
    m_startMinimizedCheck->setToolTip(tr("启动时不显示主窗口"));
    systemForm->addRow(m_startMinimizedCheck);

    // 热键设置
    auto *hotkeyLayout = new QHBoxLayout();
    m_hotkeyButton = new QPushButton(m_settings->hotkeySequence());
    m_hotkeyButton->setMinimumWidth(120);
    m_hotkeyButton->setToolTip(tr("点击后按下新快捷键"));
    connect(m_hotkeyButton, &QPushButton::clicked, this, [this]() {
        m_hotkeyButton->setText(tr("按下快捷键..."));
        m_hotkeyButton->setFocus();
        m_hotkeyButton->installEventFilter(this);
        m_capturingHotkey = true;
    });
    hotkeyLayout->addWidget(m_hotkeyButton);

    auto *resetHotkeyBtn = new QPushButton(tr("重置"));
    resetHotkeyBtn->setFixedWidth(60);
    connect(resetHotkeyBtn, &QPushButton::clicked, this, [this]() {
        m_hotkeyButton->setText("Win+C");
    });
    hotkeyLayout->addWidget(resetHotkeyBtn);

    systemForm->addRow(tr("全局热键:"), hotkeyLayout);

    tabWidget->addTab(systemTab, tr("💻 系统"));

    // === 提醒设置 ===
    auto *reminderTab = new QWidget();
    auto *reminderForm = new QFormLayout(reminderTab);
    reminderForm->setSpacing(10);

    m_reminderCombo = new QComboBox();
    m_reminderCombo->addItem(tr("5分钟前"), 5);
    m_reminderCombo->addItem(tr("15分钟前"), 15);
    m_reminderCombo->addItem(tr("30分钟前"), 30);
    m_reminderCombo->addItem(tr("1小时前"), 60);
    m_reminderCombo->addItem(tr("1天前"), 1440);
    reminderForm->addRow(tr("默认提醒时间:"), m_reminderCombo);

    m_soundCheck = new QCheckBox(tr("启用提醒声音"));
    reminderForm->addRow(m_soundCheck);

    tabWidget->addTab(reminderTab, tr("🔔 提醒"));

    mainLayout->addWidget(tabWidget);

    // 按钮
    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttonBox->button(QDialogButtonBox::Ok)->setText(tr("确定"));
    buttonBox->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    connect(buttonBox, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void SettingsDialog::loadSettings()
{
    // 日历
    int idx = m_firstDayCombo->findData(m_settings->firstDayOfWeek());
    if (idx >= 0) m_firstDayCombo->setCurrentIndex(idx);

    idx = m_dateFormatCombo->findData(m_settings->dateFormat());
    if (idx >= 0) m_dateFormatCombo->setCurrentIndex(idx);

    // 外观
    idx = m_themeCombo->findData(m_settings->theme());
    if (idx >= 0) m_themeCombo->setCurrentIndex(idx);

    m_opacitySpin->setValue(m_settings->windowOpacity());

    // 系统
    m_autoStartCheck->setChecked(m_settings->autoStart());
    m_startMinimizedCheck->setChecked(m_settings->startMinimized());
    m_hotkeyButton->setText(m_settings->hotkeySequence());

    // 提醒
    idx = m_reminderCombo->findData(m_settings->defaultReminderMinutes());
    if (idx >= 0) m_reminderCombo->setCurrentIndex(idx);

    m_soundCheck->setChecked(m_settings->reminderSoundEnabled());
}

void SettingsDialog::accept()
{
    // 应用日历设置
    m_settings->setFirstDayOfWeek(m_firstDayCombo->currentData().toInt());
    m_settings->setDateFormat(m_dateFormatCombo->currentData().toString());

    // 应用外观设置
    m_settings->setTheme(m_themeCombo->currentData().toString());
    m_settings->setWindowOpacity(m_opacitySpin->value());

    // 应用系统设置
    m_settings->setAutoStart(m_autoStartCheck->isChecked());
    m_settings->setStartMinimized(m_startMinimizedCheck->isChecked());

    // 应用热键
    QString hotkey = m_hotkeyButton->text();
    if (hotkey != tr("按下快捷键...") && !hotkey.isEmpty()) {
        m_settings->setHotkeySequence(hotkey);
    }

    // 应用提醒设置
    m_settings->setDefaultReminderMinutes(m_reminderCombo->currentData().toInt());
    m_settings->setReminderSoundEnabled(m_soundCheck->isChecked());

    QDialog::accept();
}

bool SettingsDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (m_capturingHotkey && watched == m_hotkeyButton &&
        event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent*>(event);
        // 忽略单独的修饰键
        int key = keyEvent->key();
        if (key == Qt::Key_Control || key == Qt::Key_Shift ||
            key == Qt::Key_Alt || key == Qt::Key_Meta) {
            return true;
        }

        QString seq = keyEventToString(keyEvent);
        m_hotkeyButton->setText(seq);
        m_capturingHotkey = false;
        m_hotkeyButton->removeEventFilter(this);
        return true;
    }
    return QDialog::eventFilter(watched, event);
}

QString SettingsDialog::keyEventToString(QKeyEvent *event)
{
    QStringList parts;
    Qt::KeyboardModifiers mods = event->modifiers();

    if (mods & Qt::ControlModifier) parts << "Ctrl";
    if (mods & Qt::AltModifier)     parts << "Alt";
    if (mods & Qt::ShiftModifier)   parts << "Shift";
    if (mods & Qt::MetaModifier)    parts << "Win";

    int key = event->key();
    if (key >= Qt::Key_F1 && key <= Qt::Key_F12) {
        parts << QString("F%1").arg(key - Qt::Key_F1 + 1);
    } else if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        parts << QChar(key);
    } else if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        parts << QChar(key);
    }

    return parts.join("+");
}

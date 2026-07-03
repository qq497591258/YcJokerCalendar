#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QDialog>

class QComboBox;
class QCheckBox;
class QSpinBox;
class QPushButton;
class SettingsManager;

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(SettingsManager *settings, QWidget *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void accept() override;

private:
    void setupUi();
    void loadSettings();
    QString keyEventToString(QKeyEvent *event);

    SettingsManager *m_settings;

    // 日历设置
    QComboBox *m_firstDayCombo = nullptr;
    QComboBox *m_dateFormatCombo = nullptr;

    // 外观设置
    QComboBox *m_themeCombo = nullptr;
    QSpinBox *m_opacitySpin = nullptr;

    // 热键设置
    QPushButton *m_hotkeyButton = nullptr;
    bool m_capturingHotkey = false;

    // 系统设置
    QCheckBox *m_autoStartCheck = nullptr;
    QCheckBox *m_startMinimizedCheck = nullptr;

    // 提醒设置
    QComboBox *m_reminderCombo = nullptr;
    QCheckBox *m_soundCheck = nullptr;
};

#endif // SETTINGSDIALOG_H

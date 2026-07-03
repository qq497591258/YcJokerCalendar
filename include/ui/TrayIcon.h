#ifndef TRAYICON_H
#define TRAYICON_H

#include <QObject>
#include <QSystemTrayIcon>

class QMenu;

class TrayIcon : public QObject
{
    Q_OBJECT

public:
    explicit TrayIcon(QObject *parent = nullptr);

    void show();
    void hide();

signals:
    void activated();
    void showCalendar();
    void showSettings();
    void quitApp();

private slots:
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onTooltipTimer();

private:
    void setupMenu();
    void updateTooltip();

    QSystemTrayIcon *m_trayIcon = nullptr;
    QMenu *m_trayMenu = nullptr;
    QTimer *m_tooltipTimer = nullptr;
};

#endif // TRAYICON_H

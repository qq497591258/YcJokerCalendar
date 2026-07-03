#include "core/AppCore.h"

#include <QApplication>
#include <QSharedMemory>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("WinCal");
    app.setApplicationVersion("0.1.0");
    app.setOrganizationName("WinCal");

    // 单实例检测
    QSharedMemory sharedMemory("WinCal_Instance_Check");
    if (!sharedMemory.create(1)) {
        QMessageBox::warning(nullptr, QObject::tr("提示"),
                             QObject::tr("WinCal 已经在运行中！"));
        return 0;
    }

    // 初始化核心
    AppCore core;
    if (!core.initialize()) {
        return -1;
    }

    return app.exec();
}

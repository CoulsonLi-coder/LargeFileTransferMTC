#include "mainwindow.h"
#include <QApplication>
#include <QLoggingCategory>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("LargeFileTransfer");
    // 禁用 QSocketNotifier 相关的调试日志
    QLoggingCategory::setFilterRules("qt.network.socketnotifier.debug=false");

    MainWindow w;
    w.show();

    return a.exec();
}

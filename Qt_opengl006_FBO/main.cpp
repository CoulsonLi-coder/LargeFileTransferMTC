#include "glwidget.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 创建自定义 OpenGL 部件并显示
    GLWidget w;
    w.show();

    return a.exec();
}

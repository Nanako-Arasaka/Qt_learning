#include <QApplication>   // 应用对象，负责事件循环
#include "mainwindow.h"   // 主窗口

// ============================================================
// LayoutLab-02 的程序入口：创建并显示 MainWindow
// ============================================================

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MainWindow window;
    window.resize(640, 460);
    window.show();

    // 进入事件循环，等待鼠标、键盘、重绘、定时器等事件。
    return app.exec();
}
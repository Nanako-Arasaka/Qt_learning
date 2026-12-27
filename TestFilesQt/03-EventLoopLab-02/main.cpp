#include <QApplication>   // 应用对象，负责启动主事件循环
#include "mywidget.h"     // 自定义画布控件

// ============================================================
// EventLoopLab-02 的程序入口：创建并显示 MyWidget 后进入事件循环
//
// 流程：
// 1. 创建 QApplication，提供主线程事件循环；
// 2. 创建并显示 MyWidget；
// 3. 调用 app.exec() 进入事件循环，等待鼠标、键盘、定时器、
//    自定义事件、重绘事件等不断到来并分发。
// ============================================================
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MyWidget w;
    w.resize(520, 420);
    w.show();

    // 进入事件循环：
    // 不调用 exec() 时，窗口虽然能短暂显示，但不会持续响应与分发事件。
    return app.exec();
}
#include <QApplication>   // 应用对象与事件循环
#include <QWidget>        // 主窗口
#include <QVBoxLayout>    // 垂直布局，让标签和按钮上下排布
#include <QLabel>         // 显示文本
#include <QPushButton>    // 触发按钮
#include "counter.h"      // 自定义 Counter 类

// ============================================================
// SignalSlotLab-01 的程序入口：按钮触发计数器自增，由 Lambda 槽刷新标签
// ============================================================

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 1. 创建窗口与布局（控件都挂到 window 下，由对象树自动释放）。
    QWidget window;
    auto *layout = new QVBoxLayout(&window);
    auto *label = new QLabel("Count: 0", &window);
    auto *button = new QPushButton("Increment", &window);
    layout->addWidget(label);
    layout->addWidget(button);

    // 2. 创建计数器对象（栈对象，作用域在 main 内，不挂 parent）。
    Counter counter;

    // 3. 连接：counter.valueChanged -> Lambda 槽：
    //    第三个参数 &window 是 context 上下文对象：
    //    当 window 销毁时，Qt 会自动断开这条连接，避免悬空调用。
    QObject::connect(&counter, &Counter::valueChanged, &window,
                     [label](int val) {
                         // Lambda 捕获 label 指针，在信号触发时更新界面文字。
                         label->setText(QString("Count: %1").arg(val));
                     });

    // 4. 连接：按钮 clicked -> Counter::increment 槽：
    //    使用函数指针语法，编译期检查信号与槽的参数兼容性。
    QObject::connect(button, &QPushButton::clicked,
                     &counter, &Counter::increment);

    // 5. 显示窗口并进入事件循环。
    window.resize(300, 150);
    window.show();
    return app.exec();
}
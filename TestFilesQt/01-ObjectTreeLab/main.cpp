#include <QApplication>   // 应用程序对象，负责事件循环
#include <QWidget>        // 主窗口
#include <QLabel>         // 标签
#include <QVBoxLayout>    // 垂直布局
#include <QPointer>       // 观察 QObject 的弱引用守卫
#include <QTimer>         // 定时器，用于演示 deleteLater 和自动关闭
#include <QDebug>         // 控制台日志输出

#include "mybutton.h"     // 自定义按钮 MyButton
#include "myobject.h"     // 自定义对象 MyObject

// ============================================================
// ObjectTreeLab 的程序入口：搭建对象树并观察销毁顺序
//
// 流程：
// 1. 创建没有 parent 的顶层窗口，设置 WA_DeleteOnClose；
// 2. 创建带 parent 的按钮、标签并安装布局，形成父子对象树；
// 3. 用 QPointer 观察 MyObject，演示手动 delete、deleteLater 与窗口关闭时的递归析构。
// ============================================================

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // 1. 创建主窗口（堆对象，没有 parent）。
    auto *window = new QWidget;

    // 关键设置：窗口关闭时自动 delete 窗口对象，
    // 这样窗口析构时才会触发对象树递归释放子对象。
    window->setAttribute(Qt::WA_DeleteOnClose);

    window->setWindowTitle("Object Tree Deep Lab");

    // 2. 给窗口安装布局；布局本身也是 QObject，会挂在 window 下。
    auto *layout = new QVBoxLayout(window);

    // 3. 创建子控件，parent 都设为 window，因此归 window 对象树管理。
    auto *btn1 = new MyButton("Btn1", window);
    btn1->setObjectName("btn1");   // 供 findChild 按名字查找
    layout->addWidget(btn1);

    auto *btn2 = new MyButton("Btn2", window);
    btn2->setObjectName("btn2");
    layout->addWidget(btn2);

    auto *label = new QLabel("Label", window);
    label->setObjectName("label");
    layout->addWidget(label);

    // 4. 演示 children() 和 findChild()。
    qDebug() << "[查询] window 当前直接子对象数量:"
             << window->children().size();

    for (QObject *child : window->children()) {
        qDebug() << "  child:" << child->metaObject()->className()
        << "objectName:" << child->objectName();
    }

    // findChild<MyButton*> 要求类型声明了 Q_OBJECT；Qt 6.7 起在编译期做这项检查。
    auto *found = window->findChild<MyButton *>("btn1");
    qDebug() << "[查找] findChild<MyButton*>(\"btn1\") ->"
             << (found ? found->text() : QString("nullptr"));

    // 按基类查找所有按钮（MyButton 是 QPushButton 子类，也会被找到）。
    const auto allButtons = window->findChildren<QPushButton *>();
    qDebug() << "[查找] 找到 QPushButton 数量:" << allButtons.size();
    for (QPushButton *b : allButtons) {
        qDebug() << "  button:" << b->text() << "objectName:" << b->objectName();
    }

    // 5. 演示手动 delete 一个子 QObject。
    auto *tempObj = new MyObject("tempObj", window);
    QPointer<MyObject> tempGuard(tempObj);

    qDebug() << "[手动删除前] tempGuard.isNull() ="
             << tempGuard.isNull();

    // 手动删除子对象；它会自动从 window 的 children 列表移除。
    delete tempObj;

    qDebug() << "[手动删除后] tempGuard.isNull() ="
             << tempGuard.isNull();   // true：QPointer 自动置空

    // 6. 演示 deleteLater：安全延迟删除。
    auto *laterObj = new MyObject("laterObj", window);
    QPointer<MyObject> laterGuard(laterObj);

    // 500ms 后向事件循环投递删除任务，在安全时机删除对象。
    QTimer::singleShot(500, laterObj, &QObject::deleteLater);

    // 7. 1 秒后检查子对象数量和 laterGuard 状态。
    QTimer::singleShot(1000, window, [window, laterGuard]() {
        qDebug() << "[1s 检查] window 直接子对象数量:"
                 << window->children().size();
        qDebug() << "[1s 检查] laterGuard.isNull() ="
                 << laterGuard.isNull();   // 此时应为 true
    });

    // 8. 1.5 秒后关闭窗口；WA_DeleteOnClose 会 delete window，
    //    window 析构时，递归 delete 剩余子对象（按钮、标签、布局等）。
    QTimer::singleShot(1500, window, &QWidget::close);

    window->resize(320, 220);
    window->show();

    const int ret = app.exec();

    // 9. 事件循环结束后，窗口及其子对象都已经析构。
    qDebug() << "[exec 返回后] tempGuard.isNull() ="
             << tempGuard.isNull();
    qDebug() << "[exec 返回后] laterGuard.isNull() ="
             << laterGuard.isNull();

    return ret;
}
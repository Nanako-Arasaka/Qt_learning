#include <QApplication>   // 应用程序对象与事件循环
#include <QObject>        // 静态 connect 函数与接收者基类
#include <QTimer>         // singleShot 延迟确认接收者已删除
#include <QPointer>       // 弱引用守卫，观察接收者生命周期
#include <QDebug>         // 控制台日志输出
#include <QString>        // QString 信号参数

#include "sender.h"       // 定义重载信号与普通信号的发送者
#include "receiver.h"     // 定义槽函数的接收者

// ============================================================
// SignalSlotLab-02 的程序入口：用 qOverload 选择重载信号，并用 QPointer 观察 deleteLater 销毁接收者
// ============================================================

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    Sender sender;

    // 1. 堆上创建接收者 A，连接到重载信号的 int 版本。
    auto *receiverA = new Receiver("ReceiverA");
    QPointer<Receiver> guardA(receiverA);

    QObject::connect(&sender,
                     qOverload<int>(&Sender::notify),   // 明确选择 int 重载
                     receiverA,
                     &Receiver::onIntNotify);

    // 2. 接收者 B，连接到重载信号的 QString 版本。
    auto *receiverB = new Receiver("ReceiverB");
    QPointer<Receiver> guardB(receiverB);

    QObject::connect(&sender,
                     qOverload<const QString &>(&Sender::notify), // 明确选择 QString 重载
                     receiverB,
                     &Receiver::onStringNotify);

    // 3. 带 context 的 Lambda 连接：context 是 receiverA，
    //    当 receiverA 销毁时，这条连接会自动断开。
    QObject::connect(&sender,
                     &Sender::valueChanged,
                     receiverA,   // context：生命周期绑定到 receiverA
                     [receiverA](int v) {
                         qDebug() << "[Lambda ctx=ReceiverA] value ="
                                  << v << "name =" << receiverA->name();
                     });

    // 4. 普通槽连接：valueChanged -> receiverB 的槽。
    QObject::connect(&sender, &Sender::valueChanged,
                     receiverB, &Receiver::onValueChanged);

    // 5. 发射一轮信号，验证所有连接都生效。
    qDebug() << "===== 第 1 轮发射：两个 Receiver 都存活 =====";
    sender.emitNotify(200);
    sender.emitNotify(QString("hello-qt"));
    emit sender.valueChanged(10);

    // 6. 手动删除 receiverA（模拟业务中某个接收者提前销毁）。
    qDebug() << "===== 手动删除 ReceiverA =====";
    delete receiverA;   // 删除后 guardA 自动为空
    receiverA = nullptr;

    qDebug() << "guardA.isNull() =" << guardA.isNull(); // 应为 true
    qDebug() << "guardB.isNull() =" << guardB.isNull(); // 应为 false

    // 7. 再发射一轮：receiverA 已经销毁，它的槽和以它为 context 的 Lambda 不应再被调用。
    qDebug() << "===== 第 2 轮发射：只有 ReceiverB 存活 =====";
    sender.emitNotify(404);             // 只有 B 收到
    sender.emitNotify(QString("after-delete-A"));
    emit sender.valueChanged(99);       // 只有 B 的槽收到；A 的 Lambda 已自动断连

    // 8. 演示 deleteLater：安全延迟删除 receiverB。
    qDebug() << "===== 调用 ReceiverB 的 deleteLater() =====";
    receiverB->deleteLater();

    // 9. 100ms 后确认 B 已被事件循环安全删除；此时不再发射信号，避免访问空指针。
    QTimer::singleShot(100, &app, [&]() {
        qDebug() << "guardB.isNull() =" << guardB.isNull(); // 应为 true
        qDebug() << "===== 演示结束，退出事件循环 =====";
        QCoreApplication::quit();
    });

    return app.exec();
}
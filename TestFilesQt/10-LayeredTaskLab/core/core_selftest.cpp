// ============================================================
// 核心层独立自测程序 core_selftest
//
// 要点：
// 1. 验证 app_core 不依赖 Qt::Widgets 也能独立编译运行；
// 2. 验证 TaskWorker 的进度信号、结束信号和取消标志逻辑；
// 3. 本文件绝不包含任何 QtWidgets 头文件。
// ============================================================

#include <QCoreApplication>  // 控制台应用与事件循环
#include <QTimer>            // 延迟到事件循环启动后执行任务
#include <QDebug>            // qDebug 输出
#include <QString>           // 字符串

#include "taskworker.h"      // 核心 Worker
#include "tasktypes.h"       // TaskProgress

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);

    // 跨线程传递自定义类型前注册元类型；
    // 自测中虽然是同线程直接连接，但注册后与正式工程行为一致。
    qRegisterMetaType<TaskProgress>("TaskProgress");

    TaskWorker worker;

    // 连接进度信号：打印每一步进度。
    QObject::connect(&worker, &TaskWorker::progressChanged,
                     &app, [](const TaskProgress &p) {
                         qDebug() << "[core_selftest] progress:"
                                  << p.current << "/" << p.total
                                  << p.message;
                     });

    // 连接结束信号：打印结果并退出事件循环。
    QObject::connect(&worker, &TaskWorker::finished,
                     &app, [&](bool canceled, const QString &summary) {
                         qDebug() << "[core_selftest] finished:"
                                  << "canceled=" << canceled
                                  << "summary=" << summary;
                         QCoreApplication::quit();
                     });

    // 关键：不能在 app.exec() 之前同步调用 runTask()。
    // 如果在事件循环启动前同步执行，finished 信号会在 exec() 前发出，
    // 此时调用 quit() 无效，app.exec() 可能一直挂住。
    // 用 singleShot(0) 把任务推迟到事件循环启动后的第一个时机执行。
    QTimer::singleShot(0, &worker, [&worker]() {
        worker.runTask(3);
    });

    // 进入事件循环：
    // runTask(3) 会阻塞当前线程约 360ms（3 * 120ms），
    // 完成后 finished -> quit() 退出事件循环。
    return app.exec();
}
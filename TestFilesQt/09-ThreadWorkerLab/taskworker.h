#pragma once

#include <QObject>     // TaskWorker 继承 QObject，才能 moveToThread 和使用信号与槽
#include <QString>     // finished 信号中的 summary
#include <atomic>      // std::atomic<bool> 线程安全取消标志

#include "tasktypes.h" // TaskProgress 结构体和 Q_DECLARE_METATYPE

// ============================================================
// Worker：普通 QObject，将被 moveToThread 移入后台线程
//
// 要点：
// 1. Worker 不要设置 GUI 父对象，否则线程亲和性冲突；
// 2. Worker 的槽在后台线程执行，不能直接碰 GUI 控件；
// 3. 向主线程通知 UI 一律通过信号，让跨线程连接自动排队；
// 4. 取消标志使用原子变量，由主线程直接写、Worker 线程读，
//    因为 runTask() 执行期间会阻塞 worker 事件循环，
//    不能指望排队槽来及时处理取消。
// ============================================================
class TaskWorker : public QObject {
    Q_OBJECT

public:
    explicit TaskWorker(QObject *parent = nullptr)
        : QObject(parent) {}

    // 重置取消标志：由主线程在开始新任务前直接调用。
    // 注意不要放在 runTask() 开头清空，否则用户“秒点取消”会被覆盖。
    void resetCancel() {
        m_cancel.store(false, std::memory_order_release);
    }

    // 请求取消：只做一次原子写，线程安全，不阻塞 UI。
    // 故意不设计成通过排队槽调用，确保 runTask 忙循环时也能立即生效。
    void requestCancel() {
        m_cancel.store(true, std::memory_order_release);
    }

public slots:
    // 后台任务入口：
    // 由主线程通过 queued invokeMethod 触发，在 worker 线程事件循环中执行。
    void runTask(int steps);

signals:
    // 进度信号：
    // Worker 在后台线程发射；MainWindow 在主线程接收，
    // 默认 AutoConnection 会因跨线程自动变成 QueuedConnection。
    void progressChanged(const TaskProgress &progress);

    // 结束信号：成功完成或被取消时发出，携带是否取消和总结文字。
    void finished(bool canceled, const QString &summary);

private:
    // 原子取消标志：
    // false = 正常运行；true = 请求取消。
    // 用标准库 std::atomic 实现，不依赖 Qt 的 QAtomicInt。
    std::atomic<bool> m_cancel{false};
};
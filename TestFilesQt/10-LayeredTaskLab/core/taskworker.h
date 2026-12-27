#pragma once

#include <QObject>     // TaskWorker 继承 QObject，才能使用信号与槽和 moveToThread
#include <QString>     // finished 信号中的 summary
#include <atomic>      // std::atomic<bool> 线程安全取消标志

#include "tasktypes.h" // TaskProgress 结构体与 Q_DECLARE_METATYPE

// ============================================================
// 核心层 Worker：普通 QObject，可被 moveToThread 移入后台线程
//
// 要点：
// 1. 不设置 GUI 父对象，避免线程亲和性冲突；
// 2. 本类属于 core 层，只能依赖 Qt::Core，不得包含任何 QtWidgets 头文件；
// 3. 所有与界面相关的通知通过信号发出，由 ui 层连接并刷新控件；
// 4. 取消标志使用 std::atomic<bool>，主线程通过 resetCancel()/requestCancel() 直接写、
//    Worker 线程在 runTask() 循环里读；runTask() 执行期间会阻塞 Worker 线程事件循环，
//    不能指望排队槽及时处理取消，必须用原子变量。
// ============================================================
class TaskWorker : public QObject {
    Q_OBJECT

public:
    explicit TaskWorker(QObject *parent = nullptr)
        : QObject(parent) {}

    // 重置取消标志：由主线程在开始新任务前直接调用。
    // 不要放在 runTask() 开头清空，否则“刚点开始就点取消”会被覆盖。
    void resetCancel() {
        m_cancel.store(false, std::memory_order_release);
    }

    // 请求取消：只做一次原子写，线程安全，不阻塞 UI。
    // 故意不设计成通过排队槽调用，确保 runTask() 忙循环时也能立即生效。
    void requestCancel() {
        m_cancel.store(true, std::memory_order_release);
    }

public slots:
    // 后台任务入口：
    // 由主线程通过 queued invokeMethod 触发，在 Worker 所属线程执行。
    // 每一步检查原子取消标志，实现合作式取消。
    void runTask(int steps);

signals:
    // 进度信号：
    // Worker 在后台线程发射；ui 层在主线程接收时自动转 QueuedConnection。
    void progressChanged(const TaskProgress &progress);

    // 结束信号：成功完成或被取消时发出，携带是否取消和总结文字。
    void finished(bool canceled, const QString &summary);

private:
    // 原子取消标志：false=继续，true=请求停止。
    std::atomic<bool> m_cancel{false};
};
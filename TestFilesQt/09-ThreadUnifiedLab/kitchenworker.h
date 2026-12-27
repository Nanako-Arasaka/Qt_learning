#pragma once

#include <QObject>    // KitchenWorker 继承 QObject，才能使用信号与槽和 moveToThread
#include <QString>    // progress / finished 信号参数
#include <atomic>     // std::atomic<bool> 线程安全取消标志

// ============================================================
// 路线 A 的 Worker：长期固定“后厨员工”
//
// 要点：
// 1. 继承 QObject，带 Q_OBJECT，放在头文件中，由 AUTOMOC 生成 moc_kitchenworker.cpp；
// 2. 不设置 GUI 父对象，构造后由主线程 moveToThread 移入后台线程；
// 3. cook() 在后台线程事件循环中执行，内部不能直接操作界面；
// 4. 取消标志使用 std::atomic<bool>，主线程通过 requestCancel()/resetCancel() 直接写、
//    后台线程在 cook() 循环里读；cook() 执行期间会阻塞 worker 线程事件循环，
//    不能指望通过排队槽及时处理取消，必须用原子变量。
// ============================================================
class KitchenWorker : public QObject {
    Q_OBJECT

public:
    explicit KitchenWorker(QObject *parent = nullptr)
        : QObject(parent) {}

    // 重置取消标志：由主线程在开始新任务前直接调用。
    // 不要在 cook() 开头清空，否则“刚点开始就点取消”会被覆盖。
    void resetCancel() {
        m_cancel.store(false, std::memory_order_release);
    }

    // 请求取消：只做一次原子写，线程安全，不阻塞 UI。
    // 由主线程直接调用，不经过排队槽，保证 cook() 忙循环时也能立即生效。
    void requestCancel() {
        m_cancel.store(true, std::memory_order_release);
    }

public slots:
    // 后厨任务入口：
    // 由主线程通过 queued invokeMethod 触发，在后台线程执行。
    // 每一步检查原子取消标志，实现合作式取消。
    void cook(int steps);

signals:
    // 进度信号：跨线程连接自动变成 QueuedConnection，投递回主线程。
    void progress(int current, int total, const QString &msg);

    // 结束信号：成功完成或被取消时发出。
    void finished(bool canceled, const QString &summary);

private:
    // 取消标志：false=继续，true=请求停止。
    std::atomic<bool> m_cancel{false};
};
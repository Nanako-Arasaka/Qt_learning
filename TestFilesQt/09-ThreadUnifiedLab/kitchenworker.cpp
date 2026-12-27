#include "kitchenworker.h"  // KitchenWorker 类声明

#include <QThread>          // QThread::currentThread() 打印线程信息
#include <QDebug>           // qDebug
#include <chrono>           // std::chrono 时间字面量
#include <thread>           // std::this_thread::sleep_for

// ============================================================
// KitchenWorker 实现：路线 A 的固定后台 Worker，分步执行并发出进度信号
// ============================================================

void KitchenWorker::cook(int steps) {
    // 注意：这里不清空 m_cancel。
    // 取消标志由主线程 startWorker() 在排队前调用 resetCancel() 重置，
    // 避免“刚点开始、尚未进入 cook 就点取消”时取消被吞掉。

    // 防御性处理：steps <= 0 时按 1 步处理，避免异常参数导致语义不清。
    const int total = steps > 0 ? steps : 1;

    QString summary;
    bool canceled = false;

    qDebug() << "[路线A] cook 执行线程:" << QThread::currentThread()
             << "线程ID:" << QThread::currentThreadId();

    for (int i = 1; i <= total; ++i) {
        // 合作式取消：每步开始前检查原子标志，
        // 取消后最多等当前一个步骤耗时即可退出。
        if (m_cancel.load(std::memory_order_acquire)) {
            canceled = true;
            summary = QString("后厨取消，完成到 %1/%2").arg(i - 1).arg(total);
            break;
        }

        // 模拟做菜耗时：
        // 用标准库 std::this_thread::sleep_for 模拟耗时，不依赖 QThread::msleep 等 Qt 接口。
        std::this_thread::sleep_for(std::chrono::milliseconds(120));

        // 发出进度信号：
        // 发送者在后台线程、接收者在主线程，
        // AutoConnection 会自动转为 QueuedConnection，参数被拷贝投递。
        emit progress(i, total,
                      QString("后厨完成第 %1/%2 步").arg(i).arg(total));
    }

    if (!canceled) {
        summary = QStringLiteral("后厨全部做完");
    }

    // 无论成功还是取消，都发结束信号通知主线程恢复按钮、更新状态。
    emit finished(canceled, summary);
}
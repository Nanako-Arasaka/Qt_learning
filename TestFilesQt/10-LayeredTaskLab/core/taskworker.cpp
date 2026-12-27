#include "taskworker.h"  // TaskWorker 类声明

#include <QThread>       // QThread::currentThread() 打印线程信息
#include <QDebug>        // qDebug 输出
#include <chrono>        // std::chrono 时间字面量
#include <thread>        // std::this_thread::sleep_for

// ============================================================
// 核心层 TaskWorker 实现：只依赖 Qt::Core 的后台任务逻辑
// ============================================================

void TaskWorker::runTask(int steps) {
    // 注意：这里不清空 m_cancel。
    // 取消标志由调用方在开始任务前通过 resetCancel() 重置，
    // 避免“刚点开始、尚未进入 runTask 就点取消”时取消被吞掉。

    // 防御性处理：steps <= 0 时按 1 步处理，避免异常参数导致语义不清。
    const int total = steps > 0 ? steps : 1;

    QString summary;
    bool canceled = false;

    qDebug() << "[Worker] runTask 执行线程:" << QThread::currentThread()
             << "线程ID:" << QThread::currentThreadId();

    for (int i = 1; i <= total; ++i) {
        // 合作式取消：每步开始前检查原子标志，
        // 取消后最多等当前一个步骤耗时即可退出。
        if (m_cancel.load(std::memory_order_acquire)) {
            canceled = true;
            summary = QStringLiteral("任务被用户取消");
            break;
        }

        // 模拟一个耗时步骤：
        // 用标准库睡眠，跨平台且不依赖 Qt 睡眠接口。
        std::this_thread::sleep_for(std::chrono::milliseconds(120));

        // 构造进度并发出信号：
        // 跨线程连接会自动排队，TaskProgress 已声明元类型，可安全拷贝传递。
        TaskProgress p;
        p.current = i;
        p.total = total;
        p.message = QStringLiteral("已完成第 %1 / %2 步").arg(i).arg(total);

        emit progressChanged(p);
    }

    if (!canceled) {
        summary = QStringLiteral("任务全部完成");
    }

    // 无论成功还是取消，都发结束信号通知接收方恢复状态。
    emit finished(canceled, summary);
}
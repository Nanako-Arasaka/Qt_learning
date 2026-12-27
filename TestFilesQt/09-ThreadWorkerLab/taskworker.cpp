#include "taskworker.h"  // TaskWorker 类声明

#include <QThread>       // QThread::currentThread() 打印当前线程
#include <QDebug>        // qDebug 输出线程信息
#include <chrono>        // std::chrono 时间字面量
#include <thread>        // std::this_thread::sleep_for

// ============================================================
// TaskWorker 实现：runTask 在后台线程分步执行，按原子标志合作式取消
// ============================================================

void TaskWorker::runTask(int steps) {
    // 注意：这里不清空 m_cancel。
    // 取消标志由 startTask() 在排队前调用 resetCancel() 重置，
    // 避免“刚点开始、尚未进入 runTask 就点取消”时取消被吞掉。

    const int total = steps > 0 ? steps : 1;
    QString summary;
    bool canceled = false;

    qDebug() << "[Worker] runTask 执行线程:" << QThread::currentThread()
             << "线程ID:" << QThread::currentThreadId();

    for (int i = 1; i <= total; ++i) {
        // 合作式取消：
        // 每步开始前检查原子标志，保证取消后最多等一个步骤耗时即可退出。
        if (m_cancel.load(std::memory_order_acquire)) {
            canceled = true;
            summary = QStringLiteral("任务被用户取消");
            break;
        }

        // 模拟一个耗时步骤（实际项目可能是文件读写、图像处理、网络等待等）。
        // 用标准 C++ 睡眠替代 QThread::msleep，跨平台且不依赖 Qt 睡眠接口。
        std::this_thread::sleep_for(std::chrono::milliseconds(120));

        // 构造进度并通过信号发给主线程。
        // 跨线程连接会自动 Queued，TaskProgress 已注册元类型，可安全拷贝传递。
        TaskProgress p;
        p.current = i;
        p.total = total;
        p.message = QStringLiteral("已完成第 %1 / %2 步").arg(i).arg(total);

        emit progressChanged(p);
    }

    if (!canceled) {
        summary = QStringLiteral("任务全部完成");
    }

    // 无论成功还是取消，都发结束信号通知主线程恢复按钮、更新状态。
    emit finished(canceled, summary);
}
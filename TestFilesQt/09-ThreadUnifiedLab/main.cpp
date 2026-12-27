#include <QApplication>                     // GUI 应用对象，启动主事件循环
#include <QWidget>                          // 窗口基类
#include <QVBoxLayout>                      // 垂直布局
#include <QHBoxLayout>                      // 水平布局
#include <QPushButton>                      // 按钮
#include <QProgressBar>                     // 进度条
#include <QLabel>                           // 状态标签
#include <QPlainTextEdit>                   // 多行日志输出
#include <QThread>                          // 后台线程
#include <QMetaObject>                      // invokeMethod
#include <QFutureWatcher>                   // 监听 QFuture 进度与完成
#include <QFuture>                          // 异步结果对象
#include <QPromise>                         // RunWithPromise 模式报告进度/结果
#include <QtConcurrent/QtConcurrentRun>     // QtConcurrent::run
#include <atomic>                           // std::atomic<bool> 取消标志
#include <thread>                           // std::this_thread::sleep_for
#include <chrono>                           // std::chrono 时间字面量
#include <QString>                          // 字符串
#include <QDebug>                           // qDebug 输出

#include "kitchenworker.h"                  // 路线 A 的 Worker

// ============================================================
// ThreadUnifiedLab 的程序入口：前台界面同时驱动两条后台任务路线
//
// 要点：
// 1. 路线 A：QThread + moveToThread + KitchenWorker，长期固定一个后台线程。
// 2. 路线 B：QtConcurrent::run + QPromise + QFutureWatcher，使用线程池的临时任务。
// ============================================================

// ============================================================
// 路线 B 任务结果
//
// 设计动机：为什么需要 canceled 字段？
// 如果只在主线程看外部取消标志，存在竞态：
// 用户点击取消的同时，后台可能刚好算完最后一步。
// 让任务自身返回 canceled，可以准确区分“完整结果”和“部分结果”。
// ============================================================
struct WorkResult {
    qint64 sum = 0;        // 求和结果；取消时为部分和
    bool canceled = false; // true 表示因取消而提前返回
};

// ============================================================
// 主窗口：前台
//
// 同时演示两条后台任务路线：
// 路线 A：QThread + moveToThread + Worker（长期固定后台线程 + 跨线程信号与槽）。
// 路线 B：QtConcurrent::run + QPromise + QFutureWatcher（线程池临时任务）。
//
// 说明：
// 本类没有自定义信号，所有 connect 都使用新式成员函数指针，
// 因此不需要 Q_OBJECT 和 moc 生成代码。
// ============================================================
class FrontWindow : public QWidget {
public:
    explicit FrontWindow(QWidget *parent = nullptr)
        : QWidget(parent) {
        setWindowTitle("前台 + 后厨（两条路线）");

        // 根布局：路线 A 控制条 + 进度条、路线 B 控制条 + 进度条、日志框。
        auto *root = new QVBoxLayout(this);

        // ------------------------------------------------------------
        // 路线 A 控件：固定后厨 Worker
        // ------------------------------------------------------------
        auto *barA = new QHBoxLayout;
        m_workerStartBtn = new QPushButton("路线A：后厨做 20 步", this);
        m_workerStopBtn  = new QPushButton("路线A：叫停", this);
        m_workerStopBtn->setEnabled(false); // 未开始时不可叫停
        m_workerStatus   = new QLabel("路线A 就绪", this);

        barA->addWidget(m_workerStartBtn);
        barA->addWidget(m_workerStopBtn);
        barA->addWidget(m_workerStatus, 1); // stretch=1，占据剩余宽度
        root->addLayout(barA);

        m_workerBar = new QProgressBar(this);
        m_workerBar->setRange(0, 100);
        m_workerBar->setValue(0);
        root->addWidget(m_workerBar);

        // ------------------------------------------------------------
        // 路线 B 控件：线程池临时任务
        // ------------------------------------------------------------
        auto *barB = new QHBoxLayout;
        m_concStartBtn = new QPushButton("路线B：临时工算 1..20 和", this);
        m_concStopBtn  = new QPushButton("路线B：叫停", this);
        m_concStopBtn->setEnabled(false);
        m_concStatus   = new QLabel("路线B 就绪", this);

        barB->addWidget(m_concStartBtn);
        barB->addWidget(m_concStopBtn);
        barB->addWidget(m_concStatus, 1);
        root->addLayout(barB);

        m_concBar = new QProgressBar(this);
        m_concBar->setRange(0, 100);
        m_concBar->setValue(0);
        root->addWidget(m_concBar);

        // 日志输出框
        m_log = new QPlainTextEdit(this);
        m_log->setReadOnly(true);
        root->addWidget(m_log);

        // ============================================================
        // 路线 A 初始化：把厨师调进后厨
        // ============================================================
        // Worker 不设 GUI 父对象，稍后 moveToThread；
        // QThread 以 this 为 parent，窗口销毁时由对象树管理。
        m_worker = new KitchenWorker;
        m_workerThread = new QThread(this);

        // 改变 Worker 的线程亲和性：此后 cook() 等槽在后台线程执行。
        m_worker->moveToThread(m_workerThread);

        // 后台线程结束时自动删除 Worker（对象树之外的显式回收）。
        connect(m_workerThread, &QThread::finished,
                m_worker, &QObject::deleteLater);

        // Worker 后台进度信号 -> 主线程槽（跨线程自动 Queued）。
        connect(m_worker, &KitchenWorker::progress,
                this, &FrontWindow::onWorkerProgress);
        connect(m_worker, &KitchenWorker::finished,
                this, &FrontWindow::onWorkerFinished);

        // 按钮信号
        connect(m_workerStartBtn, &QPushButton::clicked,
                this, &FrontWindow::startWorker);
        connect(m_workerStopBtn, &QPushButton::clicked,
                this, &FrontWindow::stopWorker);

        // 启动后台线程事件循环：必须启动后，排队槽才会执行。
        m_workerThread->start();

        // ============================================================
        // 路线 B 初始化：临时工监视器
        // ============================================================
        // 模板参数必须与 QFuture 结果类型一致
        m_watcher = new QFutureWatcher<WorkResult>(this);

        // 进度信号：只有后台通过 QPromise 报告进度时才会触发。
        connect(m_watcher, &QFutureWatcher<WorkResult>::progressValueChanged,
                this, [this](int v) {
                    m_concBar->setValue(v);
                });

        // 完成信号：跨线程结果回主线程。
        connect(m_watcher, &QFutureWatcher<WorkResult>::finished,
                this, &FrontWindow::onConcurrentFinished);

        // 按钮信号
        connect(m_concStartBtn, &QPushButton::clicked,
                this, &FrontWindow::startConcurrent);
        connect(m_concStopBtn, &QPushButton::clicked,
                this, &FrontWindow::stopConcurrent);
    }

    // ------------------------------------------------------------
    // 析构：关店时安全清理两条路线
    //
    // 顺序：
    // 1. 路线 B：先置取消标志并等待 QtConcurrent 任务结束，
    //    否则后台 Lambda 捕获的 this 会悬空；
    // 2. 路线 A：先请求取消，再 quit() + wait() 等待后台线程退出；
    //    Worker 由 QThread::finished -> deleteLater 回收。
    // ------------------------------------------------------------
    ~FrontWindow() override {
        // 路线 B：等待线程池任务结束。
        if (m_watcher && m_watcher->isRunning()) {
            m_concCancel.store(true, std::memory_order_release);
            m_watcher->waitForFinished();
        }

        // 路线 A：请求取消并等待后台线程真正退出。
        if (m_worker) {
            m_worker->requestCancel();
        }
        if (m_workerThread && m_workerThread->isRunning()) {
            m_workerThread->quit();
            m_workerThread->wait();
        }
        m_worker = nullptr; // Worker 已由 finished -> deleteLater 回收
    }

private:
    // ------------------------------------------------------------
    // 路线 A：开始后厨任务
    // ------------------------------------------------------------
    void startWorker() {
        // 防重入：按钮虽已禁用，仍用标志兜底。
        if (m_workerRunning) {
            return;
        }
        m_workerRunning = true;

        m_workerStartBtn->setEnabled(false);
        m_workerStopBtn->setEnabled(true);
        m_workerStatus->setText("后厨工作中...");
        m_workerBar->setValue(0);

        // 关键：在排队调用 cook 之前重置取消标志。
        // 这样“刚点开始就点取消”时，取消请求不会被 cook 开头覆盖。
        m_worker->resetCancel();

        // 类型安全地跨线程排队调用 KitchenWorker::cook：
        // invokeMethod 的函数对象重载根据 context（m_worker）的线程亲和性，
        // 将调用投递到后台线程事件循环。
        QMetaObject::invokeMethod(
            m_worker,
            [worker = m_worker]() {
                worker->cook(20);
            },
            Qt::QueuedConnection);
    }

    // 路线 A：叫停
    void stopWorker() {
        m_workerStatus->setText("已向后厨举停火小旗...");
        m_workerStopBtn->setEnabled(false);

        // 只做原子写，不阻塞 UI；cook 循环下一步检查后主动返回。
        m_worker->requestCancel();
    }

    // 路线 A 进度槽：运行在主线程，可安全更新 UI。
    void onWorkerProgress(int cur, int total, const QString &msg) {
        m_workerBar->setValue(total > 0 ? cur * 100 / total : 0);
        m_workerStatus->setText(msg);
        m_log->appendPlainText("[路线A] " + msg);
    }

    // 路线 A 结束槽：运行在主线程。
    void onWorkerFinished(bool canceled, const QString &summary) {
        m_workerRunning = false;
        m_workerStatus->setText(summary);
        m_workerStartBtn->setEnabled(true);
        m_workerStopBtn->setEnabled(false);

        m_log->appendPlainText(
            QString("[路线A结束] canceled=%1, %2")
                .arg(canceled ? "true" : "false")
                .arg(summary));
    }

    // ------------------------------------------------------------
    // 路线 B：开始并行计算
    // ------------------------------------------------------------
    void startConcurrent() {
        // 防止上一次任务尚未结束时重复发起。
        if (m_watcher->isRunning()) {
            return;
        }

        m_concStartBtn->setEnabled(false);
        m_concStopBtn->setEnabled(true);
        m_concStatus->setText("临时工计算中...");
        m_concBar->setValue(0);

        // 重置取消标志：在提交任务前完成，任务开始后能看到 false。
        m_concCancel.store(false, std::memory_order_release);

        // ------------------------------------------------------------
        // 关键修正：使用 QPromise 重载
        //
        // 1. Lambda 参数为 QPromise<WorkResult>& 时，QtConcurrent::run 走 RunWithPromise 模式；
        // 2. 该重载要求 Lambda 返回 void；
        // 3. 进度用 setProgressRange/setProgressValue 报告，
        //    QFutureWatcher::progressValueChanged 才会触发；
        // 4. 结果用 addResult 提交，QFutureWatcher::result() 可取回；
        // 5. 取消通过共享原子标志合作式检查，QtConcurrent 不能强杀函数。
        // ------------------------------------------------------------
        QFuture<WorkResult> f = QtConcurrent::run(
            [this](QPromise<WorkResult> &promise) {
                const int total = 20;
                qint64 sum = 0;

                promise.setProgressRange(0, 100);
                promise.setProgressValue(0);

                qDebug() << "[路线B] 后台任务开始，线程:"
                         << QThread::currentThread();

                for (int i = 1; i <= total; ++i) {
                    // 合作式取消：每步开始前检查原子标志。
                    if (m_concCancel.load(std::memory_order_acquire)) {
                        qDebug() << "[路线B] 任务被取消，部分和:" << sum;
                        promise.addResult(WorkResult{sum, true});
                        return; // RunWithPromise 要求返回 void
                    }

                    // 模拟计算耗时
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(100));

                    sum += i;

                    // 按百分比报告进度
                    promise.setProgressValue(i * 100 / total);
                }

                qDebug() << "[路线B] 后台任务完成，总和:" << sum;
                promise.addResult(WorkResult{sum, false});
            });

        // 交给 watcher 监听：进度与完成信号会投递回主线程。
        m_watcher->setFuture(f);
    }

    // 路线 B：叫停
    void stopConcurrent() {
        m_concStatus->setText("已向临时工举停火小旗...");
        m_concStopBtn->setEnabled(false);

        // 合作式取消：只置原子标志，后台下一步检查后返回。
        m_concCancel.store(true, std::memory_order_release);
    }

    // 路线 B 完成槽：运行在主线程。
    void onConcurrentFinished() {
        // finished 信号中调用 result() 安全：future 已完成。
        const WorkResult r = m_watcher->result();

        m_concStartBtn->setEnabled(true);
        m_concStopBtn->setEnabled(false);

        if (r.canceled) {
            m_concStatus->setText("临时工已取消");
            // 进度条保持取消时的位置。
        } else {
            m_concStatus->setText("临时工完成");
            m_concBar->setValue(100);
        }

        m_log->appendPlainText(
            QString("[路线B结束] 结果=%1（%2）")
                .arg(r.sum)
                .arg(r.canceled ? "取消时部分结果" : "完整结果"));
    }

private:
    // 路线 A 成员
    KitchenWorker *m_worker = nullptr;              // 后台 Worker
    QThread       *m_workerThread = nullptr;        // 后台线程，父对象为 this
    bool           m_workerRunning = false;         // 路线 A 任务运行中标志
    QPushButton   *m_workerStartBtn = nullptr;      // 路线 A 开始按钮
    QPushButton   *m_workerStopBtn  = nullptr;      // 路线 A 叫停按钮
    QProgressBar  *m_workerBar      = nullptr;      // 路线 A 进度条
    QLabel        *m_workerStatus   = nullptr;      // 路线 A 状态标签

    // 路线 B 成员
    QFutureWatcher<WorkResult> *m_watcher = nullptr; // 监听线程池任务
    std::atomic<bool> m_concCancel{false};           // 路线 B 取消标志
    QPushButton   *m_concStartBtn = nullptr;         // 路线 B 开始按钮
    QPushButton   *m_concStopBtn  = nullptr;         // 路线 B 叫停按钮
    QProgressBar  *m_concBar      = nullptr;         // 路线 B 进度条
    QLabel        *m_concStatus   = nullptr;         // 路线 B 状态标签

    // 公共日志
    QPlainTextEdit *m_log = nullptr;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    FrontWindow w;
    w.resize(760, 520);
    w.show();

    return app.exec();
}
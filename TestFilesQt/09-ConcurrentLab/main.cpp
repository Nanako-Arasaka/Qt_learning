#include <QApplication>                     // 应用程序对象，负责启动主事件循环
#include <QWidget>                          // 所有界面控件的基类
#include <QVBoxLayout>                      // 垂直布局
#include <QHBoxLayout>                      // 水平布局
#include <QPushButton>                      // 按钮控件
#include <QProgressBar>                     // 进度条控件
#include <QLabel>                           // 状态标签
#include <QPlainTextEdit>                   // 多行纯文本编辑框，用作日志输出
#include <QFutureWatcher>                   // 监听 QFuture 的进度与完成信号
#include <QFuture>                          // 异步计算结果对象
#include <QPromise>                         // RunWithPromise 模式中手动报告进度/结果
#include <QtConcurrent/QtConcurrentRun>     // QtConcurrent::run
#include <QThread>                          // QThread::currentThread() 打印当前线程
#include <atomic>                           // std::atomic<bool> 线程安全取消标志
#include <thread>                           // std::this_thread::sleep_for
#include <chrono>                           // std::chrono 时间字面量
#include <QString>                          // 字符串
#include <QDebug>                           // qDebug 控制台输出

// ============================================================
// ConcurrentLab 的程序入口：QtConcurrent 线程池任务、进度汇报与合作式取消演示
// ============================================================

// ============================================================
// 任务结果结构体
//
// 设计动机：为什么需要 canceled 字段，而不是在主线程只看原子取消标志？
// 因为存在竞态：
// 用户点击取消置 m_cancelFlag=true 的同时，后台循环可能刚好走完最后一步。
// 如果只看外部标志，会把“完整算完的结果”误判成“已取消的部分结果”。
// 让任务自身返回 WorkResult，由后台明确报告 canceled，语义更准确。
// ============================================================
struct WorkResult {
    qint64 sum = 0;        // 求和结果；取消时为当前部分和
    bool canceled = false; // true 表示因取消而提前返回
};

// ============================================================
// 主窗口：演示 QtConcurrent::run + QPromise + QFutureWatcher
//
// 线程模型：
// 1. 主线程负责 UI 和 QFutureWatcher；
// 2. QtConcurrent::run 把任务提交给全局线程池，在后台线程执行 Lambda；
// 3. 后台通过 QPromise 报告进度与最终结果；
// 4. QFutureWatcher 在主线程发出 progressValueChanged / finished 信号，
//    槽函数因此可以安全地更新界面控件。
//
// 说明：
// 本类没有自定义信号，所有 connect 都是新式成员函数指针，
// 因此不需要 Q_OBJECT 和 moc 生成代码。
// ============================================================
class ConcurrentWindow : public QWidget {
public:
    explicit ConcurrentWindow(QWidget *parent = nullptr)
        : QWidget(parent) {
        setWindowTitle("QtConcurrent + QFutureWatcher 演示");

        // 根布局：顶部控制条 + 进度条 + 日志框。
        auto *root = new QVBoxLayout(this);
        auto *bar = new QHBoxLayout;

        // 顶部控件：开始按钮、取消按钮、状态标签。
        m_startBtn  = new QPushButton("开始并行计算", this);
        m_cancelBtn = new QPushButton("取消", this);
        m_status    = new QLabel("就绪", this);

        // 初始状态：未开始时取消按钮不可用。
        m_cancelBtn->setEnabled(false);

        bar->addWidget(m_startBtn);
        bar->addWidget(m_cancelBtn);
        bar->addWidget(m_status, 1); // stretch=1，让状态标签占据剩余宽度
        root->addLayout(bar);

        // 进度条：范围固定 0~100，后台按百分比报告进度。
        m_progress = new QProgressBar(this);
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        root->addWidget(m_progress);

        // 日志输出框：只读，显示最终结果或调试信息。
        m_log = new QPlainTextEdit(this);
        m_log->setReadOnly(true);
        root->addWidget(m_log);

        // ------------------------------------------------------------
        // 创建 QFutureWatcher<WorkResult>：
        // - 以 this 为 parent，窗口销毁时自动析构；
        // - 模板参数 WorkResult 必须与后台 QFuture<WorkResult> 类型一致。
        // ------------------------------------------------------------
        m_watcher = new QFutureWatcher<WorkResult>(this);

        // ------------------------------------------------------------
        // 进度变化信号：
        // 后台调用 promise.setProgressValue() 后，
        // QFutureWatcher 会在主线程发出 progressValueChanged(int)，
        // 这里直接更新 QProgressBar 是线程安全的。
        // ------------------------------------------------------------
        connect(m_watcher, &QFutureWatcher<WorkResult>::progressValueChanged,
                this, [this](int value) {
                    m_progress->setValue(value);
                });

        // ------------------------------------------------------------
        // 完成信号：
        // 后台任务结束（正常返回或提前取消）后，
        // QFutureWatcher 在主线程发出 finished()，
        // 此时可以安全调用 result() 取结果并更新 UI。
        // ------------------------------------------------------------
        connect(m_watcher, &QFutureWatcher<WorkResult>::finished,
                this, &ConcurrentWindow::onFinished);

        // 按钮信号连接
        connect(m_startBtn, &QPushButton::clicked,
                this, &ConcurrentWindow::startWork);
        connect(m_cancelBtn, &QPushButton::clicked,
                this, &ConcurrentWindow::cancelWork);
    }

    // ------------------------------------------------------------
    // 析构函数：窗口关闭时的安全清理
    //
    // 后台 Lambda 捕获了 this，并会访问 m_cancelFlag。
    // 如果窗口销毁时任务仍在运行，必须：
    // 1. 先置取消标志，让后台尽快退出循环；
    // 2. waitForFinished() 等待任务真正结束；
    // 然后才允许成员变量和窗口对象被销毁，避免悬空访问。
    // ------------------------------------------------------------
    ~ConcurrentWindow() override {
        if (m_watcher && m_watcher->isRunning()) {
            m_cancelFlag.store(true, std::memory_order_release);
            m_watcher->waitForFinished();
        }
    }

private:
    // ------------------------------------------------------------
    // 开始后台计算任务
    // ------------------------------------------------------------
    void startWork() {
        // 防止上一次任务尚未结束时重复发起。
        if (m_watcher->isRunning()) {
            return;
        }

        // 重置取消标志与界面状态。
        m_cancelFlag.store(false, std::memory_order_release);
        m_startBtn->setEnabled(false);
        m_cancelBtn->setEnabled(true);
        m_status->setText("并行计算中...");
        m_progress->setValue(0);
        m_log->clear();

        // ------------------------------------------------------------
        // 提交后台任务：RunWithPromise 模式
        //
        // 关键点：
        // 1. 当 Lambda 第一个参数是 QPromise<T>& 时，
        //    QtConcurrent::run 使用 RunWithPromise 重载；
        // 2. 该重载要求函数返回 void（static_assert: must return void）；
        // 3. 计算结果必须通过 promise.addResult(...) 提交；
        // 4. 进度通过 promise.setProgressRange()/setProgressValue() 报告，
        //    QFutureWatcher 的 progressValueChanged 才会触发。
        //
        // 取消机制：
        // QtConcurrent::run 无法强杀线程池里的函数，
        // 必须用合作式取消：主线程置原子标志，后台循环每步检查后主动返回。
        // ------------------------------------------------------------
        QFuture<WorkResult> future = QtConcurrent::run(
            [this](QPromise<WorkResult> &promise) {
                const int total = 20; // 总步骤数
                qint64 sum = 0;       // 当前累加和

                // 报告进度范围 0~100，与 QProgressBar 的范围一致。
                promise.setProgressRange(0, 100);
                promise.setProgressValue(0);

                qDebug() << "[Concurrent] 后台任务开始，线程:"
                         << QThread::currentThread();

                for (int i = 1; i <= total; ++i) {
                    // 合作式取消检查：
                    // 每步开始前检查原子标志；
                    // 若已取消，通过 addResult 提交部分结果并直接 return。
                    if (m_cancelFlag.load(std::memory_order_acquire)) {
                        qDebug() << "[Concurrent] 任务被取消，返回部分和:" << sum;
                        promise.addResult(WorkResult{sum, true});
                        return; // RunWithPromise 要求返回 void
                    }

                    // 模拟耗时操作：标准库睡眠，不阻塞主线程。
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(100));

                    // 累加当前步骤
                    sum += i;

                    // 报告当前进度百分比：
                    // i=1 时 5%，i=20 时 100%
                    promise.setProgressValue(i * 100 / total);
                }

                // 正常完成：提交完整结果，canceled=false。
                qDebug() << "[Concurrent] 后台任务完成，总和:" << sum;
                promise.addResult(WorkResult{sum, false});
            });

        // 把 future 交给 watcher 监听：
        // 之后 progressValueChanged / finished 信号会投递到主线程。
        m_watcher->setFuture(future);
    }

    // ------------------------------------------------------------
    // 取消任务
    //
    // 只做一次原子写，不阻塞 UI；
    // 真正的退出由后台循环下一步检查标志后主动返回完成。
    // ------------------------------------------------------------
    void cancelWork() {
        m_cancelFlag.store(true, std::memory_order_release);
        m_status->setText("正在取消（等待当前步骤结束）...");
        m_cancelBtn->setEnabled(false);
    }

    // ------------------------------------------------------------
    // 任务完成回调：运行在主线程
    //
    // 此时 future 已结束，QFutureWatcher::result() 可以安全取结果。
    // 因为后台只 addResult 一次，result() 返回那唯一一个 WorkResult。
    // ------------------------------------------------------------
    void onFinished() {
        const WorkResult r = m_watcher->result();

        // 恢复按钮状态
        m_startBtn->setEnabled(true);
        m_cancelBtn->setEnabled(false);

        // 根据后台返回的 canceled 字段判断结果类型。
        if (r.canceled) {
            m_status->setText("任务已取消");
            // 进度条保持取消时的位置，不强制到 100。
        } else {
            m_status->setText("任务完成");
            m_progress->setValue(100);
        }

        // 输出结果说明
        m_log->appendPlainText(
            QString("结果: %1（%2）")
                .arg(r.sum)
                .arg(r.canceled ? "部分结果，已取消" : "完整结果"));
    }

private:
    QFutureWatcher<WorkResult> *m_watcher = nullptr; // 监听异步任务进度和完成
    std::atomic<bool> m_cancelFlag{false};           // 线程安全取消标志：false=运行，true=取消
    QPushButton    *m_startBtn  = nullptr;           // 开始按钮
    QPushButton    *m_cancelBtn = nullptr;           // 取消按钮
    QProgressBar   *m_progress  = nullptr;           // 进度条
    QLabel         *m_status    = nullptr;           // 状态标签
    QPlainTextEdit *m_log       = nullptr;           // 日志输出框
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    ConcurrentWindow w;
    w.resize(680, 420);
    w.show();

    return app.exec();
}
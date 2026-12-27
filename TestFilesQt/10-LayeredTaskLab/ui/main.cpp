#include <QApplication>     // GUI 应用对象，启动主事件循环
#include <QWidget>          // 窗口基类
#include <QVBoxLayout>      // 垂直布局
#include <QHBoxLayout>      // 水平布局
#include <QPushButton>      // 按钮
#include <QProgressBar>     // 进度条
#include <QLabel>           // 状态标签
#include <QPlainTextEdit>   // 多行日志输出框
#include <QThread>          // 后台线程
#include <QMetaObject>      // invokeMethod
#include <QMetaType>        // qRegisterMetaType
#include <QDebug>           // qDebug
#include <QString>          // 字符串

#include "taskworker.h"     // 核心层 Worker（来自 app_core）
#include "tasktypes.h"      // TaskProgress（来自 app_core）

// ============================================================
// UI 主窗口 MainWindow：管理后台线程与 Worker 并展示进度
//
// 要点：
// 1. 负责创建并管理后台线程与 Worker 的生命周期；
// 2. 通过跨线程信号与槽接收进度和结束通知，更新界面；
// 3. 业务逻辑全部放在 app_core 中，本类不包含耗时计算；
// 4. 本类没有自定义信号，所有 connect 都是新式成员函数指针，不需要 Q_OBJECT 和 moc 生成代码。
// ============================================================
class MainWindow : public QWidget {
public:
    explicit MainWindow(QWidget *parent = nullptr)
        : QWidget(parent) {
        setWindowTitle("CMake 分层 + Worker 演示");

        // 根布局：控制区 + 进度条 + 日志框。
        auto *root = new QVBoxLayout(this);
        auto *bar = new QHBoxLayout;

        // 控制区：开始、取消、状态。
        m_startBtn  = new QPushButton("开始后台任务", this);
        m_cancelBtn = new QPushButton("取消任务", this);
        m_status    = new QLabel("就绪", this);

        // 初始状态：取消按钮不可用。
        m_cancelBtn->setEnabled(false);

        bar->addWidget(m_startBtn);
        bar->addWidget(m_cancelBtn);
        bar->addWidget(m_status, 1); // stretch=1，占据剩余宽度
        root->addLayout(bar);

        // 进度条：范围 0~100。
        m_progress = new QProgressBar(this);
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        root->addWidget(m_progress);

        // 日志输出框
        m_log = new QPlainTextEdit(this);
        m_log->setReadOnly(true);
        root->addWidget(m_log);

        // ------------------------------------------------------------
        // 创建 Worker 与后台线程：
        // - Worker 不设 GUI 父对象，稍后 moveToThread；
        // - QThread 以 this 为 parent，窗口销毁时由对象树管理。
        // ------------------------------------------------------------
        m_worker = new TaskWorker;
        m_thread = new QThread(this);

        // 改变 Worker 的线程亲和性：此后 runTask 在后台线程执行。
        m_worker->moveToThread(m_thread);

        // 后台线程结束时自动删除 Worker。
        connect(m_thread, &QThread::finished,
                m_worker, &QObject::deleteLater);

        // Worker 后台进度信号 -> 主线程槽（跨线程自动 Queued）。
        connect(m_worker, &TaskWorker::progressChanged,
                this, &MainWindow::onProgress);

        // Worker 结束信号 -> 主线程槽。
        connect(m_worker, &TaskWorker::finished,
                this, &MainWindow::onFinished);

        // 按钮信号
        connect(m_startBtn, &QPushButton::clicked,
                this, &MainWindow::startTask);
        connect(m_cancelBtn, &QPushButton::clicked,
                this, &MainWindow::cancelTask);

        // 启动后台线程事件循环：必须启动后，排队调用才会执行。
        m_thread->start();
    }

    // ------------------------------------------------------------
    // 析构：窗口关闭时安全停止后台线程
    // ------------------------------------------------------------
    ~MainWindow() override {
        // 1. 先请求取消（原子写，立即可见），让 Worker 循环尽快退出。
        if (m_worker) {
            m_worker->requestCancel();
        }

        // 2. 请求线程事件循环退出并等待线程真正结束。
        if (m_thread && m_thread->isRunning()) {
            m_thread->quit();
            // m_thread->wait();
            if (!m_thread->wait(3000)) {
                m_thread->terminate();
                m_thread->wait();
            }
        }

        // Worker 已由 QThread::finished -> deleteLater 回收。
        m_worker = nullptr;
    }

private:
    // ------------------------------------------------------------
    // 开始后台任务
    // ------------------------------------------------------------
    void startTask() {
        // 防止重复发起
        if (m_running) {
            return;
        }
        m_running = true;

        m_startBtn->setEnabled(false);
        m_cancelBtn->setEnabled(true);
        m_status->setText("任务运行中...");
        m_progress->setValue(0);
        m_log->clear();

        // 在排队调用 runTask 之前重置取消标志，
        // 避免“刚点开始就点取消”时取消标志被 runTask 开头覆盖。
        m_worker->resetCancel();

        // 类型安全地跨线程排队调用 TaskWorker::runTask：
        // invokeMethod 的函数对象重载根据 context（m_worker）的线程亲和性，
        // 将调用投递到后台线程事件循环。
        QMetaObject::invokeMethod(
            m_worker,
            [worker = m_worker]() {
                worker->runTask(20);
            },
            Qt::QueuedConnection);
    }

    // ------------------------------------------------------------
    // 取消任务
    // ------------------------------------------------------------
    void cancelTask() {
        m_status->setText("正在取消...");
        m_cancelBtn->setEnabled(false);

        // 线程安全：仅原子写取消标志，不阻塞 UI。
        // 不能通过排队槽调用，因为 runTask 循环期间 Worker 事件循环被占用。
        m_worker->requestCancel();
    }

    // ------------------------------------------------------------
    // 接收进度：运行在主线程，可安全更新 UI
    // ------------------------------------------------------------
    void onProgress(const TaskProgress &p) {
        const int percent = p.total > 0
                                ? (p.current * 100 / p.total)
                                : 0;

        m_progress->setValue(percent);
        m_status->setText(p.message);
        m_log->appendPlainText(p.message);
    }

    // ------------------------------------------------------------
    // 接收任务结束：运行在主线程
    // ------------------------------------------------------------
    void onFinished(bool canceled, const QString &summary) {
        m_running = false;
        m_status->setText(summary);
        m_startBtn->setEnabled(true);
        m_cancelBtn->setEnabled(false);

        m_log->appendPlainText(
            QString("[结束] canceled=%1, summary=%2")
                .arg(canceled ? "true" : "false")
                .arg(summary));
    }

private:
    TaskWorker    *m_worker     = nullptr; // 后台 Worker，由线程结束信号回收
    QThread       *m_thread     = nullptr; // 后台线程，父对象为 this
    bool           m_running    = false;   // 任务运行中标志，防重入
    QPushButton   *m_startBtn   = nullptr; // 开始按钮
    QPushButton   *m_cancelBtn  = nullptr; // 取消按钮
    QProgressBar  *m_progress   = nullptr; // 进度条
    QLabel        *m_status     = nullptr; // 状态标签
    QPlainTextEdit *m_log       = nullptr; // 日志输出框
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 跨线程用 QueuedConnection 传递自定义 TaskProgress 时，必须在首次连接前调用 qRegisterMetaType 注册元类型。
    // 这样 Qt 才能把参数拷贝并打包到接收线程的事件队列中。
    qRegisterMetaType<TaskProgress>("TaskProgress");

    MainWindow w;
    w.resize(680, 440);
    w.show();

    return app.exec();
}
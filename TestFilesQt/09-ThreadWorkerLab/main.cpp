#include <QApplication>     // GUI 应用对象，启动主事件循环
#include <QWidget>          // 窗口基类
#include <QVBoxLayout>      // 垂直布局
#include <QHBoxLayout>      // 水平布局
#include <QPushButton>      // 按钮
#include <QProgressBar>     // 进度条
#include <QLabel>           // 状态标签
#include <QPlainTextEdit>   // 多行日志框
#include <QThread>          // 后台线程
#include <QMetaObject>      // invokeMethod
#include <QMetaType>        // qRegisterMetaType
#include <QDebug>           // qDebug

#include "taskworker.h"     // Worker 类
#include "tasktypes.h"      // TaskProgress

// ============================================================
// 主窗口 MainWindow：创建后台线程与 Worker、连接跨线程信号与槽并更新界面
//
// 要点：
// 1. 本类没有自定义信号，所有 connect 都使用成员函数指针语法，因此不需要 Q_OBJECT 和 moc 生成代码。
// ============================================================
class MainWindow : public QWidget {
public:
    explicit MainWindow(QWidget *parent = nullptr)
        : QWidget(parent) {
        setWindowTitle("Worker + moveToThread 演示");

        // 根布局：控制区 + 进度条 + 日志框。
        auto *root = new QVBoxLayout(this);

        // 控制区：开始、取消、状态。
        auto *bar = new QHBoxLayout;
        m_startBtn  = new QPushButton("开始后台任务", this);
        m_cancelBtn = new QPushButton("取消任务", this);
        m_status    = new QLabel("就绪", this);

        // 初始状态：取消按钮不可用。
        m_cancelBtn->setEnabled(false);

        bar->addWidget(m_startBtn);
        bar->addWidget(m_cancelBtn);
        bar->addWidget(m_status, 1); // 状态标签占据剩余宽度
        root->addLayout(bar);

        // 进度条
        m_progress = new QProgressBar(this);
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        root->addWidget(m_progress);

        // 日志输出框
        m_log = new QPlainTextEdit(this);
        m_log->setReadOnly(true);
        root->addWidget(m_log);

        // ------------------------------------------------------------
        // 1. 创建 Worker 与后台线程
        // Worker 不设 parent，稍后 moveToThread；
        // QThread 以 this 为 parent，窗口销毁时由对象树管理。
        // ------------------------------------------------------------
        m_worker = new TaskWorker;
        m_thread = new QThread(this);

        // ------------------------------------------------------------
        // 2. 将 Worker 移入后台线程，改变其线程亲和性。
        // 此后 m_worker 的槽都在 m_thread 线程执行。
        // ------------------------------------------------------------
        m_worker->moveToThread(m_thread);

        // ------------------------------------------------------------
        // 3. 线程结束时自动删除 Worker。
        // QThread::finished 发出后，deleteLater 会在后台线程收尾阶段回收 Worker。
        // ------------------------------------------------------------
        connect(m_thread, &QThread::finished,
                m_worker, &QObject::deleteLater);

        // ------------------------------------------------------------
        // 4. Worker 后台进度信号 -> 主线程槽。
        // 因为发送者在 worker 线程、接收者 this 在主线程，
        // AutoConnection 会自动转为 QueuedConnection。
        // ------------------------------------------------------------
        connect(m_worker, &TaskWorker::progressChanged,
                this, &MainWindow::onProgress);

        // ------------------------------------------------------------
        // 5. Worker 结束信号 -> 主线程槽。
        // ------------------------------------------------------------
        connect(m_worker, &TaskWorker::finished,
                this, &MainWindow::onFinished);

        // ------------------------------------------------------------
        // 6. 按钮点击信号。
        // ------------------------------------------------------------
        connect(m_startBtn, &QPushButton::clicked,
                this, &MainWindow::startTask);
        connect(m_cancelBtn, &QPushButton::clicked,
                this, &MainWindow::cancelTask);

        // ------------------------------------------------------------
        // 7. 启动后台线程事件循环。
        // 注意：moveToThread 后，worker 的排队槽必须等线程事件循环启动才会执行。
        // ------------------------------------------------------------
        m_thread->start();
    }

    ~MainWindow() override {
        // 窗口关闭时的安全退出流程：
        // 1. 先请求取消（原子写，立即可见），让 Worker 循环尽快退出；
        // 2. 请求线程事件循环退出；
        // 3. wait 阻塞等待后台线程真正结束，避免线程还在运行而对象已销毁。
        if (m_worker) {
            m_worker->requestCancel();
        }

        if (m_thread && m_thread->isRunning()) {
            m_thread->quit();
            m_thread->wait();
        }

        // Worker 已由 m_thread::finished 连接的 deleteLater 回收；
        // m_thread 由 QWidget/QObject 对象树析构回收。
        m_worker = nullptr;
    }

private:
    // 开始任务：
    // 运行在主线程，操作按钮并排队调用 Worker::runTask。
    void startTask() {
        // 防止重复发起
        m_startBtn->setEnabled(false);
        m_cancelBtn->setEnabled(true);
        m_status->setText("任务运行中...");
        m_progress->setValue(0);
        m_log->clear();

        qDebug() << "[Main] startTask 主线程ID:" << QThread::currentThreadId();

        // 在排队执行 runTask 前，先重置取消标志。
        // 这样“刚点开始就点取消”时，取消标志不会被 runTask 开头覆盖。
        m_worker->resetCancel();

        // 类型安全地跨线程排队调用 Worker::runTask：
        // invokeMethod 以 m_worker 为 context，lambda 会在 m_worker 所属线程执行。
        QMetaObject::invokeMethod(
            m_worker,
            [worker = m_worker]() {
                worker->runTask(20);
            },
            Qt::QueuedConnection);
    }

    // 取消任务：
    // 运行在主线程，只做原子写并更新按钮状态，不阻塞 UI。
    void cancelTask() {
        m_status->setText("正在取消...");
        m_cancelBtn->setEnabled(false);

        // 直接调用线程安全的原子写方法。
        // 注意不能用排队槽，因为 runTask() 循环期间 worker 事件循环被占用。
        m_worker->requestCancel();
    }

    // 接收进度：
    // 此槽在主线程执行，可以安全更新 UI 控件。
    void onProgress(const TaskProgress &p) {
        const int percent = p.total > 0
                                ? (p.current * 100 / p.total)
                                : 0;

        m_progress->setValue(percent);
        m_status->setText(p.message);

        m_log->appendPlainText(
            QString("[主线程 %1] %2")
                .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()))
                .arg(p.message));
    }

    // 接收任务结束：
    // 主线程执行，恢复按钮并写入总结日志。
    void onFinished(bool canceled, const QString &summary) {
        m_status->setText(summary);
        m_startBtn->setEnabled(true);
        m_cancelBtn->setEnabled(false);

        m_log->appendPlainText(
            QString("[结束] canceled=%1, summary=%2")
                .arg(canceled ? "true" : "false")
                .arg(summary));
    }

private:
    TaskWorker   *m_worker     = nullptr; // 后台 Worker，由线程结束信号 deleteLater 回收
    QThread      *m_thread     = nullptr; // 后台线程，父对象为 this
    QPushButton  *m_startBtn   = nullptr; // 开始按钮
    QPushButton  *m_cancelBtn  = nullptr; // 取消按钮
    QProgressBar *m_progress   = nullptr; // 进度条
    QLabel       *m_status     = nullptr; // 状态标签
    QPlainTextEdit *m_log      = nullptr; // 日志输出
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 跨线程用 QueuedConnection 传递自定义 TaskProgress 时，必须在首次连接前调用 qRegisterMetaType 注册元类型。
    // 这样 Qt 才能把参数拷贝并打包到接收线程的事件队列中。
    qRegisterMetaType<TaskProgress>();

    MainWindow w;
    w.resize(680, 440);
    w.show();

    return app.exec();
}
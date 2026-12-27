# 第四层：多线程与 CMake 工程化（路线阶段 3）

> 类型：基础讲义 ｜ 适用版本：Qt 6.x（C++17） ｜ 前置：第一至第三层 ｜ 用途：掌握 QThread、QtConcurrent、同步原语与 CMake 多目标分层

每个核心知识点后紧跟完整可运行实验，代码逐段注释，规范流程与通俗映射一一对应，并包含运行验证结果、官方文档查阅地图、学习节奏与硬验收清单。

## 一、层级定位与验收目标

### 1.1 规范定位

本层解决两个工程核心问题：

1. **并发**：将耗时任务移出 GUI 主线程，使用 `QThread`、线程亲和性、跨线程信号槽、`QThreadPool/QRunnable`、`QtConcurrent/QFutureWatcher`、同步原语，保证界面不卡、可取消、线程安全退出；
2. **工程化**：使用 CMake 组织多目标构建图，将纯业务核心库与 UI 可执行目标隔离，控制依赖可见性，保证核心逻辑可独立测试、可复用、后续可平滑迁移 QML。

### 1.2 通俗理解

- **多线程**：前台（主线程/事件循环）不能停，重活交给后厨（工作线程）；后厨不能直接跑前台擦桌子（不能操作 `QWidget`），干完活按铃（跨线程信号槽）把结果传回前台。
- **CMake 分层**：施工总图纸与分包合同，把“中央厨房配方”（`app_core` 静态库，不依赖 Widgets）和“门店装修”（`app_ui` 可执行，链接 Widgets）分开，禁止配方反向依赖装修。

### 1.3 本层验收总标准

- 能用 Worker + `moveToThread` 实现后台任务，跨线程信号槽回主线程更新进度/日志；
- 支持合作式取消与安全退出，关闭程序无 `QThread: Destroyed while thread is still running`；
- 了解 `QThread` 子类化误区、线程亲和性、自定义类型元类型注册；
- 能用 `QtConcurrent::run + QFutureWatcher` 完成并行计算与结果监听；
- 能用 CMake 拆分 `app_core`（STATIC，仅 `Qt::Core` 等，不依赖 `Qt::Widgets`）+ `app_ui`（EXECUTABLE，链接 `Qt::Widgets`），并解释每条关键 CMake 命令。

---

## 二、官方文档查阅地图（Qt Creator 帮助模式 / `doc.qt.io`）

| 知识点         | Overview 搜索词                              | 核心类/API 搜索词                                                            | F1 光标位置示例               |
| --- | --- | --- | --- |
| 线程基础与模型     | `Threading Basics`、`Threads and QObjects` | `QThread`、`QObject::moveToThread`、`QObject::thread`                    | `moveToThread`、`run`    |
| 跨线程信号槽      | `Signals & Slots`                         | `Qt::ConnectionType`、`QMetaObject::invokeMethod`                       | `QueuedConnection`      |
| 同步原语        | `QMutex`、`QReadWriteLock`、`QSemaphore`    | `QMutex/QMutexLocker`、`QAtomicInt/QAtomicInteger`、`QWaitCondition`     | `QMutexLocker`          |
| 线程池与任务      | `QThreadPool`、`QRunnable`                 | `QThreadPool`、`QRunnable`、`QtConcurrent::run`                          | `QThreadPool::start`    |
| 并行与结果监听     | `QtConcurrent`                            | `QFuture`、`QFutureWatcher`、`QtConcurrent::run`                         | `QFutureWatcher`        |
| 线程退出与清理     | `QThread`                                 | `quit()`、`wait()`、`requestInterruption()`、`deleteLater()`              | `quit`、`wait`           |
| CMake 总览    | `Build with CMake`                        | `qt_standard_project_setup`、`qt_add_executable`、`qt_add_library`       | —                       |
| CMake 目标与依赖 | `CMake Documentation`                     | `target_link_libraries`、`PUBLIC/PRIVATE/INTERFACE`、`CMAKE_PREFIX_PATH` | `target_link_libraries` |

> 提示：概念先看 `Threading Basics`；线程语义、参数拷贝、元类型要求以 `QObject::connect` 与 `QThread` 类页 Detailed Description / Notes 为准。

---

## 三、节点一：Qt 线程模型、线程亲和性与 Worker + `moveToThread`

### 3.1 规范说明

#### 3.1.1 核心铁律

- `QWidget` 及其所有子类只能在 **GUI 主线程** 创建、访问、绘制和销毁；
- 后台线程不得直接调用任何 Widget 接口。

#### 3.1.2 线程亲和性（Thread Affinity）

- 每个 `QObject` 有一个所属线程（`QObject::thread()`）；
- 对象默认亲和创建它的线程；
- `obj->moveToThread(targetThread)` 改变对象及其子对象的亲和性，且必须在对象当前线程调用（通常在主线程创建后立即移入）；
- 有事件循环的线程中，对象的队列槽才会被执行。

#### 3.1.3 `QThread` 的两种用法与误区

- **子类化 `QThread` 重写 `run()`**：只有 `run()` 在新线程执行；`QThread` 对象本身仍属于创建它的线程。把普通槽写在 `QThread` 子类里，槽仍在旧线程执行——经典错误。
- **推荐模式 Worker + `moveToThread()`**：
  1. 创建普通 `QObject` 作为 Worker（不挂 GUI 父对象）；
  2. 创建 `QThread`；
  3. `worker->moveToThread(&thread)`；
  4. 通过信号槽驱动 Worker 槽函数（槽在新线程事件循环中执行）；
  5. Worker 通过信号把进度/结果投递回主线程；
  6. 退出时先让任务合作式结束，再 `thread.quit()` + `thread.wait()`，最后释放对象。

### 3.2 通俗理解

- 主线程是门店前台，事件循环是叫号台，`QWidget` 是前台桌椅——后厨不能直接跑来搬前台桌椅。
- 线程亲和性相当于“这个员工编制在哪个后厨”；`moveToThread()` 就是把他调到另一个后厨。
- `QThread` 子类化就像“新建了一个后厨，但把传菜员（普通槽）仍留在前台待命”，所以容易跑错地方。Worker + `moveToThread` 则是把一位厨师整体调进后厨，按铃叫他做菜。

### 3.3 一次后台任务的规范流程 vs 通俗映射

| 规范流程                                                                     | 通俗映射              |
| --- | --- |
| 1. 创建 Worker 与 `QThread`，调用 `worker->moveToThread(&thread)`              | 把厨师编制调到后厨         |
| 2. 连接界面按钮信号到 Worker 工作槽（跨线程自动 `QueuedConnection`）                        | 前台按铃下单，厨师有空后在后厨执行 |
| 3. 启动线程 `thread.start()` 进入线程事件循环                                        | 后厨开门运转            |
| 4. Worker 循环执行任务，每步检查取消标志；通过信号发进度/结果                                     | 厨师边做边按铃报进度        |
| 5. 主线程槽更新 `QProgressBar`、日志等 UI                                          | 前台收到铃响更新进度牌       |
| 6. 取消：设置原子取消标志，Worker 尽快退出循环                                             | 前台喊停，厨师做完当前小步就收工  |
| 7. 退出：`thread.quit(); thread.wait();`，析构时安全释放                            | 后厨下班关门，等最后一个动作收尾  |
| 8. `connect(&thread, &QThread::finished, worker, &QObject::deleteLater)` | 后厨关门后清理厨师工位       |

> **关键规范细节**：如果 Worker 的工作槽正在执行一个耗时循环，`thread.quit()` **不会强行打断这个槽**，它只是请求事件循环退出。因此必须让循环定期检查取消/中断标志并主动返回，否则 `wait()` 会一直等待或退出失败。
### 3.4 配套可运行小实验：Worker + `moveToThread` + 自定义类型进度 + 取消 + 安全退出

#### 3.4.1 文件结构

```text
ThreadWorkerLab/
├── CMakeLists.txt
├── tasktypes.h
├── taskworker.h
├── taskworker.cpp
└── main.cpp
```

#### 3.4.2 完整代码

实验一由五份文件组成。

**1. `CMakeLists.txt`**

```cmake
# ============================================================
# ThreadWorkerLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core 和 Widgets 模块；
# 2. 把多文件源程序编译成 GUI 可执行程序；
# 3. AUTOMOC 会扫描 taskworker.h（含 Q_OBJECT）生成 moc_taskworker.cpp；
# 4. main.cpp 中的 MainWindow 没有 Q_OBJECT，不需要 moc 生成代码。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名与语言
project(ThreadWorkerLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要 Core（线程/QObject/事件循环）与 Widgets（界面）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：开启 AUTOMOC/AUTOUIC/AUTORCC 等。
qt_standard_project_setup()

# 定义可执行程序目标，列出所有源文件和带 Q_OBJECT 的头文件。
# taskworker.h 必须列进来，AUTOMOC 才会扫描并生成 moc_taskworker.cpp；
# tasktypes.h 无 Q_OBJECT，列出便于 IDE/构建系统追踪依赖。
qt_add_executable(ThreadWorkerLab
    WIN32 MACOSX_BUNDLE
    main.cpp
    tasktypes.h
    taskworker.h
    taskworker.cpp
)

# 链接 Qt 模块
target_link_libraries(ThreadWorkerLab PRIVATE
    Qt::Core
    Qt::Widgets
)
```

**2. `tasktypes.h`**

```cpp
#pragma once

#include <QString>    // TaskProgress::message 使用 QString
#include <QMetaType>  // Q_DECLARE_METATYPE 需要

// ============================================================
// 自定义任务进度结构 TaskProgress：用于跨线程信号与槽传递
//
// 要点：
// 1. 可拷贝（普通结构体默认支持）；
// 2. 通过 Q_DECLARE_METATYPE 声明为元类型；
// 3. 跨线程 QueuedConnection 传递前，在首次连接之前调用 qRegisterMetaType<TaskProgress>() 注册，
//    否则 Qt 无法把参数拷贝并投递到目标线程事件队列。
// ============================================================
struct TaskProgress {
    int current = 0;    // 已完成步骤数
    int total = 0;      // 总步骤数
    QString message;    // 当前步骤描述
};

// 编译期声明：让 QVariant、信号与槽队列连接认识这个类型。
Q_DECLARE_METATYPE(TaskProgress)
```

**3. `taskworker.h`**

```cpp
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
```

**4. `taskworker.cpp`**

```cpp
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
```

**5. `main.cpp`**

```cpp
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
```

#### 3.4.3 运行过程与验证结果

窗口标题：`Worker + moveToThread 演示`，按操作顺序观察界面、日志框与控制台输出。

**启动后**

- “开始后台任务”可用，“取消任务”禁用；
- 状态标签显示 `就绪`；
- 进度条为 0；
- 日志框为空。

**点击“开始后台任务”**

- 开始按钮禁用，取消按钮启用，状态显示 `任务运行中...`；
- 日志框/控制台输出类似：

```text
[Main] startTask 主线程ID: 0x1234
[Worker] runTask 执行线程: QThread(0x...) 线程ID: 0x5678
```

- 主线程 ID 与 Worker 线程 ID 不同，说明 `moveToThread` 生效；
- 每约 120ms 刷新一次进度条和状态：

```text
[主线程 0x1234] 已完成第 1 / 20 步
[主线程 0x1234] 已完成第 2 / 20 步
...
```

- 期间界面可拖动、按钮可点击，说明后台睡眠没有阻塞主线程 UI。

**任务自然完成**

约 20 × 120ms ≈ 2.4 秒后：

- 进度条到 100%；
- 状态显示 `任务全部完成`；
- 开始按钮恢复可用，取消按钮禁用；
- 日志末尾：

```text
[结束] canceled=false, summary=任务全部完成
```

**运行中点击“取消任务”**

- 状态立即变成 `正在取消...`，取消按钮禁用；
- Worker 在最多约 120ms 内检测到取消标志，提前退出循环；
- 进度条停在当前百分比；
- 日志末尾：

```text
[结束] canceled=true, summary=任务被用户取消
```

- 开始按钮恢复可用。

**关闭窗口**

- 析构函数先 `requestCancel()`，再 `quit()` + `wait()`；
- 后台线程安全退出；
- Worker 通过 `QThread::finished -> deleteLater` 释放；
- 窗口正常销毁，无崩溃、无泄漏。
### 3.5 工程规范与避坑

- `QWidget` 及子类只能主线程操作；
- `QThread` 子类化时普通槽仍在创建线程，不推荐把业务槽写进子类；
- 创建 Worker 时不挂 GUI 父对象，使用 `moveToThread` 改变亲和性；
- 耗时槽必须是合作式循环，定期检查取消/中断标志，否则 `quit()`/`wait()` 卡住；
- 跨线程传自定义类型要 `Q_DECLARE_METATYPE` + `qRegisterMetaType`，且类型可拷贝；
- 禁止同线程 `BlockingQueuedConnection`；跨线程慎用，易死锁；
- 线程退出顺序：请求取消 → 结束任务 → `quit()` → `wait()` → 清理对象。

---

## 四、节点二：同步原语、线程池与 `QtConcurrent`

### 4.1 规范说明

#### 4.1.1 同步原语

- `QMutex` + `QMutexLocker`：互斥保护共享数据；
- `QReadWriteLock`：读多写少场景；
- `QAtomicInt` / `std::atomic`：简单标志、计数；
- `QWaitCondition` / `QSemaphore`：线程等待与资源配额。

#### 4.1.2 线程池与短任务

- `QThreadPool` + `QRunnable`：短任务，无事件循环；适合一次性计算/IO 任务；
- 注意：`QRunnable` 不是 `QObject`，不能发信号，且其内部没有事件循环，不能依赖排队槽；结果需通过其他机制（如信号包装成 QObject、或 `QtConcurrent`）。

#### 4.1.3 `QtConcurrent::run` 与 `QFutureWatcher`

- 适合数据并行/后台计算；
- `QFuture<T>` 保存结果与进度状态；
- `QFutureWatcher<T>` 是 `QObject`，提供 `progressValueChanged`、`resultReadyAt`、`finished` 等信号，天然跨线程回主线程更新 UI；
- 取消限制：普通 `QtConcurrent::run` 不会强制中断函数内部循环；若需取消，要传共享原子标志做合作式取消，或使用支持取消的并行算法（mappedReduced 等）。

### 4.2 通俗理解

- 同步原语：后厨只有一口锅时，谁先拿到锅谁用（`QMutex`）；只是通知“停火”的小旗子用原子标志即可（`QAtomicInt`）。
- `QRunnable`/线程池：临时钟点工，干完活就走，没有自己的对讲机（无事件循环）。
- `QtConcurrent` + `QFutureWatcher`：把一堆小任务分给多个临时工并行做，前台通过监视器（Watcher）查看进度和结果。

### 4.3 规范流程与通俗映射

| 规范流程（QtConcurrent）                                | 通俗映射            |
| --- | --- |
| 1. 定义纯计算函数/Lambda，接收参数并返回结果                       | 写好临时工任务说明       |
| 2. 创建共享原子取消标志（如需要）                                | 前台准备“停火小旗”      |
| 3. 调用 `QtConcurrent::run(...)` 返回 `QFuture<T>`    | 派发一批临时工并行干活     |
| 4. 创建 `QFutureWatcher<T>`，`setFuture(future)`     | 前台装好进度监视器       |
| 5. 连接 `progressValueChanged` / `finished` 信号更新 UI | 监视器叫号，前台更新进度条   |
| 6. 需要取消时置原子标志，函数内定期检查并返回                          | 挥小旗，临时工做完当前小步就停 |
| 7. `finished` 中 `future.result()` 取结果并展示          | 全部干完后验收结果       |
### 4.4 配套可运行小实验：`QtConcurrent::run` + `QFutureWatcher` 并行计算 + 合作式取消

#### 4.4.1 文件结构

```text
ConcurrentLab/
├── CMakeLists.txt
└── main.cpp
```

#### 4.4.2 完整代码

实验二由两份文件组成。

**1. `CMakeLists.txt`**

```cmake
# ============================================================
# ConcurrentLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets / Concurrent 模块；
# 2. 把 main.cpp 编译成 ConcurrentLab 可执行程序；
# 3. 保留 Qt 6 标准初始化，AUTOMOC 等自动开启。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名称与语言：C++ GUI 程序。
project(ConcurrentLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要三个模块：
# - Core：QObject、QString、事件循环、QFuture 等；
# - Widgets：QWidget、布局、按钮、进度条、文本编辑框等界面控件；
# - Concurrent：QtConcurrent::run 与 QFuture/QPromise 相关并发能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Concurrent)

# Qt 6 标准项目初始化：开启 AUTOMOC / AUTOUIC / AUTORCC 等。
qt_standard_project_setup()

# 定义可执行程序目标 ConcurrentLab。
# - WIN32：Windows 下按 GUI 程序链接，不弹控制台；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：唯一源文件。
qt_add_executable(ConcurrentLab
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块
target_link_libraries(ConcurrentLab PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Concurrent
)
```

**2. `main.cpp`**

```cpp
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
```

#### 4.4.3 运行过程与验证结果

窗口标题：`QtConcurrent + QFutureWatcher 演示`，按操作顺序观察界面、日志框与控制台输出。

**启动后**

- “开始并行计算”可用，“取消”禁用；
- 状态标签显示 `就绪`；
- 进度条为 0；
- 日志框为空。

**点击“开始并行计算”**

- 开始按钮禁用，取消按钮启用；
- 状态显示 `并行计算中...`；
- 进度条每约 100ms 前进 5%（20 步，每步 100ms，总约 2 秒），从 0 平滑增长到 100；
- 界面可拖动、可操作，说明后台任务没有阻塞主线程；
- 控制台/应用程序输出可见类似：

```text
[Concurrent] 后台任务开始，线程: QThread(0x...)
```

**任务自然完成**

约 2 秒后：

- 进度条到 100%；
- 状态显示 `任务完成`；
- 开始按钮恢复可用，取消按钮禁用；
- 日志框显示：

```text
结果: 210（完整结果）
```

- 因为 1+2+…+20 = 210；
- 控制台输出：

```text
[Concurrent] 后台任务完成，总和: 210
```

**运行中点击“取消”**

- 状态立即变成 `正在取消（等待当前步骤结束）...`，取消按钮禁用；
- 后台在最多约 100ms 内检测到取消标志，返回当前部分和；
- 进度条停在当前百分比，不会到 100；
- 状态变为 `任务已取消`；
- 开始按钮恢复可用；
- 日志框显示例如：

```text
结果: 45（部分结果，已取消）
```

- 具体数值取决于取消时已完成了多少步；
- 控制台输出：

```text
[Concurrent] 任务被取消，返回部分和: 45
```

**关闭窗口**

- 若任务仍在运行，析构函数先置取消标志，再 `waitForFinished()`；
- 后台任务最多约 100ms 内退出；
- 窗口正常销毁，无悬空访问、无崩溃、无泄漏。
### 4.5 工程规范与避坑

- `QAtomicInt`/`std::atomic` 适合标志位；复杂共享结构用 `QMutexLocker` 保护；
- `QRunnable` 无事件循环、非 QObject，不能直接依赖排队槽；
- `QtConcurrent::run` 的 `QFuture::cancel()` 对普通 run 不会强制终止内部循环，必须合作式检查标志；
- `QFutureWatcher` 自身在主线程，回调在主线程更新 UI，安全；
- 不要在并行任务中直接操作任何 `QWidget` 或非线程安全共享容器。

---

## 五、节点三：CMake 工程化与多目标分层

### 5.1 规范说明

- **目标（Target）**：可执行程序、静态库、动态库；
- **依赖边**：`target_link_libraries(target PRIVATE/PUBLIC/INTERFACE dep)`；
- **可见性**：
  - `PRIVATE`：自己用，不传给下游；
  - `PUBLIC`：自己用且下游公开头文件也依赖；
  - `INTERFACE`：自身不编译，只向下游传递；
- **分层原则**：
  - `app_core`（STATIC）：领域逻辑、并发任务/算法，只链接 `Qt::Core`（及 `Qt::Concurrent` 等基础模块），**绝不链接 `Qt::Widgets`，不 include QtWidgets**；
  - `app_ui`（EXECUTABLE）：`MainWindow`、View、Delegate、进度与交互，链接 `app_core` 与 `Qt::Widgets`；
- Qt 6 关键命令：
  - `find_package(Qt6 ... REQUIRED COMPONENTS ...)`
  - `qt_standard_project_setup()`（开启 AUTOMOC/AUTOUIC/AUTORCC）
  - `qt_add_library(app_core STATIC ...)` / `qt_add_executable(app_ui ...)`
  - 新增带 `Q_OBJECT` 的头文件必须列入对应目标源文件列表。

### 5.2 通俗理解

施工总图和分包合同：中央厨房配方（`app_core`）只依赖灶具基础（`Qt::Core`），不依赖门店装修（`Qt::Widgets`）；门店（`app_ui`）依赖中央厨房配送（`app_core`），且禁止反向。这样以后换装修风格（迁移 QML）或单独试菜（核心库单元测试），都不用重做配方。

### 5.3 规范流程与通俗映射

| 规范流程（CMake 分层）                                                | 通俗映射                         |
| --- | --- |
| 1. 顶层 `find_package(Qt6 ...)` + `qt_standard_project_setup()` | 总包明确材料清单并启用标准工法（MOC/UIC/RCC） |
| 2. 定义 `app_core` 静态库，仅链接 `Qt::Core`                           | 建中央厨房，只买基础灶具                 |
| 3. 定义 `app_ui` 可执行，链接 `app_core` + `Qt::Widgets`              | 建门店，从中央厨房取料并装修前台             |
| 4. 用 `PRIVATE/PUBLIC` 控制依赖传递                                  | 合同规定哪些材料只自用、哪些可给下游           |
| 5. 新增源文件/头文件/模块同步修改目标列表                                       | 物料入库清单同步更新                   |
| 6. 源码外构建，清缓存可切环境                                              | 工地与仓库分开，切施工队清临时记录            |
### 5.4 配套可运行小实验：把“核心任务逻辑”拆进 `app_core`，UI 留在 `app_ui`

在实验一的基础上做分层改造，并增加一个只链接 `app_core` 的独立测试目标，验证业务核心不依赖 Widgets。

#### 5.4.1 文件结构

```text
LayeredTaskLab/
├── CMakeLists.txt
├── core/
│   ├── CMakeLists.txt
│   ├── tasktypes.h
│   ├── taskworker.h
│   ├── taskworker.cpp
│   └── core_selftest.cpp      # 不依赖 Widgets 的独立自测程序
└── ui/
    ├── CMakeLists.txt
    └── main.cpp
```

#### 5.4.2 完整代码

实验三由八份文件组成。

**1. 根 `CMakeLists.txt`**

```cmake
# ============================================================
# LayeredTaskLab 顶层 CMake 构建脚本
#
# 要点：
# 1. core/ 构建静态库 app_core（只依赖 Qt::Core）与核心自测程序 core_selftest；
# 2. ui/ 构建 GUI 可执行程序 app_ui（链接 app_core 与 Qt::Widgets）；
# 3. 顶层统一查找 Qt 模块并开启 AUTOMOC 等标准设置。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名与启用语言
project(LayeredTaskLab LANGUAGES CXX)

# 顶层统一查找 Qt 6（最低 6.5）：
# - Core：QObject/QThread/QString/事件循环等基础能力；
# - Widgets：GUI 控件（只允许 ui 层链接，core 层不得链接）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：开启 AUTOMOC / AUTOUIC / AUTORCC 等。
qt_standard_project_setup()

# 添加子目录：
# core 先定义 app_core 与 core_selftest；
# ui 再定义 app_ui 并链接 app_core。
add_subdirectory(core)
add_subdirectory(ui)
```

**2. `core/CMakeLists.txt`**

```cmake
# ============================================================
# core 层构建脚本
#
# 要点：
# 1. 构建核心静态库 app_core，只包含业务逻辑与线程 Worker；
# 2. 严格禁止 app_core 链接 Qt::Widgets，保证核心层可脱离 GUI 复用；
# 3. 构建不依赖 Widgets 的控制台自测程序 core_selftest。
# ============================================================

# 定义静态库 app_core。
# 带 Q_OBJECT 的 taskworker.h 必须列进源文件列表，
# AUTOMOC 才会扫描并生成 moc_taskworker.cpp 编译进库。
qt_add_library(app_core STATIC
    tasktypes.h
    taskworker.h
    taskworker.cpp
)

# 核心库只链接 Qt::Core。
# PUBLIC：app_core 自身接口使用 Qt::Core，且下游目标也可传递获得 Core 依赖；
# 注意：这里绝对不能写 Qt::Widgets，否则会破坏核心层与界面层的分层隔离。
target_link_libraries(app_core PUBLIC
    Qt::Core
)

# 对外暴露头文件目录：
# 让 ui/ 和 core_selftest 可以直接 #include "taskworker.h" / "tasktypes.h"。
target_include_directories(app_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 独立自测可执行程序：
# 不写 WIN32 / MACOSX_BUNDLE，作为控制台程序运行，方便看 qDebug 输出。
qt_add_executable(core_selftest
    core_selftest.cpp
)

# 自测程序只链接 app_core（以及显式 Core），不链接 Widgets。
target_link_libraries(core_selftest PRIVATE
    app_core
    Qt::Core
)
```

**3. `core/tasktypes.h`**

```cpp
#pragma once

#include <QString>    // TaskProgress::message 使用 QString
#include <QMetaType>  // Q_DECLARE_METATYPE 需要

// ============================================================
// 自定义任务进度结构 TaskProgress：用于跨线程信号与槽传递
//
// 要点：
// 1. 可拷贝（普通结构体默认支持）；
// 2. 通过 Q_DECLARE_METATYPE 声明为元类型；
// 3. 跨线程 QueuedConnection 传递前，在首次连接之前调用 qRegisterMetaType<TaskProgress>() 注册，
//    否则 Qt 无法把参数拷贝并投递到目标线程事件队列。
// ============================================================
struct TaskProgress {
    int current = 0;    // 已完成步骤数
    int total = 0;      // 总步骤数
    QString message;    // 当前步骤描述
};

// 编译期声明：让 QVariant、信号与槽队列连接认识这个类型。
Q_DECLARE_METATYPE(TaskProgress)
```

**4. `core/taskworker.h`**

```cpp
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
```

**5. `core/taskworker.cpp`**

```cpp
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
```

**6. `core/core_selftest.cpp`**

```cpp
// ============================================================
// 核心层独立自测程序 core_selftest
//
// 要点：
// 1. 验证 app_core 不依赖 Qt::Widgets 也能独立编译运行；
// 2. 验证 TaskWorker 的进度信号、结束信号和取消标志逻辑；
// 3. 本文件绝不包含任何 QtWidgets 头文件。
// ============================================================

#include <QCoreApplication>  // 控制台应用与事件循环
#include <QTimer>            // 延迟到事件循环启动后执行任务
#include <QDebug>            // qDebug 输出
#include <QString>           // 字符串

#include "taskworker.h"      // 核心 Worker
#include "tasktypes.h"       // TaskProgress

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);

    // 跨线程传递自定义类型前注册元类型；
    // 自测中虽然是同线程直接连接，但注册后与正式工程行为一致。
    qRegisterMetaType<TaskProgress>("TaskProgress");

    TaskWorker worker;

    // 连接进度信号：打印每一步进度。
    QObject::connect(&worker, &TaskWorker::progressChanged,
                     &app, [](const TaskProgress &p) {
                         qDebug() << "[core_selftest] progress:"
                                  << p.current << "/" << p.total
                                  << p.message;
                     });

    // 连接结束信号：打印结果并退出事件循环。
    QObject::connect(&worker, &TaskWorker::finished,
                     &app, [&](bool canceled, const QString &summary) {
                         qDebug() << "[core_selftest] finished:"
                                  << "canceled=" << canceled
                                  << "summary=" << summary;
                         QCoreApplication::quit();
                     });

    // 关键：不能在 app.exec() 之前同步调用 runTask()。
    // 如果在事件循环启动前同步执行，finished 信号会在 exec() 前发出，
    // 此时调用 quit() 无效，app.exec() 可能一直挂住。
    // 用 singleShot(0) 把任务推迟到事件循环启动后的第一个时机执行。
    QTimer::singleShot(0, &worker, [&worker]() {
        worker.runTask(3);
    });

    // 进入事件循环：
    // runTask(3) 会阻塞当前线程约 360ms（3 * 120ms），
    // 完成后 finished -> quit() 退出事件循环。
    return app.exec();
}
```

**7. `ui/CMakeLists.txt`**

```cmake
# ============================================================
# ui 层构建脚本
#
# 要点：
# 1. 构建 GUI 可执行程序 app_ui；
# 2. 链接核心库 app_core 与 Qt::Widgets；
# 3. 依赖方向单向：app_core 不链接任何 UI 目标，只有 app_ui 单向链接 app_core。
# ============================================================

# 定义 GUI 可执行程序 app_ui。
# - WIN32：Windows 下按 GUI 程序链接，不弹控制台；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：UI 层唯一源文件。
qt_add_executable(app_ui
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# PRIVATE：app_ui 自己使用 app_core 与 Qt::Widgets，不向外传播。
target_link_libraries(app_ui PRIVATE
    app_core
    Qt::Widgets
)
```

**8. `ui/main.cpp`**

```cpp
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
```

#### 5.4.3 构建与验证结果

这套分层工程会生成两个可执行程序：`core_selftest` 和 `app_ui`。

**运行 `core_selftest`（控制台自测程序）**

终端 / Qt Creator 应用程序输出：

```text
[Worker] runTask 执行线程: QThread(0x...) 线程ID: 0x...
[core_selftest] progress: 1 / 3 "已完成第 1 / 3 步"
[core_selftest] progress: 2 / 3 "已完成第 2 / 3 步"
[core_selftest] progress: 3 / 3 "已完成第 3 / 3 步"
[core_selftest] finished: canceled= false summary= "任务全部完成"
```

约 360ms 后自动退出，返回码 0。

验证了：`app_core` 不依赖 `Qt::Widgets` 也能独立编译、连接信号槽并正常结束事件循环。

**运行 `app_ui`（GUI 程序）**

窗口标题：`CMake 分层 + Worker 演示`。

**启动后**

- “开始后台任务”可用，“取消任务”禁用；
- 状态显示 `就绪`；
- 进度条为 0；
- 日志框为空。

**点击“开始后台任务”**

- 开始按钮禁用，取消按钮启用；
- 状态显示 `任务运行中...`；
- 后台 Worker 线程每约 120ms 发一次进度；
- 进度条约每 120ms 前进 5%，约 2.4 秒到达 100%；
- 界面可拖动、不卡顿；
- 日志逐行显示：

```text
已完成第 1 / 20 步
已完成第 2 / 20 步
...
```

- 控制台/应用程序输出可见 Worker 所在线程信息，线程 ID 与主线程不同。

**任务自然完成**

- 进度条到 100%；
- 状态显示 `任务全部完成`；
- 开始按钮恢复可用，取消按钮禁用；
- 日志末尾：

```text
[结束] canceled=false, summary=任务全部完成
```

**运行中点击“取消任务”**

- 状态立即变为 `正在取消...`，取消按钮禁用；
- Worker 在最多约 120ms 内检测到取消标志并退出；
- 进度条停在当前百分比；
- 日志末尾：

```text
[结束] canceled=true, summary=任务被用户取消
```

- 开始按钮恢复可用。

**关闭窗口**

- 析构函数先 `requestCancel()`，再 `quit()` 与 `wait(3000)`；若 3 秒内未结束，则调用 `terminate()` 兜底；
- 后台线程安全退出；
- Worker 通过 `QThread::finished -> deleteLater` 回收；
- 程序无崩溃、无泄漏。
### 5.5 工程规范与避坑

- 坚持源码外构建（out-of-source）；切环境异常时清理 `CMakeCache.txt` 重新配置；
- 不硬编码 Qt 安装路径，通过 Kit 或 `CMAKE_PREFIX_PATH` 指定；
- 新增源文件、头文件（尤其带 `Q_OBJECT` 的）、`.ui`、`.qrc`、模块，都要同步更新目标列表与 `find_package`/`target_link_libraries`；
- 核心库使用 `PUBLIC` 暴露必要头路径与基础依赖，UI 层链接核心库与 `Qt::Widgets`；
- 业务核心库不得 include `Qt::Widgets`；
- `PRIVATE/PUBLIC` 不要滥用，防止 UI 依赖泄漏进核心；
- 学习阶段可保留模板里的 `install`/`qt_generate_deploy_app_script`，发布阶段再深入。

---

## 六、阶段学习节奏、综合实战与硬验收

### 6.1 建议学习节奏（约 2～3 周）

| 时间        | 内容                                                  | 对应实验/产出              |
| --- | --- | --- |
| 第 1–4 天   | 线程铁律、线程亲和性、`moveToThread`、自定义类型注册                   | 实验一（基础 Worker + 进度）  |
| 第 5–7 天   | 合作式取消、线程安全退出、`QMetaObject::invokeMethod`            | 实验一扩展：取消与关闭验证        |
| 第 8–11 天  | `QMutex/QAtomicInt`、`QtConcurrent + QFutureWatcher` | 实验二并行计算与取消           |
| 第 12–15 天 | CMake 多目标分层、`PUBLIC/PRIVATE`、独立核心测试                 | 实验三 `LayeredTaskLab` |
| 第 16–21 天 | 综合项目：文件批处理/图片压缩/下载器 + 分层收口                          | 阶段综合项目 V1→V2         |

### 6.2 推荐综合项目（任选其一）

- **多线程图片批量压缩/水印工具**：Worker 逐张处理，进度/取消，完成后展示缩略图墙，CMake 拆 `app_core`（图片算法）+ `app_ui`；
- **迷你文件搜索器（类似 Everything 的简化版）**：后台递归扫描，流式批量插入 `QAbstractTableModel`，可取消，`app_core` 只依赖 Core；
- **简易多任务下载器 / 局域网文件互传**：异步网络 + Worker/线程池，进度与取消，核心层可独立测试。

### 6.3 本层硬验收清单

- [ ] 能解释 `QWidget` 只能主线程操作及线程亲和性；
- [ ] 能说清 `QThread` 子类化误区，正确使用 Worker + `moveToThread`；
- [ ] 跨线程信号槽使用 `QueuedConnection`，自定义类型已注册元类型；
- [ ] 后台耗时槽采用合作式取消，线程退出 `quit() + wait()`，无残留运行警告；
- [ ] 会用 `QAtomicInt`/`QMutexLocker` 保护共享状态；
- [ ] 会用 `QtConcurrent::run + QFutureWatcher` 并行计算并跨线程回 UI；
- [ ] 理解 `QtConcurrent::run` 取消限制与 `QRunnable` 无事件循环的特点；
- [ ] 能用 CMake 拆出 `app_core` 静态库（不链接 Widgets）和 `app_ui` 可执行目标；
- [ ] 能解释 `PUBLIC/PRIVATE` 与新增文件/模块时的 CMake 修改点；
- [ ] 综合项目不卡 UI、可取消、线程安全退出、核心层可独立运行测试。

### 6.4 本层常见反模式

- 后台线程直接操作 `QWidget`；
- 在 `QThread` 子类里写业务槽，以为会在新线程执行；
- 耗时槽没有合作式取消检查，直接 `quit()` 卡死或强退崩溃；
- 退出程序时未 `wait()`，报 `QThread: Destroyed while thread is still running`；
- 跨线程传自定义结构体未 `Q_DECLARE_METATYPE` + `qRegisterMetaType`；
- 同线程用 `BlockingQueuedConnection` 导致自锁；
- 用 `QFuture::cancel()` 指望强杀普通 `QtConcurrent::run` 内部循环；
- CMake 中把业务核心库链接 `Qt::Widgets`，导致分层破坏、无法独立测试或迁移 QML；
- 新增带 `Q_OBJECT` 的头文件忘记加入目标源列表，导致信号槽/元对象缺失；
- 硬编码 Qt 路径或把构建产物混入源码目录。

---

## 七、与官方文档配合的学习闭环

1. **阶段起步读 Overview**：按第二章表格中的 Overview 关键词逐篇浏览，重点读 `Threading Basics` 与 `Build with CMake`，先建立线程亲和性、事件循环与多目标依赖的心智模型。
2. **编码时用 F1 查 API**：光标置于 `moveToThread`、`quit`、`wait`、`QFutureWatcher`、`target_link_libraries` 等符号，重点读 Detailed Description、Notes、Warning。
3. **示例对照**：Qt Creator 欢迎模式搜索 `Thread` / `Concurrent` / `CMake` 相关示例，先运行再定位关键几行，最后脱离示例独立重写最小版。
4. **知识沉淀**：每个节点记录“规范定义 + 通俗类比 + 1～2 条避坑”，并用综合项目反向验收线程模型与 CMake 目标依赖图。

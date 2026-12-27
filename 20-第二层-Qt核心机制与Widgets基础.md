# 第二层：Qt 核心机制与 Widgets 基础（路线阶段 1）

> 类型：基础讲义 ｜ 适用版本：Qt 6.x（C++17） ｜ 前置：第一层「C++ 地基」 ｜ 用途：掌握 QObject、信号槽、事件循环与 Widgets 布局

本层按“规范说明 → 通俗理解 → 底层机制 → 配套可运行实验 → 工程规范与避坑”的结构，逐节点讲解 Qt 核心机制与 Widgets 基础，并附官方文档查阅地图。

## 一、层级定位与验收目标

### 1.1 规范定位

本层覆盖 Qt Widgets 开发的内核：

- `QObject` 对象模型与对象树内存管理；
- 信号与槽通信机制及其线程语义；
- 事件循环、事件分发、事件过滤器与定时器；
- 窗口体系、常用控件与布局管理器；
- QSS 样式、`.qrc` 资源系统与 `QPainter` 自绘。

### 1.2 通俗理解

第一层（C++ 地基）准备砖瓦水泥；第二层让对象“活起来”：

- **对象树**是户籍本：父对象注销，子对象自动跟着清理；
- **信号槽**是对讲机与传菜铃：对象间松耦合通知；
- **事件循环**是总服务台叫号系统：持续响应鼠标、键盘、重绘、定时和跨线程排队消息；
- **窗口/控件/布局**是户型图与家具排布：缩放不乱；
- **QSS/资源/自绘**是软装、招牌与手绘：负责外观与个性化。

### 1.3 本层验收总标准

- 能独立完成一个带菜单、布局自适应、文件读写、信号槽交互的小工具（计算器/记事本/画板/小游戏）；
- 能解释对象树释放规则、栈对象挂 parent 为何崩溃、槽内为何用 `deleteLater()`；
- 能解释 `Q_OBJECT`/MOC 与信号槽的关系，以及各连接类型的线程语义；
- 能说清事件循环分发链路，能重写鼠标/键盘/绘制事件并正确使用事件过滤器；
- 能使用布局、QSS、`.qrc` 和 `paintEvent` 自绘，关闭后无崩溃、无泄漏。

---

## 二、官方文档查阅地图（Qt Creator 帮助模式 / `doc.qt.io`）

日常写代码优先把光标放在类名/函数名上按 **F1**；系统学习先查 Overview，再查类参考。

| 知识点      | Overview 搜索词                               | 核心类/API 搜索词                                                                                 | F1 光标位置示例                      |
|:-------- | ------------------------------------------ |:------------------------------------------------------------------------------------------- | ------------------------------ |
| 对象树与内存管理 | `Object Trees & Ownership`                 | `QObject`（`setParent`、`children`、`findChild`、`deleteLater`）、`QPointer`                      | `setParent`、`deleteLater`      |
| 信号与槽     | `Signals & Slots`                          | `QObject::connect`、`Qt::ConnectionType`、`qOverload`                                         | `connect`、`emit`               |
| 元对象基础    | `The Meta-Object System`                   | `Q_OBJECT`、`QMetaObject`                                                                    | `Q_OBJECT`                     |
| 事件系统     | `The Event System`                         | `QEvent`、`QCoreApplication`（`exec`、`notify`、`postEvent`、`sendEvent`）、`QObject::eventFilter` | `event`、`installEventFilter`   |
| 定时器与重绘   | `Timers` / `QTimer`                        | `QTimer`、`QWidget::update`、`QWidget::repaint`                                               | `QTimer`、`update`              |
| 窗口与布局    | `Layout Management`、`Widgets and Layouts`  | `QWidget`、`QMainWindow`、`QDialog`、`QVBoxLayout`、`QGridLayout`、`QAction`                     | `setCentralWidget`、`addWidget` |
| 样式表与资源   | `Qt Style Sheets`、`The Qt Resource System` | `QApplication::setStyleSheet`、`.qrc` 语法                                                     | `setStyleSheet`                |
| 自绘       | `Painting System`                          | `QPainter`、`QPaintEvent`、`QMouseEvent`、`QKeyEvent`                                          | `paintEvent`、`QPainter`        |

> **提示**：Qt Creator 帮助模式右上角过滤器可限定 Qt 6 / 当前模块；概念不清时先看中文镜像 `doc.qt.ac.cn` 建立印象，线程语义、调用时机、注意事项以英文原文为准。

---

## 三、节点一：QObject 与对象树

### 3.1 规范说明

`QObject` 通过父子关系构成对象树；父对象析构时递归销毁子对象。常用接口：

- `setParent()`、`children()`、`findChild()/findChildren()`；
- `deleteLater()`：向事件循环投递延迟删除事件；
- `QPointer<T>`：观察 `QObject` 的弱引用守卫，对象销毁后自动置空。

### 3.2 通俗理解

Qt 的户籍本：父对象注销，名下子对象自动清理；但前提是对象本身是堆对象且正确挂了 parent。

### 3.3 底层机制

- `QObject` 内部维护 `parent` 指针与子对象列表；
- `setParent(parent)` 将当前对象从旧父对象列表移除，再加入新父对象列表；
- `~QObject()` 析构时遍历 `children()` 并安全销毁子对象；
- 栈对象离开作用域自动析构；若它又被挂到父对象，父对象析构会再次 `delete` 它 → 双重释放；
- `deleteLater()` 避免在槽函数执行中途销毁当前对象导致悬空调用。

### 3.4 配套可运行小实验：对象树自动释放与 QPointer 观察

**文件结构**

```text
ObjectTreeLab/
├── CMakeLists.txt
└── main.cpp
```

**`CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.19)
project(ObjectTreeLab LANGUAGES CXX)

# 查找 Qt 6，只需要 Core（基础）和 Widgets（界面控件）
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准初始化：自动开启 AUTOMOC / AUTOUIC / AUTORCC 等
qt_standard_project_setup()

# 定义可执行程序目标，并列出源文件
qt_add_executable(ObjectTreeLab
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块（PRIVATE 表示仅本目标使用）
target_link_libraries(ObjectTreeLab PRIVATE
    Qt::Core
    Qt::Widgets
)
```

**`main.cpp`**

```cpp
#include <QApplication>   // 应用程序对象，负责启动事件循环
#include <QWidget>        // 基础窗口控件
#include <QPushButton>    // 按钮控件
#include <QPointer>       // 专门观察 QObject 的弱引用守卫
#include <QTimer>         // 定时器，用于 2 秒后自动关闭窗口
#include <QDebug>         // 控制台日志输出

// 自定义按钮类：仅为了在析构时打印日志，方便观察对象树释放顺序
class MyButton : public QPushButton {
public:
    // 继承基类构造函数（C++11 using 语法），避免重复写构造逻辑
    using QPushButton::QPushButton;

    // 重写析构函数：对象销毁时输出按钮文字
    ~MyButton() override {
        qDebug() << "MyButton destroyed:" << text();
    }
};

int main(int argc, char *argv[]) {
    // 1. 创建 QApplication，Qt Widgets 程序必须有它，并负责事件循环
    QApplication app(argc, argv);

    // 2. 创建主窗口（堆对象，故意不给它 parent，方便观察关闭时销毁）
    auto *window = new QWidget;

    // 关键设置：当窗口关闭时自动 delete 窗口对象
    // 如果不设这个属性，window->close() 只是隐藏窗口，不会析构，看不到对象树释放日志
    window->setAttribute(Qt::WA_DeleteOnClose);

    // 设置窗口标题
    window->setWindowTitle("Object Tree Lab");

    // 3. 创建两个子按钮，并把 window 作为它们的 parent
    //    因此 window 析构时，会递归 delete 这两个按钮
    new MyButton("Heap child 1", window);
    new MyButton("Heap child 2", window);

    // 4. 再创建一个带守卫的按钮：QPointer 用于安全观察对象是否还活着
    QPointer<QPushButton> guard = new QPushButton("Guarded", window);

    // 此时窗口和按钮都还在，guard.isNull() 应该是 false
    qDebug() << "Before close, guard is null?" << guard.isNull();

    // 5. 危险示范（只用于理解，千万不要取消注释后当正式代码运行）：
    //    栈对象离开作用域会自动析构；如果又 setParent(window)，
    //    window 析构时还会再 delete 它一次，造成双重释放崩溃。
    //
    // QPushButton stackBtn("Stack button");
    // stackBtn.setParent(window);

    // 6. 2 秒后自动关闭窗口，触发 WA_DeleteOnClose -> delete window -> 递归删子对象
    QTimer::singleShot(2000, window, &QWidget::close);

    // 7. 设置窗口大小并显示
    window->resize(300, 150);
    window->show();

    // 8. 进入主事件循环；窗口关闭并销毁后 exec() 才返回
    const int ret = app.exec();

    // 9. exec() 返回后，window 及其子按钮已经全部析构，guard 会自动置空
    qDebug() << "After exec, guard is null?" << guard.isNull();

    return ret;
}
```

**运行现象**

- 程序启动后显示窗口，约 2 秒后窗口自动关闭；
- 控制台依次打印两个 `MyButton destroyed: ...`；
- `app.exec()` 返回后打印 `After exec, guard is null? true`；
- 若取消注释栈对象那两行，关闭窗口通常会因双重释放崩溃。

### 3.5 工程规范与避坑

- 栈对象禁止设置 `QObject` parent；
- 带 parent 的堆对象禁止手动 `delete`；
- 槽内销毁自身用 `deleteLater()`，禁止直接 `delete this`；
- 一个对象同一时刻只能有一个 `QObject` parent；
- 跨线程对象不要随意挂 GUI 对象做父子；
- 对象树只管 `QObject` 派生类；`QFile`、普通 C++ 资源要用 RAII/智能指针。

---

## 四、节点二：信号与槽（Signals & Slots）

### 4.1 规范说明

对象间松耦合通信机制：发送者发射信号，接收者执行槽函数。优先使用函数指针语法；支持槽函数、普通成员函数和 Lambda。

### 4.2 通俗理解

对象之间的对讲机与传菜铃：按铃的一方不用知道谁来响应，接线负责把信号和槽连起来。

### 4.3 底层机制（与 MOC 联动）

1. 类声明写 `Q_OBJECT`、`signals:`、`slots:`；
2. CMake 的 `AUTOMOC` 让 `moc` 扫描头文件，生成 `moc_xxx.cpp`；
3. moc 为每个信号生成函数体，内部调用 `QMetaObject::activate()`；`emit` 只是空宏提示；
4. moc 生成元对象表，保存信号/槽索引和参数类型；
5. `connect()` 保存连接关系；信号发射时按连接类型调用对应槽。

### 4.4 连接类型对照

| 连接类型                       | 行为                    | 适用场景         | 注意              |
| -------------------------- | --------------------- | ------------ | --------------- |
| `AutoConnection`           | 同线程 Direct，跨线程 Queued | 默认           | 跨线程要求接收者线程有事件循环 |
| `DirectConnection`         | 发射线程立即同步调用            | 同线程或明确安全     | 跨线程直接碰 GUI 会出错  |
| `QueuedConnection`         | 投递到接收者线程事件队列          | 跨线程回主线程更新 UI | 参数需可拷贝且类型已注册    |
| `BlockingQueuedConnection` | 排队并阻塞等待槽返回            | 极少数同步需求      | 严禁同线程使用，否则自锁    |
| `UniqueConnection`         | 避免重复连接同一信号槽           | 反复初始化        | 可与其他类型按位或       |

### 4.5 配套可运行小实验：自定义信号槽与上下文连接

**文件结构**

```text
SignalSlotLab/
├── CMakeLists.txt
├── counter.h
└── main.cpp
```

**`CMakeLists.txt`**

```cmake
# ============================================================
# SignalSlotLab-01 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 编译成可执行程序 SignalSlotLab-01；
# 3. 由 AUTOMOC 扫描 counter.h 中的 Q_OBJECT 并生成 moc 代码。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(SignalSlotLab-01 LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)
qt_standard_project_setup()

# 注意：带 Q_OBJECT 的头文件 counter.h 也必须列进目标源文件列表，
# 否则 AUTOMOC 可能扫描不到，导致信号与槽/元对象缺失。
qt_add_executable(SignalSlotLab-01
    WIN32 MACOSX_BUNDLE
    main.cpp
    counter.h
)

target_link_libraries(SignalSlotLab-01 PRIVATE
    Qt::Core
    Qt::Widgets
)
```

**`counter.h`**

```cpp
#pragma once                 // 防止头文件被重复包含
#include <QObject>           // 必须继承 QObject 才能使用信号与槽/元对象

// ============================================================
// Counter 类声明：带 Q_OBJECT、不依赖界面的纯逻辑计数器，increment 槽触发 valueChanged 信号
// ============================================================

class Counter : public QObject {
    Q_OBJECT                 // 必须写：触发 moc 生成元对象代码

public:
    // 构造函数：parent 默认 nullptr，也可以挂到父对象树。
    explicit Counter(QObject *parent = nullptr)
        : QObject(parent), m_value(0) {}

    // 普通只读接口，获取当前值。
    int value() const { return m_value; }

public slots:
    // 槽函数：可由 connect 绑定，也可通过 invokeMethod 调用。
    void increment() {
        ++m_value;
        // emit 只是空宏提示；真正执行的是 moc 生成的 valueChanged 函数体。
        emit valueChanged(m_value);
    }

signals:
    // 信号：只声明、不实现（实现由 moc 自动生成）。
    // 返回类型通常是 void，参数会被打包进元对象调用。
    void valueChanged(int newValue);

private:
    int m_value = 0;         // 计数器内部状态
};
```

**`main.cpp`**

```cpp
#include <QApplication>   // 应用对象与事件循环
#include <QWidget>        // 主窗口
#include <QVBoxLayout>    // 垂直布局，让标签和按钮上下排布
#include <QLabel>         // 显示文本
#include <QPushButton>    // 触发按钮
#include "counter.h"      // 自定义 Counter 类

// ============================================================
// SignalSlotLab-01 的程序入口：按钮触发计数器自增，由 Lambda 槽刷新标签
// ============================================================

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 1. 创建窗口与布局（控件都挂到 window 下，由对象树自动释放）。
    QWidget window;
    auto *layout = new QVBoxLayout(&window);
    auto *label = new QLabel("Count: 0", &window);
    auto *button = new QPushButton("Increment", &window);
    layout->addWidget(label);
    layout->addWidget(button);

    // 2. 创建计数器对象（栈对象，作用域在 main 内，不挂 parent）。
    Counter counter;

    // 3. 连接：counter.valueChanged -> Lambda 槽：
    //    第三个参数 &window 是 context 上下文对象：
    //    当 window 销毁时，Qt 会自动断开这条连接，避免悬空调用。
    QObject::connect(&counter, &Counter::valueChanged, &window,
                     [label](int val) {
                         // Lambda 捕获 label 指针，在信号触发时更新界面文字。
                         label->setText(QString("Count: %1").arg(val));
                     });

    // 4. 连接：按钮 clicked -> Counter::increment 槽：
    //    使用函数指针语法，编译期检查信号与槽的参数兼容性。
    QObject::connect(button, &QPushButton::clicked,
                     &counter, &Counter::increment);

    // 5. 显示窗口并进入事件循环。
    window.resize(300, 150);
    window.show();
    return app.exec();
}
```

**运行现象**

- 每次点击按钮，`Counter::increment()` 被调用；
- 计数器加 1 并发射 `valueChanged(int)`；
- Lambda 槽收到新值，标签显示 `Count: N`。

### 4.6 工程规范与避坑

- 优先函数指针语法，不用旧 `SIGNAL()/SLOT()` 宏；
- 重载信号用 `qOverload<...>` 明确选择；
- Lambda 连接必须传 context 对象；
- 跨线程排队连接前，自定义类型需 `Q_DECLARE_METATYPE` + `qRegisterMetaType`；
- 不要依赖跨线程信号执行顺序；
- 同线程禁止 `BlockingQueuedConnection`。

---

## 五、节点三：事件循环与事件处理

### 5.1 规范说明

`QApplication::exec()` 启动主事件循环，持续从事件队列取出事件并分发：
`QCoreApplication::notify` → 事件过滤器 `eventFilter` → `QObject::event()` → 具体虚函数（`mousePressEvent`、`keyPressEvent`、`paintEvent`、`timerEvent` 等）。

### 5.2 通俗理解

总服务台叫号系统：点击、重绘、定时器、跨线程排队调用都先排队，再由总台依次分发。

### 5.3 底层机制

- `exec()` 无事件时睡眠等待，不占 CPU；
- `sendEvent` 同步分发；`postEvent` 异步投递且由 Qt 管理事件对象生命周期；
- `update()` 请求重绘（多次会合并）；`repaint()` 立即同步重绘（少用）；
- `QTimer` 依赖事件循环调度，不是硬实时；
- 模态对话框 `exec()` 开启局部事件循环，注意重入与对象生命周期；
- 事件过滤器返回 `true` 拦截事件，返回 `false` 继续传递。

### 5.4 配套可运行小实验：定时器驱动、鼠标事件、事件过滤器与自绘

**文件结构**

```text
EventLoopLab/
├── CMakeLists.txt
└── main.cpp
```

**`CMakeLists.txt`**

```cmake
# ============================================================
# EventLoopLab-01 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 编译成可执行程序 EventLoopLab-01；
# 3. 保留 Qt 6 标准初始化（类中没有 Q_OBJECT，也不含 .ui / .qrc）。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(EventLoopLab-01 LANGUAGES CXX)

# 查找 Qt 6，需要 Core（事件循环/定时器/QObject）和 Widgets（QWidget/QPainter/鼠标键盘事件）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# 开启 AUTOMOC/AUTOUIC/AUTORCC 等标准设置。
# 本实验的类没有 Q_OBJECT，也没有 .ui/.qrc，但保留标准初始化不影响构建。
qt_standard_project_setup()

# 定义可执行目标，列出所有源文件。
qt_add_executable(EventLoopLab-01
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块
target_link_libraries(EventLoopLab-01 PRIVATE
    Qt::Core
    Qt::Widgets
)
```

**`main.cpp`**

```cpp
#include <QApplication>   // 应用程序对象，管理主事件循环
#include <QWidget>        // 所有界面控件的基类
#include <QPainter>       // 自绘工具
#include <QTimer>         // 定时器，依赖事件循环触发 timeout
#include <QMouseEvent>    // 鼠标事件
#include <QKeyEvent>      // 键盘事件
#include <QEvent>         // 事件基类，eventFilter 中判断事件类型
#include <QDebug>         // 控制台日志输出
#include <QString>        // 字符串格式化
#include <QColor>         // 颜色
#include <QRect>          // 整数矩形区域
#include <QPointF>        // Qt 6 鼠标位置返回值类型

// ============================================================
// 自定义进度条控件 ProgressBar：自绘进度并演示鼠标事件与重绘合并
//
// 要点：
// 1. 重写 paintEvent，用 QPainter 自绘底槽、进度填充和文字；
// 2. 重写 mousePressEvent，响应鼠标点击切换暂停/继续；
// 3. 通过 update() 投递重绘请求，由事件循环合并后触发 paintEvent；本类没有自定义信号与槽，
//    只重写普通虚函数，不需要 Q_OBJECT 和 moc 生成代码。
// 4. 只有把 Q_OBJECT 写在 .cpp 文件里时，才需要在文件末尾 #include "main.moc"；本实验不采用这种写法。
// ============================================================
class ProgressBar : public QWidget {
public:
    explicit ProgressBar(QWidget *parent = nullptr)
        : QWidget(parent),
        m_value(0),       // 当前进度值，范围 0~100
        m_paused(false)   // 初始为运行状态
    {}

    // 设置进度值
    // 只修改内部数据并请求重绘，不直接在 setValue 里绘制；
    // update() 会投递 QPaintEvent，由事件循环稍后统一处理（多次调用会合并）。
    void setValue(int v) {
        m_value = v;
        update();
    }

    // 切换暂停/继续状态
    // 修改状态后立即 update()：
    // - 鼠标点击路径：mousePressEvent 调用本函数后立刻重绘；
    // - 空格键路径：eventFilter 调用本函数后立刻重绘；
    // 两条路径行为一致，不会出现等下一次定时器才刷新的延迟。
    void togglePause() {
        m_paused = !m_paused;
        update();
    }

    // 供定时器回调查询当前是否处于暂停状态。
    bool isPaused() const {
        return m_paused;
    }

protected:
    // 重写绘制事件：
    // 所有 QPainter 绘制都放在 paintEvent 中，且只做绘制，不做耗时逻辑。
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);

        // 开启抗锯齿，让圆角矩形边缘更平滑。
        p.setRenderHint(QPainter::Antialiasing);

        // 留出 10px 边距，得到底槽绘制区域。
        QRect r = rect().adjusted(10, 10, -10, -10);

        // 绘制灰色圆角底槽
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(220, 220, 220));
        p.drawRoundedRect(r, 8, 8);

        // 根据进度比例绘制填充部分。
        // 注意：m_value 为 0 时宽度为 0，不画填充。
        if (m_value > 0) {
            QRect fill = r;

            // 按百分比计算填充宽度：
            // 例如 r.width()=340、m_value=50，则填充宽度为 170。
            fill.setWidth(r.width() * m_value / 100);

            // 暂停时用橙色，运行时用蓝色。
            p.setBrush(m_paused ? QColor(255, 152, 0)
                                : QColor(45, 137, 239));
            p.drawRoundedRect(fill, 8, 8);
        }

        // 在控件中央绘制百分比文字。
        // %1 是数值，%% 输出一个百分号，%2 是暂停后缀。
        // 例如：运行中显示 "50%"，暂停时显示 "50% (Paused)"。
        p.setPen(Qt::black);
        p.drawText(rect(), Qt::AlignCenter,
                   QString("%1%%2").arg(m_value)
                       .arg(m_paused ? " (Paused)" : ""));
    }

    // 重写鼠标按下事件：
    // 点击进度条任意位置切换暂停/继续。
    // Qt 6 中 QMouseEvent::position() 返回 QPointF（控件内坐标），
    // 旧的 pos() 返回 QPoint，已不推荐使用。
    void mousePressEvent(QMouseEvent *e) override {
        qDebug() << "Mouse clicked at:" << e->position();

        // togglePause() 内部会 update()，触发重绘变色和文字变化。
        togglePause();

        // 未调用基类实现，表示该鼠标按下事件在此处理完毕。
    }

private:
    int m_value;      // 当前进度：0~100
    bool m_paused;    // 是否暂停
};

// ============================================================
// 事件过滤器对象
// 演示：在“外部对象”上拦截目标控件的事件。
//
// 工作链路：
// 事件先经过安装在目标对象上的 eventFilter，
// 若返回 true，表示事件已被处理并拦截，不再传给目标对象；
// 若返回 false（或调用基类返回），事件继续按正常流程分发。
//
// 本类只重写虚函数 eventFilter，没有自定义信号与槽，
// 因此同样不需要 Q_OBJECT。
// ============================================================
class SpaceKeyFilter : public QObject {
public:
    explicit SpaceKeyFilter(ProgressBar *bar, QObject *parent = nullptr)
        : QObject(parent), m_bar(bar)
    {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        Q_UNUSED(watched); // 本过滤器只关心事件类型，不关心具体是被哪个对象触发的

        // 只处理键盘按下事件
        if (event->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent *>(event);

            // 过滤长按产生的自动重复事件：
            // 如果不判断 isAutoRepeat()，长按空格会连续触发多次 KeyPress，
            // 导致暂停状态快速来回翻转。
            if (!ke->isAutoRepeat() && ke->key() == Qt::Key_Space) {
                qDebug() << "Space pressed -> toggle pause";
                m_bar->togglePause();

                // 返回 true：事件已处理，拦截，不再传给目标控件。
                return true;
            }
        }

        // 其他事件不处理，交回基类继续正常分发。
        return QObject::eventFilter(watched, event);
    }

private:
    ProgressBar *m_bar; // 被过滤器操作的目标进度条
};

int main(int argc, char *argv[]) {
    // 创建 QApplication，Qt Widgets 程序必须有它，并负责启动主事件循环。
    QApplication app(argc, argv);

    // 1. 创建进度条窗口（栈对象，生命周期覆盖整个事件循环）。
    ProgressBar bar;
    bar.resize(360, 110);

    // 2. 设置焦点策略，保证窗口能收到键盘事件。
    // QWidget 默认是 Qt::NoFocus，作为顶层窗口在不同平台下键盘行为可能不稳定，
    // 显式设置 StrongFocus 后，空格键事件能可靠送达 bar。
    bar.setFocusPolicy(Qt::StrongFocus);
    bar.show();
    bar.setFocus(); // 显示后设置焦点，确保键盘输入进入本窗口

    // 3. 安装事件过滤器
    // SpaceKeyFilter 以 &bar 为父对象：bar 析构时会自动 delete filter，
    // 不会泄漏；同时 filter 不早于 bar 销毁，避免 m_bar 悬空。
    auto *filter = new SpaceKeyFilter(&bar, &bar);
    bar.installEventFilter(filter);

    // 4. 使用 QTimer 每 100ms 触发一次 timeout。
    // timer 是栈对象，位于 main 作用域，在 app.exec() 运行期间一直存活。
    QTimer timer;
    int value = 0;

    // connect 的第三个参数 &bar 是 context 上下文对象：
    // 当 bar 销毁时，该 Lambda 连接会自动断开，避免悬空调用。
    // 捕获 [&value, &bar] 是安全的：value 和 bar 都存活于 main 作用域，
    // 生命周期覆盖整个 app.exec()。
    QObject::connect(&timer, &QTimer::timeout, &bar,
                     [&value, &bar]() {
                         // 暂停时不推进进度：
                         // 定时器仍会每 100ms 触发，但这里直接返回，进度值保持不变。
                         if (bar.isPaused()) {
                             return;
                         }

                         // 进度值 0~100 循环。
                         value = (value + 1) % 101;
                         bar.setValue(value);
                     });

    // 启动定时器：此后由事件循环每 100ms 派发一次 timeout。
    timer.start(100);

    // 5. 进入主事件循环：
    // 持续从事件队列取出鼠标、键盘、定时器、重绘等事件并分发；
    // 直到关闭窗口等操作导致事件循环退出，exec() 才返回。
    return app.exec();
}
```

**运行现象**

- 窗口显示进度条，每 100ms 增长 1，0~100 循环；

- **鼠标点击进度条**：控制台打印 `Mouse clicked at: QPointF(...)`，进度条立即在蓝色/橙色之间切换，并显示/隐藏 `(Paused)`；

- **按空格键**：控制台打印 `Space pressed -> toggle pause`，事件被过滤器拦截，同样立即切换暂停/继续；

- **暂停期间**：数值不再增长，填充为橙色并显示 `(Paused)`；

- **继续后**：数值继续增长，恢复蓝色；

- 关闭窗口后事件循环结束，程序正常退出，无崩溃、无泄漏。

### 5.5 工程规范与避坑

- 主线程禁止耗时阻塞，否则界面冻结；
- 慎用 `processEvents()`，易造成重入；
- `paintEvent` 只绘制，不做耗时逻辑、不弹复杂窗口；
- `postEvent` 投递的堆事件不要手动 `delete`；
- 事件过滤器返回值语义不要写反；
- `QTimer` 依赖事件循环，不保证硬实时。

---

## 六、节点四：窗口体系、控件与布局

### 6.1 规范说明

- `QWidget` 是所有控件的基类，也是容器；
- `QMainWindow` 带菜单栏、工具栏、状态栏和中心控件；
- `QDialog` 对话框；
- 布局管理器：`QVBoxLayout`、`QHBoxLayout`、`QGridLayout`、`QFormLayout`、`QStackedLayout`，结合 `sizePolicy`、stretch；
- `.ui` 文件由 `uic` 转为 `ui_xxx.h`；
- `QAction` 封装动作，供菜单/工具栏复用（Qt 6 位于 `QtGui`）。

### 6.2 通俗理解

户型图与家具排布规则：用布局而不是绝对坐标，窗口缩放、跨平台 DPI 才不会错位。

### 6.3 底层机制

- `QWidget` 本质是带几何区域、绘图表面和父子关系的 `QObject`；
- `QLayout` 管理子控件几何计算，父控件尺寸变化会触发布局重新排列；
- `.ui` 为 XML，构建时自动生成 `ui_xxx.h`，位于构建目录，不手写不手改；
- `QDialog::exec()` 启动局部事件循环（模态）；`show()/open()` 非模态。

### 6.4 配套可运行小实验：主窗口、菜单工具栏、网格布局与对话框

**文件结构**

```text
LayoutLab/
├── CMakeLists.txt
└── main.cpp
```

**`CMakeLists.txt`**

```cmake
# ============================================================
# LayoutLab-01 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 编译成可执行程序 LayoutLab-01；
# 3. 保留 Qt 6 标准初始化（类中没有 Q_OBJECT，也不含 .ui / .qrc）。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(LayoutLab-01 LANGUAGES CXX)

# 查找 Qt 6，需要 Core（基础对象/事件循环）和 Widgets（窗口/控件/布局/菜单等）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：自动开启 AUTOMOC / AUTOUIC / AUTORCC 等。
# 本实验没有 Q_OBJECT、.ui、.qrc，但保留该初始化不影响正常构建。
qt_standard_project_setup()

# 定义可执行程序目标，并列出所有源文件。
qt_add_executable(LayoutLab-01
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块（PRIVATE 表示仅本目标使用）。
target_link_libraries(LayoutLab-01 PRIVATE
    Qt::Core
    Qt::Widgets
)
```

**`main.cpp`**

```cpp
#include <QApplication>   // 应用程序对象，负责启动主事件循环
#include <QMainWindow>    // 主窗口：自带菜单栏、工具栏、状态栏和中心控件区域
#include <QWidget>        // 所有界面控件的基类，也是容器
#include <QGridLayout>    // 网格布局管理器
#include <QPushButton>    // 按钮控件
#include <QLineEdit>      // 单行输入框，这里作为只读显示框
#include <QMessageBox>    // 消息对话框
#include <QAction>        // 动作对象，可同时放入菜单和工具栏
#include <QMenuBar>       // 菜单栏
#include <QToolBar>       // 工具栏
#include <QStatusBar>     // 状态栏
#include <QString>        // 字符串类型

// ============================================================
// 自定义主窗口 MainWindow：演示菜单栏、工具栏、状态栏与网格布局
//
// 要点：
// 1. 菜单栏与工具栏共用同一个 QAction，状态栏显示提示；
// 2. QMainWindow 通过 setCentralWidget 设置中心控件，中心控件使用 QGridLayout 做自适应网格布局；
// 3. 按钮点击通过带 context 的 Lambda 槽向只读输入框追加字符，点击“关于”动作弹出模态 QMessageBox；
// 4. 本类没有自定义信号与槽，只连接已有信号，不需要 Q_OBJECT 和 moc 生成代码。
// ============================================================
class MainWindow : public QMainWindow {
public:
    MainWindow() {
        // 设置窗口标题
        setWindowTitle("Layout Lab");

        // ------------------------------------------------------------
        // 1. 菜单栏 + QAction
        // ------------------------------------------------------------
        // menuBar() 首次调用会自动创建菜单栏并挂到主窗口下；
        // addMenu() 创建“文件”菜单并返回 QMenu*。
        auto *fileMenu = menuBar()->addMenu("文件");

        // QAction 表示一个可复用动作，可同时出现在菜单和工具栏中。
        // 传入 this 作为 parent，动作对象由主窗口对象树管理，自动释放。
        auto *aboutAct = new QAction("关于", this);

        // 把同一个动作放入菜单。
        fileMenu->addAction(aboutAct);

        // 创建并添加工具栏。
        // 注意：QMainWindow 没有 toolBar() 成员函数，必须使用 addToolBar()。
        // addToolBar("主工具栏") 会创建一个 QToolBar，设置其标题，并添加到主窗口，
        // 返回 QToolBar* 供继续添加动作。
        QToolBar *toolbar = addToolBar("主工具栏");

        // 把同一个动作放入工具栏：
        // 点击菜单项或工具栏按钮都会触发同一个 triggered 信号。
        toolbar->addAction(aboutAct);

        // 状态栏显示初始提示。
        // showMessage 的 timeout 默认为 0，表示消息一直显示，直到调用 clearMessage() 或被新消息替换。
        statusBar()->showMessage("就绪");

        // 连接 aboutAct 的 triggered 信号到 Lambda 槽。
        // 第三个参数 this 是 context 上下文对象：
        // 当主窗口销毁时，这条连接会自动断开，避免悬空调用。
        connect(aboutAct, &QAction::triggered, this, [this]() {
            // QMessageBox::information 是模态信息框：
            // 会阻塞当前函数直到用户关闭，但内部运行局部事件循环，界面不会卡死。
            QMessageBox::information(this, "关于", "Layout Lab 演示程序");
        });

        // ------------------------------------------------------------
        // 2. 中心控件
        // ------------------------------------------------------------
        // QMainWindow 有固定的区域划分：菜单栏、工具栏、状态栏、中心区域。
        // 必须通过 setCentralWidget 指定中心控件，否则中间区域为空。
        // 传入 this 作为 parent，中心控件由主窗口对象树管理。
        auto *central = new QWidget(this);
        setCentralWidget(central);

        // ------------------------------------------------------------
        // 3. 网格布局
        // ------------------------------------------------------------
        // 以 central 为父控件创建网格布局；
        // 布局会自动管理其内控件的几何位置，窗口缩放时重新排列。
        auto *grid = new QGridLayout(central);

        // 创建只读显示框，直接以 central 为 parent：
        // 这样控件一开始就属于中心控件对象树，随后 addWidget 只是登记到布局中。
        auto *display = new QLineEdit(central);
        display->setReadOnly(true);             // 只读：用户不能直接键入，只能由按钮追加

        // addWidget(widget, row, column, rowSpan, columnSpan)
        // 这里放在第 0 行第 0 列，占 1 行 4 列，横跨整个网格宽度。
        grid->addWidget(display, 0, 0, 1, 4);

        // ------------------------------------------------------------
        // 4. 按钮网格
        // ------------------------------------------------------------
        // 用二维数组定义按钮文字，方便循环创建。
        // 注意：这里只是布局与信号与槽演示，没有实现真正的计算器求值逻辑。
        const char *keys[4][4] = {
            {"7", "8", "9", "/"},
            {"4", "5", "6", "*"},
            {"1", "2", "3", "-"},
            {"0", ".", "=", "+"}
        };

        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                // 每个按钮直接以 central 为 parent，由中心控件对象树管理。
                auto *btn = new QPushButton(keys[r][c], central);

                // 按钮从网格第 1 行开始排（第 0 行被显示框占用），所以行号是 r + 1。
                grid->addWidget(btn, r + 1, c);

                // 每个按钮连接自己的 Lambda 槽：
                // - display 按值捕获指针：display 生命周期覆盖整个窗口，安全；
                // - key 按值捕获当前按钮文字：必须按值捕获，
                //   否则循环变量 r/c 或 keys 内容在回调执行时可能已变化/越界；
                // - 第三个参数 this 是 context 对象：主窗口销毁时连接自动断开。
                connect(btn, &QPushButton::clicked, this,
                        [display, key = QString(keys[r][c])]() {
                            // 在现有文本末尾追加当前按钮字符。
                            display->setText(display->text() + key);
                        });
            }
        }
    }
};

int main(int argc, char *argv[]) {
    // 创建 QApplication：Qt Widgets 程序必须有它，并负责启动主事件循环。
    QApplication app(argc, argv);

    // 主窗口是栈对象，生命周期覆盖整个 app.exec()。
    MainWindow window;
    window.resize(320, 400);
    window.show();          // 非模态显示，主事件循环继续运行

    // 进入主事件循环，直到窗口关闭等操作导致事件循环退出。
    return app.exec();
}
```

**运行现象**

- 窗口标题为 `Layout Lab`；

- 菜单栏有“文件 → 关于”，工具栏有“关于”，两者共用同一个 `QAction`；

- 状态栏显示“就绪”；

- 顶部只读输入框横跨 4 列，下面是 4×4 按钮网格；

- 窗口缩放时，输入框和按钮随网格自动拉伸；

- 点击“关于”弹出模态信息框“Layout Lab 演示程序”；

- 点击任意数字/符号按钮，字符追加到顶部只读输入框；

- 关闭窗口后事件循环结束，程序正常退出，无崩溃、无泄漏。

### 6.5 工程规范与避坑

- 避免 `setGeometry` 硬编码位置，优先嵌套布局；
- `.ui` 生成的 `ui_xxx.h` 位于构建目录，不手改；
- `QMainWindow` 必须设置 centralWidget；
- 区分 `exec()`（模态、局部循环）与 `show()/open()`（非模态）；
- 创建控件要明确 parent，避免泄漏。

---

## 七、节点五：QSS、资源系统与自绘

### 7.1 规范说明

- **QSS**：类 CSS 样式表，支持选择器、伪状态（`:hover`、`:pressed`）、盒模型；
- **`.qrc` 资源系统**：XML 清单，经 `rcc` 编译进程序，运行期用 `:/prefix/path` 访问；
- **自绘**：继承 `QWidget` 重写 `paintEvent`，用 `QPainter` 画线、填充、文字、图片。

### 7.2 通俗理解

QSS 是软装涂装，`.qrc` 是打包进店面的招牌图标，`paintEvent` 是手绘特殊招牌。

### 7.3 底层机制

- QSS 在控件绘制阶段被解析生效；
- `.qrc` 加入目标后，`AUTORCC` 将其编译为二进制资源链入程序；
- `update()` 投递重绘请求，事件循环触发 `paintEvent`，在其中用 `QPainter` 实际绘制。

### 7.4 配套可运行小实验：资源 QSS + QPainter 自绘

**文件结构**

```text
StyleLab/
├── CMakeLists.txt
├── main.cpp
├── resources.qrc
└── style.qss
```

**`CMakeLists.txt`**

```cmake
# ============================================================
# StyleLab 的 CMake 构建脚本
#
# 作用：
# 1. 找到 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 和 resources.qrc 编译成 StyleLab 可执行程序；
# 3. 让 AUTORCC 自动把 style.qss 打进程序资源，运行期通过 :/style.qss 访问。
# ============================================================

# CMake 最低版本要求。
# Qt 6 推荐 3.16+，这里用 3.19 以配合 qt_standard_project_setup / qt_add_executable。
cmake_minimum_required(VERSION 3.19)

# 定义项目名称与启用的语言。
# 项目名 StyleLab 也会作为默认的目标名参考。
# LANGUAGES CXX 表示这是一个 C++ 项目，不启用 C/Fortran 等语言。
project(StyleLab LANGUAGES CXX)

# 显式开启 AUTORCC。
# AUTORCC 会扫描目标源文件列表里的 .qrc 文件，
# 自动调用 Qt 的 rcc 工具生成 qrc_resources.cpp，并编译链接进最终可执行程序。
# 这是运行时能用 ":/style.qss" 访问资源的前提。
# 即使 qt_standard_project_setup() 通常会开启它，这里显式写出更稳妥，
# 也能避免部分构建缓存/套件配置下资源没有被编译，导致 Failed to load :/style.qss。
set(CMAKE_AUTORCC ON)

# 查找 Qt 6，最低版本 6.5。
# REQUIRED：找不到 Qt 时直接报错停止，而不是继续生成一个坏构建。
# COMPONENTS Core Widgets：
# - Core：QObject、QString、QFile、事件循环等基础能力；
# - Widgets：QWidget、QPushButton、QVBoxLayout、QPainter 等界面与自绘能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：
# 配置 AUTOMOC / AUTOUIC / AUTORCC、平台相关设置、编译选项等。
# 本实验没有 Q_OBJECT 和 .ui，但保留标准初始化是 Qt 6 工程惯例。
qt_standard_project_setup()

# 定义可执行程序目标 StyleLab。
# 参数说明：
# - WIN32：Windows 下按 GUI 程序链接（不弹控制台窗口；调试时可留意 qDebug 输出位置）；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：主程序源文件；
# - resources.qrc：Qt 资源清单，必须列在目标源文件列表里，
#   AUTORCC 才会扫描它并生成资源代码。
# 注意：style.qss 不需要单独列在这里，它由 resources.qrc 引用并打包。
qt_add_executable(StyleLab
    WIN32 MACOSX_BUNDLE
    main.cpp
    resources.qrc
)

# 链接 Qt 模块到 StyleLab 目标。
# PRIVATE：表示这些依赖只供 StyleLab 自身使用，不向外传播；
# Qt::Core 与 Qt::Widgets 提供头文件路径、库路径和最终链接库。
target_link_libraries(StyleLab PRIVATE
    Qt::Core
    Qt::Widgets
)

# ============================================================
# 备选方案（可选，不需要时保持注释即可）：
# 如果不使用 resources.qrc + AUTORCC，也可以显式用 qt_add_resources：
# 直接把 style.qss 嵌入目标，等价于访问路径 :/style.qss。
#
# qt_add_resources(StyleLab "resources"
#     PREFIX "/"
#     FILES
#         style.qss
# )
#
# 使用该方案时，qt_add_executable 里就不需要再列 resources.qrc。
# ============================================================
```

**`resources.qrc`**

```xml
<RCC>
    <!-- prefix="/" 表示资源根路径为 :/ -->
    <!-- style.qss 位于 qrc 同目录，因此可通过 ":/style.qss" 访问 -->
    <qresource prefix="/">
        <file>style.qss</file>
    </qresource>
</RCC>
```

**`style.qss`**

```css
/* 普通按钮样式：绿色背景、白字、圆角 */
QPushButton {
    background-color: #4CAF50;
    color: white;
    border-radius: 8px;
    padding: 8px 16px;
    font-size: 14px;
}

/* 鼠标悬停伪状态：稍亮一点的绿色 */
QPushButton:hover {
    background-color: #45a049;
}

/* 鼠标按下伪状态：稍暗的绿色 */
QPushButton:pressed {
    background-color: #3d8b40;
}
```

**`main.cpp`**

```cpp
#include <QApplication>   // 应用对象，负责事件循环
#include <QWidget>        // 控件基类
#include <QVBoxLayout>    // 垂直布局
#include <QPushButton>    // 按钮
#include <QPainter>       // QPainter 自绘
#include <QFile>          // 读取 qrc 中的 style.qss
#include <QString>        // 字符串
#include <QColor>         // 颜色
#include <QRectF>         // 浮点矩形，用于绘制圆形区域
#include <QPointF>        // 浮点坐标
#include <QSize>          // sizeHint 返回尺寸
#include <QSizePolicy>    // 尺寸策略
#include <QtGlobal>       // qWarning

// ============================================================
// 自定义 LED 指示灯控件 LedIndicator：用 QPainter 在 paintEvent 中自绘圆形指示灯
//
// 要点：
// 1. 本类没有自定义信号与槽，因此不需要 Q_OBJECT；
// 2. toggle() 是普通成员函数，也可以直接作为新式 connect 的槽；
// 3. 重写 sizeHint() 并设置最小尺寸，避免在布局中被压扁；
// 4. 绘制时取内切正方形，保证控件非正方形时仍然画正圆。
// ============================================================
class LedIndicator : public QWidget {
public:
    explicit LedIndicator(QWidget *parent = nullptr)
        : QWidget(parent), m_on(false) {
        // 防止在布局中被压到过小。
        setMinimumSize(80, 80);

        // 水平/垂直都允许扩展，占据剩余空间。
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    // 设置开关状态；只有状态变化时才请求重绘。
    void setOn(bool on) {
        if (m_on == on) {
            return;
        }
        m_on = on;
        update();   // 投递 QPaintEvent，由事件循环触发 paintEvent
    }

    bool isOn() const {
        return m_on;
    }

    // 翻转状态，供按钮点击直接连接。
    void toggle() {
        setOn(!m_on);
    }

    // 给布局管理器提供首选尺寸。
    QSize sizeHint() const override {
        return QSize(140, 140);
    }

protected:
    // 所有 QPainter 绘制都放在 paintEvent 中。
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);

        // 抗锯齿，让圆形边缘平滑。
        p.setRenderHint(QPainter::Antialiasing);

        // 留出 10px 边距
        QRectF r = rect().adjusted(10, 10, -10, -10);

        // 尺寸过小时直接返回，避免绘制无效矩形。
        if (r.width() <= 0 || r.height() <= 0) {
            return;
        }

        // 取 r 的内切正方形，保证无论控件宽高如何都画正圆。
        const qreal side = qMin(r.width(), r.height());
        const QPointF center = r.center();

        QRectF circleRect(center.x() - side / 2.0,
                          center.y() - side / 2.0,
                          side,
                          side);

        p.setPen(Qt::NoPen);
        p.setBrush(m_on ? QColor(0, 200, 0)      // 开：绿色
                        : QColor(200, 200, 200)); // 关：灰色
        p.drawEllipse(circleRect);
    }

private:
    bool m_on;   // 当前 LED 开关状态
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 1. 从 .qrc 资源加载 QSS 样式表。
    QFile qss(":/style.qss");
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
        // 按 UTF-8 转 QString 后设置到应用。
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
    } else {
        // 资源路径错误时给出提示，避免样式静默失效。
        qWarning("Failed to load :/style.qss");
    }

    // 2. 创建窗口和垂直布局。
    // window 是栈对象，子控件由对象树自动管理。
    QWidget window;
    auto *layout = new QVBoxLayout(&window);

    auto *led = new LedIndicator(&window);
    auto *btn = new QPushButton("Toggle LED", &window);

    layout->addWidget(led);
    layout->addWidget(btn);

    // 3. 按钮点击直接连接 LedIndicator::toggle()：
    // 用 led 作为 context：led 销毁时连接自动断开；
    // 函数指针语法可编译期检查签名，普通成员函数也可作为槽。
    QObject::connect(btn, &QPushButton::clicked,
                     led, &LedIndicator::toggle);

    window.resize(240, 300);
    window.show();

    return app.exec();
}
```

**运行现象**

- 按钮显示 QSS 定义的绿色圆角样式，悬停/按下颜色变化；

- LED 始终显示为正圆，不会因为窗口拉宽拉高变成椭圆；

- 点击按钮，LED 在灰色/绿色之间切换；

- `resources.qrc` + `AUTORCC` 正常加载 `style.qss`；

- 关闭窗口正常退出，无崩溃、无泄漏。

### 7.5 工程规范与避坑

- QSS 管外观，不替代布局；
- 修改 `.qrc` 后需触发重新构建；
- `paintEvent` 内避免耗时逻辑，可局部 `update(rect)` 减少重绘；
- 资源路径统一用 `:/`，不要硬编码外部绝对路径。

---

## 八、阶段学习节奏、综合实战与硬验收

### 8.1 建议学习节奏（约 2～3 周）

| 时间        | 内容                       | 对应实验/产出         |
| --------- | ------------------------ | --------------- |
| 第 1–3 天   | 对象树、QPointer、deleteLater | 实验 1 + 父子释放实验   |
| 第 4–7 天   | 信号槽、连接类型、Lambda context  | 实验 2            |
| 第 8–11 天  | 事件循环、重写事件、事件过滤器、QTimer   | 实验 3 + 画线小控件    |
| 第 12–15 天 | 窗口体系、布局、菜单工具栏、对话框        | 实验 4            |
| 第 16–18 天 | QSS、`.qrc`、`QPainter` 自绘 | 实验 5            |
| 第 19–21 天 | 综合项目 V1→V2 与验收           | 画板/计算器/番茄钟/桌面宠物 |

### 8.2 推荐综合项目（任选其一）

- **简易像素画板**：自定义画布 + 鼠标事件画线 + 颜色/粗细工具 + 保存 PNG + 撤销重做；
- **计算器**：网格布局 + 信号槽 + 键盘事件/过滤器 + 状态管理 + QSS；
- **番茄钟/桌面宠物**：`QTimer` 驱动 + 自绘圆环或透明无边框窗口 + 托盘/菜单。

### 8.3 本层硬验收清单

- [ ] 能解释对象树释放规则，说清栈对象挂 parent 为何崩溃；
- [ ] 槽内销毁自身会用 `deleteLater()`；
- [ ] 能说清 `Q_OBJECT`/MOC 与信号槽的关系；
- [ ] 会用函数指针语法与带 context 的 Lambda 连接；
- [ ] 能解释各 `ConnectionType` 的线程语义；
- [ ] 能说清事件循环分发链路，能重写鼠标/键盘/绘制事件；
- [ ] 会用事件过滤器并正确返回 `true/false`；
- [ ] 能用布局写出自适应界面，不滥用 `setGeometry`；
- [ ] 会用 `QAction` 组织菜单/工具栏，区分 `exec()` 与 `show()`；
- [ ] 会用 QSS、`.qrc` 资源，能重写 `paintEvent` 自绘；
- [ ] 独立完成一个带菜单、布局、文件读写、信号槽交互的小工具，关闭无崩溃无泄漏。

### 8.4 本层常见反模式

- 栈对象设置 `QObject` parent；
- 带 parent 的堆对象手动 `delete`；
- 槽内直接 `delete this`；
- Lambda 连接不传 context，导致接收者销毁后悬空；
- 同线程使用 `BlockingQueuedConnection`；
- 主线程执行耗时操作或用 `processEvents()` 强行续命；
- `paintEvent` 中做耗时计算或弹复杂窗口；
- 滥用 `setGeometry` 导致缩放错乱；
- 手改构建目录生成的 `ui_xxx.h` 或忘记把新文件/`.qrc` 加入 CMake 目标。

# CMake 理解：从单文件到多目标分层

> 类型：专题文档 ｜ 适用版本：Qt 6.x（C++17） ｜ 关联：第四层「CMake 工程化」、辅助文档《CMake 构建图》 ｜ 用途：用生活类比理解多目标分层

> **核心思想：不要把全部代码塞进一个大锅里煮；把“干活的核心逻辑”和“给人看的界面”拆成两个独立的包，让 CMake 管清楚谁依赖谁。**

本文按“生活类比 → 规范概念 → 前后对比 → 完整可运行示例 → 怎么验证 → 避坑”的顺序展开。

## 一、先不用术语：为什么不能全塞一个文件里？

初学时通常这样写：

```text
MyApp/
├── CMakeLists.txt
└── main.cpp   ← 窗口、按钮、算法、文件读写全写里面
```

刚开始没问题，但项目一大就会变成：

- `main.cpp` 或 `MainWindow.cpp` 几千行，改一个算法要在一堆界面代码里找；
- 算法和 `QWidget` 缠在一起，想单独测一下计算对不对，必须先弹窗口；
- 以后想把 Widgets 界面换成 QML，发现业务代码里到处是 `QPushButton`，根本拆不动；
- 多人协作时，前端改界面、后端改逻辑，全在同一个文件里冲突。

**生活类比**：

- 全部塞一个文件 = 一家只有一间屋的小摊，炒菜、收银、打扫都在同一张桌子上，人一多就乱；
- 多目标分层 = **中央厨房（核心逻辑）+ 门店前台（界面）**：
  - 中央厨房只负责做酱料、配菜，不管门店装修；
  - 门店负责接待、摆盘、收银；
  - 门店从中央厨房拿半成品，但中央厨房绝不反过来依赖门店。

---

## 二、三个必须认识的人话翻译

### 2.1 Target（目标）：一个要产出的“包”

在 CMake 里，每定义一个 target，最后都会生成一个具体产物：

| 写法                                    | 产物                    | 类比                |
| ------------------------------------- | --------------------- | ----------------- |
| `qt_add_executable(app_ui ...)`       | `.exe` / `.app` 可执行程序 | 门店，最终给客人用         |
| `qt_add_library(app_core STATIC ...)` | 静态库 `.lib` / `.a`     | 中央厨房配方包，编译时直接打进程序 |
| `qt_add_library(xxx SHARED ...)`      | 动态库 `.dll` / `.so`    | 可单独替换的模块          |

### 2.2 `target_link_libraries`：“谁用谁的包”

```cmake
target_link_libraries(app_ui PRIVATE app_core Qt::Widgets)
```

大白话：**门店程序 `app_ui` 要使用中央厨房 `app_core` 的配方，也要用 Qt 的界面模块 `Qt::Widgets`。**

它不只是“链接一下”，还会自动把以下信息传给目标，无需手写一堆 `include_directories`：

- 头文件搜索路径；
- 编译宏定义；
- Qt 模块依赖。

### 2.3 `PRIVATE` / `PUBLIC`：依赖是否外传

| 关键字         | 自己用吗 | 下游能用吗 | 人话                    |
| ----------- | ---- | ----- | --------------------- |
| `PRIVATE`   | 能    | 不能    | 只自己内部用，不往外传           |
| `PUBLIC`    | 能    | 能     | 自己用，而且公开头文件暴露了它，下游也需要 |
| `INTERFACE` | 自己不用 | 下游用   | 纯头文件/编译选项包，常见于接口库     |

举例：

- `app_core` 的公开头文件里用了 `QString`、`QObject`，这些来自 `Qt::Core`，所以写 `PUBLIC Qt::Core`，下游 `app_ui` 也能直接用；
- `app_ui` 自己用 `Qt::Widgets`，不需要再传给谁，所以写 `PRIVATE Qt::Widgets`。

---

## 三、错误分层 vs 正确分层（一张图看懂）

### 3.1 错误做法：一个目标包打天下

```text
app_ui（唯一可执行）
 ├── main.cpp
 ├── mainwindow.cpp       ← 界面 + 业务 + 网络 + 多线程全在这里
 └── CMakeLists.txt       ← 只链接 Qt::Widgets
```

问题：

- 业务代码里混着 `#include <QWidget>`；
- 想单独测试算法，必须启动整个界面；
- 以后换 QML，全得重写。

### 3.2 正确做法：核心库 + 界面程序

```text
app_core（STATIC 静态库，只依赖 Qt::Core）
   ▲
   │ 允许依赖（单向）
   │
app_ui（EXECUTABLE，依赖 app_core + Qt::Widgets）
```

两条核心规则：

1. **单向依赖**：`app_ui` 可以用 `app_core`，`app_core` 绝不能反过来依赖 `app_ui`；
2. **核心不碰界面**：`app_core` 不链接 `Qt::Widgets`，头文件里不能 `#include <QWidget>`。

带来的好处：

- 核心逻辑可以单独写控制台程序测试；
- 改界面不动核心算法；
- 以后把 `app_ui` 换成 QML 界面，`app_core` 原样复用；
- CMake 在编译期强制守住边界，不是靠自觉。

---

## 四、动手拆一个最小项目（完整可运行）

目标：做一个“点击按钮，计算 1..N 的和并显示”的小程序，但把**计算逻辑**拆进 `app_core`，**界面**留在 `app_ui`。

### 4.1 完整代码

**文件结构**

```text
LayeredSumLab/
├── CMakeLists.txt
├── core/
│   ├── CMakeLists.txt
│   ├── sumengine.h
│   └── sumengine.cpp
└── ui/
    ├── CMakeLists.txt
    └── main.cpp
```

**1. 根目录 `CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.19)
project(LayeredSumLab LANGUAGES CXX)

# 顶层统一查找 Qt 6；子目录直接复用找好的目标
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# 开启 AUTOMOC/AUTOUIC/AUTORCC 等 Qt 标准设置
qt_standard_project_setup()

# 先加核心库目录，再加界面目录
add_subdirectory(core)
add_subdirectory(ui)
```

**2. `core/CMakeLists.txt`**

```cmake
# 定义核心静态库：只放业务/计算逻辑
qt_add_library(app_core STATIC
    sumengine.h
    sumengine.cpp
)

# 关键约束：核心库只依赖 Qt::Core，绝不链接 Qt::Widgets
target_link_libraries(app_core PUBLIC
    Qt::Core
)

# 把 core 目录暴露给下游，方便 app_ui include "sumengine.h"
target_include_directories(app_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
```

**3. `core/sumengine.h`**

```cpp
#pragma once
#include <QObject>

// 纯核心逻辑对象：继承 QObject 只为发信号，不依赖任何界面
class SumEngine : public QObject {
    Q_OBJECT
public:
    explicit SumEngine(QObject *parent = nullptr) : QObject(parent) {}

public slots:
    // 计算 1+2+...+n，并发出结果信号
    void calculate(int n);

signals:
    // 计算完成信号，参数是结果
    void resultReady(int sum);
};
```

**4. `core/sumengine.cpp`**

```cpp
#include "sumengine.h"

void SumEngine::calculate(int n)
{
    int sum = 0;
    for (int i = 1; i <= n; ++i) {
        sum += i;
    }
    // 把结果通过信号发出去，界面层自己决定怎么显示
    emit resultReady(sum);
}
```

**5. `ui/CMakeLists.txt`**

```cmake
# 定义界面可执行程序：只负责窗口、按钮、显示
qt_add_executable(app_ui
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# UI 层链接核心库和 Qt Widgets
# PRIVATE：这些依赖只给 app_ui 自己用，不向外传递
target_link_libraries(app_ui PRIVATE
    app_core
    Qt::Widgets
)
```

**6. `ui/main.cpp`**

```cpp
#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include "sumengine.h"   // 来自 app_core，因为前面 PUBLIC include 路径

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    QWidget window;
    window.setWindowTitle("CMake 分层演示");

    auto *layout = new QVBoxLayout(&window);
    auto *label  = new QLabel("尚未计算", &window);
    auto *button = new QPushButton("计算 1..20 的和", &window);

    layout->addWidget(label);
    layout->addWidget(button);

    // 创建核心逻辑对象（它只依赖 Qt::Core，不认识任何界面）
    SumEngine engine;

    // 核心发结果信号 -> 界面更新文字
    QObject::connect(&engine, &SumEngine::resultReady,
                     &window, [label](int sum) {
                         label->setText(QString("结果是：%1").arg(sum));
                     });

    // 按钮点击 -> 调用核心计算槽
    QObject::connect(button, &QPushButton::clicked,
                     &window, [&engine]() {
                         engine.calculate(20);
                     });

    window.resize(300, 160);
    window.show();
    return app.exec();
}
```

---

## 五、怎么验证“分层真的生效了”？

### 5.1 项目结构能正常构建

在 Qt Creator 打开根 `CMakeLists.txt`，构建时应能看到两个目标：

- `app_core`（静态库）
- `app_ui`（可执行程序）

### 5.2 核心库不依赖 Widgets

把下面这行临时加到 `core/sumengine.h`：

```cpp
#include <QWidget>
```

重新构建时会报错找不到 `QWidget`（因为 `app_core` 没链接 `Qt::Widgets`）；删掉这行，恢复构建正常。这就是 **CMake 在编译期强制守边界**。

### 5.3 核心库可脱离界面独立测试

在 `core/` 下加一个极简控制台测试（可选，不改也能理解）：

```cpp
// core/selftest.cpp
#include <QCoreApplication>
#include <QDebug>
#include "sumengine.h"

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    SumEngine e;
    QObject::connect(&e, &SumEngine::resultReady, [](int s){
        qDebug() << "核心库独立测试结果:" << s;
        QCoreApplication::quit();
    });
    e.calculate(20);
    return app.exec();
}
```

在 `core/CMakeLists.txt` 追加：

```cmake
qt_add_executable(core_selftest selftest.cpp)
target_link_libraries(core_selftest PRIVATE app_core)
```

它不链接 `Qt::Widgets` 也能跑，证明核心逻辑和界面彻底解耦。

---

## 六、这对以后学习/工作有什么用？

| 好处          | 具体表现                                    |
| ----------- | --------------------------------------- |
| 能单独测核心      | 不用弹窗口，写控制台/单元测试直接验证算法                   |
| 改界面不怕动坏逻辑   | 把按钮样式、布局全重写，`app_core` 一行不改             |
| 以后换 QML 很轻松 | 保留 `app_core`，把 `app_ui` 换成 QML 可执行目标即可 |
| 多人协作清楚      | 界面开发者改 `ui/`，核心逻辑开发者改 `core/`，冲突少     |
| 架构边界用工具强制   | 不是靠“口头约定”，而是 CMake 依赖图说了算               |

---

## 七、常见错误与避坑

1. **在 `core` 里 include `QWidget` 或链接 `Qt::Widgets`**：分层立刻被破坏，以后没法独立测试和迁移 QML。
2. **忘记把带 `Q_OBJECT` 的头文件加进目标源列表**：例如 `sumengine.h` 没写进 `qt_add_library(app_core STATIC ...)`，AUTOMOC 扫不到，信号槽会失效。规范：**带 `Q_OBJECT` 的头文件必须出现在对应目标的源文件列表里。**
3. **`PUBLIC` / `PRIVATE` 乱写**：`app_core` 若写 `PUBLIC Qt::Widgets`，界面依赖会污染下游；实现细节里的依赖尽量 `PRIVATE`，公开头文件暴露的依赖才用 `PUBLIC`。
4. **改完 `CMakeLists.txt` 后没重新配置**：Qt Creator 一般会自动触发；异常时清理构建目录或删除 `CMakeCache.txt` 重来。
5. **硬编码 Qt 路径**：不要写死 `C:/Qt/...`，让 Kit 或 `CMAKE_PREFIX_PATH` 提供。

---

## 八、一句话总结

**多目标分层 = 用 CMake 把“中央厨房（`app_core` 静态库，只依赖 `Qt::Core`）”和“门店前台（`app_ui` 可执行，依赖 `app_core` + `Qt::Widgets`）”拆开，并且用 `target_link_libraries` 把单向依赖写死。**

这样代码不再是一锅粥：核心能独立测试，界面能随意修改，以后换 QML 也不用推倒重来。

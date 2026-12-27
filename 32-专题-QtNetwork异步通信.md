# Qt Network 异步通信

> 类型：专题文档 ｜ 适用版本：Qt 6.x（C++17） ｜ 关联：第三层「网络基础（Qt Network）」、专题《事件驱动模型》 ｜ 用途：理解异步 HTTP 请求、生命周期、错误、超时与离线兜底

本文兼顾**规范定义**与**通俗理解**：每个概念先给标准定义，再用生活化语言解释；代码注释、执行过程与验证结果一并展开。

## 一、核心概念：什么是异步通信？

### 1.1 规范定义

**同步 I/O**：调用线程发起 I/O 请求后，必须等待操作完成或失败才能继续执行后续代码，期间线程被阻塞。

**异步 I/O**：调用发起后立即返回，实际 I/O 在后台由事件循环或 I/O 机制推进；操作完成、进度变化或发生错误时，通过信号/回调通知调用方。

在 Qt 中，`QNetworkAccessManager` 的 HTTP(S) 请求属于**事件循环驱动的异步 I/O**：

- 请求发出后立即返回 `QNetworkReply*`；
- 网络收发由底层 socket 与事件循环协作推进；
- 完成时发射 `finished` 等信号，调用方在槽中处理结果；
- 调用线程（通常是 GUI 主线程）不被阻塞，界面可继续响应。

### 1.2 通俗理解

把网络请求想成在餐厅点餐：

- **同步（错误直觉）**：点完菜站在出餐口死等，整家店没人管，客人进不来、桌面不收拾——对应界面冻结。
- **异步（Qt 的做法）**：点完菜拿号码牌回座位；菜好了服务员按铃通知；再去取餐，吃完把餐盘收走。对应代码：
  - `manager->get(req)`：点餐拿号码牌，**立即返回**；
  - `QNetworkReply*`：号码牌与取餐凭证；
  - `finished` 信号：铃响了；
  - `reply->deleteLater()`：吃完收餐盘，避免泄漏。

---

## 二、为什么 GUI 必须异步？

### 2.1 规范说明

GUI 程序的点击、重绘、定时器、排队槽调用都由**主线程事件循环**分发。任何同步阻塞操作（死循环、`sleep`、同步网络等待）都会阻塞事件循环，导致：

1. 窗口无响应、不重绘；
2. 用户输入无法处理；
3. 定时器/动画停摆；
4. 模态或局部事件循环重入时状态易错乱。

### 2.2 通俗理解

主线程事件循环是店里的“总服务台叫号系统”。如果服务员自己跑去后厨站着等一道菜，总台就没人叫号，所有顾客的单子全卡住。网络可能几十毫秒，也可能几秒超时，绝不能让主线程去等。

---

## 三、核心类与职责关系

| 类                       | 规范职责                                                        | 通俗类比        |
| ----------------------- | ----------------------------------------------------------- | ----------- |
| `QNetworkAccessManager` | 管理网络请求、连接池、代理、缓存、Cookie；`get/post` 发起请求并返回 `QNetworkReply*` | 快递站前台/餐厅点餐台 |
| `QNetworkRequest`       | 描述单次请求的 URL、请求头、超时等属性                                       | 快递单/点菜单     |
| `QNetworkReply`         | 继承 `QIODevice` 与 `QObject`；提供响应数据读取接口与进度、错误、完成信号            | 号码牌 + 外卖盒   |
| `QUrl` / `QUrlQuery`    | 构造与编码 URL、查询参数                                              | 地址与附加说明     |

### 3.1 关键对象关系

```text
QNetworkRequest（配置单：URL、Header、超时） ──┐
                                              ├──> manager.get(req) / post(req, payload)
（可选）payload（请求体） ────────────────────┘        │ 立即返回
                                                       ▼
                                    QNetworkReply*（号码牌；QIODevice + QObject）
                                                       │ 后台异步收发（事件循环驱动）
                                                       ▼
                            信号：readyRead / downloadProgress / errorOccurred / finished
                                                       │
                                                       ▼
                      槽函数：检查错误 → 读数据 → 解析 → 更新界面 → reply->deleteLater()
```

其中 `manager` 为 `QNetworkAccessManager`（总管，通常一个窗口复用一个）；`QNetworkRequest` 与可选的 `payload` 是**入参**，`QNetworkReply*` 是**返回值**。

### 3.2 必须记住的三条规则

1. **一个 `QNetworkAccessManager` 通常复用一个实例**，不必每次请求新建。
2. **`get()/post()` 立即返回 `QNetworkReply*`**，此时数据尚未到达，不要立刻读。
3. **`QNetworkReply*` 归调用者管理**，处理完成后必须调用 `deleteLater()`。

---

## 四、一次请求的完整生命周期

### 4.1 规范流程

1. 构造 `QNetworkRequest`，设置 URL、Header、传输超时；
2. 调用 `manager->get(req)` 或 `post(req, payload)`，立即得到 `QNetworkReply*`；
3. 将 Reply 的 `finished`（以及按需 `downloadProgress`、`readyRead`、`errorOccurred`）连接到槽或 Lambda；
4. 主事件循环继续运行，底层异步推进 I/O；
5. 请求结束时 `finished` 触发；在槽中：
   - 读取 `reply->readAll()`；
   - 检查 `reply->error()` 与 HTTP 状态码；
   - 解析数据、更新界面；
   - 调用 `reply->deleteLater()`。

### 4.2 通俗理解

把一次网络请求拆成“寄快递”的四个动作：

1. **填快递单**：`QNetworkRequest` 写清寄到哪（URL）、带什么头、超时多久；
2. **交给前台发出去**：用 `get/post` 发出请求，立刻拿到号码牌（`QNetworkReply*`），并说好“铃响后由谁处理”（连接 `finished`）；
3. **回座位继续干活**：事件循环照常运转，不站着等包裹；
4. **铃响拆包**：`finished` 触发后，用 `readAll()` 拆包、检查是否破损（`error()` 与 HTTP 状态码）、使用内容（解析 JSON / 刷新界面），最后丢掉包装（`deleteLater()`）。

### 4.3 信号选择速查

| 场景                  | 推荐信号/接口                            | 说明                        |
| ------------------- | ---------------------------------- | ------------------------- |
| 小数据（JSON 接口）统一收完再处理 | 只连 `finished`                      | 槽内 `readAll()`，最常用        |
| 大文件流式读取             | 连 `readyRead` + `downloadProgress` | 边到边写盘，避免一次占内存             |
| 需要单独感知错误            | 可额外连 `errorOccurred`               | 注意 `finished` 仍会触发，避免重复处理 |
| 取消请求                | 保存 Reply，调 `abort()`               | 会触发 `finished`，错误类型为取消    |

---

## 五、实验一：最小异步请求 + 心跳验证（控制台）

### 5.1 实验目的

验证三点：

1. `manager.get(req)` 立即返回，不阻塞；
2. 请求期间主事件循环正常运转（心跳持续打印）；
3. 无论成功失败，`finished` 都会触发，且可安全读取并释放 Reply。

### 5.2 文件结构

```text
NetAsyncBasic/
├── CMakeLists.txt
└── main.cpp
```

### 5.3 完整代码

实验一由两份文件组成。

**1. `CMakeLists.txt`**

```cmake
# ============================================================
# NetworkLab-02 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Network 模块（控制台程序，不需要 Widgets）；
# 2. 把 main.cpp 编译成 NetworkLab-02 控制台可执行程序；
# 3. 保留 Qt 6 标准初始化，方便扩展。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名称与语言：纯 C++ 控制台程序。
project(NetworkLab-02 LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），只需要 Core 和 Network：
# - Core：QCoreApplication、QTimer、事件循环、QDebug 等；
# - Network：QNetworkAccessManager、QNetworkRequest、QNetworkReply 等。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network)

# Qt 6 标准项目初始化：开启 AUTOMOC/AUTOUIC/AUTORCC 等。
qt_standard_project_setup()

# 定义可执行程序目标。
# 注意：不写 WIN32 / MACOSX_BUNDLE，保持为控制台程序，
# 方便在终端 / Qt Creator 应用程序输出里查看 qDebug。
qt_add_executable(NetworkLab-02
    main.cpp
)

# 链接 Qt 模块
target_link_libraries(NetworkLab-02 PRIVATE
    Qt::Core
    Qt::Network
)
```

**2. `main.cpp`**

```cpp
#include <QCoreApplication>       // 控制台应用对象与事件循环
#include <QNetworkAccessManager>  // 网络请求总管
#include <QNetworkRequest>        // 请求配置（URL、头、超时）
#include <QNetworkReply>          // 响应对象（继承 QIODevice 和 QObject）
#include <QUrl>                   // URL 类型
#include <QTimer>                 // 心跳定时器
#include <QDebug>                 // qDebug / qWarning 日志
#include <QByteArray>             // 响应字节数组
#include <QString>                // 字符串
#include <QVariant>               // attribute() 返回值类型

// ============================================================
// NetworkLab-02 的程序入口：控制台异步网络请求与心跳定时器演示
//
// 要点：
// 1. 请求发出后 main 继续运行，心跳定时器证明事件循环没有被阻塞。
// 2. finished 信号覆盖成功、失败、超时与取消四种收尾路径。
// ============================================================

int main(int argc, char *argv[]) {
    // 1. 创建 QCoreApplication：
    // 控制台程序也有事件循环，异步网络、定时器都依赖它运转。
    QCoreApplication app(argc, argv);

    // 2. 创建网络管理器（栈对象，生命周期覆盖整个 main）。
    // 实际项目中通常作为窗口/类的成员长期复用，
    // 因为 QNetworkAccessManager 内部会管理连接池和 cookie 等。
    QNetworkAccessManager manager;

    // 3. 心跳定时器：每 200ms 打印一次。
    // 目的：证明网络请求发出后函数立即返回，
    // 等待响应期间事件循环仍在运行，没有被阻塞。
    QTimer heartbeat;
    QObject::connect(&heartbeat, &QTimer::timeout, []() {
        qDebug() << "[心跳] 事件循环仍在运行...";
    });
    heartbeat.start(200);

    // 4. 构造请求：
    // 使用公开占位 JSON 接口，返回单个 todo 对象。
    QNetworkRequest req(QUrl("https://jsonplaceholder.typicode.com/todos/1"));

    // GET 请求没有请求体，设置 Accept 头表示期望 JSON 响应；
    // 比设置 Content-Type 更符合 HTTP 语义。
    req.setRawHeader("Accept", "application/json");

    // 传输超时：5 秒内未完成则视为超时。
    // Qt 5.15+ / Qt 6 可用；超时后 finished 仍会触发，
    // error() 会返回超时相关错误。
    req.setTransferTimeout(5000);

    qDebug() << "[请求] 发起 GET，函数将立即返回...";

    // 5. 发起 GET：立即返回 QNetworkReply*，此时数据尚未到达。
    // reply 的 parent 会被设置为 manager，
    // 因此 manager 析构时会自动回收 reply；这里仍显式 deleteLater 是良好习惯。
    QNetworkReply *reply = manager.get(req);

    // 6. 连接 finished：无论成功、失败、超时、取消，最终都会触发。
    // 第三个参数 &app 是 context 上下文对象：
    // app 销毁时连接自动断开，避免悬空回调。
    QObject::connect(reply, &QNetworkReply::finished, &app, [reply]() {
        qDebug() << "[完成] finished 信号触发";

        // 读取响应体（字节数组）。
        // 必须在 deleteLater 之前读取，否则 reply 释放后无法访问。
        const QByteArray data = reply->readAll();
        qDebug() << "[数据] 长度:" << data.size()
                 << "前缀片段:" << data.left(120);

        // 读取 HTTP 状态码。
        // 若请求未到达 HTTP 层（DNS 失败、连接失败、TLS 失败、超时等），
        // 该属性通常无效，toInt() 得到 0。
        const int httpStatus = reply->attribute(
                                        QNetworkRequest::HttpStatusCodeAttribute)
                                   .toInt();

        // 判断传输层错误 + HTTP 业务状态：
        // - reply->error() != NoError 覆盖断网、超时、SSL 失败等；
        // - httpStatus >= 400 覆盖 HTTP 4xx/5xx。
        if (reply->error() != QNetworkReply::NoError || httpStatus >= 400) {
            qWarning() << "[失败] 网络错误:" << reply->errorString()
                << "HTTP 状态:" << httpStatus;
        } else {
            qDebug() << "[成功] HTTP 状态:" << httpStatus;
        }

        // 7. 释放 Reply，避免泄漏。
        // 因为 reply 的 parent 是 manager，实际上 manager 析构时也会兜底删除；
        // 但显式 deleteLater 更符合工程习惯。
        // 注意：这里紧接着 quit() 退出事件循环，延迟删除事件可能来不及执行，
        // 最终由 manager 析构清理，依然安全。
        reply->deleteLater();

        // 8. 演示结束，退出事件循环。
        QCoreApplication::quit();
    });

    // 9. 进入主事件循环。
    // 如果网络不可达，5 秒超时后 finished 也会触发并退出。
    return app.exec();
}
```

### 5.4 运行过程与验证结果

按网络状态分两种情形观察；输出片段均为控制台 / 应用程序输出。

**正常联网时**

终端 / 应用程序输出先打印：

```text
[请求] 发起 GET，函数将立即返回...
```

随后每隔 200ms 出现心跳（响应到达前）：

```text
[心跳] 事件循环仍在运行...
[心跳] 事件循环仍在运行...
...
```

收到响应后：

```text
[完成] finished 信号触发
[数据] 长度: 65 前缀片段: "{\n  \"userId\": 1,\n  \"id\": 1,\n  \"title\": \"delectus aut autem\",\n  \"completed\": false\n}"
[成功] HTTP 状态: 200
```

然后事件循环退出，程序正常结束。实际 `长度` 和 `前缀片段` 可能因接口返回内容略有变化，但大致一致。

**无网络 / 超时 / TLS 失败时**

心跳会持续打印约 5 秒，然后：

```text
[完成] finished 信号触发
[数据] 长度: 0 前缀片段: ""
[失败] 网络错误: "Operation canceled"  HTTP 状态: 0
```

或 DNS 失败：

```text
[失败] 网络错误: "Host jsonplaceholder.typicode.com not found"  HTTP 状态: 0
```

Windows 上如果缺少 OpenSSL 运行库，常见：

```text
[失败] 网络错误: "TLS initialization failed"  HTTP 状态: 0
```

无论哪种失败，程序都能正常退出，不会卡死。

**核心验证结论**

- `manager.get(req)` 立即返回，说明 GET 是异步非阻塞的；
- 心跳每 200ms 打印，证明等待网络期间事件循环仍在运行；
- `finished` 统一覆盖成功、失败、超时；
- `reply->deleteLater()` 主动释放 Reply，`manager` 父级回收仅作兜底，避免长期运行堆积内存；
- `httpStatus == 0` 通常表示未到达 HTTP 层；`HTTP 4xx/5xx` 才是到达 HTTP 层的业务错误。

---

## 六、生命周期、错误、超时与取消（规范 + 通俗）

### 6.1 谁负责释放 `QNetworkReply`？

- **规范**：`QNetworkAccessManager::get/post` 返回的 `QNetworkReply*` 由调用者负责在完成后调用 `deleteLater()`；Reply 的父对象通常是 Manager，但不应依赖 Manager 析构时才释放，否则长期运行会堆积内存。
- **通俗**：吃完外卖必须自己把盒子扔了，不能堆在桌上等餐厅打烊。

### 6.2 错误判断必须同时看什么？

- **规范**：`reply->error() != QNetworkReply::NoError` 表示传输层或协议层错误；HTTP 状态码通过 `QNetworkRequest::HttpStatusCodeAttribute` 获取。部分服务端 4xx/5xx 可能传输完成但业务失败，需同时检查 `httpStatus >= 400`。
- **通俗**：快递送到不代表东西没问题；要看外包装（网络错误）也要看签收单（HTTP 状态码）。

### 6.3 超时

- **规范**：`QNetworkRequest::setTransferTimeout(ms)` 设置传输超时；超时后 `finished` 触发，`error()` 为超时/取消类错误。
- **通俗**：给快递员一个最晚送达时间，超了就别等了，按失败处理。

### 6.4 取消

- **规范**：保存当前 `QNetworkReply*`（推荐用 `QPointer<QNetworkReply>` 防悬空），用户点取消时调用 `reply->abort()`；这会触发 `finished`，错误类型通常为 `QNetworkReply::OperationCanceledError`。
- **通俗**：用户喊“不要了”，便通知快递员退回；注意区分“用户主动不要”和“真出错了”。

### 6.5 并发请求

- **规范**：每个请求的 Reply 应单独管理，不要用一个成员变量覆盖多个并发 Reply；Lambda 中捕获各自的 `reply`，分别连接 `finished`。
- **通俗**：一次只拿一个号码牌容易丢单；多点几单就每单单独拿牌。

### 6.6 需要开线程做 HTTP 吗？

- **规范**：`QNetworkAccessManager` 基于事件循环异步 I/O，通常不需要为其单独创建 QThread；需要后台的是“响应后的重计算/大文件写盘/图片解码”等 CPU/磁盘密集任务。
- **通俗**：快递站自己会异步派送，不用再雇一个人蹲在门口等。

---

## 七、实验二：带界面、取消、超时、JSON 解析与离线兜底的完整示例

### 7.1 文件结构

```text
NetAsyncUiLab/
├── CMakeLists.txt
└── main.cpp
```

### 7.2 完整代码

实验二由两份文件组成。

**1. `CMakeLists.txt`**

```cmake
# ============================================================
# NetAsyncUiLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets / Network 三个模块；
# 2. 把 main.cpp 编译成 GUI 可执行程序；
# 3. 开启 AUTOMOC/AUTOUIC/AUTORCC 等 Qt 6 标准初始化（本实验的类没有 Q_OBJECT，仍保留这些设置）。
# ============================================================

# CMake 最低版本要求。
# Qt 6 推荐 3.16+，这里使用 3.19 以配合 qt_standard_project_setup / qt_add_executable。
cmake_minimum_required(VERSION 3.19)

# 定义项目名称与语言。
# LANGUAGES CXX 表示这是纯 C++ 项目。
project(NetAsyncUiLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要以下模块：
# - Core：QObject、QTimer、QString、事件循环、QJson 等基础能力；
# - Widgets：QWidget、布局、按钮、标签、文本编辑框等界面控件；
# - Network：QNetworkAccessManager、QNetworkRequest、QNetworkReply、
#            QTcpServer、QTcpSocket 等网络能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

# Qt 6 标准项目初始化：
# 自动配置 AUTOMOC / AUTOUIC / AUTORCC、编译选项和平台相关设置。
qt_standard_project_setup()

# 定义可执行程序目标 NetAsyncUiLab。
# - WIN32：Windows 下按 GUI 程序链接（不弹控制台窗口）；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：唯一源文件。
qt_add_executable(NetAsyncUiLab
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块。
# PRIVATE 表示这些依赖只供 NetAsyncUiLab 自身使用，不向外传播。
target_link_libraries(NetAsyncUiLab PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Network
)
```

**2. `main.cpp`**

```cpp
#include <QApplication>                 // GUI 应用对象，负责启动主事件循环
#include <QWidget>                      // 所有界面控件的基类
#include <QVBoxLayout>                  // 垂直布局管理器
#include <QHBoxLayout>                  // 水平布局管理器
#include <QPushButton>                  // 按钮控件
#include <QLabel>                       // 状态标签、界面时钟标签
#include <QTextEdit>                    // 多行只读输出框
#include <QTimer>                       // 界面时钟定时器、本地慢速服务延迟定时器
#include <QTime>                        // 当前时间格式化
#include <QPointer>                     // 观察 QObject 生命周期，对象销毁后自动置空
#include <QNetworkAccessManager>        // 网络请求管理器（负责发出 GET 等请求）
#include <QNetworkRequest>              // 请求配置对象（URL、请求头、超时）
#include <QNetworkReply>                // 响应对象，继承 QIODevice 和 QObject
#include <QTcpServer>                   // 本地延迟 HTTP 服务器
#include <QTcpSocket>                   // 本地服务器接受的客户端连接套接字
#include <QHostAddress>                 // 主机地址枚举（LocalHost 回环地址）
#include <QAbstractSocket>              // 套接字状态枚举（ConnectedState 等）
#include <QJsonDocument>                // JSON 根文档
#include <QJsonObject>                  // JSON 对象
#include <QJsonArray>                   // JSON 数组
#include <QJsonValue>                   // JSON 值
#include <QJsonParseError>              // JSON 解析错误信息
#include <QUrl>                         // URL 类型
#include <QString>                      // 字符串
#include <QByteArray>                   // 字节数组
#include <QVariant>                     // QNetworkReply::attribute() 返回值类型
#include <QDebug>                       // qDebug / qWarning

// ============================================================
// NetAsyncUiLab 的程序入口：界面异步 HTTP 请求、真实取消与离线模拟数据演示
//
// 要点：
// 1. 内置 QTcpServer 延迟 3 秒响应，点击取消由 abort() 触发 OperationCanceledError。
// 2. 离线模拟只解析本地 JSON，不经过真实请求，也不会产生 QNetworkReply 的取消与完成信号。
// ============================================================

// ============================================================
// 主窗口：演示 Qt Network 异步请求 + 真实取消 + 本地慢速 HTTP 服务 + 离线 JSON
//
// 三个按钮职责清晰分离：
// 1. “在线获取 JSON（公网）”：
//    请求 jsonplaceholder.typicode.com，验证真实外网异步请求、成功/失败/TLS/超时；
// 2. “本地慢速请求(3s)”：
//    使用内置 QTcpServer 监听 127.0.0.1 随机端口，收到请求后故意延迟 3 秒，
//    再返回真实 HTTP 200 + JSON。点击“取消请求”时走的是真实的 QNetworkReply::abort()，
//    可稳定复现 OperationCanceledError 和收尾逻辑；
// 3. “离线模拟数据”：
//    完全不经过网络，直接解析内置 JSON，作为断网兜底。
//
// 设计动机：为什么不用 QTimer 假装慢速请求？
// 因为假定时器不会触发真实的 QNetworkReply::abort()/finished，
// 测不到 Qt Network 的取消错误码和 Reply 生命周期；
// 用本地慢速 HTTP 服务则全程走真实网络栈。
//
// 说明：
// 本类没有自定义信号，所有 connect 都使用新式函数指针/Lambda，
// 因此不需要 Q_OBJECT 和 moc 生成代码。
// ============================================================
class NetWindow : public QWidget {
public:
    explicit NetWindow(QWidget *parent = nullptr)
        : QWidget(parent) {
        setWindowTitle("Qt Network 异步演示（规范+通俗）");

        // 根布局：顶部按钮区 + 输出区 + 底部界面时钟。
        auto *root = new QVBoxLayout(this);

        // ------------------------------------------------------------
        // 顶部操作区：
        // 公网获取、本地慢速请求、取消、离线模拟、状态标签。
        // ------------------------------------------------------------
        auto *bar = new QHBoxLayout;

        m_fetchBtn     = new QPushButton("在线获取 JSON（公网）", this);
        m_slowLocalBtn = new QPushButton("本地慢速请求(3s)", this);
        m_cancelBtn    = new QPushButton("取消请求", this);
        m_mockBtn      = new QPushButton("离线模拟数据", this);
        m_status       = new QLabel("就绪", this);

        // 初始没有进行中的请求，取消按钮不可用。
        m_cancelBtn->setEnabled(false);

        bar->addWidget(m_fetchBtn);
        bar->addWidget(m_slowLocalBtn);
        bar->addWidget(m_cancelBtn);
        bar->addWidget(m_mockBtn);
        bar->addWidget(m_status, 1); // stretch=1，状态标签占据剩余宽度
        root->addLayout(bar);

        // ------------------------------------------------------------
        // 输出区域：只读文本框，显示 JSON 解析结果或错误信息
        // ------------------------------------------------------------
        m_output = new QTextEdit(this);
        m_output->setReadOnly(true);
        root->addWidget(m_output);

        // ------------------------------------------------------------
        // 界面时钟：每 100ms 刷新一次
        // 目的：证明网络等待或本地 3 秒慢速请求期间，
        // 主线程事件循环依然在运转，界面没有卡死。
        // ------------------------------------------------------------
        auto *clockLabel = new QLabel(this);
        root->addWidget(clockLabel);

        // 先设置一次初始时间，避免启动后前 100ms 标签为空。
        clockLabel->setText("界面时间：" +
                            QTime::currentTime().toString("hh:mm:ss.zzz"));

        auto *clockTimer = new QTimer(this);
        connect(clockTimer, &QTimer::timeout, this, [clockLabel]() {
            clockLabel->setText("界面时间：" +
                                QTime::currentTime().toString("hh:mm:ss.zzz"));
        });
        clockTimer->start(100);

        // ------------------------------------------------------------
        // 网络请求管理器：
        // 整个窗口生命周期复用一个实例，以 this 为 parent，
        // 窗口销毁时自动析构。
        // ------------------------------------------------------------
        m_manager = new QNetworkAccessManager(this);

        // ------------------------------------------------------------
        // 本地慢速 HTTP 服务器：
        // - 监听 127.0.0.1 的随机空闲端口（端口传 0 由系统分配）；
        // - 收到连接后延迟 3 秒再返回真实 HTTP 200 + JSON；
        // - 让“取消请求”操作的是真实 QNetworkReply，而不是假定时器。
        // ------------------------------------------------------------
        m_slowServer = new QTcpServer(this);
        connect(m_slowServer, &QTcpServer::newConnection,
                this, &NetWindow::onSlowServerNewConnection);

        // 监听失败时打印警告，方便排查端口/系统限制。
        if (!m_slowServer->listen(QHostAddress::LocalHost, 0)) {
            qWarning() << "本地慢速服务器监听失败:"
                       << m_slowServer->errorString();
        }

        // 按钮信号与槽连接
        connect(m_fetchBtn, &QPushButton::clicked,
                this, &NetWindow::startPublicRequest);
        connect(m_slowLocalBtn, &QPushButton::clicked,
                this, &NetWindow::startSlowLocalRequest);
        connect(m_cancelBtn, &QPushButton::clicked,
                this, &NetWindow::cancelRequest);
        connect(m_mockBtn, &QPushButton::clicked,
                this, &NetWindow::showMock);
    }

private:
    // ------------------------------------------------------------
    // 统一设置“是否有请求进行中”的按钮状态
    //
    // busy=true：
    //   - 禁用公网/本地慢速/离线按钮，避免并发请求或覆盖结果；
    //   - 启用取消按钮。
    // busy=false：
    //   - 恢复三个发起按钮；
    //   - 禁用取消按钮。
    // ------------------------------------------------------------
    void setBusy(bool busy) {
        m_fetchBtn->setEnabled(!busy);
        m_slowLocalBtn->setEnabled(!busy);
        m_mockBtn->setEnabled(!busy);
        m_cancelBtn->setEnabled(busy);
    }

    // ------------------------------------------------------------
    // 发起公网 JSON 请求
    // ------------------------------------------------------------
    void startPublicRequest() {
        startRequestWithUrl(
            QUrl("https://jsonplaceholder.typicode.com/todos"),
            QStringLiteral("公网请求中..."));
    }

    // ------------------------------------------------------------
    // 发起本地慢速请求
    // URL 指向本实验内置 QTcpServer 的 127.0.0.1 随机端口，
    // 服务端故意延迟 3 秒返回，提供稳定可取消窗口。
    // ------------------------------------------------------------
    void startSlowLocalRequest() {
        if (!m_slowServer || !m_slowServer->isListening()) {
            m_status->setText("本地慢速服务器未启动");
            return;
        }

        const QUrl url(
            QStringLiteral("http://127.0.0.1:%1/slow")
                .arg(m_slowServer->serverPort()));

        startRequestWithUrl(
            url,
            QStringLiteral("本地慢速请求中（3 秒内可取消）..."));
    }

    // ------------------------------------------------------------
    // 通用请求入口：
    // 公网请求和本地慢速请求都走这里，统一处理：
    // 1. 防止重复发起；
    // 2. 设置 Accept 头和 5 秒传输超时；
    // 3. 用 QPointer 观察 Reply 生命周期；
    // 4. 连接下载进度与 finished；
    // 5. 统一处理成功、HTTP 错误、传输错误、主动取消；
    // 6. 读取数据后 deleteLater 回收 Reply。
    // ------------------------------------------------------------
    void startRequestWithUrl(const QUrl &url, const QString &busyText) {
        // 已有未完成请求时不重复发起：
        // 否则会覆盖 m_reply 导致旧请求无法取消，也会产生多条并发结果。
        if (m_reply) {
            return;
        }

        // 1. 构造请求
        QNetworkRequest req(url);

        // GET 请求没有请求体，设置 Accept 头表示期望 JSON 响应；
        // 比设置 Content-Type 更符合 HTTP 语义。
        req.setRawHeader("Accept", "application/json");

        // 传输超时：5 秒内未完成则视为超时。
        // 本地慢速请求 3 秒返回，不会被该超时打断。
        req.setTransferTimeout(5000);

        // 2. 发起请求：立即返回 QNetworkReply*，此时数据尚未到达。
        // 用 QPointer 观察其生命周期，Reply 销毁后自动置空，避免野指针。
        m_reply = m_manager->get(req);
        QNetworkReply *reply = m_reply;

        // 3. 更新界面为“忙碌中”。
        setBusy(true);
        m_status->setText(busyText);

        // 4. 连接下载进度信号：
        // 小接口通常很快，但写法通用；
        // total <= 0 表示总大小未知（例如分块传输），此时不更新状态。
        connect(reply, &QNetworkReply::downloadProgress,
                this, [this](qint64 received, qint64 total) {
                    if (total > 0) {
                        // 多参数 arg(a, b) 替代链式 .arg().arg()，
                        // 避免额外临时字符串，也消除 clazy-qstring-arg 警告。
                        m_status->setText(
                            QString("下载中：%1 / %2").arg(received, total));
                    }
                });

        // 5. 统一在 finished 处理所有结束情况：
        // - 成功；
        // - HTTP 4xx/5xx；
        // - DNS/连接/TLS/超时错误；
        // - 用户点击取消触发 abort()。
        //
        // Lambda 捕获 reply 原始指针用于读取；
        // context 为 this：窗口销毁时连接自动断开，避免悬空调用。
        connect(reply, &QNetworkReply::finished, this,
                [this, reply]() {
                    // 恢复按钮状态
                    setBusy(false);

                    // 判断是否是用户主动取消：
                    // abort() 会触发 finished，错误类型为 OperationCanceledError。
                    const bool canceled =
                        (reply->error() == QNetworkReply::OperationCanceledError);

                    // 读取响应体：必须在 deleteLater 之前读取。
                    const QByteArray data = reply->readAll();

                    // 读取 HTTP 状态码：
                    // 若请求未到达 HTTP 层（DNS 失败、连接失败、TLS 失败、超时、取消），
                    // 该属性通常无效，toInt() 得到 0。
                    const int httpStatus = reply->attribute(
                                                    QNetworkRequest::HttpStatusCodeAttribute)
                                               .toInt();

                    // 判断错误：传输层错误 或 HTTP 4xx/5xx。
                    if (reply->error() != QNetworkReply::NoError ||
                        httpStatus >= 400) {
                        if (canceled) {
                            m_status->setText("已取消");
                            m_output->setPlainText("请求已被用户取消。");
                        } else {
                            m_status->setText("请求失败：" + reply->errorString());

                            // 多参数 arg(a, b, c) 替代链式 .arg().arg().arg()。
                            m_output->setPlainText(
                                QString("错误：%1\nHTTP 状态：%2\n响应片段：\n%3")
                                    .arg(reply->errorString(),
                                         QString::number(httpStatus),
                                         QString::fromUtf8(data.left(300))));
                        }
                    } else {
                        // 成功：解析 JSON 并显示；
                        // showParsedJson 内部会更新最终状态。
                        showParsedJson(data);
                    }

                    // 清理观察指针并释放 Reply。
                    // m_reply 是 QPointer，与 reply 比较后置空，避免悬空。
                    if (m_reply == reply) {
                        m_reply = nullptr;
                    }

                    // 必须回收 Reply，否则泄漏；
                    // 用 deleteLater 避免在信号回调中途直接 delete。
                    reply->deleteLater();
                });
    }

    // ------------------------------------------------------------
    // 本地慢速服务器收到新连接
    //
    // 实现细节：
    // 1. 取出 pending 的连接套接字；
    // 2. 读掉客户端发来的请求数据，避免接收缓冲区堆积；
    // 3. 客户端断开时自动 deleteLater 回收套接字；
    // 4. 用 QTimer::singleShot(3000, socket, ...) 延迟 3 秒写回响应：
    //    - 以 socket 为 context：若客户端提前 abort 导致 socket 销毁，
    //      定时器自动取消，不会访问悬空对象；
    //    - 再用 QPointer 二次防御；
    // 5. 写回标准 HTTP/1.1 200 响应，带 Content-Length 和 Connection: close。
    // ------------------------------------------------------------
    void onSlowServerNewConnection() {
        while (m_slowServer->hasPendingConnections()) {
            QTcpSocket *socket = m_slowServer->nextPendingConnection();

            // 读掉客户端请求数据（GET 请求头通常一次到达）。
            connect(socket, &QTcpSocket::readyRead, socket, [socket]() {
                socket->readAll();
            });

            // 客户端断开后回收套接字。
            connect(socket, &QTcpSocket::disconnected,
                    socket, &QObject::deleteLater);

            // 准备返回的 JSON 数据。
            const QByteArray payload = R"([
                {"id": 101, "title": "本地慢速任务 A", "completed": false},
                {"id": 102, "title": "本地慢速任务 B", "completed": true}
            ])";

            // 拼装完整 HTTP/1.1 响应。
            const QByteArray response =
                QByteArray("HTTP/1.1 200 OK\r\n"
                           "Content-Type: application/json; charset=utf-8\r\n"
                           "Content-Length: ") +
                QByteArray::number(static_cast<qlonglong>(payload.size())) +
                "\r\n"
                "Connection: close\r\n\r\n" +
                payload;

            // QPointer 观察 socket，防止 3 秒内客户端取消导致 socket 已销毁。
            QPointer<QTcpSocket> guard(socket);

            // 延迟 3 秒写回响应。
            // 以 socket 为 context：socket 销毁则定时器自动取消。
            QTimer::singleShot(3000, socket, [guard, response]() {
                if (!guard) {
                    return;
                }
                if (guard->state() != QAbstractSocket::ConnectedState) {
                    return;
                }

                guard->write(response);
                guard->disconnectFromHost(); // 写完关闭连接
            });
        }
    }

    // ------------------------------------------------------------
    // 取消当前请求
    // ------------------------------------------------------------
    void cancelRequest() {
        if (m_reply) {
            m_status->setText("正在取消...");

            // 立即禁用取消按钮，防止重复点击多次 abort()。
            m_cancelBtn->setEnabled(false);

            // abort() 会让 Reply 以 OperationCanceledError 结束，
            // 随后 finished 回调统一收尾（恢复按钮、显示“已取消”）。
            // 对于本地慢速请求，abort 会断开连接，
            // 服务端 socket 随之 disconnected，3 秒定时器自动取消。
            m_reply->abort();
        }
    }

    // ------------------------------------------------------------
    // 离线模拟数据：不经过网络，直接解析内置 JSON
    // 用于断网/离线环境下练 JSON 解析和界面刷新。
    // ------------------------------------------------------------
    void showMock() {
        const QByteArray mock = R"([
            {"id": 1, "title": "离线任务 A", "completed": false},
            {"id": 2, "title": "离线任务 B", "completed": true}
        ])";
        showParsedJson(mock);
    }

    // ------------------------------------------------------------
    // 解析并显示 JSON
    // 兼容顶层是数组或单个对象；其他顶层类型明确提示不支持。
    // ------------------------------------------------------------
    void showParsedJson(const QByteArray &data) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(data, &err);

        if (err.error != QJsonParseError::NoError) {
            m_status->setText("JSON 解析失败");
            m_output->setPlainText(
                "JSON 解析错误：" + err.errorString() +
                "\n原始片段：\n" +
                QString::fromUtf8(data.left(300)));
            return;
        }

        QString text;
        int count = 0;

        // 顶层是数组
        if (doc.isArray()) {
            for (const QJsonValue &v : doc.array()) {
                if (!v.isObject()) {
                    continue;
                }

                const QJsonObject o = v.toObject();
                const QString idStr = QString::number(o.value("id").toInt());
                const QString title = o.value("title").toString();
                const QString completed =
                    o.value("completed").toBool()
                        ? QStringLiteral("已完成")
                        : QStringLiteral("未完成");

                // 多参数 arg(a, b, c)，避免链式 .arg() 产生临时对象。
                text += QStringLiteral("#%1  %2  [%3]\n")
                            .arg(idStr, title, completed);
                ++count;
            }
        } else if (doc.isObject()) {
            // 顶层是单个对象，包装成一条处理。
            const QJsonObject o = doc.object();
            const QString idStr = QString::number(o.value("id").toInt());
            const QString title = o.value("title").toString();
            const QString completed =
                o.value("completed").toBool()
                    ? QStringLiteral("已完成")
                    : QStringLiteral("未完成");

            text += QStringLiteral("#%1  %2  [%3]\n")
                        .arg(idStr, title, completed);
            count = 1;
        } else {
            // 顶层既不是数组也不是对象，例如字符串/数字/null。
            m_status->setText("JSON 顶层类型不支持");
            m_output->setPlainText("JSON 顶层既不是数组也不是对象。");
            return;
        }

        m_output->setPlainText(text.isEmpty() ? "（无数据）" : text);
        m_status->setText(QString("解析完成，共 %1 条").arg(count));
    }

private:
    QNetworkAccessManager *m_manager = nullptr; // 网络请求管理器，窗口生命周期内复用

    // QPointer 在 Reply 被销毁后自动置空，避免野指针；
    // 请求进行中用于判断是否已有未完成请求，并用于取消。
    QPointer<QNetworkReply> m_reply;

    QTcpServer *m_slowServer = nullptr; // 本地延迟 HTTP 服务器，用于稳定测试取消

    QPushButton *m_fetchBtn     = nullptr; // 公网请求按钮
    QPushButton *m_slowLocalBtn = nullptr; // 本地慢速请求按钮
    QPushButton *m_cancelBtn    = nullptr; // 取消按钮
    QPushButton *m_mockBtn      = nullptr; // 离线模拟按钮
    QLabel      *m_status       = nullptr; // 状态标签
    QTextEdit   *m_output       = nullptr; // 只读输出框
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    NetWindow w;
    w.resize(820, 480);
    w.show();

    return app.exec();
}
```

### 7.3 运行过程与验证结果

实验二包含公网请求、本地慢速请求、取消与离线模拟四条路径，按操作顺序观察。

**一、启动后的初始状态**

窗口标题：`Qt Network 异步演示（规范+通俗）`，默认大小约 `820x480`。

**界面元素**

- 顶部按钮从左到右：
  - `在线获取 JSON（公网）`：可用；
  - `本地慢速请求(3s)`：可用；
  - `取消请求`：**禁用**；
  - `离线模拟数据`：可用。
- 状态标签：`就绪`；
- 中间只读输出框：空白；
- 底部时钟标签：`界面时间：HH:mm:ss.zzz`，每 100ms 刷新一次。

**内部状态**

- `QNetworkAccessManager` 已创建；
- `QTcpServer` 已监听 `127.0.0.1` 的随机空闲端口；
- 若本地端口监听失败，控制台/应用程序输出会出现：

```text
本地慢速服务器监听失败: "..."
```

- 正常情况下无任何警告。

**二、点击“在线获取 JSON（公网）”**

**请求进行中**

- `在线获取 JSON（公网）`、`本地慢速请求(3s)`、`离线模拟数据` 变为**禁用**；
- `取消请求` 变为**可用**；
- 状态标签：`公网请求中...`；若响应总大小已知，会短暂显示 `下载中：xxx / yyy`；
- 底部时钟持续每 100ms 跳动，窗口可拖动，界面不卡死。

**联网成功且 TLS 正常**

请求完成后，所有按钮恢复初始状态；输出框显示 `jsonplaceholder` 返回的 200 条待办，格式如下（实际内容以接口为准）：

```text
#1  delectus aut autem  [未完成]
#2  quis ut nam facilis et officia qui  [未完成]
#3  fugiat veniam minus  [未完成]
...
```

状态标签：

```text
解析完成，共 200 条
```

**失败情况（断网 / 超时 / TLS 失败）**

等待最长约 5 秒后，状态标签为 `请求失败："..."`，输出框显示：

```text
错误：...
HTTP 状态：0
响应片段：
...
```

- 按钮恢复可用，可继续点击本地慢速或离线模拟；
- Windows 若缺少 OpenSSL DLL，常见错误为 `TLS initialization failed`。

**三、点击“本地慢速请求(3s)”**

**请求进行中**

- 三个发起按钮禁用，`取消请求` 可用；
- 状态标签：`本地慢速请求中（3 秒内可取消）...`；
- 底部时钟持续跳动；
- 本地 `QTcpServer` 收到连接后，会在内部延迟 3 秒再返回 HTTP 响应。

**不点取消，等待 3 秒**

3 秒后本地服务器返回真实 `HTTP/1.1 200 OK` 和 JSON：

```json
[
  {"id": 101, "title": "本地慢速任务 A", "completed": false},
  {"id": 102, "title": "本地慢速任务 B", "completed": true}
]
```

输出框显示：

```text
#101  本地慢速任务 A  [未完成]
#102  本地慢速任务 B  [已完成]
```

状态标签为 `解析完成，共 2 条`，按钮恢复初始状态。

**3 秒内点击“取消请求”**

- 状态标签立即变为 `正在取消...`，`取消请求` 按钮立即禁用；
- 调用 `m_reply->abort()`，触发 `finished`，错误类型为 `OperationCanceledError`；
- 客户端断开连接，服务端 socket 触发 `disconnected` 并 `deleteLater`，延迟 3 秒的定时器因以 socket 为 context 自动取消；
- 状态标签变为 `已取消`，输出框显示：

```text
请求已被用户取消。
```

- 按钮恢复初始状态，不会在 3 秒后再弹出结果。

**四、点击“离线模拟数据”**

- 不经过网络，立即解析内置 JSON；
- 输出框显示：

```text
#1  离线任务 A  [未完成]
#2  离线任务 B  [已完成]
```

- 状态标签为 `解析完成，共 2 条`。

**五、关闭窗口**

- `m_manager`、`m_slowServer`、按钮、标签、输出框、定时器都由对象树自动销毁；
- 若此时有未完成请求，Reply 随管理器销毁，连接以 `this` 为 context 自动断开；
- 本地服务器监听的随机端口随之释放；
- 程序正常退出，无崩溃、无泄漏、无 `QThread` 相关报错。

**六、核心验证结论**

- 公网请求验证真实异步网络 + JSON 解析 + 错误处理；
- 本地慢速请求走真实 `QNetworkReply` 和 HTTP 协议，3 秒窗口内可稳定验证 `abort()` 取消路径；
- 取消后服务端延迟任务自动取消，不会写已销毁 socket；
- 离线模拟完全不依赖网络，保证断网也能练 JSON 解析；
- 底部时钟持续刷新，证明等待网络和本地延迟期间事件循环没有被阻塞。

---

## 八、POST、请求头与 URL 参数（补充规范与示例）

### 8.1 带查询参数的 GET

带查询参数的 GET：用 `QUrlQuery` 组装查询串，再构造 `QNetworkRequest`，其余流程与普通 GET 相同。

```cpp
QUrl url("https://example.com/api/search");
QUrlQuery query;
query.addQueryItem("q", "qt network");
query.addQueryItem("page", "1");
url.setQuery(query);

QNetworkRequest req(url);
// 其余同 GET 流程：manager.get(req) -> finished -> readAll -> deleteLater
```

### 8.2 发送 JSON 的 POST

发送 JSON 的 POST：把对象序列化为字节数组作为请求体，并设置 `Content-Type: application/json`。

```cpp
QJsonObject body;
body["title"] = "学习 Qt Network";
body["completed"] = false;

QNetworkRequest req(QUrl("https://example.com/api/todos"));
// 明确内容类型为 JSON
req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

const QByteArray payload =
    QJsonDocument(body).toJson(QJsonDocument::Compact);

QNetworkReply *reply = manager.post(req, payload);
// 后续同样连 finished、检查错误、readAll、解析、deleteLater
```

### 8.3 自定义请求头

沿用 8.2 中的 `req`，在发起请求前追加自定义请求头（如鉴权令牌、请求 ID）：

```cpp
req.setRawHeader("Authorization", "Bearer your-token");
req.setRawHeader("X-Request-Id", "req-123456");
```

---

## 九、常见反模式与规范速查

| 反模式                               | 后果              | 正确做法                                       |
| --------------------------------- | --------------- | ------------------------------------------ |
| GUI 线程用 `waitForFinished()`/死循环等待 | 界面冻结、无响应        | 只连信号，异步处理                                  |
| 用完 Reply 不 `deleteLater()`        | 内存持续增长          | `finished` 槽末尾释放                           |
| 只看 `error()` 不看 HTTP 状态码          | 4xx/5xx 业务失败被忽略 | 同时检查 `error()` 与 `HttpStatusCodeAttribute` |
| 不设超时                              | 断网时长时间等待        | `req.setTransferTimeout(5000)`             |
| 取消与真实错误不区分                        | 用户取消也弹错误框       | 判断 `OperationCanceledError`                |
| 多请求共用一个裸 Reply 成员                 | 覆盖指针，无法单独取消/释放  | 每请求单独捕获或列表管理，观察用 `QPointer`                |
| 为 HTTP 额外开线程                      | 增加复杂度与跨线程通信成本   | 通常不需要，网络本身异步                               |
| JSON 解析不检查错误                      | 程序崩溃或静默失败       | `QJsonParseError` + 展示原始片段                 |
| 公开接口不稳定导致学习无反馈                    | 受网络环境影响         | 准备离线 mock 兜底                               |

---

## 十、官方文档查阅地图与练习建议

### 10.1 文档查阅

| 主题      | Overview / 类                         | F1 光标位置                                                      |
| ------- | ------------------------------------ | ------------------------------------------------------------ |
| 网络编程总览  | `Network Programming`、`Qt Network`   | —                                                            |
| 请求管理    | `QNetworkAccessManager`              | `get`、`post`                                                 |
| 请求配置    | `QNetworkRequest`                    | `setHeader`、`setTransferTimeout`                             |
| 响应与信号   | `QNetworkReply`                      | `finished`、`readyRead`、`errorOccurred`、`abort`、`deleteLater` |
| URL 参数  | `QUrl`、`QUrlQuery`                   | `setQuery`、`addQueryItem`                                    |
| JSON 解析 | `JSON Support in Qt`、`QJsonDocument` | `fromJson`、`toJson`                                          |

### 10.2 建议练习顺序

1. 跑通实验一：观察心跳在请求期间持续打印，验证异步不阻塞；
2. 将 URL 改成不可达地址或断网，验证 `finished` 仍触发并正确进入错误分支；
3. 跑通实验二：体验进度、取消、超时、离线兜底与 JSON 输出；
4. 补一个 POST 示例：把 `completed` 改为 `true` 发出去并展示响应；
5. 把实验二解析出的数组接入自定义 `QAbstractTableModel` + `QTableView`，完成“异步请求 → 刷新表格”的完整闭环。

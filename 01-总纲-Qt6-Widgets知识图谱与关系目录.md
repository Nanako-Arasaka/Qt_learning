# Qt 6 + Widgets 知识图谱与关系目录

> 类型：大纲总览 ｜ 适用版本：Qt 6.x（C++17 及以上），桌面 Widgets 开发 ｜ 用途：阶段学习路线图、速查目录与规范清单 ｜ 关联：第一至第四层讲义与各专题文档

本图谱以 **Qt 6 + Widgets** 为主线，保留准确的术语、分层结构和工程规范；对偏抽象的机制补充通俗解释，便于建立直观认识。

## 前言：文档定位与使用方式

本图谱围绕以下学习路线展开：

> **C++ 够用 → 信号槽 + 对象树 + 事件循环 → 模型/视图 + 文件/网络基础 → 多线程 + CMake 工程化 → 2–3 个完整项目交付**

- **纵向五层**：能力逐层递进，从 C++ 语言地基一直到完整项目交付。
- **横向三条支撑轴**：元对象系统（MOC）、事件驱动模型（Event Loop）、CMake 构建图（Build Graph），主要贯穿第二层至第五层。
- **使用建议**：
  1. 进入某一阶段前，先看该层的“层级定位”和“验收标准”，再对照 Qt 官方文档的 Overview 页面建立整体印象；
  2. 写代码时对照各节点的“关联关系”和“工程规范与避坑”，具体 API 用 Qt Creator 的 **F1** 查阅；
  3. 每学完一个节点，写一句核心定义、一条避坑要点，整理成自己的知识卡片。

---

## 一、全局架构：五层结构与横向支撑

### 1.1 分层总览

```text
┌─────────────────────────────────────────────────────────────────────┐
│ 第五层：完整项目交付（2–3 个分层项目，综合验收）                    │
├─────────────────────────────────────────────────────────────────────┤
│ 第四层：并发与工程化（QThread/QtConcurrent + CMake 多目标分层）     │
├─────────────────────────────────────────────────────────────────────┤
│ 第三层：数据与 I/O（Model/View + QFile/JSON/QSettings + Qt Network）│
├─────────────────────────────────────────────────────────────────────┤
│ 第二层：Qt 核心机制（信号槽 + 对象树 + 事件循环 + Widgets/布局）     │
├─────────────────────────────────────────────────────────────────────┤
│ 第一层：C++ 地基（RAII/智能指针/多态/Lambda/STL + C++17）           │
└─────────────────────────────────────────────────────────────────────┘
        ▲                        ▲                        ▲
        │                        │                        │
   【元对象系统 MOC】       【Qt 事件驱动模型】       【CMake 构建图】
   Q_OBJECT/Q_PROPERTY     QEvent/事件分发/定时器     目标/依赖/模块链接
        └──────────── 贯穿第二层至第五层的横向支撑 ────────────┘
```

> **整体类比（辅助理解）**：可以把一个 Qt 桌面软件类比为一家实体门店：C++ 是建筑和建材，MOC 是员工档案系统，事件循环是前台叫号与派单，信号槽是部门之间的内线和传菜铃，对象树是资产归属登记，Model/View 是仓库、分拣台和货架，多线程是后厨并行出餐，CMake 是施工图纸和分包合同，完整项目则是正式开业并接受验收。

### 1.2 核心关系链

- **C++ 对象生命周期** 管不好，会直接破坏 **QObject 对象树** 的所有权关系（重复释放、悬空指针、内存泄漏）；
- **MOC 元对象系统** 支撑 **信号槽、Q_PROPERTY、invokeMethod、qobject_cast**；
- **事件循环** 驱动 **界面交互、重绘、定时器，以及跨线程 QueuedConnection 的槽调用**；
- **Model/View** 依赖 **信号槽通知、视图重绘、Delegate 编辑回写** 三者的配合；
- **多线程** 的两条硬约束：**Widgets 只在主线程创建和访问**；**跨线程结果通过信号槽回到主线程**；
- **CMake** 负责把各模块编译、链接并隔离成边界清晰的工程分层。

---

## 二、三条横向支撑轴

### 2.1 元对象系统（Meta-Object System / MOC）

- **规范说明**
  - **定义**：`moc`（Meta-Object Compiler，元对象编译器）读取带 `Q_OBJECT` 宏的头文件，生成 `moc_xxx.cpp` 并随类一起编译；生成的代码为类建立静态元对象，使类在运行期可以查询自身的类名、方法、信号、槽和属性。
  - **职责**：支持信号槽查找与调用、`Q_PROPERTY` 属性系统、运行时类型信息、`qobject_cast`、`QMetaObject::invokeMethod`，以及 QSS、动画、QML 对属性的访问。
  - **核心组成**：`Q_OBJECT` 宏、`moc_xxx.cpp`、`QMetaObject`、`QMetaType`、`QVariant`。
- **通俗理解**：普通 C++ 对象编译后只保留内存布局，并不自带“自身有哪些信号、槽、属性”的清单；MOC 相当于在编译前给类附上一份运行期可查询的档案，程序才能在运行时按名字找到信号、槽和属性，并完成连接、调用或读写。
- **关联关系**
  - 与 CMake：`qt_standard_project_setup()` 默认打开 `AUTOMOC`，构建时自动对带 `Q_OBJECT` 的类运行 moc；
  - 与信号槽：连接与调用依赖元对象表；
  - 与多线程：跨线程队列传递自定义类型需注册元类型；
  - 与 Model/View：Role 数据常通过 `QVariant` 承载。
- **工程规范与避坑**
  - 自己声明信号、槽或 `Q_PROPERTY`，或者作为 `qobject_cast` 转换目标的类，必须继承 `QObject`（直接或间接），并在类声明中写 `Q_OBJECT`；只作为接收方、槽是普通成员函数或 Lambda 的类不需要 `Q_OBJECT`；
  - 修改带 `Q_OBJECT` 的头文件后若出现 vtable 或元对象相关链接错误，先重新运行 CMake 生成步骤；仍有问题再删除构建目录重新配置，不要手改 `moc_xxx.cpp`；
  - 跨线程排队连接传自定义类型时，类型必须能被 `QMetaType` 识别，通常用 `Q_DECLARE_METATYPE(Type)` 声明即可；Qt 6 下多数情况不需要再手动调用 `qRegisterMetaType`（Qt 5 时代常需显式调用）。只有需要按类型名注册、跨动态库边界，或注册点处类型不完整时，才显式调用 `qRegisterMetaType<Type>("Type")`；
  - 非 `QObject` 派生类写 `Q_OBJECT` 无法通过编译；只需要枚举或简单类型信息时可用 `Q_GADGET`。

### 2.2 事件驱动模型（Event System / Event Loop）

- **规范说明**
  - **定义**：`QCoreApplication::exec()`（GUI 程序通常是 `QApplication::exec()`）进入主事件循环，循环不断从事件队列取出事件，按 `QCoreApplication::notify` → `QObject::event` → 具体处理函数（虚函数，如 `mousePressEvent`、`paintEvent`、`timerEvent`）的路径分发。
  - **职责**：驱动鼠标/键盘输入、窗口重绘、定时器、跨线程排队调用、自定义事件。
- **通俗理解**：事件循环相当于前台叫号：点击、重绘请求、定时器到期、跨线程调用都先排进队列，由主线程一件件处理。界面“卡住不动”，通常就是主线程正在执行某个耗时任务，队列里的事件得不到处理。
- **关联关系**
  - 与信号槽：跨线程 `QueuedConnection` 本质是向接收者线程的事件队列投递一个调用事件，等该线程的事件循环取到后再执行槽；
  - 与多线程：线程要执行排队过来的槽，必须运行事件循环；只做计算、不调用 `exec()` 的线程收不到排队调用；
  - 与 Widgets：界面卡顿即主线程事件循环被阻塞；
  - 与 `deleteLater()`：把删除操作延后到当前调用栈退出、控制权回到事件循环后执行。
- **工程规范与避坑**
  - 主线程不要做同步耗时操作（大文件读写、密集计算、同步网络等待），改用后台线程 + 信号回传、`QNetworkAccessManager` 异步请求或分片处理；
  - 谨慎使用 `QApplication::processEvents()`；必须使用时限制范围，防止重入导致状态错乱或对话框反复弹出；
  - 模态对话框 `exec()` 会开启嵌套事件循环，返回前局部对象必须仍存活，并注意事件重入；
  - `QTimer` 依赖事件循环调度，不提供硬实时保证，主线程繁忙时触发时刻会延后；
  - `postEvent` 接管事件所有权（事件对象须在堆上 `new`，处理完由 Qt 自动 `delete`）；`sendEvent` 同步派发、不转移所有权，可使用栈上的事件对象。

### 2.3 CMake 构建图（Build Graph）

- **规范说明**
  - **定义**：用 `CMakeLists.txt` 描述项目目标、源文件、依赖模块、编译选项和安装部署规则；CMake 据此生成平台原生构建文件（如 Visual Studio 工程或 Ninja 文件）。
  - **职责**：管理目标与依赖可见性，触发 AUTOMOC/AUTOUIC/AUTORCC，完成模块链接与发布部署。
- **通俗理解**：CMake 相当于施工图纸和分包合同：哪些文件编进哪个目标、哪个目标可以依赖哪些库、对外公开哪些头文件、最后如何打包部署，都由它写清楚。
- **关联关系**
  - 与 MOC/UIC/RCC：自动处理 `Q_OBJECT`、`.ui`、`.qrc`；
  - 与分层架构：通过不同 target 与 `PUBLIC/PRIVATE` 强制隔离 UI 与业务核心；
  - 与部署：封装 `windeployqt`/`macdeployqt` 等依赖收集流程。
- **工程规范与避坑**
  - 坚持源码外构建（out-of-source build），源码目录与构建目录分离，避免构建产物污染仓库；
  - 不硬编码 Qt 安装路径，通过 Qt Creator Kit、`CMAKE_PREFIX_PATH` 或 `Qt6_DIR` 指定；
  - 新增源文件、`.ui`、`.qrc` 或 Qt 模块时，同步更新目标源列表以及 `find_package` / `target_link_libraries`；
  - 领域核心库不得 include 或链接 `Qt::Widgets`；若核心逻辑要做图像处理，可链接 `Qt::Gui`（`QImage`、`QPainter` 属于该模块），它不依赖窗口控件；
  - 更换构建环境后若配置异常，先删除构建目录中的 `CMakeCache.txt` 再重新配置。

---

## 三、第一层：C++ 地基

### 3.1 层级定位

- **规范定位**：支撑 Qt 开发的 C++ 最小完备能力集，聚焦对象生命周期、多态、资源管理、Lambda、容器与 C++17 基础。
- **通俗理解**：不需要成为语言专家，但对象模型、资源管理和常用语法必须扎实；否则这些底层问题会被 Qt 的对象树、信号槽和事件循环放大。
- **验收标准**：能编写 RAII 封装类；能说清虚析构与栈、堆对象生命周期的差别；能使用智能指针与 Lambda；知道栈对象不能设置 `QObject` parent。

### 3.2 核心节点

#### 3.2.1 类、对象与生命周期

- **规范说明**：掌握构造/析构顺序、成员初始化列表、栈与堆对象差异、拷贝与移动语义。
- **通俗理解**：栈对象的生命周期与作用域绑定，适合局部临时对象和成员对象；堆对象（`new` 出来的）由创建者、智能指针或 Qt 对象树决定归宿，不能出现两个所有者。栈对象像进出作用域的临时参会人员，离开就自动退场；堆对象则必须事先明确由谁负责释放。
- **关联关系**：`QObject` 对象树、`deleteLater()`、`QPointer`、智能指针。
- **工程规范与避坑**：
  - 栈对象不要设置 `QObject` parent。父对象若先于栈对象销毁，会 delete 这个栈上的子对象，栈展开时再次析构，属于未定义行为；
  - 已设置 parent 的堆对象通常交给对象树释放，无需手动 `delete`；若确需手动删除，删除后立即把指针置空，之后不得再次 delete 或继续访问；
  - 成员变量按声明顺序构造、按声明逆序析构，析构函数中使用其他成员时要考虑这一顺序；
  - `QObject` 禁止拷贝（拷贝构造和赋值运算符为 deleted），需要传递时用指针或引用。

#### 3.2.2 继承、多态与虚析构

- **规范说明**：理解虚函数、纯虚接口、重写、虚析构与运行时多态。
- **通俗理解**：同一组控件外观和行为不同，由基类统一约定接口，子类实现各自的细节；通过基类指针调用虚函数时，实际执行的是对象动态类型对应的版本。
- **关联关系**：`QWidget` 继承体系、事件虚函数重写、`qobject_cast`。
- **工程规范**：
  - 重写函数显式标注 `override`；
  - 多态基类析构函数应为虚函数（Qt 基类已满足）；
  - 区分静态类型与动态类型，向下转型优先用 `qobject_cast` 并检查结果是否为 `nullptr`，不要用 `static_cast` 硬转。

#### 3.2.3 RAII 与智能指针

- **规范说明**：资源获取即初始化；熟练使用 `std::unique_ptr`、`std::shared_ptr`、`std::weak_ptr`。
- **通俗理解**：对象在构造时接管资源，析构时自动归还，像自带定时关闭功能的龙头，不依赖开发者记得手动关闭。
- **关联关系**：非 `QObject` 资源管理、跨线程对象生命周期、观察者指针。
- **工程规范**：
  - 不要用 `shared_ptr` 管理已有 Qt parent 的 `QObject`，否则 `shared_ptr` 与对象树会各释放一次；
  - 用 `weak_ptr` 打破 `shared_ptr` 循环引用；
  - 观察 `QObject` 生命周期优先用 `QPointer`（对象销毁后自动置空），不要用裸指针；
  - `unique_ptr` 适合管理无 parent 的 `QObject` 或非 `QObject` 资源，要求类型完整。

#### 3.2.4 Lambda 与函数对象

- **规范说明**：掌握捕获列表、按值/按引用捕获、`std::function`；理解 Qt 信号槽 Lambda 槽的上下文对象机制。
- **通俗理解**：Lambda 是写在调用处的一小段回调代码，省去专门声明槽函数的样板；带 context 时，上下文对象销毁后连接会自动断开。
- **关联关系**：`connect(sender, signal, context, lambda)`、对象生命周期与悬空引用风险。
- **工程规范**：
  - 优先用带 context 对象的 `connect(sender, &Sender::sig, context, lambda)`；context 销毁时连接自动断开，Lambda 的执行线程也由 context 的线程亲和性决定；
  - 捕获 `this` 时确保对象生命周期覆盖回调执行期，否则用 `QPointer` 防止悬空；
  - 跨线程 Lambda 不得直接操作 GUI 对象。

#### 3.2.5 STL、Qt 容器与 C++17

- **规范说明**：理解 `std::vector/map/string` 与 `QList/QMap/QString` 的定位；Qt 6 要求 C++17，`QVector` 已成为 `QList` 的别名。
- **通俗理解**：都是存放数据的容器；Qt 容器带隐式共享，复制和赋值时只增加引用计数，代价低，写入时才分离（detach）出独立副本。隐式共享不等于线程安全，跨线程并发修改仍需加锁或只由单线程修改。
- **关联关系**：Model 底层数据、JSON 解析、模块间数据传递。
- **工程规范**：
  - 新代码统一使用 `QList`，无需纠结旧版 `QVector`；
  - 理解 Copy-on-Write：触发 detach 后原迭代器可能失效，不要跨修改持有迭代器；
  - 接口边界可优先 Qt 类型，纯算法内部可用 STL。

#### 3.2.6 类型转换与 QVariant

- **规范说明**：掌握 `static_cast`、`dynamic_cast`、`qobject_cast` 与 `QVariant` 通用类型容器。
- **通俗理解**：`QVariant` 是“万能快递盒”，可装整数、字符串、颜色、日期、列表等，用于 Model Role、配置、属性和队列消息等需要一个变量装多种类型的场合。
- **关联关系**：`Q_PROPERTY`、Model Role、`QSettings`、跨线程队列参数。
- **工程规范**：
  - `QObject` 体系向下转型优先用 `qobject_cast`；
  - 从 `QVariant` 取值前先检查 `isValid()` / `canConvert<T>()`，或用 `value<T>()`，避免 `toString()` 静默返回空值掩盖错误；
  - 自定义类型存入 `QVariant` 或跨线程传递前用 `Q_DECLARE_METATYPE` 声明；需要按名称识别或跨库传递时再 `qRegisterMetaType`。

---

## 四、第二层：Qt 核心机制与 Widgets 基础

### 4.1 层级定位

- **规范定位**：Qt 对象模型、信号槽、事件处理、窗口控件、布局、样式与资源系统。
- **通俗理解**：门店的组织制度与装修布局，决定软件能否正常响应、正确释放、自适应显示。
- **验收标准**：独立完成一个带菜单、布局、信号槽交互的界面程序（如计算器，或数据暂存内存的简化记事本）；文件读写留到第三层再补。能说清对象树释放规则，能解释连接类型在同线程、跨线程下的行为差异，以及事件循环与界面刷新之间的关系。

### 4.2 核心节点

#### 4.2.1 QObject 与对象树

- **规范说明**：`QObject` 通过父子关系构成对象树；父对象析构时递归销毁子对象。常用接口有 `setParent()`、`children()`、`findChild()` / `findChildren()`。
- **通俗理解**：对象树是 Qt 的资产归属登记本：父对象注销时，名下的子对象一并清理，不必逐个手动释放。
- **关联关系**：C++ 析构顺序、`deleteLater()`、`QPointer`、线程亲和性。
- **工程规范与避坑**：
  - 仅正确设置 parent 的 `QObject` 派生堆对象由对象树自动释放；
  - 栈对象不得设置 parent；
  - 一个对象同一时刻只能有一个 `QObject` parent，再次 `setParent()` 会先从原父对象脱离；
  - 跨线程的 QObject 不要随意把 GUI 对象设为 parent，父子对象应属同一线程；
  - 槽函数中销毁自身应调用 `deleteLater()`；直接 `delete this` 仅在对象为堆分配、删除后立即返回且不再访问任何成员时才可使用。

#### 4.2.2 信号与槽（Signals & Slots）

- **规范说明**：对象间松耦合通信机制。发送者发射信号，接收者执行槽函数；优先使用函数指针语法连接。
- **通俗理解**：对象间的对讲机与传菜铃，双方无需知晓彼此具体实现。
- **连接类型对照**：

| 连接类型                       | 行为说明                                     | 适用场景          | 前提/注意                                                  |
| -------------------------- | ---------------------------------------- | ------------- | ------------------------------------------------------ |
| `AutoConnection`           | 发射时比较当前线程与接收者线程亲和性：相同则 Direct，不同则 Queued | 默认连接方式        | 跨线程时接收者线程须有事件循环                                        |
| `DirectConnection`         | 在发射线程立即同步调用槽                             | 同线程，或明确线程安全   | 跨线程直接调用接收者的 GUI 对象会出错                                  |
| `QueuedConnection`         | 向接收者线程事件队列投递调用事件                         | 跨线程通知主线程更新 UI | 参数需可拷贝且类型已注册，接收者线程有事件循环                                |
| `BlockingQueuedConnection` | 投递事件并阻塞，等待槽返回                            | 极少数需要跨线程同步的场合 | 严禁同线程使用（死锁）；跨线程也需防互等                                   |
| `UniqueConnection`         | 同一信号槽已连接过则本次连接失败                         | 反复执行初始化的场景    | 用 `Qt::UniqueConnection` 按位或组合；仅支持成员函数指针连接，对 Lambda 无效 |

- **关联关系**：MOC 元对象系统、事件循环、线程亲和性、context 生命周期自动断连。
- **工程规范与避坑**：
  - 推荐写法：`connect(sender, &Sender::valueChanged, receiver, &Receiver::updateValue);`，编译期检查信号与槽签名；
  - 重载信号使用 `qOverload<...>(&Sender::sig)` 明确选择；
  - 连接 Lambda 时传入 context 对象，防止接收者销毁后回调悬空；
  - 不要依赖来自不同发送线程的信号的执行顺序；同一对发送者、接收者的排队信号一般按发射顺序到达；
  - 连接失败时检查 `connect` 的返回值，并在调试输出中查看 Qt 的警告（如 “No such signal ... ”）。

#### 4.2.3 事件循环与事件处理

- **规范说明**：`QApplication::exec()` 启动事件循环；事件经 `notify` → `event()` → 具体事件处理函数分发；可使用事件过滤器拦截。
- **通俗理解**：总服务台叫号分发机制，所有点击、重绘、定时、排队消息按序处理。
- **关联关系**：`QTimer`、模态对话框局部循环、`QueuedConnection`、`deleteLater()`。
- **工程规范与避坑**：
  - 主线程禁止阻塞式耗时操作；
  - 事件过滤器注意返回值 `true`（拦截）与 `false`（继续传递）语义；
  - `postEvent` 接管事件所有权（事件须堆分配、处理完自动 delete）；`sendEvent` 同步派发、不转移所有权（可用栈上事件对象）；
  - 模态对话框 `exec()` 会开启嵌套事件循环，注意事件重入与局部对象的生命周期。

#### 4.2.4 窗口体系、控件与布局

- **规范说明**：以 `QWidget` 为基础，常用 `QMainWindow`、`QDialog`；布局管理器包括 `QVBoxLayout`、`QHBoxLayout`、`QGridLayout`、`QFormLayout`、`QStackedLayout`；结合 `sizePolicy`、stretch 管理伸缩。
- **通俗理解**：户型图与家具排布规则；用布局而不是绝对坐标，窗口缩放与跨平台 DPI 才不会错位。
- **关联关系**：`.ui` 文件与 UIC、`QAction`（Qt 6 位于 `QtGui`）、QSS、`paintEvent`。
- **工程规范与避坑**：
  - 避免普遍使用 `setGeometry()` 硬编码位置和大小，优先交给布局管理器；
  - `.ui` 生成的 `ui_xxx.h` 位于构建目录，不应手写或手改，改界面要改 `.ui` 原文件；
  - `QMainWindow` 一般需设置 `centralWidget` 作为中心区域；
  - 菜单栏、工具栏、状态栏配合 `QAction` 组织，同一动作可在菜单和工具栏间共享状态。

#### 4.2.5 QSS、资源系统与自绘

- **规范说明**：QSS 提供类 CSS 外观样式；`.qrc` 资源文件经 RCC 编入程序，使用 `:/prefix/path` 访问；复杂图形通过继承 `QWidget` 并重写 `paintEvent` 配合 `QPainter` 绘制。
- **通俗理解**：QSS 是软装与涂装，`.qrc` 是打包进店面的招牌图标，`paintEvent` 是手绘特殊招牌。
- **关联关系**：`Q_PROPERTY` 与伪状态选择、事件重绘、CMake AUTORCC。
- **工程规范与避坑**：
  - QSS 只负责外观，不应用于替代布局来管理尺寸与位置；
  - 修改 `.qrc` 后需要重新构建才会更新资源；
  - 自绘控件不要把耗时逻辑放进 `paintEvent`，只做绘制；需要刷新时调用 `update()`，不要直接调 `repaint()`；
  - `paintEvent` 内创建的 `QPainter` 要在函数返回前析构（通常用栈对象），避免绘制状态未结束。

---

## 五、第三层：模型/视图与数据、网络 I/O

### 5.1 层级定位

- **规范定位**：Model/View/Delegate 架构、文件与配置持久化、Qt Network 异步通信。
- **通俗理解**：把仓库（数据）、分拣台（排序过滤）、货架（视图）和售货员（Delegate）分开；账本存磁盘，便签记偏好；网络请求像叫快递员上门取件，送到后再按门铃通知。
- **验收标准**：实现自定义 `QAbstractTableModel` + `QTableView` + `QSortFilterProxyModel` + 至少一列自定义 Delegate + JSON 持久化；能使用 `QNetworkAccessManager` 异步请求并刷新界面。

### 5.2 核心节点

#### 5.2.1 Model/View 架构

- **规范说明**
  - **Model**：`QAbstractItemModel`、`QAbstractListModel`、`QAbstractTableModel`、`QStandardItemModel`、`QFileSystemModel`，负责数据与索引。
  - **View**：`QListView`、`QTableView`、`QTreeView`，负责展示与交互。
  - **Delegate**：`QStyledItemDelegate`，负责单元格绘制与编辑。
  - **Proxy**：`QSortFilterProxyModel`，负责排序过滤与索引映射。
  - **Selection**：`QItemSelectionModel`，负责选择状态。
- **通俗理解**：Model 是仓库，View 是橱窗货架，Delegate 是售货员，Proxy 是分拣台，`QModelIndex` 是取货单。
- **核心接口与通知机制**：
  - 必理解：`rowCount()`、`columnCount()`、`data()`、`setData()`、`flags()`、`headerData()`；
  - 常用 Role：`DisplayRole`、`EditRole`、`DecorationRole`、`ToolTipRole`、`UserRole`；
  - 变更通知：`beginInsertRows/endInsertRows`、`beginRemoveRows/endRemoveRows`、`beginResetModel/endResetModel`、`dataChanged`。
- **通知时序规范（关键）**：
  1. 先调用 `beginInsertRows(parent, first, last)`；
  2. 修改底层数据容器；
  3. 最后调用 `endInsertRows()`。
     删除用 `beginRemoveRows/endRemoveRows`，移动用 `beginMoveRows/endMoveRows`；修改已有数据后发射 `dataChanged(topLeft, bottomRight, roles)`，`roles` 通常传 `{Qt::DisplayRole, Qt::EditRole}`。
- **关联关系**：信号槽通知、事件重绘、Delegate 回写 Model、多线程结果回主线程更新 Model、Proxy 索引映射。
- **工程规范与避坑**：
  - 未配对 begin/end 或顺序错误，会导致视图不刷新甚至崩溃；
  - `QTableWidget/QListWidget` 适合小数据与快速原型，大数据与复杂展示应使用自定义 Model + View；
  - Model 一般仅在主线程修改；后台线程计算完成后通过信号槽交回主线程更新；
  - Proxy 与源 Model 索引转换使用 `mapToSource()` / `mapFromSource()`。

#### 5.2.2 文件、流与配置 I/O

- **规范说明**：`QFile/QFileInfo/QDir`、`QTextStream`、`QDataStream`、JSON（`QJsonDocument/QJsonObject/QJsonArray`）、`QSettings`、`QStandardPaths`、`QRegularExpression`。
- **通俗理解**：文件与目录是系统里的账本档案，JSON 是结构化单据，`QSettings` 是程序偏好便签，`QStandardPaths` 负责给出各类文件在系统中的标准目录。
- **关联关系**：`QFileDialog`、模型数据持久化、自定义类型序列化。
- **工程规范与避坑**：
  - Qt 6 文本编码以 `QStringConverter` / `QStringEncoder` 为主，不再以 `QTextCodec` 为主力（旧代码兼容时才用 Qt5Compat 中的 `QTextCodec`）；
  - `QDataStream` 读写应设定版本号并为自定义类型实现 `operator<< / >>`；
  - 路径使用 `QStandardPaths`，避免硬编码盘符；
  - 所有读写操作检查返回值与错误信息；
  - `QRegExp` 不再是主力 API，新代码使用 `QRegularExpression`（旧代码迁移可暂时用 Core5Compat）；

#### 5.2.3 网络基础（Qt Network）

- **规范说明**：`QNetworkAccessManager`、`QNetworkRequest`、`QNetworkReply` 实现异步 HTTP(S) 通信；通过 `finished`、`readyRead`、`errorOccurred`、`downloadProgress` 等信号接收结果。
- **通俗理解**：通过网络管理器叫快递员出门取件，调用后立即返回，不阻塞界面；快递送到（数据到达或失败）后触发信号，再由槽函数处理。
- **关联关系**：事件循环、信号槽、JSON 解析、Reply 生命周期管理。
- **工程规范与避坑**：
  - 每个 Reply 处理完毕后调用 `deleteLater()` 释放，避免长时间运行后内存占用持续增长（Reply 默认挂在管理器下，不会随单次请求自动释放）；
  - 禁止在 GUI 线程同步等待网络结果；
  - 必须处理错误、超时与取消场景；
  - 通常无需自建线程执行 HTTP 请求，Qt 网络本身就是异步事件驱动。

---

## 六、第四层：多线程与 CMake 工程化

### 6.1 层级定位

- **规范定位**：Qt 线程模型、线程亲和性、跨线程通信、线程池/并行计算；CMake 多目标分层与构建规范。
- **通俗理解**：后厨并行处理重活、按铃通知前台，同时用施工图纸隔离核心配方与店面装修。
- **验收标准**：使用 Worker + `moveToThread` 或 `QtConcurrent` 实现后台任务与进度回传；线程安全退出；CMake 拆分不含 Widgets 的核心静态库。

### 6.2 核心节点

#### 6.2.1 Qt 多线程模型

- **规范说明**
  - **铁律**：`QWidget` 及其子类只能在 GUI 主线程创建和访问。
  - **线程亲和性**：`QObject` 属于创建时所在的线程，线程亲和性决定其事件上下文和排队槽在哪里执行；`moveToThread()` 可以改变对象的线程亲和性，但对象不能有 parent，且只能在当前所属线程调用。
  - **子类化 `QThread`**：只有 `run()` 的函数体在新线程执行；`QThread` 对象本身仍属于创建它的线程，它的普通槽也在创建线程执行。
  - **推荐模式 Worker + `moveToThread()`**：定义一个无 parent 的普通 `QObject` 作为 Worker，创建 `QThread` 后把 Worker 移入线程，工作槽在 Worker 所在线程的事件循环中执行。退出时先 `connect(thread, &QThread::finished, worker, &QObject::deleteLater)`，再 `thread.quit()`、`thread.wait()`；不要等 `wait()` 返回后才对 Worker 调 `deleteLater()`（此时线程事件循环已停止，延删不会执行）。
  - **线程池与并行**：`QThreadPool + QRunnable` 适合短任务（`QRunnable` 不是 `QObject`，没有事件循环）；`QtConcurrent::run + QFuture/QFutureWatcher` 适合并行计算和结果监听。
  - **同步原语**：`QMutex/QMutexLocker`、`QReadWriteLock`、`QSemaphore`、`QWaitCondition`、`QAtomic*`。
- **通俗理解**：前台不能停，重活交给后厨；后厨不能直接跑前台擦桌子，干完按铃传回前台。
- **关联关系**：事件循环、对象树（跨线程不挂 GUI parent）、Model 更新、网络异步。
- **工程规范与避坑**：
  - 跨线程通信使用 `QueuedConnection` 或 `QMetaObject::invokeMethod(...)`，不要直接调用对方对象的方法；
  - 排队信号槽的参数必须可拷贝，自定义类型需先注册元类型；
  - 禁止同线程使用 `BlockingQueuedConnection`，否则立即死锁；
  - `QRunnable::run()` 运行在线程池线程中，没有事件循环，且 `QRunnable` 本身不是 `QObject`，不能直接发信号；应通过位于主线程的 `QObject` 桥接、`QFutureWatcher`，或用 `QMetaObject::invokeMethod` 把结果投递回主线程；
  - 释放 Worker 的正确顺序：`connect(thread, &QThread::finished, worker, &QObject::deleteLater)` → `thread.quit()` → `thread.wait()`；
  - 少用 `terminate()`：强制终止不会执行栈展开和清理，容易泄漏资源或破坏锁状态；优先使用合作式取消（原子标志轮询）；
  - 退出前确保线程已结束，避免出现 `QThread: Destroyed while thread is still running`。

#### 6.2.2 CMake 工程化与分层

- **规范说明**

  - 关键命令：`cmake_minimum_required`、`project(... LANGUAGES CXX)`、`find_package(Qt6 ... REQUIRED COMPONENTS ...)`、`qt_standard_project_setup()`、`qt_add_executable` / `qt_add_library`、`target_link_libraries`、`install`、`qt_generate_deploy_app_script`。

- **通俗理解**：施工图纸与分包合同：核心计算、服务模块和界面各自成包，依赖方向明确，改界面不用动核心。

**推荐分层结构**

```text
app_core (静态库，C++ / Qt::Core；做图像处理可加 Qt::Gui；不链接 Qt::Widgets)
    ▲
app_service (可选，Qt::Core / Qt::Network，文件/网络/持久化)
    ▲
app_ui (可执行程序，Qt::Widgets，MainWindow/View/Delegate；链接 app_core)
```

箭头表示依赖方向：`app_ui` 依赖 `app_service`（可选）和 `app_core`；底层不得反向 include 上层头文件。

- **关联关系**：MOC/UIC/RCC 自动处理、对象生命周期、多线程核心库独立测试、部署打包。

- **工程规范与避坑**：

  - 源码外构建，环境切换异常时清理 `CMakeCache.txt` 重新配置；
  - 业务核心库不得 include `QtWidgets` 头文件，也不得链接 `Qt::Widgets`；如果用到 `QImage`、`QPainter`，可链接 `Qt::Gui`；
  - 用 `PRIVATE` / `PUBLIC` 控制依赖传递：只有公共头文件用到的依赖才写 `PUBLIC`，否则写 `PRIVATE`，避免界面依赖向核心库渗透；
  - 为核心库提供一个不依赖界面的控制台测试目标，验证核心逻辑能脱离 UI 运行；
  - 学习阶段可保留模板中的 `install` 与部署脚本，发布前再深入掌握打包细节。

---

## 七、第五层：2–3 个完整项目交付

### 7.1 本层定位与设计原则

#### 7.1.1 规范定位

本层是前四层能力的综合验收：完成 **2–3 个可独立构建、运行、演示的项目**（其中项目 3 明确要求 CMake 拆分核心库与 UI 目标），把 C++ 地基、Qt 核心机制、Model/View 与 I/O、多线程和 CMake 工程化串起来，并检验对象所有权、事件循环、数据流、线程模型与构建目标边界。

#### 7.1.2 通俗理解

前四层分别学材料、制度、仓库、后厨和施工图纸；第五层是实际把店跑起来、接受检验。项目不追求功能大而全，而要求短时间就能跑起来、每加一个机制立刻能看到变化、计划覆盖的机制不缩水，并且做完后还愿意继续用或继续改。

#### 7.1.3 项目主线与备选池原则

- **主线骨架采用三阶段递进项目（7.3 的三个主线案例）**：画板练自绘与事件 → 收藏馆练 Model/View 与 I/O → 图片工具复用图像处理和列表，再叠加多线程与 CMake 分层。三者离线可跑、验收点清晰，适合作为课堂主线。
- **兴趣备选采用各项目的备选池（7.3 与 7.4）**：覆盖趣味互动、日常实用、视觉呈现、网络通信四类需求，用于替换主线、因材施教或作为阶段奖励，避免学习者因对单一案例无感而中途放弃。
- **V1 → V2 渐进迭代**：先做 30 分钟～1 小时可交互的最小版，再按知识图谱节点补机制，禁止一次性堆功能。
- **每次改动都应有可见反馈**：出图、变色、进度推进、缩略图刷新、过滤结果变化，让人能马上确认代码是否生效。
- **离线兜底**：涉及网络或联调的项目必须提供本地 mock、缓存或单机模拟模式，避免环境问题打断练习。
- **工程边界**：多线程项目不得阻塞主线程；跨线程 UI 更新必须回主线程；CMake 分层项目的核心库不得依赖 `Qt::Widgets`。

### 7.2 项目梯度与覆盖范围总表

| 阶段 / 项目                         | 主要依赖层级 | 主线案例（推荐）                      | 备选案例（按兴趣替换 / 扩展）                                                               | 核心机制覆盖                                                                                                                                                                                          |
| ------------------------------- | ------ | ----------------------------- | ------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **项目 1：视觉与交互反馈型桌面工具**           | 第一、二层  | **简易像素画板 / 涂鸦板**              | 桌面宠物/悬浮球、节奏点击器/打击垫、贪吃蛇/2048/打砖块、记忆翻牌/连连看、桌面番茄钟/自绘圆环时钟、迷你便签贴                    | 对象树、信号槽、事件循环、鼠标/键盘事件、事件过滤器、布局、QSS、`.qrc`、`QPainter` 自绘、`QTimer`、托盘/无边框窗口（备选）                                                                                                                    |
| **项目 2：Model/View 数据应用与异步 I/O** | 第二、三层  | **表情包/壁纸/电影收藏馆（结合异步刷新与离线兜底）** | 剪贴板历史管理器、本地 Markdown 笔记/代码片段管理器、异步热点/天气/随机图片看板、正则/日志高亮查看器、局域网传纸条/双窗口聊天         | 自定义 `QAbstractListModel/QAbstractTableModel`、`beginInsertRows/endInsertRows` 等通知、`QSortFilterProxyModel`、自定义 Delegate、JSON/`QSettings`/`QStandardPaths`、`QNetworkAccessManager`、Reply 生命周期与错误处理 |
| **项目 3：多线程、异步与 CMake 分层桌面软件**   | 第三、四层  | **多线程图片批量压缩/加水印/九宫格预览工具**     | 迷你“Everything”文件搜索器/多任务下载器、重复/大文件清理器、实时系统监控/迷你任务管理器、分形艺术渲染器、局域网文件互传/迷你 AirDrop | Worker + `moveToThread`、跨线程 Queued 信号槽、合作式取消与线程安全退出、`QAtomicInt/QMutex`、`QtConcurrent + QFutureWatcher`、CMake 拆 `app_core`（不链接 Qt::Widgets，可链接 Qt::Gui）与 `app_ui`                               |

> 说明：三个项目本身都属于第五层交付；表中“主要依赖层级”指完成该项目需要用到哪些前序层的知识。

### 7.3 阶段项目详细设计与验收标准

#### 7.3.1 项目 1：视觉与交互反馈型桌面工具（依赖第一、二层）

**主线案例：简易像素画板 / 涂鸦板**

- **效果**：按住鼠标拖动即可画出笔迹，切换颜色和粗细立即生效，保存后得到 PNG 图片。
- **V1 最小版（30～60 分钟）**
  - 自定义画布控件继承 `QWidget`，重写 `paintEvent`、`mousePressEvent`、`mouseMoveEvent`；
  - 用 `QPainter` 画点/线；
  - 工具区提供颜色选择（`QColorDialog`）、画笔粗细调整和清空按钮。
- **V2 升级**
  - 工具栏用 `QAction` + `.qrc` 图标；
  - 撤销 / 重做：用操作栈记录每笔或每步快照，顺带练容器与对象生命周期；
  - 用 `QFileDialog` + `QImage` 保存 / 打开 PNG（先用最简单的 `QImage::save/load`，系统化文件流知识到第三层再补）；
  - 状态栏显示坐标/当前工具，自定义信号通知主窗口；
  - QSS 美化面板；用 `QShortcut` 或事件过滤器实现切换颜色、清空的快捷键。
- **覆盖知识点**：事件循环与鼠标事件分发、信号槽、对象树、布局自适应、`QPainter` 与 `paintEvent` 局部刷新、资源与 QSS。
- **验收标准**：拖拽绘制流畅；窗口缩放时画布显示正常；保存 PNG 成功；清空后无残留；能说明控件 parent 与各对象的释放责任；关闭窗口不崩溃、无泄漏。

**项目 1 备选池（按喜好替换，均须满足 V1→V2 与关闭无泄漏）**

- **桌面宠物 / 悬浮球**：无边框透明置顶窗口 + 拖动 + 右键菜单 + 系统托盘 + `QTimer` 随机表情；练事件循环、鼠标事件、`QPainter`、无边框 / 透明窗口。验收：可拖动、右键菜单正常、托盘能显示 / 隐藏、退出干净。
- **节奏点击器 / 键盘可视化打击垫**：网格按钮/自绘方块 + 键盘事件/事件过滤器 + 触发高亮或动画 + 连击/准确率统计；练事件分发、信号槽、`QTimer`、动画、QSS。
- **贪吃蛇 / 2048 / 记忆翻牌**：用 `QTimer` 驱动或翻牌状态机 + 键盘 / 鼠标事件 + 胜负与计分；把状态逻辑和绘制代码分开；最高分可顺手用 `QSettings` 持久化。验收：连续可玩、暂停 / 恢复不卡顿、重新开始正常。
- **桌面番茄钟 / 自绘圆环时钟**：`QPainter` 画圆环与剩余时间，`QTimer` 每秒刷新，开始/暂停/重置；实用且安静，练自绘与定时刷新。
- **迷你便签贴**：无边框小窗 + `QTextEdit` + 拖动 + 右键改色/置顶 + 关闭到托盘；练无边框窗口、菜单、托盘、布局、QSS。

#### 7.3.2 项目 2：Model/View 数据应用与异步 I/O（依赖第二、三层）

**主线案例：表情包 / 壁纸 / 电影收藏馆（结合异步刷新）**

- **效果**：缩略图墙 + 星级评分 + 标签搜索，运行起来接近一个可用的小应用。
- **V1 最小版**
  - 自定义 `QAbstractListModel` 或 `QAbstractTableModel` 管理条目（名称、路径、标签、评分、收藏时间）；
  - `QListView` 图标模式展示缩略图；
  - 添加本地图片/目录，JSON 保存数据；
  - 双击大图预览，删除/编辑名称。
- **V2 升级**
  - `QSortFilterProxyModel` 按名称/标签/评分过滤；
  - 自定义 `QStyledItemDelegate` 画星级或标签色块，编辑后写回 Model；
  - `QSettings` 记住上次目录与窗口大小；拖拽导入；导出/导入 JSON；
  - 结合 `QNetworkAccessManager` 异步拉取随机图片或元数据：带加载状态、错误提示、超时、Reply `deleteLater()`，并提供离线 mock/缓存兜底。
- **覆盖知识点**：自定义 Model 与 `beginInsertRows/endInsertRows` 等通知、`QModelIndex` 与 Role、Proxy 索引映射、Delegate 绘制与编辑回写、JSON/`QSettings`/`QStandardPaths`、文件目录、异步网络与 Reply 生命周期。
- **验收标准**：增删改即时刷新且通知顺序正确；搜索过滤正确；重启数据恢复；Delegate 可编辑回写；断网/失败不卡界面，Reply 无泄漏，离线模式可用。

**项目 2 备选池（可单独做，也可与主线组合）**

- **剪贴板历史管理器**：`QClipboard::dataChanged` 监听 + 自定义 ListModel 存历史 + 点击写回剪贴板 + 去重与最大条数（正确发 `beginRemoveRows/endRemoveRows`）+ Proxy 搜索 + Delegate 星标/时间 + JSON/`QSettings` 持久化 + 托盘常驻；几乎每天可用。验收：复制即入列、删除/清理通知正确、过滤生效、重启恢复。
- **本地 Markdown 笔记 / 代码片段管理器**：左侧列表 Model + 搜索 Proxy，右侧 `QTextEdit/QTextBrowser` 编辑预览，JSON 保存，可选 `QSyntaxHighlighter` 简易高亮；边学边用。
- **异步热点 / 天气 / 随机图片看板**：`QNetworkAccessManager` 请求公开 JSON + `QTimer` 定时刷新 + 本地缓存 + Delegate 画温度条/进度条；必须提供离线 mock。
- **正则 / 日志高亮查看器**：`QPlainTextEdit` 读日志 + `QRegularExpression` 搜索高亮 + 右侧命中列表（Model + View）点击跳转 + `QSyntaxHighlighter` 按日志级别上色。
- **局域网传纸条 / 双窗口聊天**：`QTcpServer` + `QTcpSocket`，聊天记录用自定义 Model，JSON 保存历史，Proxy 搜索，处理断线与端口占用；趣味互动强，但需单机双实例可测。

#### 7.3.3 项目 3：多线程、异步与 CMake 分层桌面软件（依赖第三、四层）

**主线案例：多线程图片批量压缩 / 加水印 / 九宫格预览工具**

- **效果**：拖入照片点击开始，进度条实时推进、缩略图陆续出现、随时可以取消；结束后直接打开输出目录查看结果。

- **V1 最小版**

  - 选择目录或拖拽图片列表；
  - 后台 Worker（`QObject` + `moveToThread`）逐张处理：缩放、压缩、加文字水印；
  - 进度、日志等信号发回主线程，更新 `QProgressBar` 和日志区；
  - 合作式取消（轮询原子标志）与线程安全退出：先让事件循环退出并等线程结束，Worker 在线程结束前 `deleteLater()`。

- **V2 升级**

  - 用 `QtConcurrent::run` + `QFutureWatcher` 并行生成缩略图，对比两种并发模式的线程数与耗时；
  - 完成后用缩略图墙、前后对比或九宫格拼接预览展示结果（复用项目 2 的 Model/View）；
  - 失败文件列表、跳过已存在文件；`QAtomicInt` 统计成功/失败数。

**CMake 分层要求**

```text
app_core (STATIC，C++ / Qt::Core / Qt::Gui / Qt::Concurrent：目录扫描、图片缩放 / 压缩 / 水印、任务状态)
    ▲
app_ui   (EXECUTABLE，Qt::Widgets，链接 app_core：主窗口、进度、缩略图展示)
```

`app_core` 做图片处理会用到 `QImage`、`QPainter`、`QTransform` 等 QtGui 类，因此必须链接 `Qt::Gui`；它仍然不得 include 或链接 `Qt::Widgets`。`app_core` 不创建任何窗口，尽量再提供一个独立控制台目标做无界面自测。

- **覆盖知识点**：线程亲和性、`moveToThread`、跨线程 Queued 信号槽、自定义类型元类型注册、合作式取消与安全退出、`QAtomicInt/QMutex`、`QtConcurrent/QFutureWatcher`、CMake 多目标与 `PRIVATE/PUBLIC` 依赖隔离。

- **验收标准**：处理期间界面不卡；点击取消后能在短时间内退出；关闭窗口不出现 `QThread: Destroyed while thread is still running`；跨线程只通过信号槽更新 UI；`app_core` 能脱离界面独立运行测试。

**项目 3 备选池（均要求 CMake 拆核心库与 UI 目标）**

- **迷你“Everything”文件搜索器 / 多任务下载器**：后台递归扫描或下载任务，结果流式批量插入 `QAbstractTableModel`（`beginInsertRows/endInsertRows`），可取消，显示已扫描数/速度/耗时；工具感强。
- **重复 / 大文件清理器**：Worker 扫描 + `QCryptographicHash` 哈希，主线程表格展示重复组与可节省空间，支持取消与安全退出；`QtConcurrent` 可升级并行哈希。
- **实时系统监控 / 迷你任务管理器**：后台定时采样进程/CPU/内存，主线程 `QTableView` + Proxy 过滤排序，`QPainter` 折线图；动态反馈强。
- **分形艺术渲染器**：Mandelbrot/Julia 分形，`QtConcurrent`/`QThreadPool` 分块并行，缩放先低清再高清，保存 PNG，对比线程数耗时；视觉效果好，但算法门槛略高。
- **局域网文件互传 / 迷你 AirDrop**：`QTcpServer/QTcpSocket` + 后台文件流读写 + 进度/速度/剩余时间 + 多任务并发 + 断线提示；互动实用，环境联调要求较高。

### 7.4 选型矩阵与精简落地组合

#### 7.4.1 按偏好选型矩阵

| 阶段   | 偏向趣味互动       | 偏向日常实用              | 偏向视觉呈现         |
| ---- | ------------ | ------------------- | -------------- |
| 阶段 1 | 桌面宠物 / 节奏点击器 | 迷你便签贴               | 记忆翻牌 / 番茄钟圆环   |
| 阶段 2 | 局域网传纸条       | 剪贴板历史 / Markdown 笔记 | 日志高亮查看器 / 异步看板 |
| 阶段 3 | 局域网文件互传      | 重复文件清理器 / 文件搜索器     | 分形渲染器 / 任务管理器  |

#### 7.4.2 只做 3 个项目的精简组合

**组合 A：主线工具流（推荐初学优先，复用链最完整）**

| 阶段   | 主案例                | 运行后能直接看到的效果          |
| ---- | ------------------ | -------------------- |
| 阶段 1 | 简易像素画板             | 拖动鼠标就能画图，保存即得 PNG    |
| 阶段 2 | 表情包 / 壁纸收藏馆 + 异步刷新 | 缩略图 + 搜索 + 星级，像真实小软件 |
| 阶段 3 | 多线程图片批处理工具         | 进度条推进、缩略图陆续出现、可随时取消  |

**复用关系**：画板练 `QPainter` 与事件；收藏馆练 Model/View、JSON、网络；图片工具复用图像/缩略图/列表 Model，并用 CMake 拆出 `app_core` 收口。

**组合 B：好玩与日用流（适合兴趣驱动）**

| 阶段   | 主案例                         | 运行后能直接看到的效果         |
| ---- | --------------------------- | ------------------- |
| 阶段 1 | 桌面宠物 / 悬浮球（备选：节奏点击器）        | 运行后出现在桌面上，可拖拽、可互动   |
| 阶段 2 | 剪贴板历史管理器（备选：局域网传纸条）         | 复制即入列表，点击即可恢复，日常真能用 |
| 阶段 3 | 重复文件清理器 或 局域网文件互传（奖励：分形渲染器） | 进度、数量、速度实时变化，结果一目了然 |

### 7.5 交付通用规范

1. 每个项目具备清晰目录结构、README（功能、构建方式、依赖、运行说明）；
2. 坚持 V1 → V2 迭代，每个版本均可独立运行和演示；
3. 调试使用 Debug + 断点/日志，发布前验证 Release 与部署脚本；
4. 所有耗时任务不占用主线程；所有跨线程 UI 更新经信号槽回到主线程；
5. 涉及网络或外部接口的项目提供离线 mock 或本地缓存兜底；
6. CMake 分层项目保证 `app_core` 不链接 `Qt::Widgets`（做图像处理时可链接 `Qt::Gui`），并支持通过独立控制台目标或无界面测试验证核心逻辑；
7. 新增带 `Q_OBJECT` 的头文件、`.ui`、`.qrc` 与 Qt 模块时，同步更新目标源列表与 `find_package`/`target_link_libraries`。

### 7.6 第五层硬验收清单

- [ ] 完成 2–3 个项目（项目 3 含 CMake 分层），均可独立构建、运行、演示；
- [ ] 能讲清对象所有权与父子释放规则，关闭无崩溃、无泄漏；
- [ ] 能讲清事件循环如何驱动交互、重绘、定时器与跨线程排队调用；
- [ ] Model/View 项目能正确配对 `begin/end` 通知、Proxy 索引映射、Delegate 编辑回写；
- [ ] 网络项目能正确处理 Reply 生命周期、错误、超时，并有离线兜底；
- [ ] 多线程项目能合作式取消、线程安全退出，无残留运行线程警告；
- [ ] `app_core` 不链接 `Qt::Widgets`，核心逻辑可脱离界面运行或测试；
- [ ] 能画出项目的数据流、线程模型与 CMake 目标依赖关系图；
- [ ] 备选项目如涉及无边框/托盘/局域网等，关闭与异常路径同样干净无残留。

---

## 八、全局速查规范

### 8.1 对象所有权与释放

| 场景             | 推荐管理方式                                                                                                   | 禁止 / 注意事项                                                              |
| -------------- | -------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| GUI 子控件        | 设置 parent，由对象树释放                                                                                         | 通常无需手动 delete；如手动删除，删除后不得再访问或重复删除                                      |
| 栈对象            | 随作用域自动析构                                                                                                 | 不得设置 `QObject` parent（父对象先析构时会二次析构栈对象）                                 |
| 无 parent 堆对象   | `unique_ptr` 或显式 `delete` / `deleteLater`                                                                | 避免内存泄漏；`unique_ptr` 不要与 Qt parent 混用                                   |
| 槽内销毁自身         | `deleteLater()`                                                                                          | 仅当对象堆分配、删除后立即返回且不再访问任何成员时，才可使用 `delete this`                           |
| 观察 `QObject`   | `QPointer`                                                                                               | 对象销毁后自动置空，避免裸指针悬空                                                      |
| 跨线程对象          | Worker 不带 parent，`moveToThread`；先 `connect(thread, finished, worker, deleteLater)`，再 `quit()` + `wait()` | 不挂接 GUI 对象作 parent；`quit()` / `wait()` 之后不要再对 Worker 调 `deleteLater()` |
| 非 `QObject` 资源 | RAII / 智能指针                                                                                              | 对象树不负责管理这些资源                                                           |

### 8.2 线程与连接类型速查

| 场景                            | Auto 行为                   | 槽执行线程        | 前提 / 注意                                                   |
| ----------------------------- | ------------------------- | ------------ | --------------------------------------------------------- |
| 同线程（发射线程与接收者线程相同）             | Direct                    | 发射线程         | 无额外条件                                                     |
| 跨线程（发射线程与接收者线程不同）             | Queued                    | 接收者线程        | 接收者线程必须运行事件循环；参数可拷贝且类型已注册                                 |
| 显式 `DirectConnection`         | Direct                    | 发射线程         | 立即同步调用；跨线程不要直接操作接收者的 GUI 对象                               |
| 显式 `QueuedConnection`         | Queued                    | 接收者线程        | 同上；适合把后台结果送回主线程                                           |
| 显式 `BlockingQueuedConnection` | 阻塞等待槽返回                   | 接收者线程        | 禁止同线程使用（死锁）；跨线程也容易互等，慎用                                   |
| 显式 `UniqueConnection`         | 与上述类型按位或组合                | 取决于组合类型      | 只对成员函数指针连接有效，对 Lambda / 仿函数无效                             |
| `QThread` 子类                  | 只有 `run()` 跑在新线程          | `run()` 的调用体 | `QThread` 对象及其普通槽仍在创建它的线程                                 |
| `QRunnable`（`QThreadPool` 任务） | 不是 `QObject`、无事件循环，不能用排队槽 | —            | 通过 `QObject` 桥接、`QFutureWatcher` 或 `invokeMethod` 回主线程发结果 |

### 8.3 Qt 6 与 Qt 5 关键差异

- 构建系统以 **CMake** 为主，qmake 处于维护状态；
- 要求 **C++17** 起；
- `QList` 与 `QVector` 已统一：Qt 6 中 `QVector` 是 `QList` 的别名，`QList` 采用连续数组实现；
- `QRegExp` 不再位于 QtCore，迁移到 `Core5Compat`，新代码使用 `QRegularExpression`；
- `QTextCodec` 不再位于 QtCore，迁移到 `Core5Compat`，新代码使用 `QStringConverter`；
- `QAction` 归属 `QtGui`（Qt 5 中位于 QtWidgets）；
- `QDesktopWidget` 移除，使用 `QScreen` 获取屏幕信息；
- 高 DPI 缩放默认启用，无需再设置旧的高 DPI 属性。

### 8.4 常见反模式清单

- 主线程执行耗时 I/O 或密集计算；
- 误以为 `QThread` 子类的普通槽在新线程执行（实际只有 `run()` 跑在新线程）；
- 对带 parent 的对象调用 `moveToThread()`，或给跨线程对象设置 GUI parent；
- 自定义 Model 修改数据后未发 `begin/end` 通知或 `dataChanged`；
- 修改已有数据时误用 `beginInsertRows/endInsertRows`；
- 大数据量或复杂展示硬用 `QTableWidget`；
- 业务逻辑全部堆进窗口类；
- 滥用 `processEvents()`；
- 跨线程直接访问 `QWidget`；
- 跨线程排队信号传递未注册的自定义类型；
- 在 `QRunnable` 中调用依赖事件循环的 API，或把 `QRunnable` 当 `QObject` 直接发信号；
- 用 `shared_ptr` 管理带 Qt parent 的对象，造成双重释放；
- `quit()` / `wait()` 之后才调用 `deleteLater()`，导致 Worker 泄漏；
- CMake 硬编码 Qt 路径，或沿用 Qt 5 旧变量写法。

---

## 九、与官方文档配合的学习闭环

1. **阶段起步读 Overview**：
   - 第二层：官方文档 `Basics` 下的 `Signals & Slots`、`Object Model`、`The Event System`、`The Meta-Object System`；
   - 第三层：`Model/View Programming`、`Input/Output`、`Networking` 相关 Overview 页面；
   - 第四层：线程与并发相关 Overview（如 `Threading Basics` 等）、`Build with CMake`。
2. **编码时用 F1 查 API**：光标置于类名、函数名上按 F1，重点阅读类页面的 Detailed Description、Notes、Warning 与 Deprecated 标记。
3. **中英文配合**：概念建立阶段可借助中文文档镜像辅助理解；线程语义、参数约束、版本差异、注意事项以英文原文为准。
4. **示例对照法**：在 Qt Creator 欢迎模式打开官方 Examples，先运行观察，再定位关键实现，最后脱离示例独立重写最小版本。
5. **知识沉淀**：每个核心节点记录一句规范定义 + 一条通俗理解 + 1～2 条避坑要点，并加入 Qt Creator 书签。

**总结**：以规范图谱定义“层次、职责、关系与边界”，以通俗解释降低理解门槛。按此路线逐层推进、以三个项目反向验收后，即可具备扎实的 Qt 6 Widgets 开发能力，并顺利衔接后续 QML 扩展与工程实践。

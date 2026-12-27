# QObject 与对象树

> 类型：专题文档 ｜ 适用版本：Qt 6.x（C++17） ｜ 关联：第二层「QObject 与对象树」、专题《元对象系统》 ｜ 用途：理解父子关系、对象销毁顺序与内存管理边界

本文围绕 **QObject 与对象树** 展开：先给出一句话概括，再用生活类比、底层机制、规则、完整实验和验证结果串起来。

## 一、一句话理解

**QObject 对象树就是 Qt 的“资产归属登记”：一个 `QObject` 可以认一个父对象；父对象销毁时，Qt 会自动把名下所有子对象一起销毁。**

普通 C++ 里，`new` 出来的对象要自己 `delete`；Qt 里，只要把子对象的 `parent` 设成父对象，就可以交给对象树统一清理。

---

## 二、生活类比：公司组织架构

把对象树想成一家公司：

- 每个 `QObject` 是一名员工；
- `parent` 是他的直属上级；
- 一名员工同一时刻只能有一个直属上级；
- 上级离职/注销时，名下所有下属一起被清理；
- 员工也可以换部门：`setParent(新上级)`，先从旧上级名下移除，再挂到新上级名下；
- 但“临时工”（栈对象）不能挂到公司编制里，否则清理时会被删两次；
- 公司管不到外部供应商（非 `QObject` 资源，如文件句柄、普通 C++ 对象），那些要自己用 RAII/智能指针管理。

---

## 三、规范定义与核心接口

`QObject` 通过父子关系构成对象树：

- `QObject(QObject *parent = nullptr)`：构造时指定父对象；
- `setParent(QObject *parent)`：设置/更换父对象；
- `parent()`：获取父对象；
- `children()`：获取直接子对象列表；
- `findChild<T*>()` / `findChildren<T*>()`：按类型/名字查找子对象；
- `deleteLater()`：向事件循环投递延迟删除；
- `QPointer<T>`：观察 `QObject` 的弱引用守卫，对象销毁后自动置空。

### 3.1 对象树的建立方式

常见方式有：

**1. 构造时传 parent**

```cpp
auto *btn = new QPushButton("OK", parentWidget);
```

**2. 调用 `setParent()`**

```cpp
btn->setParent(parentWidget);
```

**3. 布局管理器自动接管**

```cpp
layout->addWidget(btn);
```

`addWidget()` 会把控件重新挂到布局所属的父控件下。

**4. `QMainWindow::setCentralWidget()`**

中心控件会成为主窗口的子对象。

**5. 普通 `QObject` 也可以挂父子**

```cpp
auto *worker = new Worker(parentObject);
```

---

## 四、底层机制：父对象析构时发生了什么？

简化伪代码：

```cpp
QObject::~QObject()
{
    // 遍历自己的子对象列表
    for (QObject *child : children()) {
        delete child;   // 递归触发子对象析构
    }
}
```

子对象析构时，会把自己从父对象的 `children()` 列表中移除，避免父对象再次删除它。

因此：

- 父对象析构 → 自动删除所有子对象；
- 子对象析构 → 自动从父对象列表移除；
- 如果子对象已经被手动删除，父对象不会重复删它；
- 如果栈对象被设了 parent，栈展开时先析构一次，父对象析构时又删一次 → **双重释放，未定义行为/崩溃**。

---

## 五、五条必须记住的规则

**1. 栈对象不要设置 `QObject` parent**

```cpp
QPushButton btn;
btn.setParent(parent); // 禁止：栈对象离开作用域与父对象析构会双重释放
```

**2. 带 parent 的堆对象通常不要手动 `delete`**

```cpp
auto *btn = new QPushButton(parent);
// 不要 delete btn; 父对象会负责
```

如果确实要手动删，删完立即把指针置空，之后不能再访问或重复删。

**3. 一个对象同一时刻只能有一个 `QObject` parent**

再次 `setParent()` 会先从原父对象脱离，再加入新父对象。

**4. 跨线程对象不要随意挂 GUI 对象做父子**

父子对象通常应属于同一线程；后台 Worker 不设 GUI parent，用 `moveToThread()` 管理。

**5. 槽函数里销毁自身用 `deleteLater()`**

```cpp
deleteLater(); // 等当前调用栈退出、回到事件循环再删，安全
```

直接 `delete this` 只有在对象堆分配、删除后立即返回且不再访问任何成员时才可用；一般不推荐。

---

## 六、对象树管不到什么？

对象树只管理 **挂了 parent 的 `QObject` 派生堆对象**。以下情况要自己管：

- 栈对象；
- 没有 parent 的堆对象；
- 非 `QObject` 资源：文件句柄、Socket、普通 C++ 对象；
- 跨线程 Worker（通常无 parent，用 `deleteLater` 或线程 `finished` 后清理）；
- 被多个所有者共享的对象。

这些用 `unique_ptr`、RAII 封装或显式释放。

---

## 七、完整可运行小实验：亲眼看对象树释放

### 7.1 完整代码

**文件结构**

```text
ObjectTreeDeepLab/
├── CMakeLists.txt
├── main.cpp
├── mybutton.h
├── mybutton.cpp
├── myobject.h
└── myobject.cpp
```

**1. `CMakeLists.txt`**

```cmake
# ============================================================
# ObjectTreeLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 与 MyButton、MyObject 的实现编译成可执行程序 ObjectTreeLab；
# 3. 由 AUTOMOC 扫描 mybutton.h、myobject.h 中的 Q_OBJECT 并生成 moc 代码。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(ObjectTreeLab LANGUAGES CXX)

# 查找 Qt 6 的 Core 和 Widgets 模块。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# 自动开启 AUTOMOC / AUTOUIC / AUTORCC 等 Qt 标准设置。
qt_standard_project_setup()

# 定义可执行目标
# 注意：所有带 Q_OBJECT 的头文件及其对应 .cpp 都必须列在这里，
# 否则 AUTOMOC 可能扫描不到，导致信号与槽或元对象缺失。
qt_add_executable(ObjectTreeLab
    WIN32 MACOSX_BUNDLE
    main.cpp
    mybutton.h
    mybutton.cpp
    myobject.h
    myobject.cpp
)

# 链接 Qt 模块
target_link_libraries(ObjectTreeLab PRIVATE
    Qt::Core
    Qt::Widgets
)
```

**2. `mybutton.h`**

```cpp
#pragma once

#include <QPushButton>   // MyButton 继承自 QPushButton

// ============================================================
// MyButton 类声明：析构时打印文字的按钮，用于观察对象树释放顺序
// ============================================================

class MyButton : public QPushButton {
    Q_OBJECT             // 必须有，触发 moc 生成元对象代码

public:
    // 继承基类构造函数，避免重复写构造逻辑。
    using QPushButton::QPushButton;

    // 重写析构函数：对象销毁时输出按钮文字。
    ~MyButton() override;
};
```

**3. `mybutton.cpp`**

```cpp
#include "mybutton.h"  // MyButton 类声明（析构函数重写）
#include <QDebug>      // 析构时的日志输出

// ============================================================
// MyButton 的析构函数实现：销毁时打印按钮文字，用于观察对象树释放顺序
// ============================================================

// 析构时打印日志，用于观察对象树自动销毁子对象。
MyButton::~MyButton()
{
    qDebug() << "[析构] MyButton:" << text();
}
```

**4. `myobject.h`**

```cpp
#pragma once

#include <QObject>  // QObject 基类与 Q_OBJECT
#include <QString>  // 对象名称类型

// ============================================================
// MyObject 类声明：带 Q_OBJECT、不参与界面显示的普通对象，用于观察手动 delete 与 deleteLater 的销毁时机
// ============================================================

class MyObject : public QObject {
    Q_OBJECT             // 用于元对象、qobject_cast、metaObject()->className()

public:
    explicit MyObject(const QString &name, QObject *parent = nullptr);

    ~MyObject() override;

    QString name() const;

private:
    QString m_name;
};
```

**5. `myobject.cpp`**

```cpp
#include "myobject.h"  // MyObject 类声明
#include <QDebug>      // 析构时的日志输出

// ============================================================
// MyObject 的实现：构造时保存名称，析构时打印名称
// ============================================================

MyObject::MyObject(const QString &name, QObject *parent)
    : QObject(parent), m_name(name)
{
}

MyObject::~MyObject()
{
    qDebug() << "[析构] MyObject:" << m_name;
}

QString MyObject::name() const
{
    return m_name;
}
```

**6. `main.cpp`**

```cpp
#include <QApplication>   // 应用程序对象，负责事件循环
#include <QWidget>        // 主窗口
#include <QLabel>         // 标签
#include <QVBoxLayout>    // 垂直布局
#include <QPointer>       // 观察 QObject 的弱引用守卫
#include <QTimer>         // 定时器，用于演示 deleteLater 和自动关闭
#include <QDebug>         // 控制台日志输出

#include "mybutton.h"     // 自定义按钮 MyButton
#include "myobject.h"     // 自定义对象 MyObject

// ============================================================
// ObjectTreeLab 的程序入口：搭建对象树并观察销毁顺序
//
// 流程：
// 1. 创建没有 parent 的顶层窗口，设置 WA_DeleteOnClose；
// 2. 创建带 parent 的按钮、标签并安装布局，形成父子对象树；
// 3. 用 QPointer 观察 MyObject，演示手动 delete、deleteLater 与窗口关闭时的递归析构。
// ============================================================

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // 1. 创建主窗口（堆对象，没有 parent）。
    auto *window = new QWidget;

    // 关键设置：窗口关闭时自动 delete 窗口对象，
    // 这样窗口析构时才会触发对象树递归释放子对象。
    window->setAttribute(Qt::WA_DeleteOnClose);

    window->setWindowTitle("Object Tree Deep Lab");

    // 2. 给窗口安装布局；布局本身也是 QObject，会挂在 window 下。
    auto *layout = new QVBoxLayout(window);

    // 3. 创建子控件，parent 都设为 window，因此归 window 对象树管理。
    auto *btn1 = new MyButton("Btn1", window);
    btn1->setObjectName("btn1");   // 供 findChild 按名字查找
    layout->addWidget(btn1);

    auto *btn2 = new MyButton("Btn2", window);
    btn2->setObjectName("btn2");
    layout->addWidget(btn2);

    auto *label = new QLabel("Label", window);
    label->setObjectName("label");
    layout->addWidget(label);

    // 4. 演示 children() 和 findChild()。
    qDebug() << "[查询] window 当前直接子对象数量:"
             << window->children().size();

    for (QObject *child : window->children()) {
        qDebug() << "  child:" << child->metaObject()->className()
        << "objectName:" << child->objectName();
    }

    // findChild<MyButton*> 要求类型声明了 Q_OBJECT；Qt 6.7 起在编译期做这项检查。
    auto *found = window->findChild<MyButton *>("btn1");
    qDebug() << "[查找] findChild<MyButton*>(\"btn1\") ->"
             << (found ? found->text() : QString("nullptr"));

    // 按基类查找所有按钮（MyButton 是 QPushButton 子类，也会被找到）。
    const auto allButtons = window->findChildren<QPushButton *>();
    qDebug() << "[查找] 找到 QPushButton 数量:" << allButtons.size();
    for (QPushButton *b : allButtons) {
        qDebug() << "  button:" << b->text() << "objectName:" << b->objectName();
    }

    // 5. 演示手动 delete 一个子 QObject。
    auto *tempObj = new MyObject("tempObj", window);
    QPointer<MyObject> tempGuard(tempObj);

    qDebug() << "[手动删除前] tempGuard.isNull() ="
             << tempGuard.isNull();

    // 手动删除子对象；它会自动从 window 的 children 列表移除。
    delete tempObj;

    qDebug() << "[手动删除后] tempGuard.isNull() ="
             << tempGuard.isNull();   // true：QPointer 自动置空

    // 6. 演示 deleteLater：安全延迟删除。
    auto *laterObj = new MyObject("laterObj", window);
    QPointer<MyObject> laterGuard(laterObj);

    // 500ms 后向事件循环投递删除任务，在安全时机删除对象。
    QTimer::singleShot(500, laterObj, &QObject::deleteLater);

    // 7. 1 秒后检查子对象数量和 laterGuard 状态。
    QTimer::singleShot(1000, window, [window, laterGuard]() {
        qDebug() << "[1s 检查] window 直接子对象数量:"
                 << window->children().size();
        qDebug() << "[1s 检查] laterGuard.isNull() ="
                 << laterGuard.isNull();   // 此时应为 true
    });

    // 8. 1.5 秒后关闭窗口；WA_DeleteOnClose 会 delete window，
    //    window 析构时，递归 delete 剩余子对象（按钮、标签、布局等）。
    QTimer::singleShot(1500, window, &QWidget::close);

    window->resize(320, 220);
    window->show();

    const int ret = app.exec();

    // 9. 事件循环结束后，窗口及其子对象都已经析构。
    qDebug() << "[exec 返回后] tempGuard.isNull() ="
             << tempGuard.isNull();
    qDebug() << "[exec 返回后] laterGuard.isNull() ="
             << laterGuard.isNull();

    return ret;
}
```

---

## 八、运行过程与验证结果

预期控制台输出（顺序可能因对象树销毁顺序略有差异）。

**1. 窗口显示后**

```text
[查询] window 当前直接子对象数量: 6
  child: QVBoxLayout objectName: ""
  child: MyButton objectName: "btn1"
  child: MyButton objectName: "btn2"
  child: QLabel objectName: "label"
  child: MyObject objectName: ""
[查找] findChild<MyButton*>("btn1") -> "Btn1"
```

数量可能包含布局、按钮、标签、临时对象等，具体以实际输出为准。

**2. 手动删除 `tempObj`**

```text
[手动删除前] tempGuard.isNull() = false
[析构] MyObject: tempObj
[手动删除后] tempGuard.isNull() = true
```

**3. 500ms 后 `laterObj` 被 `deleteLater()` 删除**

```text
[析构] MyObject: laterObj
```

**4. 1 秒检查**

```text
[1s 检查] window 直接子对象数量: ...
[1s 检查] laterGuard.isNull() = true
```

**5. 1.5 秒关闭窗口，触发 `WA_DeleteOnClose` → `delete window` → 递归删除子对象**

```text
[析构] MyButton: Btn1
[析构] MyButton: Btn2
```

**6. 事件循环退出后**

```text
[exec 返回后] tempGuard.isNull() = true
[exec 返回后] laterGuard.isNull() = true
```

这说明：

- `children()` 能看到直接子对象；
- `findChild` 能按类型和对象名查找；
- 手动 `delete` 子对象后，`QPointer` 自动置空；
- `deleteLater()` 在事件循环安全时机删除；
- 关闭并删除父窗口时，剩余子控件自动析构；
- 不需要手动 delete 带 parent 的按钮。

---

## 九、常见崩溃场景与排查

### 9.1 栈对象挂 parent

```cpp
QPushButton btn;
btn.setParent(window); // 禁止
```

窗口析构会 `delete` 栈地址；栈展开又析构一次 → 崩溃。

### 9.2 带 parent 的堆对象手动 delete 后继续访问

```cpp
auto *btn = new QPushButton(window);
delete btn;
btn->setText("x"); // 悬空指针
```

删完立即置空，不再访问。

### 9.3 父子跨线程

```cpp
auto *worker = new Worker; // 主线程创建
auto *thread = new QThread;
worker->moveToThread(thread);
worker->setParent(someGuiWidget); // 错误：线程亲和性冲突
```

Worker 不带 parent；用 `finished -> deleteLater` 清理。

### 9.4 槽内直接 `delete this`

```cpp
void MyWidget::onClicked() {
    delete this; // 危险：当前成员函数还没返回，后续访问崩溃
}
```

用 `deleteLater()`。

### 9.5 以为对象树能管所有资源

`QFile`、普通 C++ 对象、无 parent 的堆对象不会被对象树释放。

---

## 十、官方文档怎么查

- Overview：搜索 `Object Trees & Ownership`；
- 类参考：`QObject`，重点看：
  - `setParent()`、`parent()`、`children()`、`findChild()`、`findChildren()`；
  - `deleteLater()`；
  - Detailed Description 中对象树与所有权说明；
- `QPointer` 类页；
- 编码时把光标放在 `setParent`、`deleteLater`、`findChild` 上按 **F1**。

---

## 十一、小练习（10～20 分钟）

1. 运行上面的实验，观察析构日志顺序；
2. 把 `btn1` 改成栈对象并 `setParent(window)`，注释掉其余部分，观察崩溃（仅实验，不要留在正式代码）；
3. 给 `window` 加一个 `QTimer::singleShot` 删除某个子按钮，验证 `children()` 数量变化；
4. 用 `findChildren<QPushButton*>()` 找出所有按钮并打印文字；
5. 把 `laterObj` 改成 `deleteLater()` 在槽函数中调用，体会事件循环安全删除。

**一句话收尾**：对象树不是“万能内存管理”，它只负责**挂了 parent 的 QObject 派生堆对象**。记住“栈对象不挂 parent、带 parent 不手动 delete、槽内用 deleteLater、跨线程不挂 GUI parent、非 QObject 自己 RAII”，就能避开绝大多数崩溃。

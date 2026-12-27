# Model/View 架构详解：Model、View 与 Delegate

> 类型：专题文档 ｜ 适用版本：Qt 6.x（C++17） ｜ 关联：第三层「Model/View 架构」、专题《信号与槽》 ｜ 用途：理解三层职责、数据流、索引映射与自定义 Delegate

本文从底层机制、通俗类比、完整可运行日志追踪实验、Delegate 职责边界与常见问题排查几个方面，系统讲解 **Model/View（Model/View/Delegate）** 架构。

## 一、名称辨析：Model/View 与 Model/View/Delegate

这两者说的是**同一套架构**，区别只在于是否把 **Delegate（委托）** 单独拎出来强调。

### 1.1 官方文档常称 Model/View 的原因

Qt 官方专题名为 **`Model/View Programming`**，原因有三：

1. **核心思想是数据与显示分离**：Model 管数据，View 管展示；
2. **Delegate 有默认实现**：普通文本、数字、复选框等场景，View 自带 `QStyledItemDelegate`，开发者不必自己写；
3. **Delegate 挂在 View 上**：通过 `view->setItemDelegate(...)` 设置，从大类归属看是 View 处理单格绘制/编辑的下属组件。

所以日常说“把 Model 设给 View”完全正确。

### 1.2 三层架构：Model/View/Delegate

真正拆开职责时，Delegate 是独立的一层：

| 层            | 负责什么                  | 不负责什么             |
| ------------ | --------------------- | ----------------- |
| **Model**    | 数据、行列结构、Role 返回值、变更通知 | 不画图、不处理鼠标         |
| **View**     | 滚动、布局、选择、触发编辑         | 不存数据，默认不处理复杂单元格外观 |
| **Delegate** | 单个格子的绘制与编辑控件          | 不存整批数据、不管滚动布局     |

当需要把某列画成进度条、星级、彩色标签，或双击弹出下拉框、日期选择器时，就必须自定义 Delegate。此时只说“Model/View”不够准确，因此很多教程和工程实践会叫 **Model/View/Delegate 三层架构**。

### 1.3 与经典 MVC 的关系

- 经典 MVC：Model（数据）、View（显示）、Controller（输入逻辑）；
- Qt 的 Model/View：把 Controller 的职责分散到 **View**（选择、滚动、触发编辑）和 **Delegate**（单格绘制与编辑）中。

因此严格说，Qt 这套更接近 **Model/View/Delegate**，官方为了简化统称 Model/View。

---

## 二、Model/View 与 `QTableWidget` 的取舍

### 2.1 `QTableWidget` 的局限

最直观的写法：

```cpp
auto *table = new QTableWidget(3, 2, this);
table->setItem(0, 0, new QTableWidgetItem("买菜"));
```

它把**数据**和**界面格子**绑在一起：一个 `QTableWidgetItem` 既存文字，又负责显示。

问题：

- 真实数据若在 `QList<Task>`，需要手动同步到表格；
- 增删改要同时维护业务数据和表格对象；
- 大数据量会创建海量格子对象，内存和刷新开销大；
- 搜索过滤、排序要自己搬数据重填；
- 业务逻辑与界面耦合严重。

### 2.2 Model/View 的思维反转（控制权反转）

把职责分开：

- **数据归数据**：底层仍是业务容器 `QList<Task>`，外面套一层标准问答接口叫 **Model**；
- **画面归画面**：**View** 不存数据，只向 Model 提问：“有多少行、多少列？第 3 行第 1 列按这个 Role 显示什么？”然后画出来。

```text
以前：业务数据 <──手动同步──> 表格格子（又存数据又画界面）

现在：业务数据 ──包装──> Model（回答查询、发变更通知）
                            ▲
                            │ View 主动问数据、监听通知
                          View（只画界面）
```

**关键转变**：不是开发者把数据塞给表格去画，而是 View 主动向 Model 要数据。

---

## 三、核心角色全解

把 Model/View 想成“仓库—货架—售货员—分拣台”系统：

| 角色            | Qt 类                                         | 职责                               | 类比         |
| ------------- | -------------------------------------------- | -------------------------------- | ---------- |
| **Model**     | `QAbstractTableModel` / `QAbstractListModel` | 存数据；回答行列数、某格某 Role 的值、能否编辑；改完发通知 | 仓库管理员 + 账本 |
| **View**      | `QTableView` / `QListView` / `QTreeView`     | 展示、滚动、选中、触发编辑；不存数据               | 橱窗货架       |
| **Delegate**  | `QStyledItemDelegate`                        | 负责单格绘制和编辑控件；默认已够用，特殊格才自定义        | 摆货/售货员     |
| **Proxy**     | `QSortFilterProxyModel`                      | 插在 Model 与 View 之间做搜索、过滤、排序      | 分拣台/筛选员    |
| **Index**     | `QModelIndex`                                | 标明行、列、父索引、所属 Model 的“取货单”        | 坐标/取货单     |
| **Selection** | `QItemSelectionModel`                        | 管理选择状态                           | 顾客选中的货单    |

### 3.1 `QModelIndex` 的作用

Model 可能是树形结构，又可能隔着 Proxy，还需校验是否属于同一模型。

`QModelIndex` 携带行、列、父索引、模型指针，是 View、Delegate 与 Model 之间传递位置的标准凭证。

### 3.2 持久索引 `QPersistentModelIndex`

普通 `QModelIndex` 不宜长期裸存：Model 增删、排序、过滤后行号可能变化。

需要长期跟踪选中项时，用 **`QPersistentModelIndex`**，结构变化时它会自动更新或失效。

### 3.3 Role 的含义

`data(index, role)` 中同一个格子会被 View 以不同问题询问：

| Role                 | 询问含义    | 返回示例                            |
| -------------------- | ------- | ------------------------------- |
| `Qt::DisplayRole`    | 显示文字    | `"买菜"`                          |
| `Qt::EditRole`       | 编辑初始值   | `"买菜"`                          |
| `Qt::CheckStateRole` | 复选框状态   | `Qt::Checked` / `Qt::Unchecked` |
| `Qt::DecorationRole` | 图标或颜色   | `QIcon` / `QColor`              |
| `Qt::ToolTipRole`    | 悬停提示    | `"截止今天"`                        |
| `Qt::UserRole` 及以后   | 自定义业务数据 | 任务 ID、原始数值                      |

一条业务记录可同时回答多个 Role，不必为每个显示属性额外开列。

---

## 四、数据流动：读、改、增、删四条路径

### 4.1 读：View 主动问 Model

1. View 调用 `rowCount()`、`columnCount()`，决定格子数与滚动条；
2. 对可见格子构造 `QModelIndex(row, col)`；
3. 通过默认 Delegate 调用 `data(index, Qt::DisplayRole)` 等取数据；
4. 绘制到屏幕。

开发者不需要写“把第 3 行画到 y=120”的代码，View 会主动来问。

### 4.2 改：Delegate 写回 → `setData` → 通知 → 刷新

1. 用户双击格子；
2. View 让 Delegate 创建编辑控件（默认 `QLineEdit`，可换成 `QComboBox` 等）；
3. 编辑结束，Delegate 调用 `model->setData(index, 新值, Qt::EditRole)`；
4. `setData()` 修改底层容器；
5. **必须 `emit dataChanged(index, index, {role})`**；
6. View 收到通知，重新调用 `data()` 刷新该格。

漏发通知 → 数据已变但画面不更新，甚至重绘后仍是旧值。

### 4.3 增：严格配对 `beginInsertRows` / `endInsertRows`

View 内部维护行号、持久索引、滚动位置、选中项。直接改容器会让索引错位，轻则不刷新，重则崩溃。

正确顺序：

```text
beginInsertRows(parent, first, last)  // 先喊要插
修改底层数据容器
endInsertRows()                       // 再喊插完了
```

删行同理：`beginRemoveRows` → 改容器 → `endRemoveRows`。

整体换数据：`beginResetModel` → 换数据 → `endResetModel`（会丢选中/滚动状态，尽量少用）。

### 4.4 删/选：Proxy 索引必须转换

加了 `QSortFilterProxyModel` 后：

```text
源 Model 行顺序：[A, B, C, D]
Proxy 过滤结果： [A, C]
View 选中第 1 行 → 实际是 C
```

若直接用 `view->currentIndex().row()` 删源 Model 第 1 行，会删错 B。必须：

```cpp
QModelIndex srcIdx = proxy->mapToSource(view->currentIndex());
model->removeRow(srcIdx.row());
```

反向映射用 `mapFromSource`。

---

## 五、实战追踪：带日志的极小实验

让 Model 每次被询问都打印日志，运行后即可直观看到 View 何时询问、编辑如何回写、通知如何触发刷新。

### 5.1 完整代码

**文件结构**

```text
MvTraceLab/
├── CMakeLists.txt
└── main.cpp
```

**1. `CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.19)
project(MvTraceLab LANGUAGES CXX)

# 查找 Qt 6 的 Core 与 Widgets 模块
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# 开启 AUTOMOC/AUTOUIC/AUTORCC 等 Qt 标准设置
qt_standard_project_setup()

# 定义可执行目标；单文件内含 Q_OBJECT，需包含 main.moc
qt_add_executable(MvTraceLab
    WIN32 MACOSX_BUNDLE
    main.cpp
)

target_link_libraries(MvTraceLab PRIVATE
    Qt::Core
    Qt::Widgets
)
```

**2. `main.cpp`**

```cpp
#include <QApplication>
#include <QTableView>
#include <QAbstractTableModel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QDebug>

// 极简表格模型：2 列，每列均可编辑；
// 每次被 View 询问或修改时输出日志，便于观察 Model/View 交互
class TraceModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit TraceModel(QObject *parent = nullptr)
        : QAbstractTableModel(parent) {
        // 初始两行数据，存放在真正的底层容器 m_rows 里
        m_rows = { {"第一行", 10}, {"第二行", 20} };
    }

    // View 询问：当前有多少行？
    int rowCount(const QModelIndex &parent = QModelIndex()) const override {
        if (parent.isValid()) return 0; // 扁平表，父索引有效时无子行
        qDebug() << "[View 问] rowCount ->" << m_rows.size();
        return m_rows.size();
    }

    // View 询问：当前有多少列？
    int columnCount(const QModelIndex &parent = QModelIndex()) const override {
        if (parent.isValid()) return 0;
        qDebug() << "[View 问] columnCount -> 2";
        return 2;
    }

    // View/Delegate 询问：指定格子按指定 Role 返回什么数据？
    QVariant data(const QModelIndex &index,
                  int role = Qt::DisplayRole) const override {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
            return {};

        // 只打印最常用的 Display/Edit Role，避免日志刷屏
        if (role == Qt::DisplayRole || role == Qt::EditRole) {
            qDebug() << "[View 问] data(row=" << index.row()
                     << ", col=" << index.column()
                     << ", role=" << (role == Qt::DisplayRole ? "Display" : "Edit")
                     << ")";
        }

        const Row &r = m_rows.at(index.row());
        if (role == Qt::DisplayRole || role == Qt::EditRole) {
            if (index.column() == 0) return r.name;
            if (index.column() == 1) return r.value;
        }
        return {};
    }

    // Delegate 编辑完成后写回入口
    bool setData(const QModelIndex &index,
                 const QVariant &value,
                 int role = Qt::EditRole) override {
        if (!index.isValid() || index.row() < 0 ||
            index.row() >= m_rows.size() || role != Qt::EditRole) {
            return false;
        }

        qDebug() << "[Delegate 写回] setData(row=" << index.row()
                 << ", col=" << index.column()
                 << ", value=" << value << ")";

        Row &r = m_rows[index.row()];
        if (index.column() == 0) {
            r.name = value.toString();
        } else if (index.column() == 1) {
            bool ok = false;
            const int v = value.toInt(&ok);
            if (!ok) return false; // 第二列必须能转成整数
            r.value = v;
        } else {
            return false;
        }

        // 关键：发 dataChanged 通知 View 这一格变了，请重新调用 data() 刷新
        qDebug() << "[Model 通知] emit dataChanged";
        emit dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole});
        return true;
    }

    // 告诉 View 每个格子的能力标志：可选中、可编辑
    Qt::ItemFlags flags(const QModelIndex &index) const override {
        if (!index.isValid()) return Qt::NoItemFlags;
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
    }

    // 表头文字
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
            return {};
        return section == 0 ? "名称" : "数值";
    }

    // 正确增行：严格 begin -> 改容器 -> end 顺序
    void appendRow() {
        const int newRow = m_rows.size();

        qDebug() << "[Model 增行] beginInsertRows, newRow=" << newRow;
        beginInsertRows(QModelIndex(), newRow, newRow);     // 1. 先通知要插入
        m_rows.push_back({QString("新增 %1").arg(newRow + 1), newRow * 10}); // 2. 改底层数据
        endInsertRows();                                    // 3. 再通知插入完成
        qDebug() << "[Model 增行] endInsertRows";
    }

    // 错误示范：只改容器，不发任何通知（仅用于观察后果）
    void appendRowWithoutNotify() {
        m_rows.push_back({"偷偷加的一行", 999});
        qDebug() << "[错误示范] 改了容器但没发 begin/end 通知";
    }

private:
    struct Row {
        QString name; // 第 0 列：名称
        int value;    // 第 1 列：数值
    };
    QList<Row> m_rows; // 真正的数据仓库
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 主窗口与垂直布局
    QWidget window;
    auto *root = new QVBoxLayout(&window);

    // 模型与视图
    auto *model = new TraceModel(&window);
    auto *view = new QTableView(&window);
    view->setModel(model); // 把模型交给视图；之后视图会主动向模型提问

    // 两个演示按钮
    auto *btnAdd = new QPushButton("正确增行（带通知）", &window);
    auto *btnBad = new QPushButton("错误增行（不带通知）", &window);

    auto *bar = new QHBoxLayout;
    bar->addWidget(btnAdd);
    bar->addWidget(btnBad);
    root->addLayout(bar);
    root->addWidget(view);

    // 按钮触发模型修改
    QObject::connect(btnAdd, &QPushButton::clicked,
                     model, &TraceModel::appendRow);
    QObject::connect(btnBad, &QPushButton::clicked,
                     model, &TraceModel::appendRowWithoutNotify);

    window.resize(500, 300);
    window.show();

    return app.exec();
}

// 单文件内定义了带 Q_OBJECT 的类，需要让 moc 生成代码并包含进来
#include "main.moc"
```

### 5.2 运行观察要点

1. **窗口刚显示**：控制台出现 `rowCount -> 2`、`columnCount -> 2`，以及多次 `data(row=..., col=..., role=Display)` —— 证明 View 主动来问 Model。
2. **双击第一格改名回车**：打印 `[Delegate 写回] setData(...)` → `[Model 通知] emit dataChanged` → 紧接着 `[View 问] data(row=0, col=0, role=Display)` —— 证明编辑经 Delegate 写回，通知后 View 重新取数刷新。
3. **点“正确增行”**：打印 `beginInsertRows` → `endInsertRows` → `rowCount -> 3` → 请求新行数据。
4. **点“错误增行”**：底层容器多了元素，但界面完全不动，也没有 `rowCount` 询问；拖动窗口强制重绘有时会出现索引错位或异常 —— 这就是漏发通知的后果。

---

## 六、Delegate 的适用范围与自定义时机

默认 `QStyledItemDelegate` 已支持：

- 文本显示（`DisplayRole`）；
- 复选框（`CheckStateRole`）；
- 普通文本/数字编辑（`EditRole`，默认 `QLineEdit`）。

需要自定义 Delegate 的场景：

1. 某列要画成进度条、星级、彩色标签、圆角格子；
2. 某列要用非默认编辑控件（`QComboBox`、日期选择器、滑块）；
3. 需要特殊格式化或输入校验。

Delegate 的五个关键虚函数：

- `paint(...)`：这格怎么画；
- `createEditor(...)`：双击时创建什么编辑控件；
- `setEditorData(...)`：把 Model 当前值填入编辑器；
- `setModelData(...)`：用户改完，把值经 `model->setData()` 写回；
- `updateEditorGeometry(...)`：调整编辑器位置。

自定义 Delegate 的完整示例可对照《第三层：模型/视图与数据、网络 I/O》3.4 中的 Delegate 部分；例如可把优先级列自绘为 5 个小格，并用 `QComboBox` 编辑写回。

---

## 七、常见问题排查

**1. 为什么 `data()` 是 `const`，修改要 `setData()`？**

View 读数据极其频繁，不应改状态；修改走独立入口，便于校验并发 `dataChanged` 通知。类比：看货单不改仓库，改仓库走入库单。

**2. `QModelIndex` 能长期保存吗？**

不建议长期裸存，增删排序过滤后行号可能变。长期追踪用 `QPersistentModelIndex`。

**3. 改了 Model 界面不动，排查什么？**

① 增删是否配对 `begin/end` 且顺序正确；② 改已有项是否发 `dataChanged`；③ 是否在非主线程直接改 Model。

**4. 为什么大数据不用 `QTableWidget`？**

它每格一个对象，数据与 UI 混在一起；Model/View 只问当前可见区域，数据留在自己的容器，过滤排序由 Proxy 处理。

**5. Proxy 索引为何要转换？**

过滤/排序后 View 的第 0 行不一定是源数据第 0 行，必须 `mapToSource` / `mapFromSource`。

**6. 为什么叫 Model/View 又叫 Model/View/Delegate？**

统称 Model/View；当把单格绘制与编辑职责明确拆出时叫 Model/View/Delegate。日常普通表格用默认 Delegate，所以常说 Model/View；做自定义外观或编辑控件时必须按三层思考。

---

## 八、渐进练习路线与文档查阅

### 8.1 练习顺序

1. 跑通 `MvTraceLab`，看日志理解“View 来问、setData 写回、dataChanged 刷新”；
2. 增加删除功能：`beginRemoveRows` → `erase` → `endRemoveRows`；
3. 增加复选框列：`flags` 加 `ItemIsUserCheckable`，`data` 返回 `CheckStateRole`，`setData` 处理勾选；
4. 接入 `QSortFilterProxyModel` + 搜索框，再故意不 `mapToSource` 删除一次，观察删错行；
5. 自定义 `QStyledItemDelegate`：把数值列画成进度条或用 `QComboBox` 编辑；
6. 接 JSON 保存/加载：`Model ↔ QJsonArray ↔ QFile`，启动恢复数据。

### 8.2 官方文档查阅

- Overview：`Model/View Programming`（重点看 Inserting/Removing Rows、Delegate 章节）
- 类参考：`QAbstractItemModel`、`QAbstractTableModel`、`QAbstractListModel`、`QModelIndex`、`QPersistentModelIndex`、`QSortFilterProxyModel`、`QStyledItemDelegate`
- F1 光标位置：`beginInsertRows`、`dataChanged`、`mapToSource`、`setModel`、`setItemDelegate`
- 示例：Qt Creator 欢迎模式搜索 `Model View`，先跑再对照 `TraceModel` 看调用差异。

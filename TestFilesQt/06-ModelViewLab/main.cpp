#include <QApplication>            // 应用程序对象，负责启动主事件循环
#include <QWidget>                 // 基础窗口控件
#include <QVBoxLayout>             // 垂直布局
#include <QHBoxLayout>             // 水平布局
#include <QTableView>              // 表格视图
#include <QPushButton>             // 按钮控件
#include <QLineEdit>               // 单行输入框
#include <QComboBox>               // 下拉框，用于优先级编辑
#include <QStyledItemDelegate>     // 自定义单元格绘制/编辑基类
#include <QSortFilterProxyModel>   // 排序/过滤代理模型
#include <QAbstractTableModel>     // 自定义表格模型基类
#include <QPainter>                // 自绘工具
#include <QHeaderView>             // 表头视图
#include <QMessageBox>             // 消息对话框
#include <QString>                 // 字符串类型
#include <QVariant>                // 通用数据容器（Model/View 数据传递）
#include <QList>                   // 列表容器
#include <QStyle>                  // 样式接口，Delegate 绘制背景时使用
#include <QColor>                  // 颜色
#include <QRect>                   // 整数矩形
#include <QtGlobal>                // qBound 等全局工具
#include <algorithm>               // std::sort / std::unique
#include <functional>              // std::greater

// ============================================================
// ModelViewLab 的程序入口：任务表格的模型、视图、排序代理与自定义委托演示
// ============================================================

// ============================================================
// 任务数据结构
// Model 底层仓库保存的就是 TaskItem 对象。
// ============================================================
struct TaskItem {
    QString title;      // 任务名称
    int priority = 1;   // 优先级：1~5，默认 1
    bool done = false;  // 是否完成，默认未完成
};

// ============================================================
// 自定义表格模型：继承 QAbstractTableModel
//
// Model/View 架构中的 Model 只负责“数据仓库 + 数据访问协议”：
// - rowCount / columnCount 告诉 View 表格形状；
// - data 按 role 返回显示、编辑、勾选状态等数据；
// - setData 把 View/Delegate 的编辑结果写回底层数据；
// - addTask / removeTask 通过 begin/end 通知 View 增删行。
//
// 说明：
// 本类没有自定义信号与槽，也没有自定义属性；
// dataChanged、beginInsertRows 等信号都来自基类 QAbstractItemModel。
// 因此这里不需要 Q_OBJECT 和 moc 生成代码。
// 如果后续给 TaskModel 增加自定义信号与槽，再把它拆到 taskmodel.h。
// 并加回 Q_OBJECT，同时把该头文件加入 CMake 的 qt_add_executable 列表。
// ============================================================
class TaskModel : public QAbstractTableModel {
public:
    explicit TaskModel(QObject *parent = nullptr)
        : QAbstractTableModel(parent) {}

    // 返回行数。
    // QAbstractTableModel 是扁平表格模型：
    // parent 有效时表示查询某个父节点下的子行，本模型没有层级，返回 0。
    int rowCount(const QModelIndex &parent = QModelIndex()) const override {
        if (parent.isValid()) return 0;
        return m_items.size();
    }

    // 返回列数：任务名、优先级、完成状态。
    int columnCount(const QModelIndex &parent = QModelIndex()) const override {
        if (parent.isValid()) return 0;
        return 3;
    }

    // 返回表头文字。
    // 只处理水平表头的 DisplayRole；其他表头或非 DisplayRole 返回空 QVariant，与基类默认行为一致。
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
            return QVariant();

        switch (section) {
        case 0: return QStringLiteral("任务");
        case 1: return QStringLiteral("优先级");
        case 2: return QStringLiteral("完成");
        default: return QVariant();
        }
    }

    // View/Delegate 取数据的统一入口。
    // 根据 role 返回不同语义的数据：
    // - DisplayRole：显示用文本；
    // - EditRole：编辑用值；
    // - CheckStateRole：勾选状态；
    // - UserRole：自定义用途（这里给 Delegate 提供优先级原始值）。
    QVariant data(const QModelIndex &index,
                  int role = Qt::DisplayRole) const override {
        if (!index.isValid() ||
            index.row() < 0 || index.row() >= m_items.size()) {
            return QVariant();
        }

        const TaskItem &item = m_items.at(index.row());

        switch (index.column()) {
        case 0: // 任务名
            if (role == Qt::DisplayRole || role == Qt::EditRole)
                return item.title;
            break;

        case 1: // 优先级
            if (role == Qt::DisplayRole || role == Qt::EditRole)
                return item.priority;
            // Delegate 绘制 5 个小格子时通过 UserRole 取原始优先级。
            if (role == Qt::UserRole)
                return item.priority;
            break;

        case 2: // 完成状态
            // CheckStateRole 让 View 绘制复选框并处理点击勾选。
            if (role == Qt::CheckStateRole)
                return item.done ? Qt::Checked : Qt::Unchecked;
            // DisplayRole 显示文字说明。
            if (role == Qt::DisplayRole)
                return item.done ? QStringLiteral("已完成")
                                 : QStringLiteral("未完成");
            break;
        }

        return QVariant();
    }

    // 编辑写回入口。
    // View/Delegate 修改数据后会调用 setData。
    // 返回值 true 表示写回成功，false 表示未修改/非法输入。
    bool setData(const QModelIndex &index,
                 const QVariant &value,
                 int role = Qt::EditRole) override {
        if (!index.isValid() ||
            index.row() < 0 || index.row() >= m_items.size()) {
            return false;
        }

        TaskItem &item = m_items[index.row()];

        if (index.column() == 0 && role == Qt::EditRole) {
            // 任务名：去掉首尾空白；空标题或未变化时拒绝写回。
            const QString newTitle = value.toString().trimmed();
            if (newTitle.isEmpty() || newTitle == item.title)
                return false;
            item.title = newTitle;
        } else if (index.column() == 1 && role == Qt::EditRole) {
            // 优先级：限制在 1~5；未变化时拒绝写回。
            const int newPriority = qBound(1, value.toInt(), 5);
            if (newPriority == item.priority)
                return false;
            item.priority = newPriority;
        } else if (index.column() == 2 && role == Qt::CheckStateRole) {
            // 完成状态：只接受 Checked/Unchecked。
            const bool newDone = (value.toInt() == Qt::Checked);
            if (newDone == item.done)
                return false;
            item.done = newDone;
        } else {
            return false;
        }

        // 关键：通知 View 当前单元格数据已变化，View 才会重绘。
        // 最后一个参数是变化的 role 列表，这里只通知实际修改的那个 role。
        emit dataChanged(index, index, {role});
        return true;
    }

    // 决定单元格能力（可编辑、可勾选、可选中等）。
    Qt::ItemFlags flags(const QModelIndex &index) const override {
        if (!index.isValid()) return Qt::NoItemFlags;

        Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;

        // 任务名、优先级列可编辑。
        if (index.column() == 0 || index.column() == 1)
            f |= Qt::ItemIsEditable;

        // 完成状态列可勾选
        if (index.column() == 2)
            f |= Qt::ItemIsUserCheckable;

        return f;
    }

    // 新增任务。
    // 必须严格按 beginInsertRows -> 修改数据 -> endInsertRows 顺序，
    // 这样 View、Proxy 和 selectionModel 才能同步更新。
    void addTask(const QString &title) {
        const int row = m_items.size();      // 新行插入到末尾
        beginInsertRows(QModelIndex(), row, row);
        m_items.push_back(TaskItem{title, 1, false});
        endInsertRows();
    }

    // 删除指定行。
    // 同样必须严格配对 beginRemoveRows/endRemoveRows。
    void removeTask(int row) {
        if (row < 0 || row >= m_items.size()) return;
        beginRemoveRows(QModelIndex(), row, row);
        m_items.removeAt(row);
        endRemoveRows();
    }

    // 只读访问底层数据（演示/调试用）。
    QList<TaskItem> items() const { return m_items; }

private:
    QList<TaskItem> m_items; // 真正的底层数据仓库
};

// ============================================================
// 自定义 Delegate：负责“优先级”列的显示与编辑
//
// 职责：
// 1. createEditor/setEditorData/setModelData：编辑时用 QComboBox 选 1~5；
// 2. paint：不显示普通数字，而是把优先级画成 5 个小格子，高亮前 val 个；
// 3. updateEditorGeometry：让编辑器覆盖单元格区域。
//
// 本类只重写 QStyledItemDelegate 的虚函数，没有自定义信号与槽，
// 因此不需要 Q_OBJECT。
// ============================================================
class PriorityDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    // 创建编辑控件：优先级列用 QComboBox，其他列交给基类默认编辑器。
    QWidget *createEditor(QWidget *parent,
                          const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override {
        if (index.column() != 1)
            return QStyledItemDelegate::createEditor(parent, option, index);

        auto *box = new QComboBox(parent);
        box->addItems({"1", "2", "3", "4", "5"});
        return box;
    }

    // 编辑器创建后，从 Model 取当前值并写入编辑器。
    void setEditorData(QWidget *editor, const QModelIndex &index) const override {
        if (index.column() != 1) {
            QStyledItemDelegate::setEditorData(editor, index);
            return;
        }

        auto *box = qobject_cast<QComboBox *>(editor);
        if (!box) return;

        // EditRole 拿到 1~5 的整数，下拉框索引是 0~4。
        const int val = index.data(Qt::EditRole).toInt();
        box->setCurrentIndex(qBound(0, val - 1, box->count() - 1));
    }

    // 编辑器完成编辑后，把值写回 Model。
    void setModelData(QWidget *editor,
                      QAbstractItemModel *model,
                      const QModelIndex &index) const override {
        if (index.column() != 1) {
            QStyledItemDelegate::setModelData(editor, model, index);
            return;
        }

        auto *box = qobject_cast<QComboBox *>(editor);
        if (!box) return;

        // 下拉框索引 0~4 转回优先级 1~5。
        const int val = box->currentIndex() + 1;
        model->setData(index, val, Qt::EditRole);
    }

    // 调整编辑器几何位置，使其正好覆盖当前单元格。
    void updateEditorGeometry(QWidget *editor,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override {
        Q_UNUSED(index);
        editor->setGeometry(option.rect);
    }

    // 自定义绘制：
    // 先按标准方式绘制背景/选中态/焦点框，再在其上画 5 个优先级小格。
    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        if (index.column() != 1) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }

        // 1. 先画标准背景和选中高亮。
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        opt.text.clear(); // 本列不画默认数字文字，改画格子
        QStyle *style = opt.widget ? opt.widget->style()
                                   : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

        // 2. 取优先级原始值（1~5）。
        const int val = index.data(Qt::UserRole).toInt();

        // 3. 计算 5 个格子的总宽和居中起点。
        const int gap = 4;
        const int blockW = 12;
        const int blockH = 8;

        const QRect r = option.rect;
        const int totalW = 5 * blockW + 4 * gap;
        int x = r.left() + (r.width() - totalW) / 2;
        int y = r.top() + (r.height() - blockH) / 2;

        // 4. 逐个绘制格子：前 val 个高亮，其余灰色。
        painter->save();
        // 裁剪到当前单元格，避免列宽过窄时画到相邻列。
        painter->setClipRect(option.rect);
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(Qt::NoPen);

        for (int i = 1; i <= 5; ++i) {
            painter->setBrush(i <= val ? QColor(45, 137, 239)
                                       : QColor(210, 210, 210));
            painter->drawRoundedRect(QRect(x, y, blockW, blockH), 3, 3);
            x += blockW + gap;
        }

        painter->restore();
    }
};

int main(int argc, char *argv[]) {
    // 创建 QApplication：Qt Widgets 程序必须有它，并负责启动主事件循环。
    QApplication app(argc, argv);

    // 主窗口是栈对象，生命周期覆盖整个 app.exec()。
    QWidget window;
    window.setWindowTitle("Model/View Lab");

    // 根布局：垂直排列顶部工具条和下方表格。
    auto *root = new QVBoxLayout(&window);

    // ------------------------------------------------------------
    // 顶部工具条：输入框 + 添加/删除按钮 + 搜索框
    // ------------------------------------------------------------
    auto *top = new QHBoxLayout;

    auto *edit = new QLineEdit(&window);
    edit->setPlaceholderText("输入新任务");

    auto *addBtn = new QPushButton("添加", &window);
    auto *delBtn = new QPushButton("删除选中", &window);

    auto *filterEdit = new QLineEdit(&window);
    filterEdit->setPlaceholderText("搜索任务...");

    top->addWidget(edit);
    top->addWidget(addBtn);
    top->addWidget(delBtn);
    top->addWidget(filterEdit);
    root->addLayout(top);

    // ------------------------------------------------------------
    // 核心三件套：Model -> Proxy -> View
    // Model 存数据，Proxy 做过滤/排序，View 负责显示。
    // ------------------------------------------------------------
    auto *model = new TaskModel(&window);
    model->addTask("学习 QAbstractTableModel");
    model->addTask("实现 beginInsertRows 通知");
    model->addTask("加一个自定义 Delegate");

    auto *proxy = new QSortFilterProxyModel(&window);
    proxy->setSourceModel(model);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy->setFilterKeyColumn(-1); // -1 表示所有列都参与过滤

    auto *view = new QTableView(&window);
    view->setModel(proxy);
    // 只对优先级列生效：Delegate 内部对非第 1 列会回退到默认绘制/编辑。
    view->setItemDelegate(new PriorityDelegate(view));
    view->horizontalHeader()->setStretchLastSection(true);
    // 整行选中，便于删除逻辑按行处理。
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    // 允许双击、选中后单击、按编辑键进入编辑。
    view->setEditTriggers(QAbstractItemView::DoubleClicked |
                          QAbstractItemView::SelectedClicked |
                          QAbstractItemView::EditKeyPressed);
    root->addWidget(view);

    // ------------------------------------------------------------
    // 添加任务
    // Lambda 捕获 edit 和 model 指针，context 为 &window：
    // window 销毁时连接自动断开，避免悬空调用。
    // ------------------------------------------------------------
    QObject::connect(addBtn, &QPushButton::clicked, &window,
                     [edit, model]() {
                         const QString t = edit->text().trimmed();
                         if (t.isEmpty()) return;
                         model->addTask(t);
                         edit->clear();
                     });

    // ------------------------------------------------------------
    // 删除选中
    // 注意：
    // 1. View 绑定的是 Proxy，选中的索引是代理索引；
    // 2. 删除 Model 数据前必须 mapToSource 得到源模型行号；
    // 3. 支持多选：selectedRows() 返回选中的整行；
    // 4. 必须按行号降序删除，否则删掉前一行后后续行号会偏移；
    // 5. 排序后去重，防止重复删除同一行。
    // ------------------------------------------------------------
    QObject::connect(delBtn, &QPushButton::clicked, &window,
                     [view, proxy, model]() {
                         const QModelIndexList selected =
                             view->selectionModel()->selectedRows();

                         if (selected.isEmpty()) {
                             QMessageBox::information(view, "提示",
                                                      "请先选中至少一行");
                             return;
                         }

                         QList<int> sourceRows;
                         for (const QModelIndex &proxyIdx : selected) {
                             const QModelIndex srcIdx =
                                 proxy->mapToSource(proxyIdx);
                             if (srcIdx.isValid())
                                 sourceRows.append(srcIdx.row());
                         }

                         if (sourceRows.isEmpty())
                             return;

                         // 降序排序并去重
                         std::sort(sourceRows.begin(), sourceRows.end(),
                                   std::greater<int>());
                         sourceRows.erase(
                             std::unique(sourceRows.begin(), sourceRows.end()),
                             sourceRows.end());

                         for (int row : sourceRows) {
                             model->removeTask(row);
                         }
                     });

    // ------------------------------------------------------------
    // 搜索过滤
    // 直接设置固定字符串，QSortFilterProxyModel 会自动发出布局变化信号，
    // View 随之刷新显示。
    // ------------------------------------------------------------
    QObject::connect(filterEdit, &QLineEdit::textChanged, &window,
                     [proxy](const QString &text) {
                         proxy->setFilterFixedString(text);
                     });

    window.resize(720, 420);
    window.show();

    // 进入主事件循环，直到窗口关闭。
    return app.exec();
}
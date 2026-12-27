#include "mainwindow.h"  // MainWindow 类声明

#include <QAction>       // 菜单/工具栏共享动作（Qt 6 位于 QtGui）
#include <QApplication>  // 应用对象
#include <QComboBox>     // 下拉选择
#include <QDialog>       // 非模态对话框
#include <QFormLayout>   // 表单布局
#include <QGridLayout>   // 网格布局
#include <QHBoxLayout>   // 水平布局
#include <QLabel>        // 文本标签
#include <QLineEdit>     // 单行输入
#include <QMenuBar>      // 菜单栏
#include <QMessageBox>   // 模态信息框
#include <QPushButton>   // 按钮
#include <QSizePolicy>   // 尺寸策略
#include <QSpinBox>      // 整数输入
#include <QStatusBar>    // 状态栏
#include <QTextEdit>     // 多行输入
#include <QToolBar>      // 工具栏
#include <QVBoxLayout>   // 垂直布局
#include <QWidget>       // 中心容器控件（显式包含更规范）

// ============================================================
// MainWindow 实现：菜单、工具栏、状态栏与多种布局的演示界面
// ============================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("窗口体系、控件与布局实验");

    // 1. 创建菜单/工具栏动作（同一 QAction 可复用）。
    setupActions();

    // 2. 创建中心控件与嵌套布局。
    setupCentralWidget();

    // 3. 先初始化摘要，再设置启动状态栏提示，
    //    避免 updateSummary() 中的状态栏文字把“就绪”立刻覆盖掉。
    updateSummary();
    statusBar()->showMessage("就绪");
}

void MainWindow::setupActions()
{
    // “关于”动作：菜单和工具栏共用同一个 QAction。
    auto *aboutAct = new QAction("关于", this);
    aboutAct->setStatusTip("显示关于信息");
    connect(aboutAct, &QAction::triggered, this, &MainWindow::showModalInfo);

    // “非模态窗口”动作
    auto *nonModalAct = new QAction("非模态窗口", this);
    nonModalAct->setStatusTip("打开一个非模态对话框");
    connect(nonModalAct, &QAction::triggered,
            this, &MainWindow::showNonModalDialog);

    // “清空”动作
    auto *clearAct = new QAction("清空", this);
    clearAct->setStatusTip("清空表单内容");
    connect(clearAct, &QAction::triggered, this, &MainWindow::clearForm);

    // 菜单栏
    auto *fileMenu = menuBar()->addMenu("文件");
    fileMenu->addAction(clearAct);
    fileMenu->addSeparator();
    fileMenu->addAction(aboutAct);

    auto *viewMenu = menuBar()->addMenu("窗口");
    viewMenu->addAction(nonModalAct);

    // 工具栏：复用同样的 QAction。
    auto *toolBar = addToolBar("常用");
    toolBar->addAction(clearAct);
    toolBar->addAction(nonModalAct);
    toolBar->addAction(aboutAct);
}

void MainWindow::setupCentralWidget()
{
    // QMainWindow 中心区域必须设置 centralWidget，否则中间为空。
    auto *central = new QWidget(this);
    setCentralWidget(central);

    // 根布局：从上到下
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(12, 12, 12, 12); // 四周留白
    rootLayout->setSpacing(8);                      // 子项间距

    // ------------------------------------------------------------
    // 顶部：表单区（QFormLayout）
    // ------------------------------------------------------------
    auto *formLayout = new QFormLayout;
    formLayout->setSpacing(8);

    m_nameEdit = new QLineEdit(central);
    m_nameEdit->setPlaceholderText("请输入姓名");
    // 单行输入框：水平方向可扩展，垂直高度固定。
    m_nameEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_ageSpin = new QSpinBox(central);
    m_ageSpin->setRange(0, 150);
    m_ageSpin->setValue(18);
    m_ageSpin->setSuffix(" 岁");

    m_roleCombo = new QComboBox(central);
    m_roleCombo->addItems({"学生", "开发者", "设计师", "其他"});

    m_remarkEdit = new QTextEdit(central);
    m_remarkEdit->setPlaceholderText("备注（多行文本）");
    // 多行文本：水平、垂直都尽量占满可用空间。
    m_remarkEdit->setSizePolicy(QSizePolicy::Expanding,
                                QSizePolicy::Expanding);

    // QFormLayout 自动按“标签 + 输入控件”成对排布。
    formLayout->addRow("姓名：", m_nameEdit);
    formLayout->addRow("年龄：", m_ageSpin);
    formLayout->addRow("身份：", m_roleCombo);
    formLayout->addRow("备注：", m_remarkEdit);

    // 拉伸比例 1：表单区占主要垂直空间。
    rootLayout->addLayout(formLayout, 1);

    // ------------------------------------------------------------
    // 中部：按钮区（QGridLayout）
    // ------------------------------------------------------------
    auto *gridLayout = new QGridLayout;
    gridLayout->setSpacing(6);

    auto *btnClear = new QPushButton("清空", central);
    auto *btnModal = new QPushButton("模态信息框", central);
    auto *btnNonModal = new QPushButton("非模态窗口", central);

    // 同一行三列摆放三个按钮。
    gridLayout->addWidget(btnClear, 0, 0);
    gridLayout->addWidget(btnModal, 0, 1);
    gridLayout->addWidget(btnNonModal, 0, 2);

    rootLayout->addLayout(gridLayout);

    // ------------------------------------------------------------
    // 底部：摘要区（QHBoxLayout + 弹簧）
    // ------------------------------------------------------------
    auto *summaryLayout = new QHBoxLayout;

    m_summaryLabel = new QLabel(central);
    m_summaryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    // 标签用 stretch=0（按自身建议大小靠左），弹簧占剩余空间。
    summaryLayout->addWidget(m_summaryLabel, 0);
    summaryLayout->addStretch(1);

    rootLayout->addLayout(summaryLayout);

    // ------------------------------------------------------------
    // 信号与槽：输入变化实时刷新摘要
    // ------------------------------------------------------------
    connect(m_nameEdit, &QLineEdit::textChanged,
            this, &MainWindow::updateSummary);

    // Qt 5 的 QSpinBox::valueChanged 有 int 与 QString 两个重载，Qt 6 只保留 int；用 qOverload<int> 明确写出参数类型。
    connect(m_ageSpin, qOverload<int>(&QSpinBox::valueChanged),
            this, &MainWindow::updateSummary);

    connect(m_roleCombo, &QComboBox::currentTextChanged,
            this, &MainWindow::updateSummary);

    connect(m_remarkEdit, &QTextEdit::textChanged,
            this, &MainWindow::updateSummary);

    // 按钮连接
    connect(btnClear, &QPushButton::clicked,
            this, &MainWindow::clearForm);
    connect(btnModal, &QPushButton::clicked,
            this, &MainWindow::showModalInfo);
    connect(btnNonModal, &QPushButton::clicked,
            this, &MainWindow::showNonModalDialog);
}

void MainWindow::updateSummary()
{
    const QString name = m_nameEdit->text().trimmed();
    const int age = m_ageSpin->value();
    const QString role = m_roleCombo->currentText();
    const QString remark = m_remarkEdit->toPlainText().trimmed();

    QString summary = QString("摘要：%1｜%2岁｜%3")
                          .arg(name.isEmpty() ? "（未填写姓名）" : name)
                          .arg(age)
                          .arg(role);

    if (!remark.isEmpty()) {
        summary += QString("｜备注：%1").arg(
            remark.left(20) + (remark.size() > 20 ? "..." : ""));
    }

    m_summaryLabel->setText(summary);
    statusBar()->showMessage("表单已更新");
}

void MainWindow::clearForm()
{
    // 这些 set/clear 会触发各自信号，使 updateSummary() 自动刷新摘要；
    // 最后再把状态栏改成“已清空表单”。
    m_nameEdit->clear();
    m_ageSpin->setValue(18);
    m_roleCombo->setCurrentIndex(0);
    m_remarkEdit->clear();

    statusBar()->showMessage("已清空表单");
}

void MainWindow::showModalInfo()
{
    // QMessageBox::information 内部是模态 exec()，会开启局部事件循环，
    // 关闭后函数才返回；期间主窗口不可操作。
    QMessageBox::information(
        this,
        "关于",
        "这是窗口体系、控件与布局的实验程序。\n"
        "演示了 QMainWindow、QFormLayout、QGridLayout、QHBoxLayout、QAction 等。");
}

void MainWindow::showNonModalDialog()
{
    // 每次点击创建新的非模态对话框，并设为关闭时自动销毁，避免重复打开泄漏。
    auto *dialog = new QDialog(this);
    dialog->setWindowTitle("非模态窗口");
    dialog->setAttribute(Qt::WA_DeleteOnClose);

    auto *layout = new QVBoxLayout(dialog);

    auto *label = new QLabel("这是一个非模态对话框。\n"
                             "主窗口仍可同时操作。", dialog);
    auto *btnClose = new QPushButton("关闭", dialog);

    layout->addWidget(label);
    layout->addWidget(btnClose);

    // 点击按钮关闭对话框
    connect(btnClose, &QPushButton::clicked, dialog, &QDialog::close);

    // 非模态显示：show() 立即返回，不阻塞主窗口事件循环。
    dialog->resize(260, 120);
    dialog->show();
}
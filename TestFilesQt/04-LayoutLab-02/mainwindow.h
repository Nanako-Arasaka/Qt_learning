#pragma once

#include <QMainWindow>   // 主窗口基类
#include <QString>       // 摘要/提示文本

// ============================================================
// 自定义主窗口 MainWindow：演示 QMainWindow、布局嵌套与对话框
//
// 作用：
// 1. 演示 QMainWindow 的菜单栏、工具栏、状态栏与中心控件，以及 QAction 在菜单和工具栏之间复用；
// 2. 演示 QFormLayout / QGridLayout / QHBoxLayout / QVBoxLayout 嵌套；
// 3. 演示输入控件信号实时更新摘要；
// 4. 演示模态 QMessageBox 与非模态 QDialog 的显示与释放方式。
// ============================================================

// 前向声明控件类型，减少头文件依赖；
// 完整定义在 mainwindow.cpp 中再包含。
class QLineEdit;
class QSpinBox;
class QComboBox;
class QTextEdit;
class QLabel;
class QAction;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    // 输入变化时刷新底部摘要。
    void updateSummary();

    // 清空表单
    void clearForm();

    // 模态信息框示例
    void showModalInfo();

    // 非模态对话框示例
    void showNonModalDialog();

private:
    // 创建菜单/工具栏动作并连接槽。
    void setupActions();

    // 创建中心控件及嵌套布局。
    void setupCentralWidget();

    // 表单控件指针：均归属主窗口对象树，不需要手动 delete。
    QLineEdit *m_nameEdit = nullptr;
    QSpinBox  *m_ageSpin = nullptr;
    QComboBox *m_roleCombo = nullptr;
    QTextEdit *m_remarkEdit = nullptr;
    QLabel    *m_summaryLabel = nullptr;
};
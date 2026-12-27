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
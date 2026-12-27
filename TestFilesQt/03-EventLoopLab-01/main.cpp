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
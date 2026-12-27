#include <QApplication>   // 应用对象，负责事件循环
#include <QWidget>        // 控件基类
#include <QVBoxLayout>    // 垂直布局
#include <QPushButton>    // 按钮
#include <QPainter>       // QPainter 自绘
#include <QFile>          // 读取 qrc 中的 style.qss
#include <QString>        // 字符串
#include <QColor>         // 颜色
#include <QRectF>         // 浮点矩形，用于绘制圆形区域
#include <QPointF>        // 浮点坐标
#include <QSize>          // sizeHint 返回尺寸
#include <QSizePolicy>    // 尺寸策略
#include <QtGlobal>       // qWarning

// ============================================================
// 自定义 LED 指示灯控件 LedIndicator：用 QPainter 在 paintEvent 中自绘圆形指示灯
//
// 要点：
// 1. 本类没有自定义信号与槽，因此不需要 Q_OBJECT；
// 2. toggle() 是普通成员函数，也可以直接作为新式 connect 的槽；
// 3. 重写 sizeHint() 并设置最小尺寸，避免在布局中被压扁；
// 4. 绘制时取内切正方形，保证控件非正方形时仍然画正圆。
// ============================================================
class LedIndicator : public QWidget {
public:
    explicit LedIndicator(QWidget *parent = nullptr)
        : QWidget(parent), m_on(false) {
        // 防止在布局中被压到过小。
        setMinimumSize(80, 80);

        // 水平/垂直都允许扩展，占据剩余空间。
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    // 设置开关状态；只有状态变化时才请求重绘。
    void setOn(bool on) {
        if (m_on == on) {
            return;
        }
        m_on = on;
        update();   // 投递 QPaintEvent，由事件循环触发 paintEvent
    }

    bool isOn() const {
        return m_on;
    }

    // 翻转状态，供按钮点击直接连接。
    void toggle() {
        setOn(!m_on);
    }

    // 给布局管理器提供首选尺寸。
    QSize sizeHint() const override {
        return QSize(140, 140);
    }

protected:
    // 所有 QPainter 绘制都放在 paintEvent 中。
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);

        // 抗锯齿，让圆形边缘平滑。
        p.setRenderHint(QPainter::Antialiasing);

        // 留出 10px 边距
        QRectF r = rect().adjusted(10, 10, -10, -10);

        // 尺寸过小时直接返回，避免绘制无效矩形。
        if (r.width() <= 0 || r.height() <= 0) {
            return;
        }

        // 取 r 的内切正方形，保证无论控件宽高如何都画正圆。
        const qreal side = qMin(r.width(), r.height());
        const QPointF center = r.center();

        QRectF circleRect(center.x() - side / 2.0,
                          center.y() - side / 2.0,
                          side,
                          side);

        p.setPen(Qt::NoPen);
        p.setBrush(m_on ? QColor(0, 200, 0)      // 开：绿色
                        : QColor(200, 200, 200)); // 关：灰色
        p.drawEllipse(circleRect);
    }

private:
    bool m_on;   // 当前 LED 开关状态
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 1. 从 .qrc 资源加载 QSS 样式表。
    QFile qss(":/style.qss");
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
        // 按 UTF-8 转 QString 后设置到应用。
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
    } else {
        // 资源路径错误时给出提示，避免样式静默失效。
        qWarning("Failed to load :/style.qss");
    }

    // 2. 创建窗口和垂直布局。
    // window 是栈对象，子控件由对象树自动管理。
    QWidget window;
    auto *layout = new QVBoxLayout(&window);

    auto *led = new LedIndicator(&window);
    auto *btn = new QPushButton("Toggle LED", &window);

    layout->addWidget(led);
    layout->addWidget(btn);

    // 3. 按钮点击直接连接 LedIndicator::toggle()：
    // 用 led 作为 context：led 销毁时连接自动断开；
    // 函数指针语法可编译期检查签名，普通成员函数也可作为槽。
    QObject::connect(btn, &QPushButton::clicked,
                     led, &LedIndicator::toggle);

    window.resize(240, 300);
    window.show();

    return app.exec();
}
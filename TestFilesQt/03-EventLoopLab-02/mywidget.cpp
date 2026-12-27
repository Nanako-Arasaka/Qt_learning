#include "mywidget.h"        // MyWidget 类声明
#include "customevent.h"     // 自定义事件 MyCustomEvent 定义

#include <QMouseEvent>       // QMouseEvent
#include <QPaintEvent>       // QPaintEvent
#include <QTimerEvent>       // QTimerEvent
#include <QKeyEvent>         // QKeyEvent
#include <QPainter>          // QPainter 自绘
#include <QCoreApplication>  // postEvent / sendEvent
#include <QDebug>            // 控制台日志
#include <QPushButton>       // 子按钮，用于事件过滤器演示
#include <QVBoxLayout>       // 布局
#include <QFont>             // 字体
#include <QRectF>            // 浮点矩形
#include <QPointF>           // 浮点坐标
#include <QSize>             // sizeHint
#include <QSizePolicy>       // 尺寸策略
#include <QColor>            // 颜色
#include <QtGlobal>          // qMin

// ============================================================
// MyWidget 实现：重写事件处理函数并自绘事件分发示意
//
// 要点：
// 1. mousePressEvent / timerEvent / eventFilter 记录事件来源，paintEvent 负责绘制界面。
// 2. 自定义事件由 postEvent（异步）与 sendEvent（同步）送入 event()，再按类型分发。
// ============================================================

MyWidget::MyWidget(QWidget *parent)
    : QWidget(parent)
{
    // 1. 设置窗口基本属性。
    setWindowTitle("事件驱动模型实验 (Event Loop Lab)");
    setMinimumSize(460, 340);

    // 允许控件接收键盘焦点，便于后续扩展键盘事件实验。
    setFocusPolicy(Qt::StrongFocus);

    // 水平/垂直都允许扩展，配合布局自适应。
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // 2. 布局与底部按钮：
    //    上方留白作为画布，点击画布空白区会触发 MyWidget::mousePressEvent；
    //    底部放一个按钮，并给它安装事件过滤器，演示拦截按钮事件。
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    // 弹簧把按钮推到下方，同时让上方空白区域占据大部分鼠标点击范围。
    layout->addStretch(1);

    m_filterBtn = new QPushButton(
        "事件过滤器演示按钮（点击/空格会被拦截）", this);
    layout->addWidget(m_filterBtn);

    // 把当前 MyWidget 安装为目标按钮的事件过滤器：
    // 之后发往 m_filterBtn 的事件会先进入 MyWidget::eventFilter()。
    m_filterBtn->installEventFilter(this);

    // 3. 启动定时器：
    //    startTimer(1000) 每 1000ms 向当前对象投递一个 QTimerEvent。
    //    保存返回的 timerId，便于析构时 killTimer。
    m_timerId = startTimer(1000);

    qDebug() << "[构造] MyWidget 创建完成，timerId =" << m_timerId;
}

MyWidget::~MyWidget()
{
    // 规范做法：对象析构前关闭自己启动的定时器，避免资源或事件残留。
    if (m_timerId != 0) {
        killTimer(m_timerId);
        m_timerId = 0;
    }
    qDebug() << "[析构] MyWidget 已销毁";
}

bool MyWidget::event(QEvent *e)
{
    // 1. 自定义事件优先在总入口 event() 中识别：
    //    标准事件分发函数（mousePressEvent 等）不认识 MyCustomEvent。
    if (e->type() == MyCustomEvent::Type) {
        auto *ce = static_cast<MyCustomEvent *>(e);

        m_customValue = ce->value();
        m_lastSync = ce->isSyncMode();

        qDebug() << "[event] 收到自定义事件，值 =" << m_customValue
                 << "方式 =" << (m_lastSync ? "sendEvent(同步)"
                                            : "postEvent(异步)");

        // 请求重绘：投递 QPaintEvent，由事件循环稍后合并处理。
        update();
        return true; // 返回 true：事件已处理，不再继续传递
    }

    // 2. 其他标准事件交回基类继续分派：
    //    例如鼠标事件会继续进入 mousePressEvent()，绘制进入 paintEvent()。
    return QWidget::event(e);
}

void MyWidget::mousePressEvent(QMouseEvent *e)
{
    ++m_clicks;
    const int value = m_clicks * 10;

    // 1. 根据鼠标键位分别演示两种事件发送方式：
    //    - 左键：postEvent 异步投递，进入事件队列，等当前函数返回后由事件循环处理；
    //    - 右键：sendEvent 同步派发，立即进入 event() 处理完才返回。
    if (e->button() == Qt::LeftButton) {
        m_lastEventSource = "鼠标左键 postEvent（异步）";

        qDebug() << "[mousePressEvent] 左键点击位置:" << e->position()
                 << "次数:" << m_clicks
                 << "-> postEvent 异步投递值:" << value;

        // postEvent 接管堆事件所有权：处理完后 Qt 自动 delete，不能自行 delete。
        auto *ce = new MyCustomEvent(value, false);
        QCoreApplication::postEvent(this, ce);
    } else if (e->button() == Qt::RightButton) {
        m_lastEventSource = "鼠标右键 sendEvent（同步）";

        qDebug() << "[mousePressEvent] 右键点击位置:" << e->position()
                 << "次数:" << m_clicks
                 << "-> sendEvent 同步发送值:" << value;

        // sendEvent 不转移所有权：使用栈上事件对象即可，函数返回即销毁。
        MyCustomEvent ce(value, true);
        QCoreApplication::sendEvent(this, &ce);

        // 注意：此时 event() 已经同步执行完，m_customValue 已更新。
    }

    // 2. 请求重绘：
    //    - 左键时：本次 update 触发的 paintEvent 可能在自定义事件之前，
    //      因此可能先显示旧的 m_customValue，随后自定义事件再触发一次 update；
    //    - 右键时：sendEvent 已经同步更新了 m_customValue，本次 update 直接显示新值。
    update();
}

void MyWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // 1. 绘制背景卡片
    const QRectF bg = rect().adjusted(10, 10, -10, -10);
    if (bg.width() <= 0 || bg.height() <= 0) {
        return;
    }

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(245, 247, 250));
    p.drawRoundedRect(bg, 10, 10);

    // 2. 绘制状态文字
    QFont titleFont = p.font();
    titleFont.setPointSize(11);
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(30, 40, 50));

    const QRectF titleRect(bg.left() + 16, bg.top() + 12,
                           bg.width() - 32, 28);
    p.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
               "事件驱动模型实验（空白区左键=异步，右键=同步）");

    QFont bodyFont = p.font();
    bodyFont.setPointSize(10);
    bodyFont.setBold(false);
    p.setFont(bodyFont);
    p.setPen(QColor(55, 65, 75));

    const QString info =
        QString("画布点击次数：%1\n"
                "最近自定义值：%2\n"
                "事件发送方式：%3\n"
                "最近事件来源：%4\n"
                "定时器触发次数（每秒 +1）：%5")
            .arg(m_clicks)
            .arg(m_customValue)
            .arg(m_lastSync ? "同步 sendEvent" : "异步 postEvent")
            .arg(m_lastEventSource.isEmpty() ? "暂无" : m_lastEventSource)
            .arg(m_timerTicks);

    const QRectF bodyRect(bg.left() + 16, bg.top() + 52,
                          bg.width() - 32, bg.height() - 120);
    p.drawText(bodyRect, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, info);

    // 3. 绘制一个小状态圆点：定时器每触发一次，颜色/亮度略有变化，便于肉眼确认事件循环在跑。
    const qreal side = 28.0;
    const QPointF center(bg.right() - 30.0, bg.top() + 30.0);
    QRectF dotRect(center.x() - side / 2.0,
                   center.y() - side / 2.0,
                   side, side);

    const bool blink = (m_timerTicks % 2 == 0);
    p.setPen(Qt::NoPen);
    p.setBrush(blink ? QColor(45, 137, 239) : QColor(120, 190, 255));
    p.drawEllipse(dotRect);
}

void MyWidget::timerEvent(QTimerEvent *e)
{
    // 只处理自己启动的那个定时器，避免误处理其他定时器事件。
    if (e->timerId() != m_timerId) {
        QWidget::timerEvent(e);
        return;
    }

    ++m_timerTicks;
    qDebug() << "[timerEvent] 定时器触发（事件循环驱动），累计次数:"
             << m_timerTicks;

    // 请求重绘，让右上角小圆点交替变色，直观显示事件循环活跃。
    update();
}

bool MyWidget::eventFilter(QObject *watched, QEvent *event)
{
    // 仅拦截目标按钮 m_filterBtn 的事件。
    if (watched == m_filterBtn) {
        // 情况 1：拦截鼠标左键按下。
        if (event->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton) {
                ++m_clicks;
                const int value = m_clicks * 10;

                qDebug() << "[eventFilter] 拦截按钮鼠标左键按下，"
                         << "改为同步触发自定义事件，值 =" << value;

                m_lastEventSource = "事件过滤器拦截按钮鼠标点击";
                MyCustomEvent ce(value, true);
                QCoreApplication::sendEvent(this, &ce);
                update();

                // 返回 true：表示事件已被处理并拦截，按钮不会再收到这次按下事件。
                return true;
            }
        }

        // 情况 2：拦截空格键（按钮获得焦点时按空格）。
        if (event->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (ke->key() == Qt::Key_Space) {
                ++m_clicks;
                const int value = m_clicks * 10;

                qDebug() << "[eventFilter] 拦截按钮空格键，"
                         << "改为同步触发自定义事件，值 =" << value;

                m_lastEventSource = "事件过滤器拦截空格键";
                MyCustomEvent ce(value, true);
                QCoreApplication::sendEvent(this, &ce);
                update();

                // 返回 true：拦截这次按键，按钮不会触发默认点击动画/clicked。
                return true;
            }
        }
    }

    // 其他情况不拦截，交回基类继续正常分发。
    return QWidget::eventFilter(watched, event);
}
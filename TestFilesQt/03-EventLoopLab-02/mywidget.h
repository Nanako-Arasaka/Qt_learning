#pragma once

#include <QWidget>    // 自定义控件基类
#include <QString>    // 最近一次事件来源描述

// ============================================================
// 自定义窗口/画布控件 MyWidget
//
// 作用：
// 1. 重写 event() 处理自定义事件 MyCustomEvent，重写 timerEvent() 演示事件循环驱动的定时器；
// 2. 重写 mousePressEvent() 演示 postEvent / sendEvent；
// 3. 重写 paintEvent() 用 QPainter 自绘当前状态；
// 4. 重写 eventFilter() 演示事件过滤器拦截子按钮事件。
// ============================================================

// 前向声明事件与子控件类型，减少头文件依赖；
// 完整定义在 mywidget.cpp 中再包含。
class QEvent;
class QMouseEvent;
class QPaintEvent;
class QTimerEvent;
class QKeyEvent;
class QPushButton;

class MyWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MyWidget(QWidget *parent = nullptr);
    ~MyWidget() override;

protected:
    // 事件总入口：标准事件之外，自定义事件先在这里识别。
    bool event(QEvent *e) override;

    // 鼠标按下：左键 postEvent（异步），右键 sendEvent（同步）。
    void mousePressEvent(QMouseEvent *e) override;

    // 绘制事件：用 QPainter 画出点击次数、自定义值、定时器计数等。
    void paintEvent(QPaintEvent *e) override;

    // 定时器事件：由 startTimer() 触发。
    void timerEvent(QTimerEvent *e) override;

    // 事件过滤器：拦截子按钮的鼠标按下/空格键，演示过滤器机制。
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    int m_clicks = 0;          // 鼠标点击次数
    int m_customValue = 0;     // 最近一次自定义事件携带的值
    int m_timerTicks = 0;      // 定时器触发次数
    int m_timerId = 0;         // startTimer() 返回的定时器 ID，用于析构清理
    bool m_lastSync = false;   // 最近一次自定义事件是同步还是异步
    QString m_lastEventSource; // 最近一次自定义事件来源描述

    QPushButton *m_filterBtn = nullptr; // 用于演示事件过滤器的按钮
};
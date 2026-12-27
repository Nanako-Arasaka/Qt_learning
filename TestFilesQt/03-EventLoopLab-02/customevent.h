#pragma once

#include <QEvent>   // 自定义事件必须继承 QEvent

// ============================================================
// 自定义事件类 MyCustomEvent：携带整型数据并区分同步/异步模式
//
// 作用：
// 1. 演示如何定义用户自己的事件类型；
// 2. 配合 QCoreApplication::postEvent（异步）与 sendEvent（同步）使用；
// 3. 在 MyWidget::event() 中按类型识别并处理。
// ============================================================
class MyCustomEvent : public QEvent
{
public:
    // 自定义事件类型必须从 QEvent::User 之后开始分配，
    // 避免与 Qt 内置事件类型冲突。
    // 使用 QEvent::User + 1 表示本实验专有事件。
    static constexpr QEvent::Type Type =
        static_cast<QEvent::Type>(QEvent::User + 1);

    // 构造函数：
    // - value：携带的业务数值；
    // - syncMode：仅用于日志/界面标识，区分本次是同步发送还是异步投递。
    explicit MyCustomEvent(int value, bool syncMode)
        : QEvent(Type), m_value(value), m_syncMode(syncMode) {}

    // 读取事件携带的数值
    int value() const { return m_value; }

    // 是否由 sendEvent 同步发送（true）或 postEvent 异步投递（false）。
    bool isSyncMode() const { return m_syncMode; }

private:
    int m_value = 0;        // 自定义事件携带的整数值
    bool m_syncMode = false; // 同步/异步标识，方便观察日志
};
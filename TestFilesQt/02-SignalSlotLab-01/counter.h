#pragma once                 // 防止头文件被重复包含
#include <QObject>           // 必须继承 QObject 才能使用信号与槽/元对象

// ============================================================
// Counter 类声明：带 Q_OBJECT、不依赖界面的纯逻辑计数器，increment 槽触发 valueChanged 信号
// ============================================================

class Counter : public QObject {
    Q_OBJECT                 // 必须写：触发 moc 生成元对象代码

public:
    // 构造函数：parent 默认 nullptr，也可以挂到父对象树。
    explicit Counter(QObject *parent = nullptr)
        : QObject(parent), m_value(0) {}

    // 普通只读接口，获取当前值。
    int value() const { return m_value; }

public slots:
    // 槽函数：可由 connect 绑定，也可通过 invokeMethod 调用。
    void increment() {
        ++m_value;
        // emit 只是空宏提示；真正执行的是 moc 生成的 valueChanged 函数体。
        emit valueChanged(m_value);
    }

signals:
    // 信号：只声明、不实现（实现由 moc 自动生成）。
    // 返回类型通常是 void，参数会被打包进元对象调用。
    void valueChanged(int newValue);

private:
    int m_value = 0;         // 计数器内部状态
};
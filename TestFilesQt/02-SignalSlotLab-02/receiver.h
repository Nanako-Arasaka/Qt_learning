#pragma once

#include <QObject>    // QObject 基类、Q_OBJECT 与 slots
#include <QString>    // 接收者名称与字符串信号参数
#include <QDebug>     // 槽函数中的调试输出

// ============================================================
// 接收者 Receiver：定义整型与字符串信号的槽函数
// ============================================================
class Receiver : public QObject {
    Q_OBJECT

public:
    explicit Receiver(const QString &name, QObject *parent = nullptr)
        : QObject(parent), m_name(name) {}

    ~Receiver() override {
        qDebug() << "[Receiver 析构]" << m_name;
    }

    const QString &name() const { return m_name; }

public slots:
    void onIntNotify(int code) {
        qDebug() << "[槽 onIntNotify]" << m_name << "收到 code =" << code;
    }

    void onStringNotify(const QString &text) {
        qDebug() << "[槽 onStringNotify]" << m_name << "收到 text =" << text;
    }

    void onValueChanged(int value) {
        qDebug() << "[槽 onValueChanged]" << m_name << "收到 value =" << value;
    }

private:
    QString m_name;
};
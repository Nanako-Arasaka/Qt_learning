#pragma once

#include <QObject>    // QObject 基类与 Q_OBJECT
#include <QString>    // QString 重载信号参数

// ============================================================
// 发送者 Sender：定义重载信号与普通信号，重载信号连接时需用 qOverload 选择
// ============================================================
class Sender : public QObject {
    Q_OBJECT

public:
    explicit Sender(QObject *parent = nullptr) : QObject(parent) {}

    // 发射整型重载信号
    void emitNotify(int code) {
        emit notify(code); // 调用 moc 生成的重载版本
    }

    // 发射字符串重载信号
    void emitNotify(const QString &text) {
        emit notify(text);
    }

signals:
    // 重载信号：同名不同参数，连接时需用 qOverload 明确选择。
    void notify(int code);
    void notify(const QString &text);

    // 普通单参数信号
    void valueChanged(int value);
};
#pragma once

#include <QObject>  // QObject 基类与 Q_OBJECT
#include <QString>  // 对象名称类型

// ============================================================
// MyObject 类声明：带 Q_OBJECT、不参与界面显示的普通对象，用于观察手动 delete 与 deleteLater 的销毁时机
// ============================================================

class MyObject : public QObject {
    Q_OBJECT             // 用于元对象、qobject_cast、metaObject()->className()

public:
    explicit MyObject(const QString &name, QObject *parent = nullptr);

    ~MyObject() override;

    QString name() const;

private:
    QString m_name;
};
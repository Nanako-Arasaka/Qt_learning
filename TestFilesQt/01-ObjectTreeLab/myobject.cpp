#include "myobject.h"  // MyObject 类声明
#include <QDebug>      // 析构时的日志输出

// ============================================================
// MyObject 的实现：构造时保存名称，析构时打印名称
// ============================================================

MyObject::MyObject(const QString &name, QObject *parent)
    : QObject(parent), m_name(name)
{
}

MyObject::~MyObject()
{
    qDebug() << "[析构] MyObject:" << m_name;
}

QString MyObject::name() const
{
    return m_name;
}
#pragma once

#include <QString>    // TaskProgress::message 使用 QString
#include <QMetaType>  // Q_DECLARE_METATYPE 需要

// ============================================================
// 自定义任务进度结构 TaskProgress：用于跨线程信号与槽传递
//
// 要点：
// 1. 可拷贝（普通结构体默认支持）；
// 2. 通过 Q_DECLARE_METATYPE 声明为元类型；
// 3. 跨线程 QueuedConnection 传递前，在首次连接之前调用 qRegisterMetaType<TaskProgress>() 注册，
//    否则 Qt 无法把参数拷贝并投递到目标线程事件队列。
// ============================================================
struct TaskProgress {
    int current = 0;    // 已完成步骤数
    int total = 0;      // 总步骤数
    QString message;    // 当前步骤描述
};

// 编译期声明：让 QVariant、信号与槽队列连接认识这个类型。
Q_DECLARE_METATYPE(TaskProgress)
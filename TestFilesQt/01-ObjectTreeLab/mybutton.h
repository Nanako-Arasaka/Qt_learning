#pragma once

#include <QPushButton>   // MyButton 继承自 QPushButton

// ============================================================
// MyButton 类声明：析构时打印文字的按钮，用于观察对象树释放顺序
// ============================================================

class MyButton : public QPushButton {
    Q_OBJECT             // 必须有，触发 moc 生成元对象代码

public:
    // 继承基类构造函数，避免重复写构造逻辑。
    using QPushButton::QPushButton;

    // 重写析构函数：对象销毁时输出按钮文字。
    ~MyButton() override;
};
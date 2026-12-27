# ============================================================
# ObjectTreeLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 与 MyButton、MyObject 的实现编译成可执行程序 ObjectTreeLab；
# 3. 由 AUTOMOC 扫描 mybutton.h、myobject.h 中的 Q_OBJECT 并生成 moc 代码。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(ObjectTreeLab LANGUAGES CXX)

# 查找 Qt 6 的 Core 和 Widgets 模块。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# 自动开启 AUTOMOC / AUTOUIC / AUTORCC 等 Qt 标准设置。
qt_standard_project_setup()

# 定义可执行目标
# 注意：所有带 Q_OBJECT 的头文件及其对应 .cpp 都必须列在这里，
# 否则 AUTOMOC 可能扫描不到，导致信号与槽或元对象缺失。
qt_add_executable(ObjectTreeLab
    WIN32 MACOSX_BUNDLE
    main.cpp
    mybutton.h
    mybutton.cpp
    myobject.h
    myobject.cpp
)

# 链接 Qt 模块
target_link_libraries(ObjectTreeLab PRIVATE
    Qt::Core
    Qt::Widgets
)
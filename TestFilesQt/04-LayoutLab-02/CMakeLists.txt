# ============================================================
# LayoutLab-02 的 CMake 构建脚本
#
# 作用：
# 1. 找到 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 与 MainWindow 源码编译成可执行程序；
# 3. 让 AUTOMOC 自动扫描 mainwindow.h 中的 Q_OBJECT 并生成 moc 代码。
# ============================================================

# CMake 最低版本要求。
cmake_minimum_required(VERSION 3.19)

# 定义项目名称与语言：纯 C++ 项目。
project(LayoutLab-02 LANGUAGES CXX)

# 查找 Qt 6，最低 6.5；REQUIRED 表示找不到直接报错。
# COMPONENTS Core Widgets：
# - Core：QObject、QString、事件循环等基础能力；
# - Widgets：QMainWindow、QWidget、布局与常用控件。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准初始化：自动开启 AUTOMOC / AUTOUIC / AUTORCC 等。
# MainWindow 带 Q_OBJECT，依赖 AUTOMOC 生成元对象代码。
qt_standard_project_setup()

# 定义可执行目标。
# 关键规范：带 Q_OBJECT 的头文件 mainwindow.h 必须列在目标源文件里，
# 否则 AUTOMOC 可能扫描不到，出现元对象缺失或 AutoMoc 错误。
qt_add_executable(LayoutLab-02
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.h
    mainwindow.cpp
)

# 链接 Qt 模块。PRIVATE：仅本目标使用，不向外传播。
target_link_libraries(LayoutLab-02 PRIVATE
    Qt::Core
    Qt::Widgets
)
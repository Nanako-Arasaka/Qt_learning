# ============================================================
# EventLoopLab-02 的 CMake 构建脚本
#
# 作用：
# 1. 找到 Qt 6 的 Core / Widgets 模块；
# 2. 把源文件与带 Q_OBJECT 的头文件编译成 EventLoopLab-02 可执行程序；
# 3. 让 AUTOMOC 自动扫描带 Q_OBJECT 的头文件并生成 moc 代码。
# ============================================================

# CMake 最低版本要求。
# Qt 6 推荐 3.16+，这里使用 3.19 以配合 qt_standard_project_setup / qt_add_executable。
cmake_minimum_required(VERSION 3.19)

# 定义项目名称与启用的语言。
# LANGUAGES CXX 表示这是一个 C++ 项目，不启用 C 等其他语言。
project(EventLoopLab-02 LANGUAGES CXX)

# 查找 Qt 6，最低版本 6.5。
# REQUIRED：找不到 Qt 时直接报错停止。
# COMPONENTS Core Widgets：
# - Core：QObject、QCoreApplication、QEvent、定时器基础等；
# - Widgets：QWidget、QPainter、鼠标/键盘/绘制事件处理等。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：
# 自动开启 AUTOMOC / AUTOUIC / AUTORCC，并配置平台默认选项。
# 本实验的 MyWidget 带 Q_OBJECT，依赖 AUTOMOC 生成元对象代码。
qt_standard_project_setup()

# 定义可执行程序目标 EventLoopLab-02。
# 参数说明：
# - WIN32：Windows 下按 GUI 程序链接（不弹控制台窗口）；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp / mywidget.cpp：源文件；
# - customevent.h / mywidget.h：必须列在目标源文件中，
#   AUTOMOC 才会扫描 mywidget.h 里的 Q_OBJECT 并生成 moc_mywidget.cpp。
qt_add_executable(EventLoopLab-02
    WIN32 MACOSX_BUNDLE
    main.cpp
    customevent.h
    mywidget.h
    mywidget.cpp
)

# 链接 Qt 模块到 EventLoopLab-02 目标。
# PRIVATE：依赖只供 EventLoopLab-02 自身使用，不向外传播。
target_link_libraries(EventLoopLab-02 PRIVATE
    Qt::Core
    Qt::Widgets
)
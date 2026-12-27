# ============================================================
# EventLoopLab-01 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 编译成可执行程序 EventLoopLab-01；
# 3. 保留 Qt 6 标准初始化（类中没有 Q_OBJECT，也不含 .ui / .qrc）。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(EventLoopLab-01 LANGUAGES CXX)

# 查找 Qt 6，需要 Core（事件循环/定时器/QObject）和 Widgets（QWidget/QPainter/鼠标键盘事件）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# 开启 AUTOMOC/AUTOUIC/AUTORCC 等标准设置。
# 本实验的类没有 Q_OBJECT，也没有 .ui/.qrc，但保留标准初始化不影响构建。
qt_standard_project_setup()

# 定义可执行目标，列出所有源文件。
qt_add_executable(EventLoopLab-01
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块
target_link_libraries(EventLoopLab-01 PRIVATE
    Qt::Core
    Qt::Widgets
)
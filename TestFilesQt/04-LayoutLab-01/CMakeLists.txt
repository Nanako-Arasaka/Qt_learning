# ============================================================
# LayoutLab-01 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 编译成可执行程序 LayoutLab-01；
# 3. 保留 Qt 6 标准初始化（类中没有 Q_OBJECT，也不含 .ui / .qrc）。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(LayoutLab-01 LANGUAGES CXX)

# 查找 Qt 6，需要 Core（基础对象/事件循环）和 Widgets（窗口/控件/布局/菜单等）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：自动开启 AUTOMOC / AUTOUIC / AUTORCC 等。
# 本实验没有 Q_OBJECT、.ui、.qrc，但保留该初始化不影响正常构建。
qt_standard_project_setup()

# 定义可执行程序目标，并列出所有源文件。
qt_add_executable(LayoutLab-01
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块（PRIVATE 表示仅本目标使用）。
target_link_libraries(LayoutLab-01 PRIVATE
    Qt::Core
    Qt::Widgets
)
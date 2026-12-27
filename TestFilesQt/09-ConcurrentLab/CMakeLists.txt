# ============================================================
# ConcurrentLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets / Concurrent 模块；
# 2. 把 main.cpp 编译成 ConcurrentLab 可执行程序；
# 3. 保留 Qt 6 标准初始化，AUTOMOC 等自动开启。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名称与语言：C++ GUI 程序。
project(ConcurrentLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要三个模块：
# - Core：QObject、QString、事件循环、QFuture 等；
# - Widgets：QWidget、布局、按钮、进度条、文本编辑框等界面控件；
# - Concurrent：QtConcurrent::run 与 QFuture/QPromise 相关并发能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Concurrent)

# Qt 6 标准项目初始化：开启 AUTOMOC / AUTOUIC / AUTORCC 等。
qt_standard_project_setup()

# 定义可执行程序目标 ConcurrentLab。
# - WIN32：Windows 下按 GUI 程序链接，不弹控制台；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：唯一源文件。
qt_add_executable(ConcurrentLab
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块
target_link_libraries(ConcurrentLab PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Concurrent
)
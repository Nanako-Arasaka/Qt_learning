# ============================================================
# NetworkLab-01 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets / Network 模块；
# 2. 把 main.cpp 编译成 NetworkLab-01 可执行程序；
# 3. 自动处理 MOC/UIC/RCC（本实验的类没有 Q_OBJECT，但保留标准初始化）。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名称和语言：C++ 桌面 GUI 程序。
project(NetworkLab-01 LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要三个模块：
# - Core：QObject、QString、QJson、事件循环等基础能力；
# - Widgets：QWidget、布局、按钮、文本编辑框等界面控件；
# - Network：QNetworkAccessManager、QNetworkRequest、QNetworkReply。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

# Qt 6 标准项目初始化：
# 自动配置 AUTOMOC / AUTOUIC / AUTORCC、编译选项和平台设置。
qt_standard_project_setup()

# 定义可执行程序目标 NetworkLab-01。
# - WIN32：Windows 下按 GUI 程序链接，不弹控制台；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：唯一源文件。
qt_add_executable(NetworkLab-01
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块。
# PRIVATE 表示这些依赖只供 NetworkLab-01 自身使用，不向外传播。
target_link_libraries(NetworkLab-01 PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Network
)
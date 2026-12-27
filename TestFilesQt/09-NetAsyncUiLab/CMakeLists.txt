# ============================================================
# NetAsyncUiLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets / Network 三个模块；
# 2. 把 main.cpp 编译成 GUI 可执行程序；
# 3. 开启 AUTOMOC/AUTOUIC/AUTORCC 等 Qt 6 标准初始化（本实验的类没有 Q_OBJECT，仍保留这些设置）。
# ============================================================

# CMake 最低版本要求。
# Qt 6 推荐 3.16+，这里使用 3.19 以配合 qt_standard_project_setup / qt_add_executable。
cmake_minimum_required(VERSION 3.19)

# 定义项目名称与语言。
# LANGUAGES CXX 表示这是纯 C++ 项目。
project(NetAsyncUiLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要以下模块：
# - Core：QObject、QTimer、QString、事件循环、QJson 等基础能力；
# - Widgets：QWidget、布局、按钮、标签、文本编辑框等界面控件；
# - Network：QNetworkAccessManager、QNetworkRequest、QNetworkReply、
#            QTcpServer、QTcpSocket 等网络能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

# Qt 6 标准项目初始化：
# 自动配置 AUTOMOC / AUTOUIC / AUTORCC、编译选项和平台相关设置。
qt_standard_project_setup()

# 定义可执行程序目标 NetAsyncUiLab。
# - WIN32：Windows 下按 GUI 程序链接（不弹控制台窗口）；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：唯一源文件。
qt_add_executable(NetAsyncUiLab
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块。
# PRIVATE 表示这些依赖只供 NetAsyncUiLab 自身使用，不向外传播。
target_link_libraries(NetAsyncUiLab PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Network
)
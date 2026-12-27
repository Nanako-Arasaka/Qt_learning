# ============================================================
# NetworkLab-02 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Network 模块（控制台程序，不需要 Widgets）；
# 2. 把 main.cpp 编译成 NetworkLab-02 控制台可执行程序；
# 3. 保留 Qt 6 标准初始化，方便扩展。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名称与语言：纯 C++ 控制台程序。
project(NetworkLab-02 LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），只需要 Core 和 Network：
# - Core：QCoreApplication、QTimer、事件循环、QDebug 等；
# - Network：QNetworkAccessManager、QNetworkRequest、QNetworkReply 等。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network)

# Qt 6 标准项目初始化：开启 AUTOMOC/AUTOUIC/AUTORCC 等。
qt_standard_project_setup()

# 定义可执行程序目标。
# 注意：不写 WIN32 / MACOSX_BUNDLE，保持为控制台程序，
# 方便在终端 / Qt Creator 应用程序输出里查看 qDebug。
qt_add_executable(NetworkLab-02
    main.cpp
)

# 链接 Qt 模块
target_link_libraries(NetworkLab-02 PRIVATE
    Qt::Core
    Qt::Network
)
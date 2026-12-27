# ============================================================
# DataIOLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core 模块（控制台程序，不需要 Widgets）；
# 2. 把 main.cpp 编译成 DataIOLab 控制台可执行程序；
# 3. 保留 Qt 6 标准初始化，方便后续扩展。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名称与语言：纯 C++ 控制台程序。
project(DataIOLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），只需要 Core：
# Core 提供 QCoreApplication、QFile、QDir、QJson、QSettings、
# QDataStream、QTextStream、QRegularExpression 等全部能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core)

# Qt 6 标准项目初始化：
# 配置 AUTOMOC / AUTOUIC / AUTORCC、编译选项与平台设置。
# 本实验没有 Q_OBJECT、.ui、.qrc，但保留该调用符合 Qt 6 工程惯例。
qt_standard_project_setup()

# 定义可执行程序目标 DataIOLab。
# 注意：这里故意不写 WIN32 / MACOSX_BUNDLE，
# 让它作为“控制台程序”运行，方便在终端/Qt Creator 应用程序输出中看 qDebug。
qt_add_executable(DataIOLab
    main.cpp
)

# 链接 Qt::Core 模块。
target_link_libraries(DataIOLab PRIVATE
    Qt::Core
)
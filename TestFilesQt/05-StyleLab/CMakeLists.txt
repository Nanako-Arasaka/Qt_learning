# ============================================================
# StyleLab 的 CMake 构建脚本
#
# 作用：
# 1. 找到 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 和 resources.qrc 编译成 StyleLab 可执行程序；
# 3. 让 AUTORCC 自动把 style.qss 打进程序资源，运行期通过 :/style.qss 访问。
# ============================================================

# CMake 最低版本要求。
# Qt 6 推荐 3.16+，这里用 3.19 以配合 qt_standard_project_setup / qt_add_executable。
cmake_minimum_required(VERSION 3.19)

# 定义项目名称与启用的语言。
# 项目名 StyleLab 也会作为默认的目标名参考。
# LANGUAGES CXX 表示这是一个 C++ 项目，不启用 C/Fortran 等语言。
project(StyleLab LANGUAGES CXX)

# 显式开启 AUTORCC。
# AUTORCC 会扫描目标源文件列表里的 .qrc 文件，
# 自动调用 Qt 的 rcc 工具生成 qrc_resources.cpp，并编译链接进最终可执行程序。
# 这是运行时能用 ":/style.qss" 访问资源的前提。
# 即使 qt_standard_project_setup() 通常会开启它，这里显式写出更稳妥，
# 也能避免部分构建缓存/套件配置下资源没有被编译，导致 Failed to load :/style.qss。
set(CMAKE_AUTORCC ON)

# 查找 Qt 6，最低版本 6.5。
# REQUIRED：找不到 Qt 时直接报错停止，而不是继续生成一个坏构建。
# COMPONENTS Core Widgets：
# - Core：QObject、QString、QFile、事件循环等基础能力；
# - Widgets：QWidget、QPushButton、QVBoxLayout、QPainter 等界面与自绘能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：
# 配置 AUTOMOC / AUTOUIC / AUTORCC、平台相关设置、编译选项等。
# 本实验没有 Q_OBJECT 和 .ui，但保留标准初始化是 Qt 6 工程惯例。
qt_standard_project_setup()

# 定义可执行程序目标 StyleLab。
# 参数说明：
# - WIN32：Windows 下按 GUI 程序链接（不弹控制台窗口；调试时可留意 qDebug 输出位置）；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：主程序源文件；
# - resources.qrc：Qt 资源清单，必须列在目标源文件列表里，
#   AUTORCC 才会扫描它并生成资源代码。
# 注意：style.qss 不需要单独列在这里，它由 resources.qrc 引用并打包。
qt_add_executable(StyleLab
    WIN32 MACOSX_BUNDLE
    main.cpp
    resources.qrc
)

# 链接 Qt 模块到 StyleLab 目标。
# PRIVATE：表示这些依赖只供 StyleLab 自身使用，不向外传播；
# Qt::Core 与 Qt::Widgets 提供头文件路径、库路径和最终链接库。
target_link_libraries(StyleLab PRIVATE
    Qt::Core
    Qt::Widgets
)

# ============================================================
# 备选方案（可选，不需要时保持注释即可）：
# 如果不使用 resources.qrc + AUTORCC，也可以显式用 qt_add_resources：
# 直接把 style.qss 嵌入目标，等价于访问路径 :/style.qss。
#
# qt_add_resources(StyleLab "resources"
#     PREFIX "/"
#     FILES
#         style.qss
# )
#
# 使用该方案时，qt_add_executable 里就不需要再列 resources.qrc。
# ============================================================
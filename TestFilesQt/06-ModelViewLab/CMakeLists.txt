# ============================================================
# ModelViewLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core 和 Widgets 模块；
# 2. 把 main.cpp 编译成 ModelViewLab 可执行程序；
# 3. 自动处理 MOC/UIC/RCC（本实验的类没有 Q_OBJECT，但仍保留标准初始化）。
# ============================================================

# CMake 最低版本要求。
# Qt 6 推荐 3.16+，这里使用 3.19 以配合 qt_standard_project_setup / qt_add_executable。
cmake_minimum_required(VERSION 3.19)

# 定义项目名称和启用语言。
# LANGUAGES CXX 表示这是一个 C++ 项目。
project(ModelViewLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要以下组件：
# - Core：QObject、QString、QVariant、QList 等基础能力；
# - Widgets：QWidget、QTableView、QPushButton、QPainter 等界面与自绘能力。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：
# 自动配置 AUTOMOC / AUTOUIC / AUTORCC、编译选项和平台相关设置。
# 本实验的代码没有 Q_OBJECT，也没有 .ui/.qrc，但保留该调用是 Qt 6 工程惯例。
qt_standard_project_setup()

# 定义可执行程序目标 ModelViewLab。
# - WIN32：Windows 下按 GUI 程序链接（不弹出控制台窗口）；
# - MACOSX_BUNDLE：macOS 下生成 .app 应用包；
# - main.cpp：唯一源文件。
qt_add_executable(ModelViewLab
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# 链接 Qt 模块。
# PRIVATE 表示这些依赖只供 ModelViewLab 自身使用，不向外传播。
target_link_libraries(ModelViewLab PRIVATE
    Qt::Core
    Qt::Widgets
)
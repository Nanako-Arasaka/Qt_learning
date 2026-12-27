# ============================================================
# ThreadWorkerLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core 和 Widgets 模块；
# 2. 把多文件源程序编译成 GUI 可执行程序；
# 3. AUTOMOC 会扫描 taskworker.h（含 Q_OBJECT）生成 moc_taskworker.cpp；
# 4. main.cpp 中的 MainWindow 没有 Q_OBJECT，不需要 moc 生成代码。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名与语言
project(ThreadWorkerLab LANGUAGES CXX)

# 查找 Qt 6（最低 6.5），需要 Core（线程/QObject/事件循环）与 Widgets（界面）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：开启 AUTOMOC/AUTOUIC/AUTORCC 等。
qt_standard_project_setup()

# 定义可执行程序目标，列出所有源文件和带 Q_OBJECT 的头文件。
# taskworker.h 必须列进来，AUTOMOC 才会扫描并生成 moc_taskworker.cpp；
# tasktypes.h 无 Q_OBJECT，列出便于 IDE/构建系统追踪依赖。
qt_add_executable(ThreadWorkerLab
    WIN32 MACOSX_BUNDLE
    main.cpp
    tasktypes.h
    taskworker.h
    taskworker.cpp
)

# 链接 Qt 模块
target_link_libraries(ThreadWorkerLab PRIVATE
    Qt::Core
    Qt::Widgets
)
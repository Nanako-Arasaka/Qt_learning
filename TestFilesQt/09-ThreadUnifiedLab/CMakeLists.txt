# ============================================================
# ThreadUnifiedLab 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets / Concurrent 模块；
# 2. 把多文件源程序编译成 GUI 可执行程序；
# 3. AUTOMOC 扫描 kitchenworker.h（含 Q_OBJECT）生成 moc_kitchenworker.cpp；
# 4. main.cpp 中的 FrontWindow 没有 Q_OBJECT，不需要 moc 生成代码。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(ThreadUnifiedLab LANGUAGES CXX)

# Core：QObject/QThread/QString/事件循环；
# Widgets：窗口、按钮、进度条、日志框；
# Concurrent：QtConcurrent::run、QFuture、QPromise、QFutureWatcher。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Concurrent)

# Qt 6 标准初始化：开启 AUTOMOC/AUTOUIC/AUTORCC 等。
qt_standard_project_setup()

# 定义可执行程序目标。
# kitchenworker.h 必须列进来，AUTOMOC 才会扫描其中的 Q_OBJECT。
qt_add_executable(ThreadUnifiedLab
    WIN32 MACOSX_BUNDLE
    main.cpp
    kitchenworker.h
    kitchenworker.cpp
)

# 链接 Qt 模块
target_link_libraries(ThreadUnifiedLab PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Concurrent
)
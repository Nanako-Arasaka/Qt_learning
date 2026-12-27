# ============================================================
# SignalSlotLab-02 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 编译成可执行程序 SignalSlotLab-02；
# 3. 由 AUTOMOC 扫描 sender.h、receiver.h 中的 Q_OBJECT 并生成 moc 代码。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(SignalSlotLab-02 LANGUAGES CXX)

# 需要 Core 与 Widgets。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)
qt_standard_project_setup()

# 带 Q_OBJECT 的头文件必须列进目标源文件列表，AUTOMOC 才会生成 moc_sender.cpp / moc_receiver.cpp。
qt_add_executable(SignalSlotLab-02
    WIN32 MACOSX_BUNDLE
    main.cpp
    sender.h
    receiver.h
)

target_link_libraries(SignalSlotLab-02 PRIVATE
    Qt::Core
    Qt::Widgets
)
# ============================================================
# SignalSlotLab-01 的 CMake 构建脚本
#
# 作用：
# 1. 查找 Qt 6 的 Core / Widgets 模块；
# 2. 把 main.cpp 编译成可执行程序 SignalSlotLab-01；
# 3. 由 AUTOMOC 扫描 counter.h 中的 Q_OBJECT 并生成 moc 代码。
# ============================================================

cmake_minimum_required(VERSION 3.19)
project(SignalSlotLab-01 LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)
qt_standard_project_setup()

# 注意：带 Q_OBJECT 的头文件 counter.h 也必须列进目标源文件列表，
# 否则 AUTOMOC 可能扫描不到，导致信号与槽/元对象缺失。
qt_add_executable(SignalSlotLab-01
    WIN32 MACOSX_BUNDLE
    main.cpp
    counter.h
)

target_link_libraries(SignalSlotLab-01 PRIVATE
    Qt::Core
    Qt::Widgets
)
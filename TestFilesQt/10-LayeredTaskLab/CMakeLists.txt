# ============================================================
# LayeredTaskLab 顶层 CMake 构建脚本
#
# 要点：
# 1. core/ 构建静态库 app_core（只依赖 Qt::Core）与核心自测程序 core_selftest；
# 2. ui/ 构建 GUI 可执行程序 app_ui（链接 app_core 与 Qt::Widgets）；
# 3. 顶层统一查找 Qt 模块并开启 AUTOMOC 等标准设置。
# ============================================================

# CMake 最低版本要求
cmake_minimum_required(VERSION 3.19)

# 项目名与启用语言
project(LayeredTaskLab LANGUAGES CXX)

# 顶层统一查找 Qt 6（最低 6.5）：
# - Core：QObject/QThread/QString/事件循环等基础能力；
# - Widgets：GUI 控件（只允许 ui 层链接，core 层不得链接）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

# Qt 6 标准项目初始化：开启 AUTOMOC / AUTOUIC / AUTORCC 等。
qt_standard_project_setup()

# 添加子目录：
# core 先定义 app_core 与 core_selftest；
# ui 再定义 app_ui 并链接 app_core。
add_subdirectory(core)
add_subdirectory(ui)
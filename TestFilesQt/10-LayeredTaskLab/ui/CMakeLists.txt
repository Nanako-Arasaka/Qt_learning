# ============================================================
# ui 层构建脚本
#
# 要点：
# 1. 构建 GUI 可执行程序 app_ui；
# 2. 链接核心库 app_core 与 Qt::Widgets；
# 3. 依赖方向单向：app_core 不链接任何 UI 目标，只有 app_ui 单向链接 app_core。
# ============================================================

# 定义 GUI 可执行程序 app_ui。
# - WIN32：Windows 下按 GUI 程序链接，不弹控制台；
# - MACOSX_BUNDLE：macOS 下生成 .app 包；
# - main.cpp：UI 层唯一源文件。
qt_add_executable(app_ui
    WIN32 MACOSX_BUNDLE
    main.cpp
)

# PRIVATE：app_ui 自己使用 app_core 与 Qt::Widgets，不向外传播。
target_link_libraries(app_ui PRIVATE
    app_core
    Qt::Widgets
)
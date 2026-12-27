# ============================================================
# core 层构建脚本
#
# 要点：
# 1. 构建核心静态库 app_core，只包含业务逻辑与线程 Worker；
# 2. 严格禁止 app_core 链接 Qt::Widgets，保证核心层可脱离 GUI 复用；
# 3. 构建不依赖 Widgets 的控制台自测程序 core_selftest。
# ============================================================

# 定义静态库 app_core。
# 带 Q_OBJECT 的 taskworker.h 必须列进源文件列表，
# AUTOMOC 才会扫描并生成 moc_taskworker.cpp 编译进库。
qt_add_library(app_core STATIC
    tasktypes.h
    taskworker.h
    taskworker.cpp
)

# 核心库只链接 Qt::Core。
# PUBLIC：app_core 自身接口使用 Qt::Core，且下游目标也可传递获得 Core 依赖；
# 注意：这里绝对不能写 Qt::Widgets，否则会破坏核心层与界面层的分层隔离。
target_link_libraries(app_core PUBLIC
    Qt::Core
)

# 对外暴露头文件目录：
# 让 ui/ 和 core_selftest 可以直接 #include "taskworker.h" / "tasktypes.h"。
target_include_directories(app_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 独立自测可执行程序：
# 不写 WIN32 / MACOSX_BUNDLE，作为控制台程序运行，方便看 qDebug 输出。
qt_add_executable(core_selftest
    core_selftest.cpp
)

# 自测程序只链接 app_core（以及显式 Core），不链接 Widgets。
target_link_libraries(core_selftest PRIVATE
    app_core
    Qt::Core
)
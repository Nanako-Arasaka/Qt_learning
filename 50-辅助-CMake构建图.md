# CMake 构建图（Build Graph）

> 类型：辅助文档 ｜ 适用版本：Qt 6.x（C++17） ｜ 关联：第四层「CMake 工程化」、专题《CMake 理解》 ｜ 用途：理解目标、依赖与分层构建

本文说明 CMake 构建图是什么、为什么称为“图”，再结合 Qt 6 项目介绍其用法、分层方式与常见问题。

## 一、一句话理解

**CMake 构建图是项目的“施工总图 + 分包关系图”：节点是要产出的目标（可执行程序、静态库、动态库等），边是目标之间的依赖关系。**

Qt 项目中的 `CMakeLists.txt` 本质上就是在描述这张图：

- 有哪些 **Target（目标）**：`app_ui`、`app_core`、`app_service`……
- 每个目标包含哪些 **源文件、头文件、资源、界面文件**；
- 每个目标依赖哪些 **Qt 模块或其他库**：`Qt::Widgets`、`Qt::Network`、`app_core`；
- 哪些依赖是公开的（`PUBLIC`），哪些是私有的（`PRIVATE`）；
- 编译选项、包含路径、安装和部署规则。

CMake 读取这张图后，生成当前平台可执行的构建文件（Makefile / Ninja / Visual Studio 工程），再由底层构建工具按依赖顺序编译链接。

**通俗类比**：

- 目标节点 = 分包合同里要交付的各个包（门店程序、中央厨房核心库、配送服务库）；
- 依赖边 = 谁能用谁的材料，谁不能反向依赖谁；
- `PUBLIC/PRIVATE` = 材料是放在自己车间用，还是也允许下游分包直接用；
- 构建顺序 = 先做中央厨房和配送，再装门店。

---

## 二、为什么叫“构建图”，而不是简单“构建脚本”？

因为项目不是一堆文件平铺编译，而是**有向无环图（DAG）**：

```text
        Qt::Core / Qt::Gui / Qt::Network / Qt::Widgets  （外部依赖节点）
                    ▲               ▲
                    │               │
              app_core (STATIC)   app_service (可选)
                    ▲               ▲
                    └───────┬───────┘
                            │
                        app_ui (EXECUTABLE)
```

- 节点之间有依赖方向，不能循环依赖；
- 构建工具按拓扑顺序先编被依赖项（库），再编依赖它的目标；
- 修改一个库会触发依赖它的目标重新链接；
- `target_link_libraries` 不仅决定链接库，还会**自动传递头文件路径、编译定义、Qt 模块依赖**。

如果把所有代码塞进一个可执行目标，图就退化成单个节点，看似简单，实则失去隔离、复用、测试和迁移能力。

---

## 三、CMake 的三步工作流程

| 阶段               | 做什么                                                        | 命令/触发                                   |
| ---------------- | ---------------------------------------------------------- | --------------------------------------- |
| **配置 Configure** | 读取 `CMakeLists.txt`，检查编译器、查找 Qt、解析依赖，生成缓存 `CMakeCache.txt` | Qt Creator 配置项目 / `cmake -S . -B build` |
| **生成 Generate**  | 按生成器（Ninja / Makefiles / VS）输出原生构建文件                       | CMake 自动完成                              |
| **构建 Build**     | 调用底层工具按依赖编译、链接                                             | `cmake --build build` / Qt Creator 构建按钮 |

推荐 **源码外构建（out-of-source build）**：源码目录只放源码和 `CMakeLists.txt`，所有生成物放在独立 `build/` 目录，避免污染源码树。

---

## 四、构建图的核心元素

### 4.1 Target（目标）

常见目标类型：

| 类型    | 命令                                                       | 用途                |
| ----- | -------------------------------------------------------- | ----------------- |
| 可执行程序 | `qt_add_executable` / `add_executable`                   | 最终桌面程序            |
| 静态库   | `qt_add_library(... STATIC)` / `add_library(... STATIC)` | 核心逻辑、业务库          |
| 动态库   | `qt_add_library(... SHARED)` / `add_library(... SHARED)` | 插件或共享组件           |
| 接口库   | `add_library(... INTERFACE)`                             | 只传编译选项/头路径，不产出二进制 |

Qt 项目中，普通可执行程序优先用 `qt_add_executable`；库可以用 `qt_add_library` 或标准 `add_library`，按是否包含 Qt 元对象/UI/资源决定。

### 4.2 依赖边：`target_link_libraries`

这是构建图最核心的语句：

```cmake
target_link_libraries(app_ui
    PRIVATE
        app_core
        app_service
        Qt::Widgets
)
```

它的含义不只是“链接库”，还包括：

- 编译 `app_ui` 时自动加入 `app_core` 和 `Qt::Widgets` 的 include 路径；
- 传递必要的编译定义（如 `QT_WIDGETS_LIB`）；
- 链接阶段把对应库/模块连上；
- 按 `PRIVATE/PUBLIC/INTERFACE` 决定依赖是否继续向上游传递。

### 4.3 可见性：PRIVATE / PUBLIC / INTERFACE

| 关键字         | 自己编译用   | 下游使用者也能用 | 典型场景                      |
| ----------- | ------- | -------- | ------------------------- |
| `PRIVATE`   | ✅       | ❌        | 可执行程序链接 Qt::Widgets；实现细节库 |
| `PUBLIC`    | ✅       | ✅        | 库的公开头文件暴露了某依赖类型           |
| `INTERFACE` | ❌（自身不编） | ✅        | 纯头文件接口库/编译选项包             |

**工程规范**：

- 可执行程序通常用 `PRIVATE`；
- 库的公开头文件若 `#include <QWidget>`，则依赖应为 `PUBLIC Qt::Widgets`；
- 核心库应尽量只依赖 `Qt::Core`，甚至不把 UI 相关依赖暴露出去。

### 4.4 目标属性

除了链接，构建图还可描述：

```cmake
target_include_directories(app_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(app_core PRIVATE APP_CORE_EXPORTS)
target_compile_features(app_core PUBLIC cxx_std_17)
```

- `target_include_directories`：头文件搜索路径；
- `target_compile_definitions`：宏定义；
- `target_compile_features`：C++ 标准要求（Qt 6 要求 C++17）。

---

## 五、Qt 6 构建图的关键命令

### 5.1 标准骨架

```cmake
cmake_minimum_required(VERSION 3.19)
project(MyApp LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network)

qt_standard_project_setup()

qt_add_executable(app_ui
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
)

target_link_libraries(app_ui PRIVATE Qt::Widgets)
```

逐条含义：

| 命令                                     | 作用                                   |
| -------------------------------------- | ------------------------------------ |
| `cmake_minimum_required`               | 声明最低 CMake 版本                        |
| `project(... LANGUAGES CXX)`           | 项目名与语言                               |
| `find_package(Qt6 ... COMPONENTS ...)` | 查找 Qt 6 并加载所需模块，生成 `Qt::Widgets` 等目标 |
| `qt_standard_project_setup()`          | 开启 AUTOMOC/AUTOUIC/AUTORCC 等 Qt 必需设置 |
| `qt_add_executable`                    | 定义可执行目标并纳入 Qt 自动处理链路                 |
| `target_link_libraries`                | 把 Qt 模块连到目标上                         |

### 5.2 MOC / UIC / RCC 如何接入构建图

- **AUTOMOC**：扫描目标源文件列表里带 `Q_OBJECT` 的头文件，生成 `moc_xxx.cpp`；
- **AUTOUIC**：扫描 `.ui`，生成 `ui_xxx.h`；
- **AUTORCC**：扫描 `.qrc`，生成资源代码；
- 生成文件位于构建目录的 `*_autogen` 下，不进入源码目录。

**重要规则**：带 `Q_OBJECT` 的头文件通常要出现在目标源文件列表里（或通过其他机制被扫描），否则 MOC 可能不会处理，导致信号槽/元对象缺失。新增类文件后要同步加入 `qt_add_executable`/`qt_add_library` 列表。

### 5.3 多目标分层示例

```cmake
cmake_minimum_required(VERSION 3.19)
project(MyApp LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network)

qt_standard_project_setup()

# 核心库：纯业务/数据逻辑，不依赖 Widgets
qt_add_library(app_core STATIC
    core/taskmanager.cpp
    core/taskmanager.h
)
target_link_libraries(app_core PUBLIC Qt::Core)
target_include_directories(app_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)

# 服务库（可选）：文件/网络/持久化
qt_add_library(app_service STATIC
    service/filestore.cpp
    service/filestore.h
)
target_link_libraries(app_service PUBLIC app_core Qt::Network)

# UI 可执行程序：只在这里链接 Widgets
qt_add_executable(app_ui
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
)
target_link_libraries(app_ui PRIVATE
    app_core
    app_service
    Qt::Widgets
)
```

这张图的依赖关系是：

```text
Qt::Core ──► app_core ──► app_service ──► app_ui ──► Qt::Widgets
```

规则：

- `app_core` 不 include `QtWidgets`；
- UI 层通过公开接口/信号槽调用 `app_core`、`app_service`；
- 禁止反向依赖（核心库不能依赖 UI）；
- 以后迁移 QML 或做单元测试时，只替换/新增 UI 目标，核心库不动。

### 5.4 资源与模块按需加入

- 新增网络模块（`find_package` 与 `target_link_libraries` 需同步添加）：

```cmake
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network Concurrent)
target_link_libraries(app_ui PRIVATE Qt::Widgets Qt::Network Qt::Concurrent)
```

- 新增 `.qrc` 资源：把 `.qrc` 文件加入目标源列表，或使用 `qt_add_resources`；
- 新增 `.ui`：把 `.ui` 加入目标源列表，让 AUTOUIC 扫描。

### 5.5 安装与部署（学习期可保留模板，发布期再深入）

```cmake
install(TARGETS app_ui
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET app_ui
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
```

作用：把可执行程序安装到指定目录，并在部署时收集 Qt 运行库、平台插件等依赖。

---

## 六、与知识图谱其他部分的关系

- **元对象系统 MOC**：通过 `AUTOMOC` 接入构建图；`Q_OBJECT` 头文件必须被目标扫描。
- **事件循环/Widgets**：UI 目标链接 `Qt::Widgets`；核心库不链接它，避免 UI 污染。
- **Model/View、文件/网络**：对应 Qt 模块在 `find_package` 和 `target_link_libraries` 中按目标需要添加。
- **多线程**：核心库可独立测试并发逻辑；UI 只负责展示进度与结果。
- **项目分层**：构建图用目标和可见性把架构边界“写死”，不是靠口头约定。

---

## 七、常见错误与避坑

1. **硬编码 Qt 路径**：不要在 `CMakeLists.txt` 里写死 `C:/Qt/...`，应通过 Kit 或 `CMAKE_PREFIX_PATH` 提供。
2. **Qt 5/6 目标名混用**：Qt 6 使用 `Qt6::Widgets` 或 `Qt::Widgets`；旧教程里的 `Qt5::Widgets` 或变量写法可能找不到目标。
3. **新增源文件/UI/资源没加进目标**：文件在磁盘上存在，但没写进 `qt_add_executable`/`qt_add_library`，CMake 不会编译，MOC/UIC 也不会扫描。
4. **带 `Q_OBJECT` 的类没被 MOC 处理**：头文件未列入目标、或写在 `.cpp` 里未特殊处理，会导致信号槽/反射失效；修改后应清理构建或重跑 CMake。
5. **PUBLIC/PRIVATE 滥用**：核心库 `PUBLIC Qt::Widgets` 会把 UI 依赖传给所有下游，破坏分层；实现细节尽量 `PRIVATE`。
6. **源码目录被构建产物污染**：坚持 out-of-source build；切换 Kit 或环境异常时清理构建目录或 `CMakeCache.txt`。
7. **以为 `qt_add_executable` 和手动 AUTOMOC 可随意混用**：重复或冲突配置可能导致生成异常，应统一按 Qt 6 模板走。
8. **修改 `CMakeLists.txt` 后没重新配置**：Qt Creator 通常会自动触发，异常时手动“运行 CMake”或清理构建目录更稳妥。

---

## 八、官方文档怎么查

在 Qt Creator 帮助模式或 `doc.qt.io` 搜索：

- Overview：**`Build with CMake`**、**`CMake Manual`**（Qt 官方专题）
- 命令参考：`qt_standard_project_setup`、`qt_add_executable`、`qt_add_library`、`qt_add_resources`、`qt_generate_deploy_app_script`
- Qt 模块目标：`Qt6::Core`、`Qt6::Widgets`、`Qt6::Network`、`Qt6::Concurrent`
- 类/接口问题按 **F1**；CMake 语法问题查 CMake 官方文档（左侧目录里的 `CMake Documentation`）。

---

## 九、建议的小练习（30～60 分钟）

1. 打开一个已有的 Qt 6 Widgets 示例项目，逐行解释 `CMakeLists.txt` 中每条命令的作用。
2. 把业务逻辑拆出一个 `app_core` 静态库（例如一个纯 C++ 计算类），让 `app_ui` 链接它；确认 `app_core` 不 include `QtWidgets`。
3. 在 `app_core` 加一个带 `Q_OBJECT` 的类（只用 `Qt::Core` 的信号槽），确认 MOC 正常。
4. 给 UI 目标新增 `Qt::Network` 或 `Qt::Concurrent`，在 `find_package` 和 `target_link_libraries` 同步修改，写一行测试代码确认可用。
5. 故意删掉一个源文件在目标列表里的条目，观察构建/MOC 报错，体会构建图与文件列表的关系。

完成这组练习后，即可把 `CMakeLists.txt` 从“自动生成的模板”看成一张**可控的工程依赖图**：哪些目标、谁依赖谁、Qt 模块怎么连、MOC/UIC/RCC 怎么接入、以后怎么加模块和分层，都有据可查。

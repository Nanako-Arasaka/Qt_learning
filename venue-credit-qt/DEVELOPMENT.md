# 城市公共资源预约与信用管控系统（T7）开发文档

> **项目目录**：`venue-credit-qt/`  
> **技术栈**：C++17 · Qt 6 (Core / Widgets / Sql / Test) · CMake 3.19+ · MySQL 8 (InnoDB)  
> **开发周期**：2026-12-27 ~ 2026-12-30（累计开发 3 天，含 8 次 Git 提交、2 位协作者）  
> **文档依据**：基于仓库完整 Git 提交历史与当前源码实测状态整理

---

## 1. 项目概述与核心约束

本软件围绕 **T7：城市公共资源（场馆 / 自习室）预约与信用管控** 场景构建，旨在解决公共自习室与体育场馆预约中的占座、爽约与时段冲突问题：通过时间区间重叠检测防止重复预约，通过后台超时队列自动释放未签到资源并按规则扣除信用分，低分用户触发拒单限制。

系统遵循严格的分层与工程约束（定义于 `AGENTS.md`）：

1. **结构极简**：按职责划分为 `core`（纯 C++ 领域与算法）、`db`（持久化与业务编排）、`ui`（Qt6 界面与动效）、`sql`、`resources`、`tests`，不引入多余层级与无关模块。
2. **职责边界清晰**：
   - **Qt 层**：仅负责座位图展示、预约交互、核销操作与信用分/流水面板渲染；
   - **C++ 核心层**：承担全部时间区间重叠检测、超时违约队列、信用分映射、校验责任链与阶梯/线性扣分逻辑；
   - **MySQL 层**：负责用户档案、资源、预约单与信用流水的持久化与事务一致性。
3. **关键红线约束**：
   - 禁止使用 UI 定时器（如主线程 `QTimer`）扫描业务超时；
   - 信用分变更必须与写入信用流水在同一数据库事务内原子完成；
   - 时间区间严格采用左闭右开 `[startSec, endSec)` 处理相邻边界。

---

## 2. 三天开发历程（基于 Git 提交历史）

> 注：仓库内合作者 `Yao0454` 的 2 次提交采用 UTC 时区记录，下表已统一换算为北京时间（UTC+8）以还原真实时间线。

### 2.1 提交时间线总览

| 阶段 | 日期与时间（UTC+8） | Commit | 作者 | 提交摘要 | 规模变化 |
| --- | --- | --- | --- | --- | --- |
| 准备期 | 2026-12-27 19:40 | `1cf72e1` | Nanako-Arasaka | Initial commit: Qt6 Widgets learning notes and labs | Qt6 知识体系与 10 个实验项目初始化 |
| **Day 1** | 2026-12-28 09:34 | `e202ce0` | Nanako-Arasaka | 清理无用文件，保留可借用文件 | 引入 `smart-venue` 参考实现与文档（68 files） |
| **Day 1** | 2026-12-28 09:51 | `61f9618` | Nanako-Arasaka | 新建项目骨架和协作约定 | 新增 9 文件，+232 行（骨架 + SQL + `AGENTS.md`） |
| **Day 1** | 2026-12-28 11:24 | `9dfc474` | Nanako-Arasaka | 做好预约和核销双界面，加上动画和滚动数字 | 改动 14 文件，+3,063 / -43 行（完整 UI 与动效） |
| **Day 2** | 2026-12-29 | — | — | 无提交（界面向核心算法层过渡与设计梳理） | — |
| **Day 3** | 2026-12-30 09:28 | `743a2b5` | Nanako-Arasaka | 补上资源预约实体、信用哈希表和区间树 | 改动 7 文件，+576 / -3 行（Core 第一批） |
| **Day 3** | 2026-12-30 09:33 | `5454516` | Yao0454 | Fixed Bugs | 改动 15 文件，UI 头文件统一 `.h` → `.hpp` 及格式化 |
| **Day 3** | 2026-12-30 09:34 | `63faf08` | Yao0454 | Merge branch 'main' of Qt_learning | 合并远程 `main` 的 Core 提交与本地 UI 规范化分支 |
| **Day 3** | 2026-12-30 10:39 | `1ec917f` | Nanako-Arasaka | 补齐超时队列、扣分策略和校验责任链 | 改动 6 文件，+445 行（Core 第二批 + 全量单测） |

### 2.2 分日迭代复盘

- **准备阶段（2026-12-27）**：完成 Qt6 Widgets 全链路技术调研与 10 组实验（对象树、信号槽、事件循环、样式与布局、Model-View、异步网络、多线程与分层工程），为后续快速构建高完成度桌面端奠定基础。
- **第 1 天（2026-12-28）：骨架确立与 UI 先行**
  - 先理清可参考的业务模型与交互范式（`e202ce0`），随后 17 分钟内建立 `venue-credit-qt` 极简骨架、CMake 工程、MySQL 四表 Schema（`sql/init.sql`）与协作规约（`61f9618`）。
  - 在接下来约 1.5 小时内完成「资源预约 + 当前预约/信用核销」双界面落地（`9dfc474`），涵盖自绘资源格、时段格、弹性物理选框、滚动数字控件、主题样式表及 UI 自动化冒烟测试，形成可交互演示原型。
- **第 2 天（2026-12-29）：设计沉淀期**
  - 当日无代码提交，用于收敛核心领域建模（数据结构选型、状态机边界、责任链错误契约）。
- **第 3 天（2026-12-30）：纯 C++ 核心域收口与双人协作合流**
  - 上午将 `venue_core` 由空壳 `INTERFACE` 升级为静态库 `STATIC`，连续两轮提交补全全部核心实体、三大数据结构（区间树、链地址法哈希表、最小堆超时队列）与三大设计模式（状态机、策略模式、责任链模式），并补充 7 组覆盖边界条件的 C++ 单元测试（`743a2b5`、`1ec917f`）。
  - 同期协作者 `Yao0454` 将 `src/ui/` 下全部头文件统一重命名为 `.hpp` 并统一代码格式（`5454516`），通过 `63faf08` 与核心层提交顺利合并，未产生功能冲突。

---

## 3. 系统架构与工程结构

### 3.1 分层架构图

```mermaid
flowchart TD
    subgraph UI["Qt6 Widgets 表现层 (src/ui)"]
        MW["MainWindow (双页导航 / 顶栏信用胶囊 / 用户切换)"]
        SM["SeatMapWidget (时段选择 / 类型筛选 / 座位图)"]
        CP["CreditPanel (信用分仪表 / 预约核销 / 信用流水表)"]
        MW --> SM
        MW --> CP
    end

    subgraph SVC["业务编排与持久化层 (src/db - 待实现)"]
        BS["BookingService (流程编排 + 后台超时调度线程)"]
        DB["MySqlStorage (事务锁座 / 同事务扣分与写流水)"]
        BS --> DB
    end

    subgraph CORE["C++ 核心领域层 (venue_core 静态库, src/core)"]
        VC["ValidationChain (责任链校验)"]
        IT["IntervalTree (区间树冲突检测)"]
        CH["CreditHashTable (FNV-1a 信用哈希表)"]
        TQ["TimeoutQueue (最小堆超时队列)"]
        PS["PenaltyStrategy (阶梯/线性扣分策略)"]
        DM["Resource / Reservation (多态资源 & 状态机)"]
        VC --> IT
        VC --> CH
        VC --> DM
    end

    subgraph STORE["数据持久化 (sql/init.sql)"]
        MYSQL[("MySQL 8 InnoDB\nusers / resources / reservations / credit_ledger")]
    end

    MW -. "当前使用内置 Demo 数据\n下一步接入 BookingService" .-> BS
    BS --> CORE
    DB --> MYSQL
```

### 3.2 目录结构与代码规模统计

截至 `1ec917f`，`venue-credit-qt` 项目有效代码总计 **4,198 行**（不含 `build/` 构建产物）：

| 模块路径 | 文件数 | 代码行数 | 当前状态 | 职责说明 |
| --- | ---: | ---: | --- | --- |
| `src/core/` | 9 | 821 | 已完成 | 资源多态、预约状态机、信用哈希表、区间树、超时队列、扣分策略、校验责任链 |
| `src/ui/` | 10 | 2,720 | 已完成（演示态） | 双页面主窗体、座位图、信用面板、滚动数字、自绘卡片、弹性选框与动效工具 |
| `src/db/` | 0 | 0 | **待开发** | 规划存放 `MySqlStorage`（MySQL 事务持久化）与 `BookingService`（业务编排与后台调度） |
| `src/main.cpp` | 1 | 17 | 已完成 | 应用程序入口与 QSS 样式加载 |
| `resources/` | 2 | 272 (QSS) | 已完成 | Qt 资源清单 `resources.qrc` 与全局浅色现代主题 `theme.qss` |
| `sql/init.sql` | 1 | 69 | 已完成 | MySQL 建库建表、索引/外键约束及演示种子数据 |
| `tests/test_all.cpp` | 1 | 296 | 已完成（核心+UI） | QtTest 自动化测试套件（10 个测试槽函数） |
| **合计** | **24** | **4,198** | — | 构建目标：`venue_core`、`VenueCreditApp`、`test_all` |

---

## 4. 核心模块设计详解

### 4.1 数据库设计（`sql/init.sql`）

数据库 `venue_credit`（`utf8mb4` + `InnoDB`）包含 4 张核心表，并预置 3 名演示用户（张同学 100 分、李同学 75 分、王同学 45 分受限）与 6 个演示资源（3 个自习室座位 + 3 个体育场地）：

| 表名 | 核心字段 | 约束与索引设计 |
| --- | --- | --- |
| `users` | `id`, `identity_no`, `name`, `credit_score`, `updated_at` | `identity_no` 唯一索引，与 C++ 侧 `CreditHashTable` 键一一对应 |
| `resources` | `id`, `code`, `name`, `resource_type(SEAT/COURT)`, `zone`, `has_power`, `max_players` | `code` 唯一索引，单表映射 `Seat` 与 `Court` 子类差异属性 |
| `reservations` | `id`, `reservation_no`, `identity_no`, `resource_id`, `start_time`, `end_time`, `checkin_deadline`, `state` | 外键关联 `users`/`resources`；建立 `idx_res_time(resource_id, start_time, end_time)` 与 `idx_res_deadline(state, checkin_deadline)` 复合索引 |
| `credit_ledger` | `id`, `identity_no`, `reservation_no`, `delta`, `score_after`, `reason`, `created_at` | 外键关联 `users`；建立 `idx_ledger_identity(identity_no, created_at)` 支持按时间倒序查询流水 |

### 4.2 C++ 核心领域层（`src/core/`）

1. **资源多态层次（`Resource.h`）**
   - 抽象基类 `Resource` 封装通用字段（编码、名称、区域、小时费率、启停状态 `isActive`）与纯虚接口 `type()`、`typeLabel()`、`featureSummary()`。
   - 派生类 `Seat`（自习室座位：电源、静音区属性）与 `Court`（体育场地：运动分类、最大人数）均标记为 `final`。
2. **预约状态机（`Reservation.h`）**
   - `Reservation` 内置 `canTransitionReservationState()` 合法性校验，`checkIn(nowSec)` 严格校验 `nowSec <= checkinDeadlineSec`，终态（`Completed`、`Violated`）不可逆转：

```mermaid
stateDiagram-v2
    [*] --> Reserved : 创建预约
    Reserved --> InUse : checkIn(nowSec <= deadline)
    Reserved --> Violated : 超时未签到 markViolated()
    InUse --> Completed : 核销离场 complete()
    Completed --> [*]
    Violated --> [*]
```

3. **区间树冲突检测（`IntervalTree.h/.cpp`）**
   - `TimeInterval` 严格定义左闭右开 `[startSec, endSec)`，重叠条件为 `startSec < other.endSec && other.startSec < endSec`，确保 `[08:00, 10:00)` 与 `[10:00, 12:00)` 端点相接不冲突，且拒绝 `startSec >= endSec` 的非法区间。
   - 基于增广二叉搜索树（节点维护子树最大右端点 `maxEnd`），支持 `insert()`、`removeByReservationNo()`、`hasConflict()` 与 `findConflicts()`，在左右子树上同时通过 `maxEnd <= query.startSec` 与 `node->interval.startSec >= query.endSec` 双向剪枝。
4. **信用哈希表与流水生成（`CreditLedger.h`）**
   - 自研链地址法哈希表 `CreditHashTable`，使用 64 位 FNV-1a 哈希函数映射学号/身份证号至 `[0, 100]` 信用分，负载因子超过 `0.75` 时自动 2 倍扩容 `rehash()`。
   - 内置预约信用阈值 `kMinAllowedScore = 60`（`canReserve()`），通过 `applyDelta()` 同步截断更新分数并返回完整 `CreditLedgerEntry`（含 `scoreBefore`、`scoreAfter`、实际 `delta`），便于后续由数据库层在单事务中落盘。
5. **最小堆超时清理队列（`TimeoutQueue.h/.cpp`）**
   - 自研数组二叉最小堆（按 `checkinDeadlineSec` 升序）配合 `QSet<QString> m_activeReservations` 实现 **惰性删除（Lazy Deletion）**：用户正常签到调用 `cancel()` 为 $O(1)$ 标记，堆顶在 `peekNextDeadline()` 与 `popExpired(nowSec)` 时自动丢弃已取消条目。
   - 与 `Reservation::checkIn()` 保持边界一致：`nowSec == checkinDeadlineSec` 仍未超时，仅 `nowSec > checkinDeadlineSec` 判定违约弹出。
6. **违约扣分策略（`PenaltyStrategy.h`，策略模式）**
   - 抽象接口 `PenaltyStrategy` 提供 `calculatePenalty(overdueSeconds)` 与中文流水描述 `describePenalty()`。
   - 内置两种可替换策略：
     - `TieredOverduePenaltyStrategy`（阶梯策略）：`<= 0s` 扣 0 分；`1s ~ 15min` 扣 5 分；`15min ~ 30min` 扣 15 分；`> 30min` 扣 25 分。
     - `LinearOverduePenaltyStrategy`（线性步长策略）：按可配置步长（默认 10 分钟）向上取整累计扣分，并受单次上限封顶。
7. **预约校验责任链（`ValidationChain.h`，责任链模式）**
   - `createDefaultValidationChain()` 按固定顺序串联 3 个处理器，任一环节失败即短路返回结构化错误码 `ValidationErrorCode` 与提示文案：
     1. `TimeAndResourceValidator`：校验时间区间有效性（`InvalidTimeRange`）与资源可用性（`ResourceInactive`）；
     2. `IntervalConflictValidator`：调用区间树拦截时段冲突（`IntervalConflict`）；
     3. `CreditScoreValidator`：调用信用哈希表拦截未建档（`UserNotFound`）或低于 60 分用户（`InsufficientCredit`）。

### 4.3 Qt6 界面与动效体系（`src/ui/` & `resources/theme.qss`）

- **双页面导航结构（`MainWindow`）**：顶部集成品牌标识、带平滑滑块的「资源预约 / 当前预约」分段切换栏、关键字搜索框、演示用户下拉框与实时变色的顶栏信用分胶囊；切换页面伴随方向感知的淡入滑移过渡动画。
- **资源预约页（`SeatMapWidget`）**：
  - 时段选择器采用 `SlotTileButton` + `ElasticSelectionOverlay`（物理速度感知的压缩回弹选框）；
  - 资源网格采用 `SeatTileButton` 自绘卡片，内置自定义属性 `tileOpacity` 替代 `QGraphicsOpacityEffect`，规避了 Qt 透明度特效与父级阴影叠加时的渲染错位问题；支持按 `ALL / SEAT / COURT` 分类筛选与关键词过滤的重排补间动画；
  - 底部汇总卡片动态联动所选场地、时段与剩余名额，低分或已有进行中预约时给出明确拦截提示。
- **信用与核销页（`CreditPanel`）**：
  - 集成 `RollingNumberWidget`（纯 `QPainter` 驱动的垂直滚动数字控件）与平滑过渡进度条展示信用分；
  - 展示当前预约单凭证码与状态标签，提供「立即签到」「完成离场」「模拟超时违约」操作按钮，状态变化时触发 `AccentCardFrame` 边界脉冲闪光与信用流水表首行高亮渐隐。

---

## 5. 构建方式与测试验证

### 5.1 构建与运行

```bash
cd venue-credit-qt
cmake -S . -B build && cmake --build build -j4
# 运行自动化测试（无图形界面环境或 CI 下建议附加 offscreen 平台插件）
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

### 5.2 单元测试覆盖情况（`tests/test_all.cpp`）

当前测试套件共 **10 个测试用例**，截至 `1ec917f` 在 `QT_QPA_PLATFORM=offscreen` 下 **10/10 全部通过**（耗时约 4.82 秒）：

| 类别 | 测试用例 | 验证要点 |
| --- | --- | --- |
| UI 与动效 | `uiBuildsAndLoadsTheme` | QSS 资源加载、主窗体初始化、双页面导航切换动画 |
| UI 与动效 | `everydayInteractionsAnimateCleanly` | 时段切换弹性选框收敛、空闲座位点选、分类筛选重排后可见性一致 |
| UI 与动效 | `rollingDigitsAnimateAndSettle` | 滚动数字启动动画并准确收敛至目标数值 |
| C++ 核心层 | `resourcePolymorphism` | `Seat` / `Court` 多态类型标签与特征摘要输出 |
| C++ 核心层 | `reservationStateMachineTransitions` | 超时拒签、`Reserved → InUse → Completed` 正常流转、非法跳转拦截与终态不可逆 |
| C++ 核心层 | `intervalTreeOverlapAndBoundaries` | 无效区间拒插、半开相邻边界不冲突、1 秒交叉与跨多区间冲突检测、删单释放 |
| C++ 核心层 | `creditHashTableAndLedger` | 扩容 `rehash`、60 分阈值判定、扣分流水生成与 0 分下限截断 |
| C++ 核心层 | `timeoutQueueMinHeapAndCancellation` | 最小堆截止时间排序、取消签到惰性删除、恰好等于截止时刻不误判超时 |
| C++ 核心层 | `penaltyStrategyCalculation` | 阶梯策略各分段边界（0s / 15m / 15m+1s / 30m / 30m+1s）与线性策略封顶计算 |
| C++ 核心层 | `validationChainOrderAndErrorContract` | 责任链短路顺序与 5 类失败错误码 + 正常放行全覆盖 |

---

## 6. 当前开发进度与后续计划

### 6.1 进度评估矩阵

| 里程碑模块 | 状态 | 说明 |
| --- | --- | --- |
| 工程骨架、协作规约与 MySQL Schema | 已完成 | `CMakeLists.txt`、`AGENTS.md`、`sql/init.sql` 已就绪 |
| Qt6 预约 / 核销双界面与自定义动效 | 已完成 | 交互、动画、样式与 UI 单元测试通过 |
| C++ 核心域算法与设计模式（`venue_core`） | 已完成 | 7 个核心模块全部落地并通过 7 组边界单元测试 |
| MySQL 持久化与事务层（`src/db/MySqlStorage`） | **待开发** | `src/db/` 目录当前为空，需实现事务锁座、扣分与流水同事务落盘 |
| 业务服务编排与后台超时线程（`src/db/BookingService`） | **待开发** | 需将 `ValidationChain`、`IntervalTree`、`TimeoutQueue` 等串联为统一服务，并以非 UI 后台线程消费超时队列 |
| UI 替换 Demo 数据并接入真实服务 | **待开发** | `MainWindow` 目前仍使用内存 `DemoUser` 演示逻辑，需改为绑定 `BookingService` |
| 事务并发测试与集成联调 | **待开发** | 补齐 T7 要求的“事务防并发锁座”与端到端超时释放测试 |

### 6.2 下一阶段行动建议

1. **优先实现 `src/db/MySqlStorage.h/.cpp`**：基于 `Qt6::Sql` 封装连接管理与事务边界，确保“查询冲突 + 写入预约单”以及“更新用户信用分 + 插入 `credit_ledger`”均在 `QSqlDatabase::transaction()` 事务内原子提交/回滚。
2. **实现 `src/db/BookingService.h/.cpp`**：启动时从 MySQL 加载用户信用分到 `CreditHashTable`、加载有效预约到各资源的 `IntervalTree` 与全局 `TimeoutQueue`；使用独立后台工作线程（如 `std::thread` + `std::condition_variable::wait_until` 按堆顶 `peekNextDeadline()` 精准唤醒）替代 UI 定时器处理违约释放。
3. **完成 UI 联调与细节收敛**：
   - 将 `MainWindow::handleBooking` / `handleCheckin` / `handleComplete` / `handleSimulateTimeout` 委托给 `BookingService`，并在界面展示真实错误契约与信用流水；
   - 顺带统一 `src/core/`（当前为 `.h`）与 `src/ui/`（当前为 `.hpp`）的头文件命名约定，并同步更新 `venue-credit-qt/README.md`。

# T7 城市公共资源（场馆 / 自习室）预约与信用管控

严格按 T7 要求精简设计：**Qt 做座位图与信用分面板；MySQL 存资源、预约、信用流水；区间冲突检测、超时违约清理与扣分全部在 C++ 层完成。**

## 目录结构

```text
venue-credit-qt/
├── CMakeLists.txt
├── sql/init.sql                 # MySQL 建表与演示数据
├── resources/
│   ├── resources.qrc
│   └── theme.qss                # 座位图与信用状态样式
├── src/
│   ├── main.cpp                 # 程序入口
│   ├── core/                    # 纯 C++：类型层次、算法与设计模式
│   │   ├── Resource.h           # Resource 抽象基类 -> Seat / Court
│   │   ├── Reservation.h        # ReservationState 状态机（预约中/使用中/已完成/已违约）
│   │   ├── CreditLedger.h       # 信用流水记录 + 学号/身份证号信用分哈希表
│   │   ├── IntervalTree.h/.cpp  # 区间树（时间重叠冲突校验）
│   │   ├── TimeoutQueue.h/.cpp  # 优先队列（超时未签到违约清理队列）
│   │   ├── PenaltyStrategy.h    # 策略模式（按违约时长扣分）
│   │   └── ValidationChain.h    # 责任链模式（时段校验 -> 区间冲突 -> 信用阈值）
│   ├── db/                      # MySQL 持久化与事务边界
│   │   ├── MySqlStorage.h/.cpp  # 事务锁座、资源/预约持久化、扣分写流水同事务
│   │   └── BookingService.h/.cpp# 业务流程编排 + 后台超时调度（非 UI 定时器）
│   └── ui/                      # Qt Widgets 界面
│       ├── MainWindow.h/.cpp    # 资源选择、预约提交与签到核销
│       ├── SeatMapWidget.h/.cpp # 座位图面板
│       └── CreditPanel.h/.cpp   # 信用分与流水面板
└── tests/
    └── test_all.cpp             # 单元测试（时间重叠边界/扣分阈值/超时释放/事务防并发）
```

## 构建与测试

```bash
cmake -S . -B build && cmake --build build -j4
ctest --test-dir build --output-on-failure
```

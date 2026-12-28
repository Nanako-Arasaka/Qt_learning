# SmartVenue（智场通）校园体育场馆预约系统

基于 **NestJS + Prisma + SQLite** 的校园体育场馆分时预约与运营管理后端服务，覆盖「场馆检索 → 时段余量 → 场地选场 → 下单支付 → 扫码核销 → 运营看板」完整业务闭环。

---

## 一、项目结构

```
smart-venue/
├── server/               # 后端服务（NestJS 10 + Prisma 5 + SQLite）
│   ├── src/
│   │   ├── auth/         # 账号登录 / JWT 鉴权 / RefreshToken 轮换与吊销
│   │   ├── venues/       # 场馆检索与时段余量（动态生成时段、场地占用查询）
│   │   ├── bookings/     # 预约核心（事务防超卖、场地互斥、取消退款）
│   │   ├── orders/       # 订单管理与模拟支付（幂等流水、超时自动关闭）
│   │   ├── checkin/      # 核销管理（防重复核销、审计留痕）
│   │   ├── admin/        # 管理端（场馆 CRUD、时段开关、闭馆/开馆、账号管理、审计日志）
│   │   ├── dashboard/    # 运营看板（KPI、趋势、热力矩阵、资金结算）
│   │   ├── notifications/# 站内通知
│   │   └── dev/          # 开发辅助（超时订单扫描定时任务、压测数据注入）
│   ├── prisma/
│   │   ├── schema.prisma # 数据模型定义
│   │   └── seed.ts       # 初始化种子数据脚本
│   └── test/             # E2E 测试配置与前置脚本
└── docs/                 # 架构、接口与数据库设计文档
    ├── architecture.md
    ├── api.md
    └── database.md
```

---

## 二、快速启动

```bash
cd server
npm install
npx prisma generate
npx prisma db push
npx ts-node prisma/seed.ts   # 初始化默认账号与场馆数据（首次运行）
npm run start:dev            # 默认监听 http://127.0.0.1:3000/api
```

### 预置账号

| 账号 | 密码 | 角色 | 说明 |
| :--- | :--- | :--- | :--- |
| `superadmin` | `admin123` | `SUPER_ADMIN` | 超级管理员，可管理全部 8 个场馆、分配负责人及开通/删除管理员账号 |
| `admin` | `admin123` | `ADMIN` | 场馆管理员，绑定星羽羽毛球馆、冠军篮球中心 |
| `admin_li` | `admin123` | `ADMIN` | 场馆管理员，绑定悦动网球馆、活力乒乓球馆 |
| `user` | `user123` | `USER` | 普通用户账号 |

---

## 三、常用命令

```bash
cd server
npm run start:dev       # 开发模式（热重载）
npm run build           # 编译构建
npm test                # 运行 E2E 测试（自动准备独立测试库 test-e2e.db）
npx prisma studio       # 数据库可视化管理
```

---

## 四、核心特性

- **认证与权限**：JWT Access Token（2 小时）+ Refresh Token 轮换（30 天）+ `tokenVersion` 即时吊销机制；基于角色的 `RolesGuard` 与场馆绑定隔离校验；登录失败限流。
- **并发防超卖**：`BookingsService` 在 Prisma 事务中通过条件原子更新扣减 `VenueSlot` 容量，并借助 `CourtOccupancy` 唯一索引防止同时段同场地冲突。
- **放号与同行人校验**：支持按场馆配置 `advanceDays`（提前可约天数）与 `releaseTime`（每日放号时刻）；支持同行人信息校验。
- **支付与超时释放**：`OrdersService` 支持幂等支付流水生成；定时任务每分钟扫描超时未支付订单并自动释放时段与场地库存。
- **核销与运营分析**：两步式核销预检与确认，拦截重复核销；`DashboardService` 聚合输出今日 KPI、7 天营收趋势、实时负荷与热力矩阵。

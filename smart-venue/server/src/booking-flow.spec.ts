import { Test, TestingModule } from '@nestjs/testing';
import { INestApplication, ValidationPipe } from '@nestjs/common';
import * as request from 'supertest';
import { AppModule } from '../src/app.module';
import { PrismaService } from '../src/common/prisma/prisma.service';

describe('SmartVenue Business Flow & Anti-Overselling E2E Test', () => {
  let app: INestApplication;
  let prisma: PrismaService;
  let userToken: string;
  let adminToken: string;
  let venueId: string;
  let slotId: string;
  let createdBookingId: string;
  let createdOrderId: string;
  let bookingCode: string;

  beforeAll(async () => {
    const moduleFixture: TestingModule = await Test.createTestingModule({
      imports: [AppModule],
    }).compile();

    app = moduleFixture.createNestApplication();
    app.setGlobalPrefix('api');
    app.useGlobalPipes(new ValidationPipe({ whitelist: true, transform: true }));
    await app.init();

    prisma = moduleFixture.get<PrismaService>(PrismaService);
  });

  afterAll(async () => {
    await app.close();
  });

  it('TEST 01: 用户账号密码登录并获取 Token', async () => {
    const res = await request(app.getHttpServer())
      .post('/api/auth/login')
      .send({ username: 'user', password: 'user123' })
      .expect(201);

    expect(res.body.code).toBe(0);
    expect(res.body.data.token).toBeDefined();
    expect(res.body.data.user.role).toBe('USER');
    userToken = res.body.data.token;
  });

  it('TEST 02: 管理员账号密码登录并获取 Token', async () => {
    const res = await request(app.getHttpServer())
      .post('/api/auth/login')
      .send({ username: 'admin', password: 'admin123' })
      .expect(201);

    expect(res.body.code).toBe(0);
    expect(res.body.data.token).toBeDefined();
    expect(res.body.data.user.role).toBe('ADMIN');
    adminToken = res.body.data.token;
  });

  it('TEST 03: 查询场馆列表与实时余量 Slots', async () => {
    const venuesRes = await request(app.getHttpServer())
      .get('/api/venues')
      .expect(200);

    expect(venuesRes.body.code).toBe(0);
    const venues = Array.isArray(venuesRes.body.data) ? venuesRes.body.data : venuesRes.body.data.list;
    expect(venues.length).toBeGreaterThan(0);
    venueId = venues[0].id;

    const tomorrow = new Date();
    tomorrow.setDate(tomorrow.getDate() + 1);
    const dateStr = tomorrow.toISOString().slice(0, 10);

    const availRes = await request(app.getHttpServer())
      .get(`/api/venues/${venueId}/availability?date=${dateStr}`)
      .expect(200);

    expect(availRes.body.code).toBe(0);
    expect(availRes.body.data.slots.length).toBeGreaterThan(0);
    const availableSlot = availRes.body.data.slots.find((s: any) => s.remaining > 0);
    expect(availableSlot).toBeDefined();
    slotId = availableSlot.id;
  });

  it('TEST 04: 创建预约并原子扣减库存 (防超卖检验)', async () => {
    const beforeSlot = await prisma.venueSlot.findUnique({ where: { id: slotId } });
    const beforeBooked = beforeSlot!.bookedCapacity;

    const res = await request(app.getHttpServer())
      .post('/api/bookings')
      .set('Authorization', `Bearer ${userToken}`)
      .send({
        venueId,
        slotId,
        quantity: 1,
        contactName: '自动化测试张同学',
        studentNo: '20240001',
        contactPhone: '13800138000',
        companionName: '自动化测试同行人',
        companionPhone: '13900139000',
        companionStudentNo: '20240002',
      })
      .expect(201);

    expect(res.body.code).toBe(0);
    expect(res.body.data.bookingId).toBeDefined();
    expect(res.body.data.orderId).toBeDefined();
    createdBookingId = res.body.data.bookingId;
    createdOrderId = res.body.data.orderId;
    bookingCode = res.body.data.bookingCode;

    // 检查数据库中库存是否严格 +1
    const afterSlot = await prisma.venueSlot.findUnique({ where: { id: slotId } });
    expect(afterSlot!.bookedCapacity).toBe(beforeBooked + 1);
  });

  it('TEST 05: 模拟在线支付订单并扭转状态', async () => {
    const res = await request(app.getHttpServer())
      .post(`/api/orders/${createdOrderId}/pay`)
      .set('Authorization', `Bearer ${userToken}`)
      .expect(201);

    expect(res.body.code).toBe(0);
    expect(res.body.data.paymentNo).toBeDefined();

    // 验证订单和预约状态
    const booking = await prisma.booking.findUnique({ where: { id: createdBookingId } });
    expect(booking!.status).toBe('CONFIRMED');

    const order = await prisma.order.findUnique({ where: { id: createdOrderId } });
    expect(order!.paymentStatus).toBe('PAID');
    expect(order!.orderStatus).toBe('PAID');
  });

  it('TEST 06: 二维码核销预检', async () => {
    const res = await request(app.getHttpServer())
      .post('/api/admin/checkin/verify')
      .set('Authorization', `Bearer ${adminToken}`)
      .send({ code: bookingCode })
      .expect(201);

    expect(res.body.code).toBe(0);
    expect(res.body.data.bookingId).toBe(createdBookingId);
    expect(res.body.data.canConfirm).toBe(true);
  });

  it('TEST 07: 管理员确认核销入场', async () => {
    const res = await request(app.getHttpServer())
      .post('/api/admin/checkin/confirm')
      .set('Authorization', `Bearer ${adminToken}`)
      .send({ bookingId: createdBookingId })
      .expect(201);

    expect(res.body.code).toBe(0);
    expect(res.body.data.checkinRecordId).toBeDefined();

    const booking = await prisma.booking.findUnique({ where: { id: createdBookingId } });
    expect(booking!.status).toBe('CHECKED_IN');
  });

  it('TEST 08: 重复核销安全拦截', async () => {
    const res = await request(app.getHttpServer())
      .post('/api/admin/checkin/verify')
      .set('Authorization', `Bearer ${adminToken}`)
      .send({ code: bookingCode })
      .expect(400);

    expect(res.body.code).toBe(40051); // CHECKIN_ALREADY_DONE
  });

  it('TEST 09: 普通用户禁止访问 Admin 接口 (RoleGuard 拦截)', async () => {
    const res = await request(app.getHttpServer())
      .get('/api/admin/dashboard')
      .set('Authorization', `Bearer ${userToken}`)
      .expect(403);

    expect(res.body.code).toBe(40301);
  });

  it('TEST 10: 管理员访问 Dashboard 数据看板成功', async () => {
    const res = await request(app.getHttpServer())
      .get('/api/admin/dashboard')
      .set('Authorization', `Bearer ${adminToken}`)
      .expect(200);

    expect(res.body.code).toBe(0);
    expect(res.body.data.kpi.todayOrders).toBeGreaterThanOrEqual(1);
    expect(res.body.data.incomeTrend.length).toBe(7);
  });

  // ========== 放号规则、同行人、时段开关与越权隔离用例 ==========

  let superAdminToken = '';
  let adminLiToken = '';
  let adminUserId = '';

  const dayStr = (offset: number) => {
    const d = new Date();
    d.setDate(d.getDate() + offset);
    return d.toISOString().slice(0, 10);
  };

  async function ensureExtraTokens() {
    if (!superAdminToken) {
      const sa = await request(app.getHttpServer())
        .post('/api/auth/login')
        .send({ username: 'superadmin', password: 'admin123' })
        .expect(201);
      superAdminToken = sa.body.data.token;

      const li = await request(app.getHttpServer())
        .post('/api/auth/login')
        .send({ username: 'admin_li', password: 'admin123' })
        .expect(201);
      adminLiToken = li.body.data.token;

      const admins = await request(app.getHttpServer())
        .get('/api/admin/users?role=ADMIN&page=1&pageSize=50')
        .set('Authorization', `Bearer ${superAdminToken}`);
      adminUserId = admins.body.data.list.find((u: any) => u.username === 'admin')?.id || '';
    }
  }

  it('TEST 11: 放号时间规则（advanceDays=1+releaseTime，第2天不可约）', async () => {
    // 种子数据：1号馆（羽毛球）advanceDays=1、releaseTime=20:00
    const dateBeyond = dayStr(2);
    const avail = await request(app.getHttpServer())
      .get(`/api/venues/1/availability?date=${dateBeyond}`)
      .expect(200);

    expect(avail.body.code).toBe(0);
    expect(avail.body.data.slots.length).toBeGreaterThan(0);
    // 超出可约窗口：全部未放号、不可选
    for (const s of avail.body.data.slots) {
      expect(s.isSelectable).toBe(false);
      expect(s.status).toBe('NOT_RELEASED');
    }

    // 下单应被时间校验拦截（BOOKING_TIME_INVALID）
    const res = await request(app.getHttpServer())
      .post('/api/bookings')
      .set('Authorization', `Bearer ${userToken}`)
      .send({
        venueId: '1',
        slotId: avail.body.data.slots[0].id,
        quantity: 1,
        contactName: '测试同学',
        studentNo: '20240001',
        contactPhone: '13800138000',
        companionName: '同行人',
        companionPhone: '13900139000',
        companionStudentNo: '20240002',
      })
      .expect(400);
    expect(res.body.code).toBe(40034);
  }, 30000);

  it('TEST 12: 同行人必填校验（缺字段逐个拒绝）', async () => {
    // 4号馆（乒乓球）advanceDays=7 无放号限制，取明天可约时段
    const avail = await request(app.getHttpServer())
      .get(`/api/venues/4/availability?date=${dayStr(1)}`)
      .expect(200);
    const slot = avail.body.data.slots.find((s: any) => s.isSelectable);
    expect(slot).toBeDefined();

    const base = {
      venueId: '4',
      slotId: slot.id,
      quantity: 1,
      contactName: '测试同学',
      studentNo: '20240001',
      contactPhone: '13800138000',
    };

    // 缺同行人姓名
    const r1 = await request(app.getHttpServer())
      .post('/api/bookings').set('Authorization', `Bearer ${userToken}`)
      .send(base).expect(400);
    expect(r1.body.code).toBe(40001);

    // 有姓名缺手机号
    const r2 = await request(app.getHttpServer())
      .post('/api/bookings').set('Authorization', `Bearer ${userToken}`)
      .send({ ...base, companionName: '同行人' }).expect(400);
    expect(r2.body.code).toBe(40001);

    // 姓名+手机号但缺少学号
    const r3 = await request(app.getHttpServer())
      .post('/api/bookings').set('Authorization', `Bearer ${userToken}`)
      .send({ ...base, companionName: '同行人', companionPhone: '13900139000' }).expect(400);
    expect(r3.body.code).toBe(40001);

    // 完整信息 → 成功
    const r4 = await request(app.getHttpServer())
      .post('/api/bookings').set('Authorization', `Bearer ${userToken}`)
      .send({ ...base, companionName: '同行人', companionPhone: '13900139000', companionStudentNo: '20240002' })
      .expect(201);
    expect(r4.body.code).toBe(0);
  }, 30000);

  it('TEST 13: 时段使用权开关（关闭后不可预约，开放后恢复）', async () => {
    await ensureExtraTokens();
    const avail = await request(app.getHttpServer())
      .get(`/api/venues/4/availability?date=${dayStr(1)}`)
      .expect(200);
    const slot = avail.body.data.slots.find((s: any) => s.isSelectable);
    expect(slot).toBeDefined();

    // 超管关闭该时段
    await request(app.getHttpServer())
      .post(`/api/admin/slots/${slot.id}/close`)
      .set('Authorization', `Bearer ${superAdminToken}`)
      .expect(201);

    // 余量接口：不可选 + 暂停开放
    const after = await request(app.getHttpServer())
      .get(`/api/venues/4/availability?date=${dayStr(1)}`)
      .expect(200);
    const closedSlot = after.body.data.slots.find((s: any) => s.id === slot.id);
    expect(closedSlot.isSelectable).toBe(false);

    // 用户下单被拦截（SLOT_CLOSED）
    const res = await request(app.getHttpServer())
      .post('/api/bookings')
      .set('Authorization', `Bearer ${userToken}`)
      .send({
        venueId: '4', slotId: slot.id, quantity: 1,
        contactName: '测试同学', studentNo: '20240001', contactPhone: '13800138000',
        companionName: '同行人', companionPhone: '13900139000', companionStudentNo: '20240002',
      })
      .expect(400);
    expect(res.body.code).toBe(40023);

    // 重新开放 → 恢复可选
    await request(app.getHttpServer())
      .post(`/api/admin/slots/${slot.id}/open`)
      .set('Authorization', `Bearer ${superAdminToken}`)
      .expect(201);
    const reopened = await request(app.getHttpServer())
      .get(`/api/venues/4/availability?date=${dayStr(1)}`)
      .expect(200);
    expect(reopened.body.data.slots.find((s: any) => s.id === slot.id).isSelectable).toBe(true);
  }, 30000);

  it('TEST 14: 批量开关（按天关闭 / 按时刻开放）', async () => {
    await ensureExtraTokens();
    const date = dayStr(1);

    // 按天关闭 4号馆明天全部时段
    const closeRes = await request(app.getHttpServer())
      .post('/api/admin/venues/4/slots-batch')
      .set('Authorization', `Bearer ${superAdminToken}`)
      .send({ date, action: 'close' })
      .expect(201);
    expect(closeRes.body.data.updated).toBeGreaterThan(0);

    const afterClose = await request(app.getHttpServer())
      .get(`/api/venues/4/availability?date=${date}`)
      .expect(200);
    for (const s of afterClose.body.data.slots) {
      expect(s.isSelectable).toBe(false);
    }

    // 按时刻开放：未来 7 天每天 13:00 时段
    const openRes = await request(app.getHttpServer())
      .post('/api/admin/venues/4/slots-batch')
      .set('Authorization', `Bearer ${superAdminToken}`)
      .send({ startTime: '13:00', action: 'open' })
      .expect(201);
    expect(openRes.body.data.updated).toBeGreaterThan(0);

    const afterOpen = await request(app.getHttpServer())
      .get(`/api/venues/4/availability?date=${date}`)
      .expect(200);
    const s1300 = afterOpen.body.data.slots.find((s: any) => s.startTime === '13:00');
    expect(s1300).toBeDefined();
    expect(s1300.isSelectable).toBe(true);
  }, 30000);

  it('TEST 15: 数据隔离（管理员工作台只含自己绑定的馆）', async () => {
    await ensureExtraTokens();

    // 王管理员（admin）绑定 1、2 号馆
    const wb1 = await request(app.getHttpServer())
      .get('/api/admin/workbench')
      .set('Authorization', `Bearer ${adminToken}`)
      .expect(200);
    expect(wb1.body.data.list.map((v: any) => v.id).sort()).toEqual(['1', '2']);

    // 李主管（admin_li）绑定 3、4 号馆
    const wb2 = await request(app.getHttpServer())
      .get('/api/admin/workbench')
      .set('Authorization', `Bearer ${adminLiToken}`)
      .expect(200);
    expect(wb2.body.data.list.map((v: any) => v.id).sort()).toEqual(['3', '4']);

    // 超管看到全部 8 个
    const wb3 = await request(app.getHttpServer())
      .get('/api/admin/workbench')
      .set('Authorization', `Bearer ${superAdminToken}`)
      .expect(200);
    expect(wb3.body.data.list.length).toBe(8);
  }, 30000);

  it('TEST 16: 场馆绑定（超管可分配/解绑，普通管理员改绑定被拒）', async () => {
    await ensureExtraTokens();
    expect(adminUserId).toBeTruthy();

    // 超管把 5 号馆分配给王管理员
    await request(app.getHttpServer())
      .put('/api/admin/venues/5')
      .set('Authorization', `Bearer ${superAdminToken}`)
      .send({ adminId: adminUserId })
      .expect(200);

    const wb = await request(app.getHttpServer())
      .get('/api/admin/workbench')
      .set('Authorization', `Bearer ${adminToken}`)
      .expect(200);
    expect(wb.body.data.list.map((v: any) => v.id).sort()).toEqual(['1', '2', '5']);

    // 普通管理员尝试改绑定 → 403
    const forbidden = await request(app.getHttpServer())
      .put('/api/admin/venues/5')
      .set('Authorization', `Bearer ${adminToken}`)
      .send({ adminId: adminUserId })
      .expect(403);
    expect(forbidden.body.code).toBe(40301);

    // 超管解绑（adminId 传空字符串）
    await request(app.getHttpServer())
      .put('/api/admin/venues/5')
      .set('Authorization', `Bearer ${superAdminToken}`)
      .send({ adminId: '' })
      .expect(200);

    const wbAfter = await request(app.getHttpServer())
      .get('/api/admin/workbench')
      .set('Authorization', `Bearer ${adminToken}`)
      .expect(200);
    expect(wbAfter.body.data.list.map((v: any) => v.id).sort()).toEqual(['1', '2']);
  }, 30000);

  it('TEST 17: 越权防护（admin_li 操作他人场馆时段 → 403）', async () => {
    await ensureExtraTokens();
    // 1号馆属于王管理员，李主管无权关闭其时段
    const avail = await request(app.getHttpServer())
      .get(`/api/venues/1/availability?date=${dayStr(1)}`)
      .expect(200);
    const slot = avail.body.data.slots[0];

    const res = await request(app.getHttpServer())
      .post(`/api/admin/slots/${slot.id}/close`)
      .set('Authorization', `Bearer ${adminLiToken}`)
      .expect(403);
    expect(res.body.code).toBe(40301);
  }, 30000);
});

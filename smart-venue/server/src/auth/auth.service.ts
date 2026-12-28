import { Injectable, Logger } from '@nestjs/common';
import { JwtService } from '@nestjs/jwt';
import * as bcrypt from 'bcryptjs';
import { PrismaService } from '../common/prisma/prisma.service';
import { LoginDto } from './dto/login.dto';
import { BusinessException, BusinessErrorCode } from '../common/exceptions/business.exception';
import * as dayjs from 'dayjs';

@Injectable()
export class AuthService {
  private readonly logger = new Logger(AuthService.name);
  // 简易登录限流：每用户名 5 分钟内最多 10 次失败
  private readonly loginAttempts = new Map<string, number[]>();

  constructor(
    private prisma: PrismaService,
    private jwtService: JwtService,
  ) {}

  /**
   * 账号密码登录：后端根据账号密码识别角色，前端不再切换角色
   * 密码统一使用 bcrypt 哈希校验；对历史明文密码做透明升级（验证通过后自动重写为哈希）。
   */
  async login(dto: LoginDto) {
    this.checkRateLimit(dto.username);

    const user = await this.prisma.user.findUnique({
      where: { username: dto.username },
    });

    if (!user || user.status !== 'ACTIVE') {
      this.recordFailedAttempt(dto.username);
      throw new BusinessException('账号或密码错误', BusinessErrorCode.UNAUTHORIZED);
    }

    const passwordOk = await this.verifyPassword(user, dto.password);
    if (!passwordOk) {
      this.recordFailedAttempt(dto.username);
      throw new BusinessException('账号或密码错误', BusinessErrorCode.UNAUTHORIZED);
    }

    this.loginAttempts.delete(dto.username);

    return this.issueSession(user);
  }

  /**
   * 签发会话：access token（2h）+ refresh token（30 天，轮换制）
   * tokenVersion 纳入 payload，管理员禁用/删除账号时可立即吊销全部已签发 token。
   */
  private async issueSession(user: { id: string; username?: string | null; role: string; nickname: string; avatar?: string | null; phone?: string | null }) {
    const payload = {
      sub: user.id,
      username: user.username,
      role: user.role,
      nickname: user.nickname,
      tv: await this.getTokenVersion(user.id),
    };

    const token = this.jwtService.sign(payload);
    const refreshToken = await this.createRefreshToken(user.id);

    return {
      token,
      refreshToken,
      user: {
        id: user.id,
        username: user.username,
        nickname: user.nickname,
        avatar: user.avatar,
        phone: user.phone,
        role: user.role,
      },
    };
  }

  private async getTokenVersion(userId: string): Promise<number> {
    const user = await this.prisma.user.findUnique({
      where: { id: userId },
      select: { tokenVersion: true },
    });
    return user?.tokenVersion ?? 0;
  }

  private generateRefreshTokenString(): string {
    return `rt_${Date.now().toString(36)}_${Math.random().toString(36).slice(2)}${Math.random().toString(36).slice(2)}`;
  }

  private async createRefreshToken(userId: string) {
    const token = this.generateRefreshTokenString();
    // 30 天有效期
    const expiresAt = dayjs().add(30, 'day').toDate();
    await this.prisma.refreshToken.create({
      data: { token, userId, expiresAt },
    });
    return token;
  }

  /**
   * 刷新会话（refresh token 轮换：旧 refresh token 立即作废，防止重放）
   */
  async refresh(refreshToken: string) {
    if (!refreshToken) {
      throw new BusinessException('缺少刷新凭证', BusinessErrorCode.UNAUTHORIZED);
    }

    // 原子化轮换：条件更新（revokedAt=null 才吊销）防并发重放——
    // 同一 refresh token 并发提交两个请求，只有一个能 count=1 通过，另一个拿到 0 直接拒绝。
    const revoke = await this.prisma.refreshToken.updateMany({
      where: { token: refreshToken, revokedAt: null },
      data: { revokedAt: new Date() },
    });
    if (revoke.count === 0) {
      throw new BusinessException('登录已过期，请重新登录', BusinessErrorCode.UNAUTHORIZED);
    }

    const stored = await this.prisma.refreshToken.findUnique({
      where: { token: refreshToken },
      include: { user: true },
    });

    if (!stored || stored.expiresAt < new Date()) {
      throw new BusinessException('登录已过期，请重新登录', BusinessErrorCode.UNAUTHORIZED);
    }

    if (stored.user.status !== 'ACTIVE') {
      throw new BusinessException('账号已被禁用', BusinessErrorCode.UNAUTHORIZED);
    }

    const token = this.jwtService.sign({
      sub: stored.user.id,
      username: stored.user.username,
      role: stored.user.role,
      nickname: stored.user.nickname,
      tv: stored.user.tokenVersion,
    });
    const newRefreshToken = await this.createRefreshToken(stored.user.id);

    return { token, refreshToken: newRefreshToken };
  }

  /**
   * 退出登录：吊销 refresh token，access token 短期内自然过期（2h）
   */
  async logout(refreshToken: string) {
    if (!refreshToken) return { message: '已退出登录' };
    await this.prisma.refreshToken.updateMany({
      where: { token: refreshToken, revokedAt: null },
      data: { revokedAt: new Date() },
    });
    return { message: '已退出登录' };
  }

  /**
   * 校验密码：bcrypt 哈希优先；历史明文密码验证通过后自动升级为哈希存储
   */
  private async verifyPassword(user: { id: string; password: string | null }, plain: string): Promise<boolean> {
    if (!user.password) return false;

    // bcrypt 哈希特征：$2a$ / $2b$ / $2y$ 开头
    if (/^\$2[aby]\$/.test(user.password)) {
      return bcrypt.compare(plain, user.password);
    }

    // 历史明文兼容：比对成功后透明升级
    if (user.password === plain) {
      const hash = await bcrypt.hash(plain, 10);
      await this.prisma.user.update({
        where: { id: user.id },
        data: { password: hash },
      });
      this.logger.log(`用户 ${user.id} 的明文密码已自动升级为 bcrypt 哈希`);
      return true;
    }

    return false;
  }

  private checkRateLimit(username: string) {
    const windowStart = Date.now() - 5 * 60 * 1000;
    const attempts = (this.loginAttempts.get(username) || []).filter((t) => t > windowStart);
    if (attempts.length >= 10) {
      throw new BusinessException('尝试次数过多，请5分钟后再试', BusinessErrorCode.FORBIDDEN);
    }
  }

  private recordFailedAttempt(username: string) {
    const windowStart = Date.now() - 5 * 60 * 1000;
    const attempts = (this.loginAttempts.get(username) || []).filter((t) => t > windowStart);
    attempts.push(Date.now());
    this.loginAttempts.set(username, attempts);
  }

  async getProfile(userId: string) {
    const user = await this.prisma.user.findUnique({
      where: { id: userId },
      select: {
        id: true,
        username: true,
        nickname: true,
        avatar: true,
        phone: true,
        role: true,
        createdAt: true,
      },
    });
    if (!user) {
      throw new BusinessException('用户不存在', BusinessErrorCode.NOT_FOUND);
    }
    return user;
  }
}

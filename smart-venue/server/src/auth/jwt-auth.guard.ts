import { Injectable, ExecutionContext, UnauthorizedException } from '@nestjs/common';
import { AuthGuard } from '@nestjs/passport';
import { Reflector } from '@nestjs/core';
import { SetMetadata } from '@nestjs/common';

export const IS_PUBLIC_KEY = 'isPublic';
export const Public = () => SetMetadata(IS_PUBLIC_KEY, true);

@Injectable()
export class JwtAuthGuard extends AuthGuard('jwt') {
  constructor(private reflector: Reflector) {
    super();
  }

  canActivate(context: ExecutionContext) {
    const isPublic = this.reflector.getAllAndOverride<boolean>(IS_PUBLIC_KEY, [
      context.getHandler(),
      context.getClass(),
    ]);
    if (isPublic) {
      // 仍然尝试提取解析 token，即使没有也不抛出 401
      const request = context.switchToHttp().getRequest();
      const authHeader = request.headers?.authorization;
      if (!authHeader) {
        return true;
      }
      return super.canActivate(context);
    }
    return super.canActivate(context);
  }

  handleRequest(err: any, user: any, info: any, context: ExecutionContext) {
    const isPublic = this.reflector.getAllAndOverride<boolean>(IS_PUBLIC_KEY, [
      context.getHandler(),
      context.getClass(),
    ]);
    if (isPublic && (err || !user)) {
      return null;
    }
    if (err || !user) {
      // 必须抛 UnauthorizedException（401），不能抛普通 Error：
      // 普通 Error 会被全局过滤器当成 500，前端收到 500 不会触发 refreshToken 续期，
      // 用户就被误踢出登录；抛 401 后前端自动续期，体验无感。
      throw new UnauthorizedException(err?.message || info?.message || '未授权或登录失效');
    }
    return user;
  }
}

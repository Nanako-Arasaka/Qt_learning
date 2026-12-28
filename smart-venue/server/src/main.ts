import { NestFactory } from '@nestjs/core';
import { AppModule } from './app.module';
import { Logger } from '@nestjs/common';

async function bootstrap() {
  const logger = new Logger('Bootstrap');
  const app = await NestFactory.create(AppModule);

  // 跨域配置：通过 CORS_ORIGINS 环境变量注入白名单（逗号分隔），
  // 生产环境禁止通配 origin；未配置时仅允许本地开发地址。
  const corsOrigins = (process.env.CORS_ORIGINS ||
    'http://localhost:5173,http://127.0.0.1:5173,http://localhost:3000,http://127.0.0.1:3000')
    .split(',')
    .map((o) => o.trim())
    .filter(Boolean);

  app.enableCors({
    origin: corsOrigins,
    methods: 'GET,HEAD,PUT,PATCH,POST,DELETE,OPTIONS',
    credentials: true,
  });

  // 全局 API 前缀
  app.setGlobalPrefix('api');

  const PORT = process.env.PORT || 3000;
  await app.listen(PORT, '0.0.0.0');

  logger.log(`========================================================`);
  logger.log(`🚀 SmartVenue (智场通) 服务端已启动，监听端口: ${PORT}`);
  logger.log(`📡 本地接口地址: http://127.0.0.1:${PORT}/api`);
  logger.log(`🏸 场馆与余量接口: http://127.0.0.1:${PORT}/api/venues`);
  logger.log(`📊 管理端数据看板: http://127.0.0.1:${PORT}/api/admin/dashboard`);
  logger.log(`========================================================`);
}

bootstrap();

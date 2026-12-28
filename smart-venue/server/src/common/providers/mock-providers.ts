import { Injectable, Logger } from '@nestjs/common';

export interface PaymentGatewayResult {
  transactionNo: string;
  paymentNo: string;
  paidAt: Date;
  status: 'SUCCESS' | 'FAILED';
}

export interface RefundResult {
  refundNo: string;
  transactionNo: string;
  amount: number;
  completedAt: Date;
  status: 'SUCCESS' | 'FAILED';
}

@Injectable()
export class MockPaymentProvider {
  private readonly logger = new Logger('MockPayment');

  async createPayment(orderNo: string, amount: number): Promise<PaymentGatewayResult> {
    this.logger.log(`Mock Payment initiated: orderNo=${orderNo}, amount=${amount / 100}元`);
    const dateStr = new Date().toISOString().replace(/[-:T.Z]/g, '').slice(0, 14);
    const randomSuffix = Math.floor(1000 + Math.random() * 9000);
    const transactionNo = `PAYTX${dateStr}${randomSuffix}`;
    const paymentNo = `PAY${dateStr}${randomSuffix}`;

    return {
      transactionNo,
      paymentNo,
      paidAt: new Date(),
      status: 'SUCCESS',
    };
  }
}

@Injectable()
export class MockRefundProvider {
  private readonly logger = new Logger('MockRefund');

  async processRefund(orderNo: string, amount: number, reason?: string): Promise<RefundResult> {
    this.logger.log(`Mock Refund processing: orderNo=${orderNo}, amount=${amount / 100}元, reason=${reason || '用户主动取消'}`);
    const dateStr = new Date().toISOString().replace(/[-:T.Z]/g, '').slice(0, 14);
    const randomSuffix = Math.floor(1000 + Math.random() * 9000);
    const refundNo = `RF${dateStr}${randomSuffix}`;
    const transactionNo = `RFTX${dateStr}${randomSuffix}`;

    return {
      refundNo,
      transactionNo,
      amount,
      completedAt: new Date(),
      status: 'SUCCESS',
    };
  }
}

@Injectable()
export class MockSmsProvider {
  private readonly logger = new Logger('MockSMS');

  async sendBookingNotification(phone: string, venueName: string, timeStr: string, code: string): Promise<boolean> {
    this.logger.log(`[SMS Sent to ${phone}] 尊敬的客户，您已成功预约【${venueName}】时段【${timeStr}】，核销码为【${code}】。请凭码入场！`);
    return true;
  }
}

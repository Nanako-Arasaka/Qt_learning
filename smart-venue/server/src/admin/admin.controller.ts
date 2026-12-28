import {
  Controller,
  Get,
  Post,
  Put,
  Delete,
  Body,
  Param,
  Query,
  UseGuards,
} from '@nestjs/common';
import { AdminService } from './admin.service';
import { CreateVenueDto, UpdateVenueDto } from './dto/admin-venue.dto';
import { CreateUserDto } from './dto/create-user.dto';
import { Roles } from '../common/decorators/roles.decorator';
import { RolesGuard } from '../common/guards/roles.guard';
import { CurrentUser } from '../common/decorators/current-user.decorator';

@UseGuards(RolesGuard)
@Roles('ADMIN', 'SUPER_ADMIN')
@Controller('admin')
export class AdminController {
  constructor(private readonly adminService: AdminService) {}

  @Get('venues')
  async getVenues(
    @Query('page') page?: string,
    @Query('pageSize') pageSize?: string,
    @Query('keyword') keyword?: string,
    @CurrentUser('id') operatorId?: string,
    @CurrentUser('role') operatorRole?: string,
  ) {
    return this.adminService.getVenues(
      page ? parseInt(page, 10) : 1,
      pageSize ? parseInt(pageSize, 10) : 20,
      keyword,
      operatorId,
      operatorRole,
    );
  }

  @Get('workbench')
  async getWorkbench(
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole: string,
  ) {
    return this.adminService.getWorkbench(operatorId, operatorRole);
  }

  @Post('slots/:slotId/close')
  async closeSlot(
    @Param('slotId') slotId: string,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole: string,
  ) {
    return this.adminService.setSlotStatus(slotId, true, operatorId, operatorRole);
  }

  @Post('slots/:slotId/open')
  async openSlot(
    @Param('slotId') slotId: string,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole: string,
  ) {
    return this.adminService.setSlotStatus(slotId, false, operatorId, operatorRole);
  }

  @Post('venues/:venueId/slots-batch')
  async batchSetSlots(
    @Param('venueId') venueId: string,
    @Body() body: { date?: string; startTime?: string; action: 'close' | 'open' },
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole: string,
  ) {
    return this.adminService.batchSetSlots(venueId, body, operatorId, operatorRole);
  }

  @Post('venues')
  async createVenue(
    @Body() dto: CreateVenueDto,
    @CurrentUser('id') operatorId: string,
  ) {
    return this.adminService.createVenue(dto, operatorId);
  }

  @Put('venues/:id')
  async updateVenue(
    @Param('id') id: string,
    @Body() dto: UpdateVenueDto,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole?: string,
  ) {
    return this.adminService.updateVenue(id, dto, operatorId, operatorRole);
  }

  @Post('venues/:id/preview-time-change')
  async previewTimeChange(
    @Param('id') id: string,
    @Body('openTime') openTime: string,
    @Body('closeTime') closeTime: string,
  ) {
    return this.adminService.previewTimeChange(id, openTime, closeTime);
  }

  @Post('venues/batch-time')
  async batchUpdateTime(
    @Body('openTime') openTime: string,
    @Body('closeTime') closeTime: string,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole?: string,
  ) {
    return this.adminService.batchUpdateTime(openTime, closeTime, operatorId, operatorRole);
  }

  @Delete('venues/:id')
  async deleteVenue(
    @Param('id') id: string,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole?: string,
  ) {
    return this.adminService.deleteVenue(id, operatorId, operatorRole);
  }

  @Post('venues/:id/close-date')
  async setClosedDate(
    @Param('id') venueId: string,
    @Body('startDate') startDate: string,
    @Body('endDate') endDate: string,
    @Body('reason') reason: string,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole?: string,
  ) {
    return this.adminService.setClosedDate(venueId, startDate, endDate, reason, operatorId, operatorRole);
  }

  @Post('venues/:id/reopen')
  async reopenVenue(
    @Param('id') venueId: string,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole?: string,
  ) {
    return this.adminService.reopenVenue(venueId, operatorId, operatorRole);
  }

  @Post('users')
  async createUser(
    @Body() dto: CreateUserDto,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole: string,
  ) {
    return this.adminService.createUser(dto, operatorId, operatorRole);
  }

  @Get('users')
  async getUsers(
    @Query('role') role?: string,
    @Query('page') page?: string,
    @Query('pageSize') pageSize?: string,
  ) {
    return this.adminService.getUsers(
      role,
      page ? parseInt(page, 10) : 1,
      pageSize ? parseInt(pageSize, 10) : 50,
    );
  }

  @Delete('users/:id')
  async deleteUser(
    @Param('id') id: string,
    @CurrentUser('id') operatorId: string,
    @CurrentUser('role') operatorRole: string,
  ) {
    return this.adminService.deleteUser(id, operatorId, operatorRole);
  }

  @Get('bookings')
  async getBookings(
    @Query('page') page?: string,
    @Query('pageSize') pageSize?: string,
    @Query('venueId') venueId?: string,
    @Query('date') date?: string,
    @Query('status') status?: string,
    @Query('keyword') keyword?: string,
    @CurrentUser('id') operatorId?: string,
    @CurrentUser('role') operatorRole?: string,
  ) {
    return this.adminService.getBookings(
      page ? parseInt(page, 10) : 1,
      pageSize ? parseInt(pageSize, 10) : 20,
      venueId,
      date,
      status,
      keyword,
      operatorId,
      operatorRole,
    );
  }

  @Get('logs')
  async getLogs(
    @Query('page') page?: string,
    @Query('pageSize') pageSize?: string,
  ) {
    return this.adminService.getLogs(
      page ? parseInt(page, 10) : 1,
      pageSize ? parseInt(pageSize, 10) : 20,
    );
  }
}

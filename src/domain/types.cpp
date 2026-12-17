// Copyright 2026 朱旭. All rights reserved.
// 枚举与中文显示名的映射，便于界面与导出统一取词。

#include "src/domain/types.h"






namespace ticket {

const char* ToChinese(Role v) {
  switch (v) {
    case Role::kParticipant: return "参与者";
    case Role::kOrganizer: return "组织者";
    case Role::kChecker: return "检票人员";
    case Role::kAdmin: return "平台管理员";
  }
  return "未知";
}

const char* ToChinese(ActivityStatus v) {
  switch (v) {
    case ActivityStatus::kDraft: return "草稿";
    case ActivityStatus::kPending: return "待审核";
    case ActivityStatus::kApproved: return "审核通过";
    case ActivityStatus::kRejected: return "审核不通过";
    case ActivityStatus::kPublished: return "已发布";
    case ActivityStatus::kOffline: return "已下架";
    case ActivityStatus::kEnded: return "已结束";
    case ActivityStatus::kCancelled: return "已取消";
  }
  return "未知";
}

const char* ToChinese(SessionStatus v) {
  switch (v) {
    case SessionStatus::kPendingSale: return "待开售";
    case SessionStatus::kOnSale: return "售票中";
    case SessionStatus::kSoldOut: return "售罄";
    case SessionStatus::kEnded: return "已结束";
    case SessionStatus::kCancelled: return "已取消";
  }
  return "未知";
}

const char* ToChinese(TicketTypeStatus v) {
  switch (v) {
    case TicketTypeStatus::kPendingSale: return "待开售";
    case TicketTypeStatus::kOnSale: return "在售";
    case TicketTypeStatus::kSoldOut: return "售罄";
    case TicketTypeStatus::kStopped: return "停售";
  }
  return "未知";
}

const char* ToChinese(OrderStatus v) {
  switch (v) {
    case OrderStatus::kPendingPay: return "待支付";
    case OrderStatus::kPaid: return "已支付";
    case OrderStatus::kIssued: return "已出票";
    case OrderStatus::kUsed: return "已使用";
    case OrderStatus::kRefunded: return "已退款";
    case OrderStatus::kCancelled: return "已取消";
    case OrderStatus::kIssueError: return "出票异常";
  }
  return "未知";
}

const char* ToChinese(TicketStatus v) {
  switch (v) {
    case TicketStatus::kIssued: return "待使用";
    case TicketStatus::kUsed: return "已使用";
    case TicketStatus::kRefunding: return "退款中";
    case TicketStatus::kRefunded: return "已退款";
    case TicketStatus::kAbsent: return "缺席";
    case TicketStatus::kCancelled: return "已取消";
  }
  return "未知";
}

const char* ToChinese(WaitlistStatus v) {
  switch (v) {
    case WaitlistStatus::kWaiting: return "候补中";
    case WaitlistStatus::kPromoted: return "已递补";
    case WaitlistStatus::kExpired: return "已失效";
    case WaitlistStatus::kCancelled: return "已取消";
  }
  return "未知";
}

const char* ToChinese(RefundStatus v) {
  switch (v) {
    case RefundStatus::kApplying: return "申请中";
    case RefundStatus::kRefunding: return "退款中";
    case RefundStatus::kRefunded: return "已退款";
    case RefundStatus::kFailed: return "退款失败";
  }
  return "未知";
}

const char* ToChinese(CheckinMethod v) {
  switch (v) {
    case CheckinMethod::kQr: return "扫码核验";
    case CheckinMethod::kManual: return "人工复核";
    case CheckinMethod::kOffline: return "离线补录";
  }
  return "未知";
}

int RoleToInt(Role v) { return static_cast<int>(v); }

Role RoleFromInt(int v) {
  if (v < 0 || v > 3) return Role::kParticipant;
  return static_cast<Role>(v);
}

}  // namespace ticket

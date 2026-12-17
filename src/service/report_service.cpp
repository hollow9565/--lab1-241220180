// Copyright 2026 朱旭. All rights reserved.

#include "src/service/report_service.h"

#include <fstream>
#include <string>
#include "src/domain/text_util.h"

namespace ticket {

void ReportService::Accumulate(int session_id, ActivityStats* stats) const {
  for (const auto& t : core_.store.tickets) {
    if (t.session_id != session_id) continue;
    switch (t.status) {
      case TicketStatus::kIssued:
        ++stats->valid_tickets;
        break;
      case TicketStatus::kUsed:
        ++stats->valid_tickets;
        ++stats->used;
        break;
      case TicketStatus::kAbsent:
        ++stats->valid_tickets;
        ++stats->absent;
        break;
      case TicketStatus::kRefunded:
        ++stats->refunded;
        break;
      default:
        break;
    }
  }
  for (const auto& w : core_.store.waitlist) {
    if (w.session_id != session_id) continue;
    ++stats->waitlist_total;
    if (w.status == WaitlistStatus::kPromoted) ++stats->waitlist_promoted;
  }
}

ActivityStats ReportService::OfActivity(int activity_id) const {
  ActivityStats stats;
  for (const auto* session : core_.store.SessionsOf(activity_id)) {
    Accumulate(session->id, &stats);
  }
  for (const auto& o : core_.store.orders) {
    if (o.activity_id != activity_id) continue;
    if (o.status == OrderStatus::kIssued || o.status == OrderStatus::kUsed ||
        o.status == OrderStatus::kPaid) {
      stats.revenue_cents += o.amount_cents;
    }
  }
  for (const auto& r : core_.store.refunds) {
    if (r.status != RefundStatus::kRefunded) continue;
    const Order* order = core_.store.FindOrderByNo(r.order_no);
    if (order != nullptr && order->activity_id == activity_id) {
      stats.revenue_cents -= r.amount_cents;
    }
  }
  if (stats.valid_tickets > 0) {
    stats.checkin_rate =
        static_cast<double>(stats.used) / stats.valid_tickets * 100.0;
    stats.absent_rate =
        static_cast<double>(stats.absent) / stats.valid_tickets * 100.0;
  }
  if (stats.waitlist_total > 0) {
    stats.waitlist_rate = static_cast<double>(stats.waitlist_promoted) /
                          stats.waitlist_total * 100.0;
  }
  return stats;
}

ActivityStats ReportService::OfSession(int session_id) const {
  ActivityStats stats;
  Accumulate(session_id, &stats);
  if (stats.valid_tickets > 0) {
    stats.checkin_rate =
        static_cast<double>(stats.used) / stats.valid_tickets * 100.0;
    stats.absent_rate =
        static_cast<double>(stats.absent) / stats.valid_tickets * 100.0;
  }
  return stats;
}

bool ReportService::ExportCsv(int activity_id, const std::string& path,
                              std::string* error) const {
  const Activity* activity = core_.store.FindActivity(activity_id);
  if (activity == nullptr) {
    if (error != nullptr) *error = "活动不存在";
    return false;
  }
  std::ofstream out(path, std::ios::binary);
  if (!out) {
    if (error != nullptr) *error = "无法写入文件：" + path;
    return false;
  }
  out << "活动名称,场次,票种,票号,观演人,证件后四位,订单号,票状态,签到时间\n";
  int rows = 0;
  for (const auto& t : core_.store.tickets) {
    const Session* session = core_.store.FindSession(t.session_id);
    if (session == nullptr || session->activity_id != activity_id) continue;
    const TicketType* type = core_.store.FindTicketType(t.ticket_type_id);
    const Order* order = core_.store.FindOrder(t.order_id);
    out << "\"" << activity->name << "\","
        << DateTimeOf(session->start_time) << ","
        << (type == nullptr ? "" : type->name) << "," << t.ticket_no << ","
        << t.attendee_name << "," << t.id_tail << ","
        << (order == nullptr ? "" : order->order_no) << ","
        << ToChinese(t.status) << ","
        << (t.used_at == 0 ? "" : DateTimeOf(t.used_at)) << "\n";
    ++rows;
  }
  out << "# 导出编号 EXP-" << activity_id << "-" << rows
      << "，导出时间 " << DateTimeOf(core_.clock.Now())
      << "，水印：活动名称+组织者+导出时间+导出编号\n";
  if (error != nullptr) {
    *error = "共导出 " + IntToStr(rows) + " 条记录";
  }
  return true;
}

}  // namespace ticket

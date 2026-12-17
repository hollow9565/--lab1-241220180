// Copyright 2026 朱旭. All rights reserved.
// 集成测试：活动创建→审核发布→购票出票→候补→退票递补→签到→统计。
// 覆盖 Activity / Inventory / Trade / Waitlist / Refund / Checkin / Report / Scheduler 等模块。

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "src/app.h"

namespace ticket {
namespace {

int g_pass = 0;
int g_fail = 0;

void CheckImpl(bool ok, const char* expr, int line) {
  if (ok) {
    ++g_pass;
    return;
  }
  ++g_fail;
  std::printf("    [FAIL] %s (integration:%d)\n", expr, line);
}

#define VERIFY(cond) CheckImpl((cond), #cond, __LINE__)

const char* kTables[] = {"users",        "activities",   "sessions",
                         "ticket_types", "orders",       "tickets",
                         "waitlist",     "checkins",     "refunds",
                         "notifications", "audit_logs",  "meta"};

std::unique_ptr<App> MakeApp(const std::string& name) {
  std::string dir = "data\\" + name;
  CreateDirectoryA("data", nullptr);
  CreateDirectoryA(dir.c_str(), nullptr);
  for (const char* table : kTables) {
    std::remove((dir + "\\" + table + ".tsv").c_str());
  }
  auto app = std::make_unique<App>(dir);
  app->Init();
  return app;
}

ActivityDraft MakeDraft(int organizer_id, int64_t sale_start) {
  ActivityDraft d;
  d.name = "集成测试活动";
  d.category = "音乐会";
  d.city = "上海";
  d.venue = "测试剧院";
  d.address = "上海市测试路 1 号";
  d.intro = "用于集成测试的活动，覆盖购票、退票、候补递补与签到全流程。";
  d.organizer = "集成测试主办方";
  d.contact = "李娜";
  d.phone = "13900000002";
  d.organizer_id = organizer_id;
  d.sale_start = sale_start;
  d.poster_uploaded = true;
  return d;
}

void RunIntegration() {
  auto app = MakeApp("integration");
  int64_t now = app->core.clock.Now();

  // 1. 活动创建 → 提交审核 → 审核通过 → 发布（Activity/Auth/Audit）
  ActivityDraft draft = MakeDraft(2, now - 60);
  int activity_id = 0;
  VERIFY(app->activity.Create(draft, &activity_id).ok);
  int session_id = 0;
  VERIFY(app->activity.AddSession(activity_id, now + 3 * 86400, 1,
                                  &session_id).ok);
  int type_id = 0;
  VERIFY(app->activity.AddTicketType(session_id, "普通票", 10000, 1, true,
                                     &type_id).ok);
  VERIFY(app->activity.SubmitAudit(activity_id, 2).ok);
  VERIFY(app->activity.Approve(activity_id, 4, "集成测试审核通过").ok);
  VERIFY(app->activity.Publish(activity_id, 2).ok);
  VERIFY(app->core.store.FindTicketType(type_id)->Available() == 1);

  // 2. 用户 1 下单并支付出票（Trade/Inventory）
  std::vector<AttendeeInput> people = {{"张三", "1234"}};
  OrderOutcome order = app->trade.CreateOrder(1, type_id, 1, people, "INT-1");
  VERIFY(order.ok);
  VERIFY(order.order != nullptr);
  if (order.order == nullptr) return;
  VERIFY(app->trade.Pay(order.order->order_no).ok);
  Order* paid = app->core.store.FindOrderByNo(order.order->order_no);
  VERIFY(paid != nullptr && paid->status == OrderStatus::kIssued);
  if (paid == nullptr) return;
  auto tickets = app->core.store.TicketsOfOrder(paid->id);
  VERIFY(tickets.size() == 1);
  std::string ticket_no = tickets[0]->ticket_no;
  VERIFY(app->core.store.FindTicketType(type_id)->Available() == 0);

  // 3. 售罄后用户 5 加入候补（Waitlist）
  VERIFY(app->waitlist.Join(5, type_id).ok);
  VERIFY(app->waitlist.HasActive(5, type_id));

  // 4. 用户 1 申请退票并完成退款（Refund）→ 自动递补用户 5（Waitlist/Trade）
  VERIFY(app->refund.Request(ticket_no, 1, "集成测试退票").ok);
  VERIFY(!app->core.store.refunds.empty());
  std::string refund_no = app->core.store.refunds.back().refund_no;
  VERIFY(app->refund.Execute(refund_no).ok);
  VERIFY(app->core.store.FindTicket(ticket_no)->status ==
         TicketStatus::kRefunded);

  WaitlistEntry* promoted = nullptr;
  for (auto& w : app->core.store.waitlist) {
    if (w.ticket_type_id == type_id && w.status == WaitlistStatus::kPromoted) {
      promoted = &w;
    }
  }
  VERIFY(promoted != nullptr);
  VERIFY(promoted != nullptr && !promoted->promoted_order_no.empty());
  if (promoted == nullptr) return;

  // 5. 被递补用户支付并出票
  VERIFY(app->trade.Pay(promoted->promoted_order_no).ok);
  Order* promoted_order = app->core.store.FindOrderByNo(
      promoted->promoted_order_no);
  VERIFY(promoted_order != nullptr &&
         promoted_order->status == OrderStatus::kIssued);
  auto new_tickets = app->core.store.TicketsOfOrder(promoted_order->id);
  VERIFY(new_tickets.size() == 1);
  std::string new_ticket_no = new_tickets[0]->ticket_no;

  // 6. 签到窗口内扫码核验（Checkin）
  const Session* session = app->core.store.FindSession(session_id);
  app->core.clock.SetNow(session->start_time - 3600);
  app->trade.RefreshQr(new_ticket_no);
  Ticket* new_ticket = app->core.store.FindTicket(new_ticket_no);
  CheckinOutcome checkin = app->checkin.Verify(
      new_ticket->qr_token, new_tickets[0]->id_tail, 3, Role::kChecker);
  VERIFY(checkin.ok);
  VERIFY(app->core.store.FindTicket(new_ticket_no)->status ==
         TicketStatus::kUsed);

  // 7. 统计与定时任务（Report/Scheduler）
  ActivityStats stats = app->report.OfActivity(activity_id);
  VERIFY(stats.valid_tickets == 1);
  VERIFY(stats.used == 1);
  VERIFY(stats.refunded == 1);
  VERIFY(stats.waitlist_total == 1);
  VERIFY(stats.waitlist_promoted == 1);
  VERIFY(stats.checkin_rate > 99.0);
  app->scheduler.Tick();
  VERIFY(app->core.store.FindActivity(activity_id) != nullptr);
}

}  // namespace

int RunIntegrationTest() {
  SetConsoleOutputCP(CP_UTF8);
  std::printf("=== 活动票务与报名系统 · 集成测试 ===\n");
  RunIntegration();
  std::printf("集成测试：%d 个断言通过，%d 个失败\n", g_pass, g_fail);
  return g_fail;
}

}  // namespace ticket

int main() { return ticket::RunIntegrationTest(); }

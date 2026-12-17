// Copyright 2026 朱旭. All rights reserved.
// 单元测试实现：每个用例使用独立的临时数据目录，互不影响。

#include "src/test/selftest.h"

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include "src/app.h"
#include "src/domain/text_util.h"

namespace ticket {
namespace {

int g_pass = 0;
int g_fail = 0;
const char* g_case = "";

void CheckImpl(bool ok, const char* expr, int line) {
  if (ok) {
    ++g_pass;
    return;
  }
  ++g_fail;
  std::printf("    [FAIL] %s  (%s:%d)\n", expr, g_case, line);
}

#define VERIFY(cond) CheckImpl((cond), #cond, __LINE__)

const char* kTables[] = {"users",          "activities",   "sessions",
                         "ticket_types",   "orders",       "tickets",
                         "waitlist",       "checkins",     "refunds",
                         "notifications",  "audit_logs",   "meta"};  // NOLINT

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

int SessionOf(const Store& store, int activity_id, size_t index) {
  auto sessions = const_cast<Store&>(store).SessionsOf(activity_id);
  if (index >= sessions.size()) return 0;
  return sessions[index]->id;
}

int TypeOf(const Store& store, int session_id, const std::string& name) {
  for (const auto& t : store.ticket_types) {
    if (t.session_id == session_id && t.name == name) return t.id;
  }
  return 0;
}

ActivityDraft MakeValidDraft(int organizer_id, int64_t sale_start) {
  ActivityDraft d;
  d.name = "测试活动 · 单元测试用";
  d.category = "音乐会";
  d.city = "上海";
  d.venue = "测试剧场";
  d.address = "上海市测试路 1 号";
  d.intro = "这是一个用于单元测试的活动介绍，长度超过二十个字符，便于通过校验。";
  d.organizer = "测试主办方";
  d.contact = "李娜";
  d.phone = "13900000002";
  d.organizer_id = organizer_id;
  d.sale_start = sale_start;
  d.poster_uploaded = true;
  return d;
}

std::string TicketNoOf(const Store& store, const std::string& order_no,
                       size_t index) {
  const Order* order = store.FindOrderByNo(order_no);
  if (order == nullptr) return "";
  auto tickets = const_cast<Store&>(store).TicketsOfOrder(order->id);
  if (index >= tickets.size()) return "";
  return tickets[index]->ticket_no;
}

void TestLoginAndRoles() {
  g_case = "登录与角色";
  auto app = MakeApp("t_login");
  VERIFY(app->auth.Login("13800000001", "123456") != nullptr);
  VERIFY(app->auth.Login("13800000001", "wrong") == nullptr);
  User* zhang = app->core.store.FindUserByPhone("13800000001");
  VERIFY(app->auth.SwitchRole(zhang, Role::kOrganizer).ok == false);
  User* zhao = app->core.store.FindUserByPhone("13500000005");
  VERIFY(app->auth.SwitchRole(zhao, Role::kOrganizer).ok);
  VERIFY(zhao->current_role == Role::kOrganizer);
  VERIFY(AuthService::Allows(Role::kAdmin, "audit_activity"));
  VERIFY(AuthService::Allows(Role::kAdmin, "edit_activity_content") == false);
  VERIFY(AuthService::Allows(Role::kChecker, "export_list") == false);
}

void TestDraftValidation() {
  g_case = "草稿校验";
  auto app = MakeApp("t_draft");
  ActivityDraft bad = MakeValidDraft(2, app->core.clock.Now());
  bad.name = "短";
  VERIFY(app->activity.Create(bad, nullptr).ok == false);
  bad = MakeValidDraft(2, app->core.clock.Now());
  bad.intro = "太短";
  VERIFY(app->activity.Create(bad, nullptr).ok == false);
  ActivityDraft good = MakeValidDraft(2, app->core.clock.Now());
  int id = 0;
  VERIFY(app->activity.Create(good, &id).ok);
  VERIFY(id > 0);
  const Activity* created = app->core.store.FindActivity(id);
  VERIFY(created != nullptr && created->status == ActivityStatus::kDraft);
}

void TestCapacityValidation() {
  g_case = "容量校验";
  auto app = MakeApp("t_capacity");
  ActivityDraft d = MakeValidDraft(2, app->core.clock.Now());
  int activity_id = 0;
  app->activity.Create(d, &activity_id);
  int session_id = 0;
  VERIFY(app->activity.AddSession(activity_id, app->core.clock.Now() + 86400,
                                 100, &session_id).ok);
  VERIFY(app->activity.AddTicketType(session_id, "普通票", 10000, 80,
                                    true, nullptr).ok);
  VERIFY(app->activity.AddTicketType(session_id, "VIP 票", 20000, 30,
                                    true, nullptr).ok == false);
  VERIFY(app->activity.AddTicketType(session_id, "VIP 票", 20000, 20,
                                    true, nullptr).ok);
}

void TestAuditAndPublish() {
  g_case = "审核与发布";
  auto app = MakeApp("t_audit");
  Activity* pending = app->core.store.FindActivity(2);
  VERIFY(pending != nullptr && pending->status == ActivityStatus::kPending);
  VERIFY(app->activity.Reject(2, 4, "").ok == false);
  VERIFY(app->activity.Reject(2, 4, "海报缺少版权说明").ok);
  VERIFY(app->core.store.FindActivity(2)->status == ActivityStatus::kRejected);
  VERIFY(app->activity.SubmitAudit(2, 2).ok);
  VERIFY(app->activity.Approve(2, 4, "材料齐全").ok);
  VERIFY(app->core.store.FindActivity(2)->status == ActivityStatus::kApproved);
  VERIFY(app->activity.Publish(2, 2).ok);
  VERIFY(app->core.store.FindActivity(2)->status == ActivityStatus::kPublished);
  VERIFY(app->activity.Publish(2, 2).ok == false);
}

void TestOrderAndLimit() {
  g_case = "下单与限购";
  auto app = MakeApp("t_order");
  int session_id = SessionOf(app->core.store, 1, 0);
  int normal = TypeOf(app->core.store, session_id, "普通票");
  VERIFY(normal > 0);
  std::vector<AttendeeInput> people = {{"王五", "1111"}, {"赵六", "2222"}};
  OrderOutcome first =
      app->trade.CreateOrder(3, normal, 2, people, "REQ-T-0001");
  VERIFY(first.ok);
  VERIFY(first.order != nullptr);
  int locked_before =
      app->core.store.FindTicketType(normal)->stock_locked;
  VERIFY(locked_before >= 2);

  std::vector<AttendeeInput> more = {{"孙七", "3333"}, {"周八", "4444"},
                                     {"吴九", "5555"}};
  OrderOutcome second =
      app->trade.CreateOrder(3, normal, 3, more, "REQ-T-0002");
  VERIFY(second.ok == false);

  std::vector<AttendeeInput> dup = {{"钱十", "6666"}, {"钱十", "6666"}};
  OrderOutcome third =
      app->trade.CreateOrder(1, normal, 2, dup, "REQ-T-0003");
  VERIFY(third.ok == false);

  std::vector<AttendeeInput> same = {{"李四", "2318"}};
  OrderOutcome fourth =
      app->trade.CreateOrder(3, normal, 1, same, "REQ-T-0004");
  VERIFY(fourth.ok == false);
}

void TestIdempotency() {
  g_case = "请求幂等";
  auto app = MakeApp("t_idem");
  int session_id = SessionOf(app->core.store, 1, 0);
  int vip = TypeOf(app->core.store, session_id, "VIP 票");
  std::vector<AttendeeInput> people = {{"甲", "9001"}};
  OrderOutcome a = app->trade.CreateOrder(3, vip, 1, people, "REQ-IDEM-1");
  VERIFY(a.ok);
  OrderOutcome b = app->trade.CreateOrder(3, vip, 1, people, "REQ-IDEM-1");
  VERIFY(b.ok);
  VERIFY(a.order != nullptr && b.order != nullptr);
  if (a.order == nullptr || b.order == nullptr) return;
  VERIFY(a.order->order_no == b.order->order_no);
}

void TestPayAndIssue() {
  g_case = "支付出票";
  auto app = MakeApp("t_pay");
  int session_id = SessionOf(app->core.store, 1, 0);
  int vip = TypeOf(app->core.store, session_id, "VIP 票");
  std::vector<AttendeeInput> people = {{"甲", "9001"}, {"乙", "9002"}};
  OrderOutcome o = app->trade.CreateOrder(3, vip, 2, people, "REQ-PAY-1");
  VERIFY(o.ok);
  VERIFY(app->trade.Pay(o.order->order_no).ok);
  Order* order = app->core.store.FindOrderByNo(o.order->order_no);
  VERIFY(order != nullptr && order->status == OrderStatus::kIssued);
  auto tickets = app->core.store.TicketsOfOrder(order->id);
  VERIFY(tickets.size() == 2);
  VERIFY(app->trade.QrValid(*tickets[0]));
  app->core.clock.Advance(61);
  VERIFY(app->trade.QrValid(*tickets[0]) == false);
  std::string fresh = app->trade.RefreshQr(tickets[0]->ticket_no);
  VERIFY(fresh == tickets[0]->qr_token);
}

void TestTimeoutCancel() {
  g_case = "超时取消";
  auto app = MakeApp("t_timeout");
  int session_id = SessionOf(app->core.store, 1, 0);
  int vip = TypeOf(app->core.store, session_id, "VIP 票");
  // 先清掉演示数据里的待支付订单，保证断言只受本用例影响。
  std::vector<std::string> pending;
  for (const auto& existing : app->core.store.orders) {
    if (existing.status == OrderStatus::kPendingPay) {
      pending.push_back(existing.order_no);
    }
  }
  for (const auto& order_no : pending) {
    app->trade.CancelOrder(order_no, true);
  }
  VERIFY(app->core.store.FindTicketType(vip)->stock_locked == 0);
  std::vector<AttendeeInput> people = {{"甲", "9001"}};
  OrderOutcome o = app->trade.CreateOrder(3, vip, 1, people, "REQ-TO-1");
  VERIFY(o.ok);
  VERIFY(app->core.store.FindTicketType(vip)->stock_locked == 1);
  app->core.clock.Advance(16 * 60);
  app->scheduler.Tick();
  Order* order = app->core.store.FindOrderByNo(o.order->order_no);
  VERIFY(order != nullptr && order->status == OrderStatus::kCancelled);
  VERIFY(app->core.store.FindTicketType(vip)->stock_locked == 0);
}

void TestCheckin() {
  g_case = "签到核验";
  auto app = MakeApp("t_checkin");
  int session_id = SessionOf(app->core.store, 1, 0);
  int normal = TypeOf(app->core.store, session_id, "普通票");
  std::vector<AttendeeInput> people = {{"甲", "7001"}, {"乙", "7002"}};
  OrderOutcome o = app->trade.CreateOrder(3, normal, 2, people, "REQ-CK-1");
  VERIFY(o.ok);
  VERIFY(app->trade.Pay(o.order->order_no).ok);
  std::string t1 = TicketNoOf(app->core.store, o.order->order_no, 0);
  std::string t2 = TicketNoOf(app->core.store, o.order->order_no, 1);
  const Session* session_for_checkin =
      app->core.store.FindSession(session_id);
  app->core.clock.SetNow(session_for_checkin->start_time - 3600);
  Ticket* ticket = app->core.store.FindTicket(t1);
  app->trade.RefreshQr(t1);
  CheckinOutcome ok = app->checkin.Verify(ticket->qr_token, "7001", 3,
                                          Role::kChecker);
  VERIFY(ok.ok);
  CheckinOutcome again = app->checkin.Verify(t1, "7001", 3, Role::kChecker);
  VERIFY(again.ok == false);
  VERIFY(again.message.find("已核验") != std::string::npos);
  Ticket* t = app->core.store.FindTicket(t2);
  app->trade.RefreshQr(t2);
  CheckinOutcome mismatch = app->checkin.Verify(t->qr_token, "9999", 3,
                                                Role::kChecker);
  VERIFY(mismatch.ok == false);
  VERIFY(mismatch.need_review);
  app->core.clock.Advance(61);
  CheckinOutcome expired = app->checkin.Verify(t->qr_token, "7002", 3,
                                               Role::kChecker);
  VERIFY(expired.ok == false);
}

void TestWaitlistPromotion() {
  g_case = "候补递补";
  auto app = MakeApp("t_wait");
  int64_t now = app->core.clock.Now();
  ActivityDraft d = MakeValidDraft(2, now);
  int activity_id = 0;
  VERIFY(app->activity.Create(d, &activity_id).ok);
  int session_id = 0;
  VERIFY(app->activity.AddSession(activity_id, now + 5 * 86400, 1,
                                 &session_id).ok);
  int type_id = 0;
  VERIFY(app->activity.AddTicketType(session_id, "普通票", 10000, 1, true,
                                    &type_id).ok);
  VERIFY(app->activity.SubmitAudit(activity_id, 2).ok);
  VERIFY(app->activity.Approve(activity_id, 4, "测试审核").ok);
  VERIFY(app->activity.Publish(activity_id, 2).ok);

  std::vector<AttendeeInput> people = {{"甲", "6001"}};
  OrderOutcome o = app->trade.CreateOrder(4, type_id, 1, people, "REQ-WL-1");
  VERIFY(o.ok);
  VERIFY(app->trade.Pay(o.order->order_no).ok);
  VERIFY(app->core.store.FindTicketType(type_id)->Available() == 0);

  VERIFY(app->waitlist.Join(1, type_id).ok);
  VERIFY(app->waitlist.Join(1, type_id).ok == false);
  VERIFY(app->waitlist.HasActive(1, type_id));

  std::string ticket_no = TicketNoOf(app->core.store, o.order->order_no, 0);
  VERIFY(app->refund.Request(ticket_no, 4, "行程冲突").ok);
  Refund* refund = app->core.store.refunds.empty()
                       ? nullptr
                       : &app->core.store.refunds.back();
  VERIFY(refund != nullptr);
  if (refund == nullptr) return;
  VERIFY(app->refund.Execute(refund->refund_no).ok);

  bool promoted = false;
  for (const auto& w : app->core.store.waitlist) {
    if (w.status == WaitlistStatus::kPromoted) promoted = true;
  }
  VERIFY(promoted);
  VERIFY(app->core.store.FindTicketType(type_id)->stock_sold == 0);
}

void TestAbsentAndEnd() {
  g_case = "缺席与结束";
  auto app = MakeApp("t_absent");
  int session_id = SessionOf(app->core.store, 1, 0);
  int normal = TypeOf(app->core.store, session_id, "普通票");
  std::vector<AttendeeInput> people = {{"甲", "5001"}, {"乙", "5002"}};
  OrderOutcome o = app->trade.CreateOrder(3, normal, 2, people, "REQ-AB-1");
  VERIFY(o.ok);
  VERIFY(app->trade.Pay(o.order->order_no).ok);
  std::string t1 = TicketNoOf(app->core.store, o.order->order_no, 0);
  const Session* session_for_absent =
      app->core.store.FindSession(session_id);
  app->core.clock.SetNow(session_for_absent->start_time - 3600);
  Ticket* ticket = app->core.store.FindTicket(t1);
  app->trade.RefreshQr(t1);
  VERIFY(app->checkin.Verify(ticket->qr_token, "5001", 3,
                            Role::kChecker).ok);
  app->core.clock.Advance(6 * 3600);
  int absent = app->checkin.MarkAbsent();
  VERIFY(absent >= 1);
  std::string t2 = TicketNoOf(app->core.store, o.order->order_no, 1);
  VERIFY(app->core.store.FindTicket(t2)->status == TicketStatus::kAbsent);
}

void TestRefundCutoff() {
  g_case = "退票截止";
  auto app = MakeApp("t_refund");
  int session_id = SessionOf(app->core.store, 1, 0);
  int normal = TypeOf(app->core.store, session_id, "普通票");
  std::vector<AttendeeInput> people = {{"甲", "4001"}};
  OrderOutcome o = app->trade.CreateOrder(3, normal, 1, people, "REQ-RF-1");
  VERIFY(o.ok);
  VERIFY(app->trade.Pay(o.order->order_no).ok);
  std::string ticket_no = TicketNoOf(app->core.store, o.order->order_no, 0);
  app->core.clock.Advance(3 * 86400 - 20 * 3600);  // 距开场 20 小时
  VERIFY(app->refund.Request(ticket_no, 3, "临时有事").ok == false);
}

void TestStatsAndExport() {
  g_case = "统计与导出";
  auto app = MakeApp("t_stats");
  ActivityStats stats = app->report.OfActivity(1);
  VERIFY(stats.valid_tickets >= 2);
  VERIFY(stats.used >= 1);
  std::string error;
  VERIFY(app->report.ExportCsv(1, "data\\t_stats\\export.csv", &error));
  FILE* fp = std::fopen("data\\t_stats\\export.csv", "rb");
  VERIFY(fp != nullptr);
  if (fp != nullptr) {
    char buf[256] = {0};
    size_t n = std::fread(buf, 1, sizeof(buf) - 1, fp);
    std::fclose(fp);
    VERIFY(n > 0);
    VERIFY(std::string(buf).find("票号") != std::string::npos);
  }
}

void TestCancelActivity() {
  g_case = "活动取消";
  auto app = MakeApp("t_cancel");
  int64_t now = app->core.clock.Now();
  ActivityDraft d = MakeValidDraft(2, now);
  int activity_id = 0;
  VERIFY(app->activity.Create(d, &activity_id).ok);
  int session_id = 0;
  VERIFY(app->activity.AddSession(activity_id, now + 6 * 86400, 50,
                                 &session_id).ok);
  int type_id = 0;
  VERIFY(app->activity.AddTicketType(session_id, "普通票", 8800, 50, true,
                                    &type_id).ok);
  VERIFY(app->activity.SubmitAudit(activity_id, 2).ok);
  VERIFY(app->activity.Approve(activity_id, 4, "测试审核").ok);
  VERIFY(app->activity.Publish(activity_id, 2).ok);
  std::vector<AttendeeInput> people = {{"甲", "3001"}};
  OrderOutcome o = app->trade.CreateOrder(3, type_id, 1, people, "REQ-CA-1");
  VERIFY(o.ok);
  VERIFY(app->trade.Pay(o.order->order_no).ok);
  Result r = app->refund.CancelActivity(activity_id, 4, "场馆不可用", true);
  VERIFY(r.ok);
  VERIFY(app->core.store.FindActivity(activity_id)->status ==
        ActivityStatus::kCancelled);
  std::string ticket_no = TicketNoOf(app->core.store, o.order->order_no, 0);
  VERIFY(app->core.store.FindTicket(ticket_no)->status ==
        TicketStatus::kRefunded);
}

struct Case {
  const char* name;
  void (*fn)();
};

const Case kCases[] = {
    {"登录与角色", TestLoginAndRoles},
    {"草稿校验", TestDraftValidation},
    {"容量校验", TestCapacityValidation},
    {"审核与发布", TestAuditAndPublish},
    {"下单与限购", TestOrderAndLimit},
    {"请求幂等", TestIdempotency},
    {"支付出票", TestPayAndIssue},
    {"超时取消", TestTimeoutCancel},
    {"签到核验", TestCheckin},
    {"候补递补", TestWaitlistPromotion},
    {"缺席与结束", TestAbsentAndEnd},
    {"退票截止", TestRefundCutoff},
    {"统计与导出", TestStatsAndExport},
    {"活动取消", TestCancelActivity},
};

}  // namespace

int RunSelfTest() {
  SetConsoleOutputCP(CP_UTF8);
  std::printf("=== 活动票务与报名系统 · 单元测试 ===\n");
  for (const auto& c : kCases) {
    int before_pass = g_pass;
    int before_fail = g_fail;
    c.fn();
    int passed = g_pass - before_pass;
    int failed = g_fail - before_fail;
    std::printf("[%s] %-12s 断言 %2d 通过, %d 失败\n",
                failed == 0 ? "PASS" : "FAIL", c.name, passed, failed);
  }
  std::printf("----------------------------------------\n");
  std::printf("合计：%d 个断言通过，%d 个失败\n", g_pass, g_fail);
  return g_fail;
}

}  // namespace ticket

// Copyright 2026 朱旭. All rights reserved.
// 交易子功能单元测试：TradeService::CreateOrder（REQ-011/012/025/032）。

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
  d.name = "交易单元测试活动";
  d.category = "音乐会";
  d.city = "上海";
  d.venue = "测试剧场";
  d.address = "上海市测试路 1 号";
  d.intro = "用于交易子功能单元测试的活动，包含完整的下单校验路径。";
  d.organizer = "测试主办方";
  d.contact = "李娜";
  d.phone = "13900000002";
  d.organizer_id = organizer_id;
  d.sale_start = sale_start;
  d.poster_uploaded = true;
  return d;
}

// 新建一个已审核发布的活动，并在指定场次下添加一个票种。
int MakePublishedType(App& app, int64_t price, int stock, int64_t start_delta,
                      int* session_id_out) {
  int64_t now = app.core.clock.Now();
  ActivityDraft d = MakeDraft(2, now - 60);
  int activity_id = 0;
  if (!app.activity.Create(d, &activity_id).ok) return 0;
  int session_id = 0;
  if (!app.activity.AddSession(activity_id, now + start_delta, 200,
                               &session_id).ok) {
    return 0;
  }
  int type_id = 0;
  if (!app.activity.AddTicketType(session_id, "测试票", price, stock, true,
                                  &type_id).ok) {
    return 0;
  }
  if (!app.activity.SubmitAudit(activity_id, 2).ok) return 0;
  if (!app.activity.Approve(activity_id, 4, "单元测试审核").ok) return 0;
  if (!app.activity.Publish(activity_id, 2).ok) return 0;
  if (session_id_out != nullptr) *session_id_out = session_id;
  return type_id;
}

void TestIdempotentRequest() {
  g_case = "请求幂等";
  auto app = MakeApp("u_idem");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  VERIFY(type_id > 0);
  std::vector<AttendeeInput> people = {{"甲", "1001"}};
  OrderOutcome first = app->trade.CreateOrder(1, type_id, 1, people, "T-REQ");
  VERIFY(first.ok);
  OrderOutcome second = app->trade.CreateOrder(1, type_id, 1, people, "T-REQ");
  VERIFY(second.ok);
  VERIFY(first.order != nullptr && second.order != nullptr);
  if (first.order == nullptr || second.order == nullptr) return;
  VERIFY(first.order->order_no == second.order->order_no);
  VERIFY(second.message.find("重复请求") != std::string::npos);
}

void TestUnknownType() {
  g_case = "票种不存在";
  auto app = MakeApp("u_unknown");
  std::vector<AttendeeInput> people = {{"甲", "1002"}};
  VERIFY(app->trade.CreateOrder(1, 99999, 1, people, "T-UNKNOWN").ok == false);
}

void TestUnpublishedActivity() {
  g_case = "活动未发布";
  auto app = MakeApp("u_unpub");
  ActivityDraft d = MakeDraft(2, app->core.clock.Now());
  int activity_id = 0;
  VERIFY(app->activity.Create(d, &activity_id).ok);
  int session_id = 0;
  VERIFY(app->activity.AddSession(activity_id,
                                  app->core.clock.Now() + 5 * 86400, 50,
                                  &session_id).ok);
  int type_id = 0;
  VERIFY(app->activity.AddTicketType(session_id, "普通票", 10000, 50, true,
                                     &type_id).ok);
  std::vector<AttendeeInput> people = {{"甲", "1003"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 1, people, "T-UNPUB");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("不可售") != std::string::npos);
}

void TestCancelledSession() {
  g_case = "场次已取消";
  auto app = MakeApp("u_cancels");
  int session_id = 0;
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, &session_id);
  VERIFY(type_id > 0);
  app->core.store.FindSession(session_id)->status = SessionStatus::kCancelled;
  std::vector<AttendeeInput> people = {{"甲", "1004"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 1, people, "T-CANCEL");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("已取消") != std::string::npos);
}

void TestAfterPurchaseCutoff() {
  g_case = "超过购票截止";
  auto app = MakeApp("u_cutoff");
  int session_id = 0;
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, &session_id);
  VERIFY(type_id > 0);
  const Session* s = app->core.store.FindSession(session_id);
  app->core.clock.SetNow(s->start_time - 2 * 3600);
  std::vector<AttendeeInput> people = {{"甲", "1005"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 1, people, "T-CUTOFF");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("截止") != std::string::npos);
}

void TestInvalidQuantityZero() {
  g_case = "数量为 0";
  auto app = MakeApp("u_zero");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  std::vector<AttendeeInput> people;
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 0, people, "T-ZERO");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("数量") != std::string::npos);
}

void TestExceedLimit() {
  g_case = "单次超限";
  auto app = MakeApp("u_limit");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  std::vector<AttendeeInput> people;
  for (int i = 0; i < 5; ++i) {
    people.push_back({std::string("甲") + std::to_string(i),
                      std::to_string(2000 + i)});
  }
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 5, people, "T-LIMIT");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("最多购买") != std::string::npos);
}

void TestAttendeeCountMismatch() {
  g_case = "人数与数量不符";
  auto app = MakeApp("u_count");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  std::vector<AttendeeInput> people = {{"甲", "1006"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 2, people, "T-COUNT");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("实名") != std::string::npos);
}

void TestSoldOutAndWaitlistHint() {
  g_case = "售罄提示候补";
  auto app = MakeApp("u_soldout");
  int type_id = MakePublishedType(*app, 10000, 1, 5 * 86400, nullptr);
  std::vector<AttendeeInput> first = {{"甲", "1007"}};
  VERIFY(app->trade.CreateOrder(1, type_id, 1, first, "T-SOLD-1").ok);
  std::vector<AttendeeInput> second = {{"乙", "1008"}};
  OrderOutcome o = app->trade.CreateOrder(2, type_id, 1, second, "T-SOLD-2");
  VERIFY(o.ok == false);
  VERIFY(o.waitlist_suggested);
  VERIFY(o.message.find("售罄") != std::string::npos);
}

void TestEmptyAttendeeInfo() {
  g_case = "实名信息为空";
  auto app = MakeApp("u_empty");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  std::vector<AttendeeInput> people = {{"", "1009"}};
  VERIFY(app->trade.CreateOrder(1, type_id, 1, people, "T-EMPTY").ok == false);
  std::vector<AttendeeInput> short_tail = {{"甲", "12"}};
  VERIFY(app->trade.CreateOrder(1, type_id, 1, short_tail,
                                "T-SHORT").ok == false);
}

void TestDuplicateAttendeeInOrder() {
  g_case = "同单证件重复";
  auto app = MakeApp("u_dupin");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  std::vector<AttendeeInput> people = {{"甲", "1010"}, {"乙", "1010"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 2, people, "T-DUPIN");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("不能重复") != std::string::npos);
}

void TestDuplicateIdExistingTicket() {
  g_case = "同场已有有效票";
  auto app = MakeApp("u_dupexist");
  // 种子数据中用户 1 在活动 1 的场次 1 已有一张证件尾号 5521 的票。
  std::vector<AttendeeInput> people = {{"甲", "5521"}};
  OrderOutcome o = app->trade.CreateOrder(1, 2, 1, people, "T-DUPEXIST");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("已有有效票") != std::string::npos);
}

void TestUserLimitAcrossOrders() {
  g_case = "跨订单累计限购";
  auto app = MakeApp("u_cross");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  std::vector<AttendeeInput> first = {{"甲", "1011"}, {"乙", "1012"},
                                      {"丙", "1013"}};
  VERIFY(app->trade.CreateOrder(1, type_id, 3, first, "T-CROSS-1").ok);
  std::vector<AttendeeInput> second = {{"丁", "1014"}, {"戊", "1015"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 2, second, "T-CROSS-2");
  VERIFY(o.ok == false);
  VERIFY(o.message.find("限购") != std::string::npos);
}

void TestSuccessLocksStock() {
  g_case = "下单锁库存";
  auto app = MakeApp("u_lock");
  int session_id = 0;
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, &session_id);
  int64_t now = app->core.clock.Now();
  std::vector<AttendeeInput> people = {{"甲", "1016"}, {"乙", "1017"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 2, people, "T-LOCK");
  VERIFY(o.ok);
  VERIFY(o.order != nullptr);
  if (o.order == nullptr) return;
  VERIFY(o.order->status == OrderStatus::kPendingPay);
  VERIFY(o.order->amount_cents == 20000);
  VERIFY(o.order->expire_at == now + 900);
  TicketType* t = app->core.store.FindTicketType(type_id);
  VERIFY(t->stock_locked == 2);
  VERIFY(t->Available() == 48);
  VERIFY(o.order->request_no == "T-LOCK");
  VERIFY(o.order->attendee_snapshot.find("甲|1016") != std::string::npos);
  VERIFY(o.message.find("下单成功") != std::string::npos);
}

void TestEmptyRequestNoGenerated() {
  g_case = "空请求号自动生成";
  auto app = MakeApp("u_req");
  int type_id = MakePublishedType(*app, 10000, 50, 5 * 86400, nullptr);
  std::vector<AttendeeInput> people = {{"甲", "1018"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 1, people, "");
  VERIFY(o.ok);
  VERIFY(o.order != nullptr);
  if (o.order == nullptr) return;
  VERIFY(o.order->request_no.find("REQ-") == 0);
}

void TestFreeTicketIssuedImmediately() {
  g_case = "免费票直接出票";
  auto app = MakeApp("u_free");
  int type_id = MakePublishedType(*app, 0, 50, 5 * 86400, nullptr);
  VERIFY(type_id > 0);
  std::vector<AttendeeInput> people = {{"甲", "1019"}};
  OrderOutcome o = app->trade.CreateOrder(1, type_id, 1, people, "T-FREE");
  VERIFY(o.ok);
  VERIFY(o.order != nullptr);
  if (o.order == nullptr) return;
  VERIFY(o.order->status == OrderStatus::kIssued);
  VERIFY(app->core.store.TicketsOfOrder(o.order->id).size() == 1);
  VERIFY(o.message.find("报名成功") != std::string::npos);
}

struct Case {
  const char* name;
  void (*fn)();
};

}  // namespace

int RunTradeUnitTests() {
  SetConsoleOutputCP(CP_UTF8);
  std::printf("=== TradeService::CreateOrder 单元测试 ===\n");
  Case cases[] = {
      {"请求幂等", TestIdempotentRequest},
      {"票种不存在", TestUnknownType},
      {"活动未发布", TestUnpublishedActivity},
      {"场次已取消", TestCancelledSession},
      {"超过购票截止", TestAfterPurchaseCutoff},
      {"数量为 0", TestInvalidQuantityZero},
      {"单次超限", TestExceedLimit},
      {"人数与数量不符", TestAttendeeCountMismatch},
      {"售罄提示候补", TestSoldOutAndWaitlistHint},
      {"实名信息为空", TestEmptyAttendeeInfo},
      {"同单证件重复", TestDuplicateAttendeeInOrder},
      {"同场已有有效票", TestDuplicateIdExistingTicket},
      {"跨订单累计限购", TestUserLimitAcrossOrders},
      {"下单锁库存", TestSuccessLocksStock},
      {"空请求号自动生成", TestEmptyRequestNoGenerated},
      {"免费票直接出票", TestFreeTicketIssuedImmediately},
  };
  for (const Case& c : cases) {
    int before_pass = g_pass;
    int before_fail = g_fail;
    c.fn();
    std::printf("[%s] %s  (通过 %d, 失败 %d)\n",
                (g_fail == before_fail) ? "PASS" : "FAIL", c.name,
                g_pass - before_pass, g_fail - before_fail);
  }
  std::printf("单元测试：%d 个用例，%d 个断言通过，%d 个失败\n",
              static_cast<int>(sizeof(cases) / sizeof(cases[0])), g_pass,
              g_fail);
  return g_fail;
}

}  // namespace ticket

int main() { return ticket::RunTradeUnitTests(); }

// Copyright 2026 朱旭. All rights reserved.
// 首次运行的演示数据：四类用户、五个活动、六个场次与若干订单。

#include <cstdint>
#include <ctime>
#include <utility>
#include <vector>
#include "src/data/store.h"
#include "src/domain/text_util.h"

namespace ticket {
namespace {

int64_t AtTime(int64_t base, int day_offset, int hour, int minute) {
  std::time_t t = static_cast<std::time_t>(base);
  std::tm tm_val = {};
  localtime_s(&tm_val, &t);
  tm_val.tm_mday += day_offset;
  tm_val.tm_hour = hour;
  tm_val.tm_min = minute;
  tm_val.tm_sec = 0;
  tm_val.tm_isdst = -1;
  return static_cast<int64_t>(std::mktime(&tm_val));
}

User MakeUser(int id, const char* name, const char* phone,
              std::vector<Role> roles) {
  User u;
  u.id = id;
  u.name = name;
  u.phone = phone;
  u.password = "123456";
  u.roles = std::move(roles);
  u.current_role = u.roles.front();
  return u;
}

}  // namespace

void Store::Seed(int64_t now) {
  users.push_back(MakeUser(1, "张伟", "13800000001", {Role::kParticipant}));
  users.push_back(MakeUser(2, "李娜", "13900000002", {Role::kOrganizer}));
  users.push_back(MakeUser(3, "刘洋", "13700000003", {Role::kChecker}));
  users.push_back(MakeUser(4, "王强", "13600000004", {Role::kAdmin}));
  users.push_back(MakeUser(5, "赵敏", "13500000005",
                           {Role::kOrganizer, Role::kParticipant}));
  next_user_id = 6;

  auto add_activity = [this, now](const char* name, const char* category,
                                  const char* venue, const char* intro,
                                  int organizer_id, ActivityStatus status,
                                  int sale_days) {
    Activity a;
    a.id = next_activity_id++;
    a.code = NewActivityCode(now, a.id);
    a.name = name;
    a.category = category;
    a.city = "上海";
    a.venue = venue;
    a.address = "上海市黄浦区人民大道 300 号";
    a.intro = intro;
    a.organizer = (organizer_id == 2) ? "上海爱乐文化" : "城市艺术中心";
    a.contact = (organizer_id == 2) ? "李娜" : "赵敏";
    a.phone = (organizer_id == 2) ? "13900000002" : "13500000005";
    a.organizer_id = organizer_id;
    a.status = status;
    a.sale_start = AtTime(now, sale_days, 0, 0);
    a.poster_uploaded = status != ActivityStatus::kDraft;
    activities.push_back(a);
    return a.id;
  };

  int act1 = add_activity("城市之光交响音乐会", "音乐会", "上海大剧院",
                          "上海爱乐乐团 2026 秋冬演出季开幕音乐会，"
                          "曲目包含德沃夏克第九交响曲与《梁祝》。",
                          2, ActivityStatus::kPublished, -3);
  int act2 = add_activity("当代艺术大展 · 流动的形状", "展览", "西岸艺术中心",
                          "汇集 23 位当代艺术家的装置与影像作品，"
                          "展期两个月，学生票需现场核验学生证。",
                          2, ActivityStatus::kPending, 0);
  int act3 = add_activity("夏日回声 · 民谣专场", "音乐会", "梅赛德斯奔驰文化中心",
                          "六组民谣音乐人同台，演出时长约 150 分钟，"
                          "全场实名购票，开场前 24 小时可退票。",
                          5, ActivityStatus::kPublished, -10);
  add_activity("秋季戏剧节 · 四幕", "话剧", "上海话剧艺术中心",
               "四部原创话剧连演两周，含演后谈与工作坊，"
               "具体场次与票种仍在配置中。",
               2, ActivityStatus::kDraft, 0);
  int act5 = add_activity("亲子科学秀 · 极光实验室", "亲子", "上海科技馆",
                          "面向 6 至 12 岁儿童的互动科学秀，"
                          "含液氮实验与光学演示，家长需全程陪同。",
                          5, ActivityStatus::kPublished, -5);

  auto add_session = [this, now](int activity_id, int days, int hour,
                                 int minute, int capacity,
                                 SessionStatus status) {
    Session s;
    s.id = next_session_id++;
    s.activity_id = activity_id;
    s.start_time = AtTime(now, days, hour, minute);
    s.capacity = capacity;
    s.status = status;
    sessions.push_back(s);
    return s.id;
  };

  auto add_type = [this](int activity_id, int session_id, const char* name,
                         int64_t price_cents, int stock,
                         TicketTypeStatus status) {
    TicketType t;
    t.id = next_ticket_type_id++;
    t.session_id = session_id;
    t.activity_id = activity_id;
    t.name = name;
    t.price_cents = price_cents;
    t.stock_total = stock;
    t.limit_per_user = 4;
    t.real_name = true;
    t.status = status;
    ticket_types.push_back(t);
    return t.id;
  };

  int s1 = add_session(act1, 3, 19, 30, 500, SessionStatus::kOnSale);
  int s2 = add_session(act1, 4, 14, 0, 500, SessionStatus::kOnSale);
  int s3 = add_session(act2, 7, 14, 0, 300, SessionStatus::kPendingSale);
  int s4 = add_session(act3, 14, 19, 30, 200, SessionStatus::kOnSale);
  add_session(4, 21, 19, 30, 400, SessionStatus::kPendingSale);
  int s6 = add_session(act5, 2, 10, 0, 100, SessionStatus::kSoldOut);

  int t1 = add_type(act1, s1, "VIP 票", 38000, 50, TicketTypeStatus::kOnSale);
  int t2 = add_type(act1, s1, "普通票", 18000, 450, TicketTypeStatus::kOnSale);
  add_type(act1, s2, "VIP 票", 38000, 50, TicketTypeStatus::kOnSale);
  add_type(act1, s2, "普通票", 18000, 450, TicketTypeStatus::kOnSale);
  add_type(act2, s3, "学生票", 9900, 300, TicketTypeStatus::kPendingSale);
  add_type(act3, s4, "普通票", 28000, 200, TicketTypeStatus::kOnSale);
  add_type(4, 5, "普通票", 12000, 400, TicketTypeStatus::kPendingSale);
  int t8 = add_type(act5, s6, "亲子票", 6000, 100, TicketTypeStatus::kSoldOut);

  // 已售罄场次的计数
  for (auto& t : ticket_types) {
    if (t.id == t8) t.stock_sold = 100;
  }

  // 一笔已支付并出票的订单：2 张，其中 1 张已使用
  Order o1;
  o1.id = next_order_id++;
  o1.order_no = NewOrderNo(now - 3600, o1.id);
  o1.request_no = "REQ-SEED-0001";
  o1.user_id = 1;
  o1.activity_id = act1;
  o1.session_id = s1;
  o1.ticket_type_id = t2;
  o1.quantity = 2;
  o1.amount_cents = 36000;
  o1.status = OrderStatus::kIssued;
  o1.created_at = now - 4000;
  o1.expire_at = now - 3100;
  o1.paid_at = now - 3900;
  orders.push_back(o1);
  for (auto& t : ticket_types) {
    if (t.id == t2) {
      t.stock_sold += 2;
    }
  }

  const char* names[2] = {"张伟", "李梅"};
  const char* tails[2] = {"2318", "5521"};
  for (int i = 0; i < 2; ++i) {
    Ticket tk;
    tk.id = next_ticket_id++;
    tk.ticket_no = NewTicketNo(now - 3900, tk.id);
    tk.order_id = o1.id;
    tk.session_id = s1;
    tk.ticket_type_id = t2;
    tk.attendee_name = names[i];
    tk.id_tail = tails[i];
    tk.qr_token = "QR" + IntToStr(tk.id * 7919);
    tk.qr_issued_at = now - 40;
    tk.status = (i == 0) ? TicketStatus::kUsed : TicketStatus::kIssued;
    tk.used_at = (i == 0) ? (now - 600) : 0;
    tickets.push_back(tk);
  }

  // 一笔待支付订单（用于演示 15 分钟超时取消）
  Order o2;
  o2.id = next_order_id++;
  o2.order_no = NewOrderNo(now - 300, o2.id);
  o2.request_no = "REQ-SEED-0002";
  o2.user_id = 1;
  o2.activity_id = act1;
  o2.session_id = s1;
  o2.ticket_type_id = t1;
  o2.quantity = 1;
  o2.amount_cents = 38000;
  o2.status = OrderStatus::kPendingPay;
  o2.created_at = now - 300;
  o2.expire_at = now + 600;
  orders.push_back(o2);
  for (auto& t : ticket_types) {
    if (t.id == t1) t.stock_locked += 1;
  }

  // 一条候补记录（亲子科学秀已售罄）
  WaitlistEntry w;
  w.id = next_waitlist_id++;
  w.user_id = 1;
  w.session_id = s6;
  w.ticket_type_id = t8;
  w.joined_at = now - 86400;
  w.status = WaitlistStatus::kWaiting;
  waitlist.push_back(w);

  // 若干通知与审计日志，便于界面演示
  Notification n1;
  n1.id = next_notification_id++;
  n1.user_id = 1;
  n1.kind = "出票成功";
  n1.channel = "站内信";
  n1.content = "订单 " + o1.order_no + " 已出票，共 2 张，请按时入场。";
  n1.created_at = now - 3900;
  notifications.push_back(n1);

  Notification n2 = n1;
  n2.id = next_notification_id++;
  n2.channel = "模拟短信";
  n2.content = "【活动票务】您的电子票已生成，请出示动态二维码入场。";
  notifications.push_back(n2);

  AuditLog l1;
  l1.id = next_audit_id++;
  l1.time = now - 86400 * 3;
  l1.operator_id = 4;
  l1.role = Role::kAdmin;
  l1.action = "审核活动";
  l1.object_type = "活动";
  l1.object_id = IntToStr(act1);
  l1.before_value = "待审核";
  l1.after_value = "审核通过";
  l1.result = "成功";
  l1.reason = "材料齐全，内容合规";
  l1.ip = "10.20.3.18";
  l1.request_no = "REQ-SEED-AUDIT-1";
  l1.trace_id = "TR-SEED-0001";
  audit_logs.push_back(l1);

  AuditLog l2 = l1;
  l2.id = next_audit_id++;
  l2.time = now - 3600;
  l2.operator_id = 1;
  l2.role = Role::kParticipant;
  l2.action = "提交订单";
  l2.object_type = "订单";
  l2.object_id = o1.order_no;
  l2.before_value = "";
  l2.after_value = "待支付";
  l2.reason = "购买 2 张普通票";
  l2.trace_id = "TR-SEED-0002";
  audit_logs.push_back(l2);

  dirty = true;
}

}  // namespace ticket

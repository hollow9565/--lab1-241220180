// Copyright 2026 朱旭. All rights reserved.
// TSV 持久化与内存索引的实现。

#include "src/data/store.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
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

std::string DigitsOnlyDate(int64_t epoch) {
  std::string d = DateOf(epoch);  // 2026-10-25
  std::string out;
  for (char c : d) {
    if (c != '-') out.push_back(c);
  }
  return out;
}

std::vector<std::string> UserRow(const User& u) {
  std::string roles;
  for (size_t i = 0; i < u.roles.size(); ++i) {
    if (i > 0) roles += ",";
    roles += IntToStr(RoleToInt(u.roles[i]));
  }
  return {IntToStr(u.id), Sanitize(u.name), Sanitize(u.phone),
          Sanitize(u.password), roles, IntToStr(RoleToInt(u.current_role)),
          u.enabled ? "1" : "0"};
}

}  // namespace

Store::Store() = default;

bool Store::Load(const std::string& dir) {
  data_dir = dir;
  std::vector<std::vector<std::string>> rows;

  if (LoadTable("users", &rows)) {
    users.clear();
    for (const auto& f : rows) {
      if (f.size() < 7) continue;
      User u;
      u.id = StrToInt(f[0]);
      u.name = f[1];
      u.phone = f[2];
      u.password = f[3];
      u.roles.clear();
      for (const std::string& r : Split(f[4], ',')) {
        if (!r.empty()) u.roles.push_back(RoleFromInt(StrToInt(r)));
      }
      if (u.roles.empty()) u.roles.push_back(Role::kParticipant);
      u.current_role = RoleFromInt(StrToInt(f[5]));
      u.enabled = f[6] == "1";
      users.push_back(u);
      next_user_id = std::max(next_user_id, u.id + 1);
    }
  }

  if (LoadTable("activities", &rows)) {
    activities.clear();
    for (const auto& f : rows) {
      if (f.size() < 17) continue;
      Activity a;
      a.id = StrToInt(f[0]);
      a.code = f[1];
      a.name = f[2];
      a.category = f[3];
      a.city = f[4];
      a.venue = f[5];
      a.address = f[6];
      a.intro = f[7];
      a.organizer = f[8];
      a.contact = f[9];
      a.phone = f[10];
      a.organizer_id = StrToInt(f[11]);
      a.status = static_cast<ActivityStatus>(StrToInt(f[12]));
      a.sale_start = StrToLl(f[13]);
      a.reject_reason = f[14];
      a.poster_uploaded = f[15] == "1";
      a.has_change_pending = f[16] == "1";
      activities.push_back(a);
      next_activity_id = std::max(next_activity_id, a.id + 1);
    }
  }

  if (LoadTable("sessions", &rows)) {
    sessions.clear();
    for (const auto& f : rows) {
      if (f.size() < 5) continue;
      Session s;
      s.id = StrToInt(f[0]);
      s.activity_id = StrToInt(f[1]);
      s.start_time = StrToLl(f[2]);
      s.capacity = StrToInt(f[3]);
      s.status = static_cast<SessionStatus>(StrToInt(f[4]));
      sessions.push_back(s);
      next_session_id = std::max(next_session_id, s.id + 1);
    }
  }

  if (LoadTable("ticket_types", &rows)) {
    ticket_types.clear();
    for (const auto& f : rows) {
      if (f.size() < 11) continue;
      TicketType t;
      t.id = StrToInt(f[0]);
      t.session_id = StrToInt(f[1]);
      t.activity_id = StrToInt(f[2]);
      t.name = f[3];
      t.price_cents = StrToLl(f[4]);
      t.stock_total = StrToInt(f[5]);
      t.stock_sold = StrToInt(f[6]);
      t.stock_locked = StrToInt(f[7]);
      t.limit_per_user = StrToInt(f[8], 4);
      t.real_name = f[9] == "1";
      t.status = static_cast<TicketTypeStatus>(StrToInt(f[10]));
      ticket_types.push_back(t);
      next_ticket_type_id = std::max(next_ticket_type_id, t.id + 1);
    }
  }

  if (LoadTable("orders", &rows)) {
    orders.clear();
    for (const auto& f : rows) {
      if (f.size() < 13) continue;
      Order o;
      o.id = StrToInt(f[0]);
      o.order_no = f[1];
      o.request_no = f[2];
      o.user_id = StrToInt(f[3]);
      o.activity_id = StrToInt(f[4]);
      o.session_id = StrToInt(f[5]);
      o.ticket_type_id = StrToInt(f[6]);
      o.quantity = StrToInt(f[7]);
      o.amount_cents = StrToLl(f[8]);
      o.status = static_cast<OrderStatus>(StrToInt(f[9]));
      o.created_at = StrToLl(f[10]);
      o.expire_at = StrToLl(f[11]);
      o.paid_at = StrToLl(f[12]);
      if (f.size() > 13) o.attendee_snapshot = f[13];
      orders.push_back(o);
      next_order_id = std::max(next_order_id, o.id + 1);
    }
  }

  if (LoadTable("tickets", &rows)) {
    tickets.clear();
    for (const auto& f : rows) {
      if (f.size() < 13) continue;
      Ticket t;
      t.id = StrToInt(f[0]);
      t.ticket_no = f[1];
      t.order_id = StrToInt(f[2]);
      t.session_id = StrToInt(f[3]);
      t.ticket_type_id = StrToInt(f[4]);
      t.attendee_name = f[5];
      t.id_tail = f[6];
      t.qr_token = f[7];
      t.qr_issued_at = StrToLl(f[8]);
      t.status = static_cast<TicketStatus>(StrToInt(f[9]));
      t.used_at = StrToLl(f[10]);
      t.review_by = f[11];
      t.review_reason = f[12];
      tickets.push_back(t);
      next_ticket_id = std::max(next_ticket_id, t.id + 1);
    }
  }

  if (LoadTable("waitlist", &rows)) {
    waitlist.clear();
    for (const auto& f : rows) {
      if (f.size() < 8) continue;
      WaitlistEntry w;
      w.id = StrToInt(f[0]);
      w.user_id = StrToInt(f[1]);
      w.session_id = StrToInt(f[2]);
      w.ticket_type_id = StrToInt(f[3]);
      w.joined_at = StrToLl(f[4]);
      w.pay_deadline = StrToLl(f[5]);
      w.status = static_cast<WaitlistStatus>(StrToInt(f[6]));
      w.promoted_order_no = f[7];
      waitlist.push_back(w);
      next_waitlist_id = std::max(next_waitlist_id, w.id + 1);
    }
  }

  if (LoadTable("checkins", &rows)) {
    checkins.clear();
    for (const auto& f : rows) {
      if (f.size() < 6) continue;
      Checkin c;
      c.id = StrToInt(f[0]);
      c.ticket_no = f[1];
      c.checkin_time = StrToLl(f[2]);
      c.method = static_cast<CheckinMethod>(StrToInt(f[3]));
      c.operator_name = f[4];
      c.note = f[5];
      checkins.push_back(c);
      next_checkin_id = std::max(next_checkin_id, c.id + 1);
    }
  }

  if (LoadTable("refunds", &rows)) {
    refunds.clear();
    for (const auto& f : rows) {
      if (f.size() < 11) continue;
      Refund r;
      r.id = StrToInt(f[0]);
      r.refund_no = f[1];
      r.order_no = f[2];
      r.ticket_no = f[3];
      r.amount_cents = StrToLl(f[4]);
      r.status = static_cast<RefundStatus>(StrToInt(f[5]));
      r.retry_count = StrToInt(f[6]);
      r.created_at = StrToLl(f[7]);
      r.updated_at = StrToLl(f[8]);
      r.reason = f[9];
      r.simulated_failure = f[10] == "1";
      refunds.push_back(r);
      next_refund_id = std::max(next_refund_id, r.id + 1);
    }
  }

  if (LoadTable("notifications", &rows)) {
    notifications.clear();
    for (const auto& f : rows) {
      if (f.size() < 6) continue;
      Notification n;
      n.id = StrToInt(f[0]);
      n.user_id = StrToInt(f[1]);
      n.kind = f[2];
      n.channel = f[3];
      n.content = f[4];
      n.created_at = StrToLl(f[5]);
      notifications.push_back(n);
      next_notification_id = std::max(next_notification_id, n.id + 1);
    }
  }

  if (LoadTable("audit_logs", &rows)) {
    audit_logs.clear();
    for (const auto& f : rows) {
      if (f.size() < 14) continue;
      AuditLog l;
      l.id = StrToInt(f[0]);
      l.time = StrToLl(f[1]);
      l.operator_id = StrToInt(f[2]);
      l.role = RoleFromInt(StrToInt(f[3]));
      l.action = f[4];
      l.object_type = f[5];
      l.object_id = f[6];
      l.before_value = f[7];
      l.after_value = f[8];
      l.result = f[9];
      l.reason = f[10];
      l.ip = f[11];
      l.request_no = f[12];
      l.trace_id = f[13];
      audit_logs.push_back(l);
      next_audit_id = std::max(next_audit_id, l.id + 1);
    }
  }

  LoadMeta("next_user_id", &next_user_id);
  LoadMeta("next_activity_id", &next_activity_id);
  LoadMeta("next_session_id", &next_session_id);
  LoadMeta("next_ticket_type_id", &next_ticket_type_id);
  LoadMeta("next_order_id", &next_order_id);
  LoadMeta("next_ticket_id", &next_ticket_id);
  LoadMeta("next_waitlist_id", &next_waitlist_id);
  LoadMeta("next_checkin_id", &next_checkin_id);
  LoadMeta("next_refund_id", &next_refund_id);
  LoadMeta("next_notification_id", &next_notification_id);
  LoadMeta("next_audit_id", &next_audit_id);
  return true;
}

bool Store::Save() const {
  std::vector<std::vector<std::string>> rows;
  for (const auto& u : users) rows.push_back(UserRow(u));
  if (!SaveTable("users", rows)) return false;

  rows.clear();
  for (const auto& a : activities) {
    rows.push_back({IntToStr(a.id), Sanitize(a.code), Sanitize(a.name),
                    Sanitize(a.category), Sanitize(a.city), Sanitize(a.venue),
                    Sanitize(a.address), Sanitize(a.intro),
                    Sanitize(a.organizer), Sanitize(a.contact),
                    Sanitize(a.phone), IntToStr(a.organizer_id),
                    IntToStr(static_cast<int>(a.status)), LlToStr(a.sale_start),
                    Sanitize(a.reject_reason),
                    a.poster_uploaded ? "1" : "0",
                    a.has_change_pending ? "1" : "0"});
  }
  if (!SaveTable("activities", rows)) return false;

  rows.clear();
  for (const auto& s : sessions) {
    rows.push_back({IntToStr(s.id), IntToStr(s.activity_id),
                    LlToStr(s.start_time), IntToStr(s.capacity),
                    IntToStr(static_cast<int>(s.status))});
  }
  if (!SaveTable("sessions", rows)) return false;

  rows.clear();
  for (const auto& t : ticket_types) {
    rows.push_back({IntToStr(t.id), IntToStr(t.session_id),
                    IntToStr(t.activity_id), Sanitize(t.name),
                    LlToStr(t.price_cents), IntToStr(t.stock_total),
                    IntToStr(t.stock_sold), IntToStr(t.stock_locked),
                    IntToStr(t.limit_per_user), t.real_name ? "1" : "0",
                    IntToStr(static_cast<int>(t.status))});
  }
  if (!SaveTable("ticket_types", rows)) return false;

  rows.clear();
  for (const auto& o : orders) {
    rows.push_back({IntToStr(o.id), o.order_no, o.request_no,
                    IntToStr(o.user_id), IntToStr(o.activity_id),
                    IntToStr(o.session_id), IntToStr(o.ticket_type_id),
                    IntToStr(o.quantity), LlToStr(o.amount_cents),
                    IntToStr(static_cast<int>(o.status)), LlToStr(o.created_at),
                    LlToStr(o.expire_at), LlToStr(o.paid_at),
                    Sanitize(o.attendee_snapshot)});
  }
  if (!SaveTable("orders", rows)) return false;

  rows.clear();
  for (const auto& t : tickets) {
    rows.push_back({IntToStr(t.id), t.ticket_no, IntToStr(t.order_id),
                    IntToStr(t.session_id), IntToStr(t.ticket_type_id),
                    Sanitize(t.attendee_name), Sanitize(t.id_tail),
                    t.qr_token, LlToStr(t.qr_issued_at),
                    IntToStr(static_cast<int>(t.status)), LlToStr(t.used_at),
                    Sanitize(t.review_by), Sanitize(t.review_reason)});
  }
  if (!SaveTable("tickets", rows)) return false;

  rows.clear();
  for (const auto& w : waitlist) {
    rows.push_back({IntToStr(w.id), IntToStr(w.user_id),
                    IntToStr(w.session_id), IntToStr(w.ticket_type_id),
                    LlToStr(w.joined_at), LlToStr(w.pay_deadline),
                    IntToStr(static_cast<int>(w.status)),
                    w.promoted_order_no});
  }
  if (!SaveTable("waitlist", rows)) return false;

  rows.clear();
  for (const auto& c : checkins) {
    rows.push_back({IntToStr(c.id), c.ticket_no, LlToStr(c.checkin_time),
                    IntToStr(static_cast<int>(c.method)),
                    Sanitize(c.operator_name), Sanitize(c.note)});
  }
  if (!SaveTable("checkins", rows)) return false;

  rows.clear();
  for (const auto& r : refunds) {
    rows.push_back({IntToStr(r.id), r.refund_no, r.order_no, r.ticket_no,
                    LlToStr(r.amount_cents),
                    IntToStr(static_cast<int>(r.status)),
                    IntToStr(r.retry_count), LlToStr(r.created_at),
                    LlToStr(r.updated_at), Sanitize(r.reason),
                    r.simulated_failure ? "1" : "0"});
  }
  if (!SaveTable("refunds", rows)) return false;

  rows.clear();
  for (const auto& n : notifications) {
    rows.push_back({IntToStr(n.id), IntToStr(n.user_id), Sanitize(n.kind),
                    Sanitize(n.channel), Sanitize(n.content),
                    LlToStr(n.created_at)});
  }
  if (!SaveTable("notifications", rows)) return false;

  rows.clear();
  for (const auto& l : audit_logs) {
    rows.push_back({IntToStr(l.id), LlToStr(l.time), IntToStr(l.operator_id),
                    IntToStr(RoleToInt(l.role)), Sanitize(l.action),
                    Sanitize(l.object_type), Sanitize(l.object_id),
                    Sanitize(l.before_value), Sanitize(l.after_value),
                    Sanitize(l.result), Sanitize(l.reason), Sanitize(l.ip),
                    Sanitize(l.request_no), Sanitize(l.trace_id)});
  }
  if (!SaveTable("audit_logs", rows)) return false;

  rows.clear();
  rows.push_back({"next_user_id", IntToStr(next_user_id)});
  rows.push_back({"next_activity_id", IntToStr(next_activity_id)});
  rows.push_back({"next_session_id", IntToStr(next_session_id)});
  rows.push_back({"next_ticket_type_id", IntToStr(next_ticket_type_id)});
  rows.push_back({"next_order_id", IntToStr(next_order_id)});
  rows.push_back({"next_ticket_id", IntToStr(next_ticket_id)});
  rows.push_back({"next_waitlist_id", IntToStr(next_waitlist_id)});
  rows.push_back({"next_checkin_id", IntToStr(next_checkin_id)});
  rows.push_back({"next_refund_id", IntToStr(next_refund_id)});
  rows.push_back({"next_notification_id", IntToStr(next_notification_id)});
  rows.push_back({"next_audit_id", IntToStr(next_audit_id)});
  return SaveTable("meta", rows);
}

bool Store::LoadTable(const std::string& name,
                      std::vector<std::vector<std::string>>* rows) const {
  rows->clear();
  std::ifstream in(data_dir + "\\" + name + ".tsv", std::ios::binary);
  if (!in) return false;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty()) continue;
    rows->push_back(Split(line, '\t'));
  }
  return true;
}

bool Store::SaveTable(const std::string& name,
                      const std::vector<std::vector<std::string>>& rows) const {
  std::ofstream out(data_dir + "\\" + name + ".tsv", std::ios::binary);
  if (!out) return false;
  for (const auto& row : rows) {
    out << Join(row, "\t") << "\n";
  }
  return true;
}

void Store::LoadMeta(const std::string& name, int* value) const {
  std::vector<std::vector<std::string>> rows;
  LoadTable("meta", &rows);
  for (const auto& f : rows) {
    if (f.size() >= 2 && f[0] == name) {
      int loaded = StrToInt(f[1], 0);
      if (loaded > *value) *value = loaded;
    }
  }
}

// ---------- 查找 ----------
Activity* Store::FindActivity(int id) {
  for (auto& a : activities) {
    if (a.id == id) return &a;
  }
  return nullptr;
}

const Activity* Store::FindActivity(int id) const {
  for (const auto& a : activities) {
    if (a.id == id) return &a;
  }
  return nullptr;
}

Session* Store::FindSession(int id) {
  for (auto& s : sessions) {
    if (s.id == id) return &s;
  }
  return nullptr;
}

const Session* Store::FindSession(int id) const {
  for (const auto& s : sessions) {
    if (s.id == id) return &s;
  }
  return nullptr;
}

TicketType* Store::FindTicketType(int id) {
  for (auto& t : ticket_types) {
    if (t.id == id) return &t;
  }
  return nullptr;
}

const TicketType* Store::FindTicketType(int id) const {
  for (const auto& t : ticket_types) {
    if (t.id == id) return &t;
  }
  return nullptr;
}

Order* Store::FindOrder(int id) {
  for (auto& o : orders) {
    if (o.id == id) return &o;
  }
  return nullptr;
}

Order* Store::FindOrderByNo(const std::string& order_no) {
  for (auto& o : orders) {
    if (o.order_no == order_no) return &o;
  }
  return nullptr;
}

const Order* Store::FindOrderByNo(const std::string& order_no) const {
  for (const auto& o : orders) {
    if (o.order_no == order_no) return &o;
  }
  return nullptr;
}

Order* Store::FindOrderByRequest(const std::string& request_no) {
  for (auto& o : orders) {
    if (o.request_no == request_no) return &o;
  }
  return nullptr;
}

Ticket* Store::FindTicket(const std::string& ticket_no) {
  for (auto& t : tickets) {
    if (t.ticket_no == ticket_no) return &t;
  }
  return nullptr;
}

const Ticket* Store::FindTicket(const std::string& ticket_no) const {
  for (const auto& t : tickets) {
    if (t.ticket_no == ticket_no) return &t;
  }
  return nullptr;
}

TicketType* Store::FindTicketTypeBySession(int session_id, int type_id) {
  for (auto& t : ticket_types) {
    if (t.session_id == session_id && t.id == type_id) return &t;
  }
  return nullptr;
}

User* Store::FindUser(int id) {
  for (auto& u : users) {
    if (u.id == id) return &u;
  }
  return nullptr;
}

const User* Store::FindUser(int id) const {
  for (const auto& u : users) {
    if (u.id == id) return &u;
  }
  return nullptr;
}

User* Store::FindUserByPhone(const std::string& phone) {
  for (auto& u : users) {
    if (u.phone == phone) return &u;
  }
  return nullptr;
}

WaitlistEntry* Store::FindWaitlist(int id) {
  for (auto& w : waitlist) {
    if (w.id == id) return &w;
  }
  return nullptr;
}

Refund* Store::FindRefundByNo(const std::string& refund_no) {
  for (auto& r : refunds) {
    if (r.refund_no == refund_no) return &r;
  }
  return nullptr;
}

Checkin* Store::FindCheckinByTicket(const std::string& ticket_no) {
  for (auto& c : checkins) {
    if (c.ticket_no == ticket_no) return &c;
  }
  return nullptr;
}

std::vector<Session*> Store::SessionsOf(int activity_id) {
  std::vector<Session*> out;
  for (auto& s : sessions) {
    if (s.activity_id == activity_id) out.push_back(&s);
  }
  std::sort(out.begin(), out.end(),
            [](const Session* a, const Session* b) {
              return a->start_time < b->start_time;
            });
  return out;
}

std::vector<TicketType*> Store::TicketTypesOf(int session_id) {
  std::vector<TicketType*> out;
  for (auto& t : ticket_types) {
    if (t.session_id == session_id) out.push_back(&t);
  }
  std::sort(out.begin(), out.end(), [](const TicketType* a, const TicketType* b) {
    return a->price_cents > b->price_cents;
  });
  return out;
}

std::vector<TicketType*> Store::TicketTypesOfActivity(int activity_id) {
  std::vector<TicketType*> out;
  for (auto& t : ticket_types) {
    if (t.activity_id == activity_id) out.push_back(&t);
  }
  return out;
}

std::vector<Ticket*> Store::TicketsOfOrder(int order_id) {
  std::vector<Ticket*> out;
  for (auto& t : tickets) {
    if (t.order_id == order_id) out.push_back(&t);
  }
  return out;
}

std::vector<Ticket*> Store::TicketsOfSession(int session_id) {
  std::vector<Ticket*> out;
  for (auto& t : tickets) {
    if (t.session_id == session_id) out.push_back(&t);
  }
  return out;
}

std::string Store::NewOrderNo(int64_t now, int seq) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "OD%s-%04d",
                DigitsOnlyDate(now).c_str(), seq % 10000);
  return buf;
}

std::string Store::NewTicketNo(int64_t now, int seq) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "TK%s-%05d",
                DigitsOnlyDate(now).c_str(), seq % 100000);
  return buf;
}

std::string Store::NewRefundNo(int64_t now, int seq) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "RF%s-%04d",
                DigitsOnlyDate(now).c_str(), seq % 10000);
  return buf;
}

std::string Store::NewActivityCode(int64_t now, int seq) {
  char buf[40];
  std::snprintf(buf, sizeof(buf), "ACT-%s-%04d",
                DigitsOnlyDate(now).c_str(), seq % 10000);
  return buf;
}

}  // namespace ticket

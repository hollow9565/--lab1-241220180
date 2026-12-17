// Copyright 2026 朱旭. All rights reserved.

#include "src/service/activity_service.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "src/domain/text_util.h"
#include "src/service/audit_notify.h"

namespace ticket {
namespace {

// 场次结束时间按开始后 3 小时计算（本系统不做座位与时长配置）。
const int64_t kSessionDuration = 3 * 3600;

}  // namespace

Result ActivityService::Validate(const ActivityDraft& draft) const {
  int name_len = Utf8Length(draft.name);
  if (name_len < 2 || name_len > 60) {
    return Result::Fail("活动名称需为 2—60 个字符");
  }
  int intro_len = Utf8Length(draft.intro);
  if (intro_len < 20 || intro_len > 5000) {
    return Result::Fail("活动介绍需为 20—5000 个字符");
  }
  if (draft.category.empty() || draft.city.empty() || draft.venue.empty()) {
    return Result::Fail("分类、城市与场馆不能为空");
  }
  if (draft.contact.empty() || draft.phone.empty()) {
    return Result::Fail("联系人与电话不能为空");
  }
  if (draft.sale_start <= 0) {
    return Result::Fail("请设置开售时间");
  }
  return Result::Ok();
}

Result ActivityService::Create(const ActivityDraft& draft, int* activity_id) {
  Result check = Validate(draft);
  if (!check.ok) return check;

  Activity a;
  a.id = core_.store.next_activity_id++;
  a.code = core_.store.NewActivityCode(core_.clock.Now(), a.id);
  a.name = draft.name;
  a.category = draft.category;
  a.city = draft.city;
  a.venue = draft.venue;
  a.address = draft.address;
  a.intro = draft.intro;
  a.organizer = draft.organizer;
  a.contact = draft.contact;
  a.phone = draft.phone;
  a.organizer_id = draft.organizer_id;
  a.sale_start = draft.sale_start;
  a.poster_uploaded = draft.poster_uploaded;
  a.status = ActivityStatus::kDraft;
  core_.store.activities.push_back(a);
  if (activity_id != nullptr) *activity_id = a.id;

  audit::Write(core_, draft.organizer_id, Role::kOrganizer, "创建活动草稿",
               "活动", a.code, "", "草稿", "成功", "新建活动");
  core_.store.dirty = true;
  return Result::Ok("已保存草稿，活动编号 " + a.code);
}

Result ActivityService::UpdateDraft(int activity_id,
                                    const ActivityDraft& draft,
                                    int operator_id) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (a->status == ActivityStatus::kPending) {
    return Result::Fail("审核期间不得修改核心字段，请先撤回");
  }
  if (a->status == ActivityStatus::kPublished) {
    return Result::Fail("已发布活动的核心字段需走变更审核");
  }
  Result check = Validate(draft);
  if (!check.ok) return check;
  a->name = draft.name;
  a->category = draft.category;
  a->city = draft.city;
  a->venue = draft.venue;
  a->address = draft.address;
  a->intro = draft.intro;
  a->sale_start = draft.sale_start;
  a->poster_uploaded = draft.poster_uploaded;
  audit::Write(core_, operator_id, Role::kOrganizer, "修改活动草稿", "活动",
               a->code, "", "已更新", "成功", "组织者编辑");
  core_.store.dirty = true;
  return Result::Ok("草稿已更新");
}

Result ActivityService::AddSession(int activity_id, int64_t start_time,
                                   int capacity, int* session_id) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (capacity <= 0 || capacity > 100000) {
    return Result::Fail("场次总容量需为 1—100000 的整数");
  }
  if (start_time <= 0) return Result::Fail("请填写场次开始时间");
  Session s;
  s.id = core_.store.next_session_id++;
  s.activity_id = activity_id;
  s.start_time = start_time;
  s.capacity = capacity;
  s.status = SessionStatus::kPendingSale;
  core_.store.sessions.push_back(s);
  if (session_id != nullptr) *session_id = s.id;
  core_.store.dirty = true;
  return Result::Ok("场次已添加");
}

Result ActivityService::AddTicketType(int session_id, const std::string& name,
                                      int64_t price_cents, int stock,
                                      bool real_name, int* type_id) {
  Session* s = core_.store.FindSession(session_id);
  if (s == nullptr) return Result::Fail("场次不存在");
  if (name.empty()) return Result::Fail("票种名称不能为空");
  if (price_cents < 0 || price_cents > 9999999) {
    return Result::Fail("票价需在 0—99999.99 元之间");
  }
  if (stock <= 0 || stock > 100000) {
    return Result::Fail("票种库存需为 1—100000 的整数");
  }
  if (StockSumOfSession(session_id) + stock > s->capacity) {
    return Result::Fail("票种库存之和超过场次总容量");
  }
  TicketType t;
  t.id = core_.store.next_ticket_type_id++;
  t.session_id = session_id;
  t.activity_id = s->activity_id;
  t.name = name;
  t.price_cents = price_cents;
  t.stock_total = stock;
  t.real_name = real_name;
  t.status = TicketTypeStatus::kPendingSale;
  core_.store.ticket_types.push_back(t);
  if (type_id != nullptr) *type_id = t.id;
  core_.store.dirty = true;
  return Result::Ok("票种已添加");
}

Result ActivityService::SubmitAudit(int activity_id, int operator_id) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (a->status != ActivityStatus::kDraft &&
      a->status != ActivityStatus::kRejected) {
    return Result::Fail("只有草稿或审核不通过的活动可以提交审核");
  }
  if (!a->poster_uploaded) return Result::Fail("请先上传封面海报");
  auto sessions = core_.store.SessionsOf(activity_id);
  if (sessions.empty()) return Result::Fail("至少需要 1 个场次");
  for (const auto* s : sessions) {
    if (core_.store.TicketTypesOf(s->id).empty()) {
      return Result::Fail("每个场次至少需要 1 个票种");
    }
  }
  ActivityStatus before = a->status;
  a->status = ActivityStatus::kPending;
  a->reject_reason.clear();
  audit::Write(core_, operator_id, Role::kOrganizer, "提交活动审核", "活动",
               a->code, ToChinese(before), "待审核", "成功", "提交审核");
  core_.store.dirty = true;
  return Result::Ok("已提交审核，预计 1—2 个工作日给出结论");
}

Result ActivityService::Approve(int activity_id, int admin_id,
                                const std::string& note) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (a->status != ActivityStatus::kPending) {
    return Result::Fail("只有待审核的活动可以审核");
  }
  if (a->organizer_id == admin_id) {
    return Result::Fail("不得审核自己创建的活动，请由另一名管理员处理");
  }
  a->status = ActivityStatus::kApproved;
  a->reject_reason.clear();
  audit::Write(core_, admin_id, Role::kAdmin, "审核活动", "活动", a->code,
               "待审核", "审核通过", "成功", note);
  notify::Send(core_, a->organizer_id, "审核结果",
               "活动《" + a->name + "》审核通过，可立即或定时发布。");
  core_.store.dirty = true;
  return Result::Ok("审核通过");
}

Result ActivityService::Reject(int activity_id, int admin_id,
                               const std::string& reason) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (a->status != ActivityStatus::kPending) {
    return Result::Fail("只有待审核的活动可以审核");
  }
  if (Trim(reason).empty()) return Result::Fail("驳回原因必填");
  a->status = ActivityStatus::kRejected;
  a->reject_reason = reason;
  audit::Write(core_, admin_id, Role::kAdmin, "审核活动", "活动", a->code,
               "待审核", "审核不通过", "成功", reason);
  notify::Send(core_, a->organizer_id, "审核结果",
               "活动《" + a->name + "》未通过审核：" + reason);
  core_.store.dirty = true;
  return Result::Ok("已驳回并记录原因");
}

Result ActivityService::Publish(int activity_id, int operator_id) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (a->status != ActivityStatus::kApproved) {
    return Result::Fail("只有审核通过的活动可以发布");
  }
  if (a->sale_start <= 0) return Result::Fail("发布前必须设置开售时间");
  a->status = ActivityStatus::kPublished;
  int64_t now = core_.clock.Now();
  for (auto* s : core_.store.SessionsOf(activity_id)) {
    if (s->status == SessionStatus::kCancelled) continue;
    s->status = (now >= a->sale_start) ? SessionStatus::kOnSale
                                       : SessionStatus::kPendingSale;
    for (auto* t : core_.store.TicketTypesOf(s->id)) {
      t->status = (now >= a->sale_start) ? TicketTypeStatus::kOnSale
                                         : TicketTypeStatus::kPendingSale;
    }
  }
  audit::Write(core_, operator_id, Role::kOrganizer, "发布活动", "活动",
               a->code, "审核通过", "已发布", "成功", "发布");
  core_.store.dirty = true;
  return Result::Ok("活动已发布");
}

Result ActivityService::Offline(int activity_id, int admin_id,
                                const std::string& reason) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (a->status != ActivityStatus::kPublished) {
    return Result::Fail("只有已发布的活动可以下架");
  }
  if (Trim(reason).empty()) return Result::Fail("请填写下架原因");
  a->status = ActivityStatus::kOffline;
  for (auto* t : core_.store.TicketTypesOfActivity(activity_id)) {
    t->status = TicketTypeStatus::kStopped;
  }
  audit::Write(core_, admin_id, Role::kAdmin, "下架活动", "活动", a->code,
               "已发布", "已下架", "成功", reason);
  notify::Send(core_, a->organizer_id, "活动下架", "活动《" + a->name +
               "》已被下架：" + reason);
  core_.store.dirty = true;
  return Result::Ok("活动已下架，已停止新购票");
}

Result ActivityService::EndActivity(int activity_id) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  a->status = ActivityStatus::kEnded;
  core_.store.dirty = true;
  return Result::Ok("活动已结束");
}

Result ActivityService::RequestChange(int activity_id, int operator_id,
                                      const std::string& fields) {
  Activity* a = core_.store.FindActivity(activity_id);
  if (a == nullptr) return Result::Fail("活动不存在");
  if (a->status != ActivityStatus::kPublished) {
    return Result::Fail("只有已发布活动可以提交变更审核");
  }
  a->has_change_pending = true;
  audit::Write(core_, operator_id, Role::kOrganizer, "提交变更审核", "活动",
               a->code, "", fields, "成功", "核心字段变更");
  core_.store.dirty = true;
  return Result::Ok("变更已提交审核：" + fields);
}

std::vector<Activity*> ActivityService::ByOrganizer(int organizer_id) {
  std::vector<Activity*> out;
  for (auto& a : core_.store.activities) {
    if (a.organizer_id == organizer_id) out.push_back(&a);
  }
  std::sort(out.begin(), out.end(),
            [](const Activity* a, const Activity* b) { return a->id < b->id; });
  return out;
}

std::vector<Activity*> ActivityService::Published() {
  std::vector<Activity*> out;
  for (auto& a : core_.store.activities) {
    if (a.status == ActivityStatus::kPublished) out.push_back(&a);
  }
  return out;
}

int ActivityService::StockSumOfSession(int session_id) const {
  int sum = 0;
  for (const auto& t : core_.store.ticket_types) {
    if (t.session_id == session_id) sum += t.stock_total;
  }
  return sum;
}

int ActivityService::CapacityOfSession(int session_id) const {
  const Session* s = core_.store.FindSession(session_id);
  return s == nullptr ? 0 : s->capacity;
}

void ActivityService::RefreshSessionStates(int64_t now) {
  for (auto& s : core_.store.sessions) {
    if (s.status == SessionStatus::kCancelled) continue;
    const Activity* a = core_.store.FindActivity(s.activity_id);
    if (a == nullptr) continue;
    if (a->status == ActivityStatus::kOffline &&
        (s.status == SessionStatus::kOnSale ||
         s.status == SessionStatus::kPendingSale)) {
      s.status = SessionStatus::kCancelled;
      continue;
    }
    if (now >= s.start_time && s.status != SessionStatus::kEnded) {
      if (now >= s.start_time + kSessionDuration) {
        s.status = SessionStatus::kEnded;
      }
    }
    if (s.status == SessionStatus::kPendingSale && now >= a->sale_start) {
      s.status = SessionStatus::kOnSale;
    }
    bool all_empty = true;
    bool any = false;
    for (auto* t : core_.store.TicketTypesOf(s.id)) {
      any = true;
      if (t->Available() > 0) all_empty = false;
    }
    if (any && all_empty && s.status == SessionStatus::kOnSale) {
      s.status = SessionStatus::kSoldOut;
    }
  }
}

}  // namespace ticket

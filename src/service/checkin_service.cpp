// Copyright 2026 朱旭. All rights reserved.

#include "src/service/checkin_service.h"

#include <cstdint>
#include <string>
#include "src/domain/text_util.h"
#include "src/service/audit_notify.h"

namespace ticket {
namespace {

const int64_t kOpenBefore = 2 * 3600;   // 开始前 2 小时开放签到
const int64_t kCloseAfter = 1 * 3600;   // 开始后 1 小时停止签到
const int64_t kAbsentDelay = 2 * 3600;  // 结束后 2 小时标记缺席
const int64_t kSessionDuration = 3 * 3600;

}  // namespace

bool CheckinService::InCheckinWindow(const Session& session) const {
  int64_t now = core_.clock.Now();
  return now >= session.start_time - kOpenBefore &&
         now <= session.start_time + kCloseAfter;
}

CheckinOutcome CheckinService::Verify(const std::string& ticket_no_or_qr,
                                      const std::string& id_tail,
                                      int operator_id, Role role) {
  CheckinOutcome outcome;
  if (role != Role::kChecker && role != Role::kAdmin) {
    outcome.message = "无权限：只有检票人员可以核验";
    return outcome;
  }
  Ticket* ticket = core_.store.FindTicket(ticket_no_or_qr);
  if (ticket == nullptr) {
    for (auto& t : core_.store.tickets) {
      if (t.qr_token == ticket_no_or_qr) {
        ticket = &t;
        break;
      }
    }
  }
  if (ticket == nullptr) {
    outcome.message = "未找到该票，请确认二维码或票号";
    return outcome;
  }
  outcome.ticket = ticket;
  Session* session = core_.store.FindSession(ticket->session_id);
  if (session == nullptr) {
    outcome.message = "场次不存在";
    return outcome;
  }
  if (!InCheckinWindow(*session)) {
    outcome.message = "不在签到时间内（开始前 2 小时至开始后 1 小时）";
    return outcome;
  }
  if (ticket->status == TicketStatus::kUsed) {
    outcome.message = "已核验，时间 " + TimeOf(ticket->used_at) +
                      "，不重复入场";
    return outcome;
  }
  if (ticket->status == TicketStatus::kRefunded) {
    outcome.message = "该票已退款，禁止入场";
    return outcome;
  }
  if (ticket->status == TicketStatus::kRefunding) {
    outcome.message = "该票退款处理中，禁止入场";
    return outcome;
  }
  if (ticket->status == TicketStatus::kCancelled) {
    outcome.message = "该票已取消，禁止入场";
    return outcome;
  }
  if (ticket->qr_token != ticket_no_or_qr) {
    outcome.message = "二维码已过期，请刷新后重试";
    return outcome;
  }
  if (core_.clock.Now() - ticket->qr_issued_at > 60) {
    outcome.message = "二维码已超过 60 秒有效期，请刷新";
    return outcome;
  }
  if (Trim(id_tail) != ticket->id_tail) {
    outcome.need_review = true;
    outcome.message = "证件后四位不一致，默认拒绝入场；可转人工复核";
    return outcome;
  }
  ticket->status = TicketStatus::kUsed;
  ticket->used_at = core_.clock.Now();
  Checkin c;
  c.id = core_.store.next_checkin_id++;
  c.ticket_no = ticket->ticket_no;
  c.checkin_time = ticket->used_at;
  c.method = CheckinMethod::kQr;
  const User* op = core_.store.FindUser(operator_id);
  c.operator_name = op == nullptr ? "检票员" : op->name;
  core_.store.checkins.push_back(c);
  audit::Write(core_, operator_id, role, "扫码核验", "票", ticket->ticket_no,
               "待使用", "已使用", "成功", "证件后四位一致");
  core_.store.dirty = true;
  outcome.ok = true;
  outcome.message = "核验通过，请入场";
  return outcome;
}

Result CheckinService::ManualReview(const std::string& ticket_no,
                                    const std::string& reason,
                                    int operator_id, Role role) {
  if (role != Role::kAdmin) {
    return Result::Fail("只有平台管理员或现场主管可以人工复核");
  }
  Ticket* ticket = core_.store.FindTicket(ticket_no);
  if (ticket == nullptr) return Result::Fail("票不存在");
  if (ticket->status == TicketStatus::kUsed) {
    return Result::Fail("该票已有核验记录，同一张票只能复核一次");
  }
  if (ticket->status != TicketStatus::kIssued) {
    return Result::Fail("该票状态不允许复核入场");
  }
  Session* session = core_.store.FindSession(ticket->session_id);
  if (session == nullptr || !InCheckinWindow(*session)) {
    return Result::Fail("不在签到窗口内，不能复核");
  }
  if (Trim(reason).empty()) return Result::Fail("复核原因必填");
  ticket->status = TicketStatus::kUsed;
  ticket->used_at = core_.clock.Now();
  ticket->review_by = "管理员" + IntToStr(operator_id);
  ticket->review_reason = reason;
  Checkin c;
  c.id = core_.store.next_checkin_id++;
  c.ticket_no = ticket->ticket_no;
  c.checkin_time = ticket->used_at;
  c.method = CheckinMethod::kManual;
  c.operator_name = ticket->review_by;
  c.note = reason;
  core_.store.checkins.push_back(c);
  audit::Write(core_, operator_id, role, "人工复核", "票", ticket->ticket_no,
               "待使用", "已使用-人工复核", "成功", reason);
  core_.store.dirty = true;
  return Result::Ok("复核通过，票标记为“已使用-人工复核”");
}

Result CheckinService::Undo(const std::string& ticket_no,
                            const std::string& reason, int operator_id) {
  Ticket* ticket = core_.store.FindTicket(ticket_no);
  if (ticket == nullptr) return Result::Fail("票不存在");
  if (ticket->status != TicketStatus::kUsed) {
    return Result::Fail("只有已使用的票可以撤销签到");
  }
  Session* session = core_.store.FindSession(ticket->session_id);
  if (session == nullptr || !InCheckinWindow(*session)) {
    return Result::Fail("签到窗口外不能撤销签到");
  }
  if (Trim(reason).empty()) return Result::Fail("撤销原因必填");
  ticket->status = TicketStatus::kIssued;
  ticket->used_at = 0;
  Checkin* c = core_.store.FindCheckinByTicket(ticket_no);
  if (c != nullptr) c->note = "已撤销：" + reason;
  audit::Write(core_, operator_id, Role::kAdmin, "撤销签到", "票", ticket_no,
               "已使用", "待使用", "成功", reason);
  core_.store.dirty = true;
  return Result::Ok("已撤销签到并留痕");
}

int CheckinService::MarkAbsent() {
  int64_t now = core_.clock.Now();
  int count = 0;
  for (auto& t : core_.store.tickets) {
    if (t.status != TicketStatus::kIssued) continue;
    const Session* session = core_.store.FindSession(t.session_id);
    if (session == nullptr) continue;
    if (now < session->start_time + kSessionDuration + kAbsentDelay) continue;
    t.status = TicketStatus::kAbsent;
    ++count;
  }
  if (count > 0) core_.store.dirty = true;
  return count;
}

int CheckinService::CheckedInCount(int session_id) const {
  int count = 0;
  for (const auto& t : core_.store.tickets) {
    if (t.session_id == session_id && t.status == TicketStatus::kUsed) ++count;
  }
  return count;
}

}  // namespace ticket

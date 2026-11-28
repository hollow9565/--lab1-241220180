// Copyright 2026 朱旭. All rights reserved.
// 平台管理端：活动审核、退款处理与审计日志。

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "src/domain/text_util.h"
#include "src/ui/view.h"

namespace ticket {
namespace ui {
namespace {

void RowButton(Ui& ui, Canvas& c, const Rect& r, const std::string& label,
               std::function<void()> action, bool primary) {
  if (primary) {
    c.RoundFill(r, 6, kPrimary);
    c.Text(r, label, 11, RGB(255, 255, 255), true, Align::kCenter);
  } else {
    c.Round(r, 6, kCard, kBorder);
    c.Text(r, label, 11, kSubText, false, Align::kCenter);
  }
  ui.Hit(r, std::move(action));
}

}  // namespace

void DrawAdminAudit(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  c.Text(Rect(area.x, area.y, 400, 30), "审核工作台", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 660, 22),
         "审核时限 1—2 个工作日（材料齐全起算）；驳回原因必填；"
         "管理员不得审核自己创建的活动",
         12, kMuted);

  Rect reason_label(area.Right() - 380, area.y + 2, 90, 20);
  c.Text(reason_label, "驳回/下架原因", 11, kSubText);
  Rect reason_input(area.Right() - 380, area.y + 24, 380, 30);
  ui.Input(reason_input, 0, "例如：海报缺少版权说明", state, 12);

  c.Text(Rect(area.x, area.y + 74, 300, 22), "待审核活动", 14, kText, true);
  int y = area.y + 104;
  int pending_count = 0;
  for (auto& activity : store.activities) {
    if (activity.status != ActivityStatus::kPending) continue;
    ++pending_count;
    Rect row(area.x, y, area.w, 104);
    ui.Card(row);
    c.Text(Rect(row.x + 16, row.y + 12, 420, 24), activity.name, 15, kText,
           true);
    ui.Badge(row.x + 16 + c.TextWidth(activity.name, 15, true) + 10,
             row.y + 15, "待审核", kPrimary, kPrimaryLight, 11);
    c.Text(Rect(row.x + 16, row.y + 42, 460, 20),
           activity.code + " · " + activity.venue + " · " + activity.category +
               " · 开售 " + DateTimeOf(activity.sale_start),
           11, kMuted);
    const User* organizer = store.FindUser(activity.organizer_id);
    c.Text(Rect(row.x + 16, row.y + 64, 460, 20),
           "组织者：" + (organizer == nullptr ? activity.organizer
                                             : organizer->name) +
               " · 场次 " + IntToStr(static_cast<int>(
                   store.SessionsOf(activity.id).size())),
           11, kSubText);
    int id = activity.id;
    RowButton(ui, c, Rect(row.Right() - 208, row.y + 36, 88, 30), "通过",
              [&state, id]() {
                Result r = state.app.activity.Approve(
                    id, state.user->id, "材料齐全，审核通过");
                state.Toast(r.message);
              }, true);
    RowButton(ui, c, Rect(row.Right() - 112, row.y + 36, 88, 30), "驳回",
              [&state, id]() {
                Result r = state.app.activity.Reject(
                    id, state.user->id, state.Field(0));
                state.Toast(r.message);
              }, false);
    y += 114;
  }
  if (pending_count == 0) {
    c.Text(Rect(area.x, area.y + 130, area.w, 30), "暂无待审核活动", 13, kMuted);
    y = area.y + 160;
  }

  c.Text(Rect(area.x, y + 6, 300, 22), "已发布活动（可下架违规活动）", 14, kText,
         true);
  y += 36;
  int published = 0;
  for (auto& activity : store.activities) {
    if (activity.status != ActivityStatus::kPublished) continue;
    if (y + 56 > area.Bottom()) break;
    ++published;
    Rect row(area.x, y, area.w, 52);
    c.Round(row, 8, kCard, kBorder);
    c.Text(Rect(row.x + 14, row.y, 420, 52), activity.name, 13, kText);
    int sold = 0;
    for (const auto* type : store.TicketTypesOfActivity(activity.id)) {
      sold += type->stock_sold;
    }
    c.Text(Rect(row.x + 400, row.y, 300, 52),
           activity.venue + " · 已售 " + IntToStr(sold) + " 张", 11, kMuted);
    int id = activity.id;
    RowButton(ui, c, Rect(row.Right() - 100, row.y + 12, 82, 28), "下架",
              [&state, id]() {
                Result r = state.app.activity.Offline(id, state.user->id,
                                                      state.Field(0));
                state.Toast(r.message);
              }, false);
    y += 60;
  }
  if (published == 0) {
    c.Text(Rect(area.x, y, 400, 24), "暂无已发布活动", 12, kMuted);
  }
}

void DrawAdminRefund(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  c.Text(Rect(area.x, area.y, 400, 30), "退款处理", 20, kText, true);
  ui.Paragraph(Rect(area.x, area.y + 30, 760, 36),
               "退款失败自动重试 3 次后转人工；单笔 ≥ 5000 元需第二管理员审批；"
               "失败期间票冻结、不释放库存",
               12, kMuted);

  int refunding = 0;
  int failed = 0;
  for (const auto& r : store.refunds) {
    if (r.status == RefundStatus::kRefunding) ++refunding;
    if (r.status == RefundStatus::kFailed) ++failed;
  }
  struct Card {
    const char* label;
    std::string value;
    COLORREF color;
  };
  Card cards[3] = {
      {"退款中", IntToStr(refunding), kWarning},
      {"退款失败", IntToStr(failed), kDanger},
      {"累计退款额",
       Money([&store]() {
         int64_t sum = 0;
         for (const auto& r : store.refunds) {
           if (r.status == RefundStatus::kRefunded) sum += r.amount_cents;
         }
         return sum;
       }()),
       kText},
  };
  int card_w = (area.w - 24) / 3;
  for (int i = 0; i < 3; ++i) {
    Rect card(area.x + i * (card_w + 12), area.y + 70, card_w, 84);
    ui.Card(card);
    c.Fill(Rect(card.x, card.y, 4, card.h), cards[i].color);
    c.Text(Rect(card.x + 18, card.y + 14, card_w - 30, 20), cards[i].label, 12,
           kSubText);
    c.Text(Rect(card.x + 18, card.y + 38, card_w - 30, 32), cards[i].value, 21,
           cards[i].color, true);
  }

  c.Text(Rect(area.x, area.y + 172, 300, 22), "退款单", 14, kText, true);
  int y = area.y + 200;
  int shown = 0;
  for (auto it = store.refunds.rbegin();
       it != store.refunds.rend() && shown < 5; ++it, ++shown) {
    Rect row(area.x, y, area.w, 72);
    ui.Card(row);
    c.Text(Rect(row.x + 16, row.y + 12, 220, 22), it->refund_no, 13, kText,
           true);
    COLORREF color = it->status == RefundStatus::kRefunded
                         ? kSuccess
                         : (it->status == RefundStatus::kFailed ? kDanger
                                                                : kWarning);
    ui.Badge(row.x + 190, row.y + 13, ToChinese(it->status), color,
             RGB(242, 245, 250), 11);
    c.Text(Rect(row.x + 16, row.y + 38, 420, 20),
           "订单 " + it->order_no + " · " + Money(it->amount_cents) +
               " · 重试 " + IntToStr(it->retry_count) + " 次",
           11, kSubText);
    std::string refund_no = it->refund_no;
    if (it->status == RefundStatus::kRefunding) {
      RowButton(ui, c, Rect(row.Right() - 210, row.y + 22, 90, 28), "执行退款",
                [&state, refund_no]() {
                  Result r = state.app.refund.Execute(refund_no);
                  state.Toast(r.message);
                }, true);
    } else if (it->status == RefundStatus::kFailed) {
      RowButton(ui, c, Rect(row.Right() - 214, row.y + 22, 88, 28), "重试",
                [&state, refund_no]() {
                  Result r = state.app.refund.Retry(refund_no);
                  state.Toast(r.message);
                }, true);
      RowButton(ui, c, Rect(row.Right() - 118, row.y + 22, 102, 28), "人工处理",
                [&state, refund_no]() {
                  Result r = state.app.refund.ManualComplete(
                      refund_no, state.user->id, "客服人工完成退款");
                  state.Toast(r.message);
                }, false);
    } else {
      c.Text(Rect(row.Right() - 180, row.y + 22, 160, 28),
             DateTimeOf(it->updated_at), 11, kMuted, false, Align::kRight);
    }
    y += 80;
  }
  if (shown == 0) {
    c.Text(Rect(area.x, area.y + 220, 400, 30), "暂无退款单", 13, kMuted);
  }
}

void DrawAdminLogs(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  c.Text(Rect(area.x, area.y, 400, 30), "审计日志", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 780, 22),
         "只追加、不可修改删除；14 项最小字段；关键操作日志写入成功才允许业务成功",
         12, kMuted);

  c.Text(Rect(area.x, area.y + 70, 300, 22), "最近 18 条操作", 14, kText, true);
  std::vector<Column> columns = {
      {"时间", 150, Align::kLeft, 0},     {"操作人", 90, Align::kLeft, 1},
      {"角色", 100, Align::kLeft, 2},     {"动作", 120, Align::kLeft, 3},
      {"对象", 120, Align::kLeft, 4},     {"结果", 70, Align::kCenter, 5},
      {"追踪号", 110, Align::kLeft, 6}};
  std::vector<std::vector<std::string>> rows;
  int count = 0;
  for (auto it = store.audit_logs.rbegin();
       it != store.audit_logs.rend() && count < 18; ++it, ++count) {
    const User* user = store.FindUser(it->operator_id);
    rows.push_back({DateTimeOf(it->time),
                    user == nullptr ? "系统" : user->name,
                    ToChinese(it->role), it->action,
                    it->object_type + " " + it->object_id, it->result,
                    it->trace_id});
  }
  ui.Table(Rect(area.x, area.y + 96, area.w, 380), columns, rows, {}, 34);
  c.Text(Rect(area.x, area.y + 490, area.w, 20),
         "说明：退款、签到、审核、库存变更、名单导出等关键操作均要求先写日志；"
         "日志保留 3 年，满 3 年后归档且仍只读。",
         11, kMuted);
}

}  // namespace ui
}  // namespace ticket

// Copyright 2026 朱旭. All rights reserved.
// 参与者端：活动发现、活动详情与下单、我的票夹、订单与候补。

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "src/domain/text_util.h"
#include "src/service/audit_notify.h"
#include "src/ui/view.h"

namespace ticket {
namespace ui {
namespace {

const COLORREF kCovers[] = {
    RGB(58, 120, 242), RGB(123, 92, 245), RGB(245, 121, 59),
    RGB(15, 181, 166), RGB(228, 87, 46), RGB(47, 111, 237),
};

void DrawCover(Canvas& c, const Rect& r, int seed, const std::string& label) {
  COLORREF base = kCovers[seed % 6];
  c.Clip(r);
  c.RoundFill(r, 10, base);
  c.Circle(r.x + r.w - 26, r.y + 24, 34, RGB(
      (GetRValue(base) + 40) % 256, (GetGValue(base) + 40) % 256,
      (GetBValue(base) + 48) % 256));
  c.Circle(r.x + 24, r.Bottom() - 12, 26, RGB(
      (GetRValue(base) + 20) % 256, (GetGValue(base) + 26) % 256,
      (GetBValue(base) + 20) % 256));
  c.ResetClip();
  if (!label.empty()) {
    c.Text(Rect(r.x + 12, r.y + 12, r.w - 24, 24), label, 12, RGB(255, 255, 255),
           true);
  }
}

std::string PriceRange(const Store& store, int activity_id) {
  int64_t low = -1;
  int64_t high = 0;
  for (const auto* type : const_cast<Store&>(store).TicketTypesOfActivity(
           activity_id)) {
    if (low < 0 || type->price_cents < low) low = type->price_cents;
    if (type->price_cents > high) high = type->price_cents;
  }
  if (low < 0) return "暂未定价";
  if (low == high) return Money(low);
  return Money(low) + " 起";
}

int FirstSessionOf(const Store& store, int activity_id) {
  auto sessions = const_cast<Store&>(store).SessionsOf(activity_id);
  return sessions.empty() ? 0 : sessions[0]->id;
}

const char* TicketStatusText(TicketStatus s) {
  switch (s) {
    case TicketStatus::kIssued: return "待使用";
    case TicketStatus::kUsed: return "已使用";
    case TicketStatus::kRefunding: return "退款中";
    case TicketStatus::kRefunded: return "已退款";
    case TicketStatus::kAbsent: return "缺席";
    case TicketStatus::kCancelled: return "已取消";
  }
  return "";
}

COLORREF TicketStatusColor(TicketStatus s) {
  switch (s) {
    case TicketStatus::kIssued: return kPrimary;
    case TicketStatus::kUsed: return kSuccess;
    case TicketStatus::kRefunding: return kWarning;
    case TicketStatus::kRefunded: return kMuted;
    case TicketStatus::kAbsent: return kDanger;
    case TicketStatus::kCancelled: return kMuted;
  }
  return kMuted;
}

}  // namespace

void DrawParticipantDiscover(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;

  c.Text(Rect(area.x, area.y, 400, 30), "发现活动", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 460, 22),
         "按关键词搜索活动名称、场馆或主办方；点击卡片查看场次与票种", 12,
         kMuted);

  Rect search(area.x, area.y + 62, 520, 38);
  ui.Input(search, 0, "搜索活动、场馆或主办方", state, 13);

  const char* categories[] = {"全部", "音乐会", "展览", "话剧", "亲子"};
  int x = area.x + 536;
  for (const char* name : categories) {
    int width = c.TextWidth(name, 13, true) + 28;
    Rect tab(x, area.y + 62, width, 38);
    bool active = state.Field(1).empty() || state.Field(1) == name ||
                  (state.Field(1) == "全部" && std::string(name) == "全部");
    if (std::string(name) == "全部" && state.Field(1).empty()) active = true;
    if (state.Field(1) == name) active = true;
    ui.Tab(tab, name, active ? state.Field(1) == name ||
                                  (state.Field(1).empty() &&
                                   std::string(name) == "全部")
                              : false,
           [&state, name]() {
             state.SetField(1, name);
             state.SetField(0, "");
           });
    x += width + 8;
  }

  std::string keyword = state.Field(0);
  std::string category = state.Field(1);
  if (category.empty()) category = "全部";
  auto activities = state.app.activity.Published();
  int drawn = 0;
  int card_w = 448;
  int card_h = 148;
  for (size_t i = 0; i < activities.size(); ++i) {
    Activity* activity = activities[i];
    if (category != "全部" && activity->category != category) continue;
    if (!keyword.empty() && activity->name.find(keyword) == std::string::npos &&
        activity->venue.find(keyword) == std::string::npos &&
        activity->organizer.find(keyword) == std::string::npos) {
      continue;
    }
    int col = drawn % 2;
    int row = drawn / 2;
    Rect card(area.x + col * (card_w + 16), area.y + 118 + row * (card_h + 16),
              card_w, card_h);
    if (card.Bottom() > area.Bottom()) break;
    ui.Card(card);
    DrawCover(c, Rect(card.x + 12, card.y + 12, 108, 124), activity->id,
              "");
    c.Text(Rect(card.x + 134, card.y + 16, 300, 24), activity->name, 15, kText,
           true);
    int session_id = FirstSessionOf(store, activity->id);
    Session* session = store.FindSession(session_id);
    c.Text(Rect(card.x + 134, card.y + 46, 300, 20),
           session == nullptr ? "待排期" : DateTimeOf(session->start_time), 12,
           kSubText);
    c.Text(Rect(card.x + 134, card.y + 68, 300, 20), activity->venue, 12,
           kMuted);
    c.Text(Rect(card.x + 134, card.y + 94, 160, 24),
           PriceRange(store, activity->id), 15, kAccent, true);
    ui.Badge(card.x + 300, card.y + 96, activity->category, kPrimary,
             kPrimaryLight, 11);
    Rect detail(card.x + 134, card.y + 118, 88, 24);
    c.Text(detail, "查看详情 ›", 12, kPrimary, true);
    ui.Hit(card, [&state, activity]() {
      state.activity_id = activity->id;
      state.session_id = FirstSessionOf(state.app.core.store, activity->id);
      state.view = ViewId::kParticipantDetail;
      state.focus = -1;
    });
    ++drawn;
  }

  if (drawn == 0) {
    c.Text(Rect(area.x, area.y + 200, area.w, 40), "没有找到符合条件的活动",
           15, kMuted, false, Align::kCenter);
  }
}

void DrawParticipantDetail(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  Activity* activity = store.FindActivity(state.activity_id);
  if (activity == nullptr) {
    c.Text(area, "活动不存在", 16, kMuted, false, Align::kCenter);
    return;
  }

  Rect back(area.x, area.y, 72, 28);
  c.Text(back, "‹ 返回", 13, kPrimary, true);
  ui.Hit(back, [&state]() {
    state.view = ViewId::kParticipantDiscover;
    state.focus = -1;
  });

  c.Text(Rect(area.x + 80, area.y, 520, 30), activity->name, 20, kText, true);
  ui.Badge(area.x + 80 + c.TextWidth(activity->name, 20, true) + 12,
           area.y + 6, ToChinese(activity->status), kSuccess, RGB(232, 248, 236),
           11);

  // 左侧：海报与信息
  Rect cover(area.x, area.y + 44, 300, 180);
  DrawCover(c, cover, activity->id, activity->category);
  c.Text(Rect(area.x, area.y + 236, 300, 22),
         activity->city + " · " + activity->venue, 13, kSubText, true);
  c.Text(Rect(area.x, area.y + 260, 300, 20), activity->address, 12, kMuted);
  c.Text(Rect(area.x, area.y + 286, 300, 20),
         "主办方：" + activity->organizer, 12, kMuted);
  c.Text(Rect(area.x, area.y + 308, 300, 20),
         "开售时间：" + DateTimeOf(activity->sale_start), 12, kMuted);
  ui.Paragraph(Rect(area.x, area.y + 336, 300, 70), activity->intro, 12,
               kSubText);

  // 右侧：场次与票种
  int right_x = area.x + 328;
  int right_w = area.w - 328;
  c.Text(Rect(right_x, area.y + 44, 200, 24), "选择场次", 14, kText, true);
  auto sessions = store.SessionsOf(activity->id);
  int sx = right_x;
  for (auto* session : sessions) {
    Rect tab(sx, area.y + 74, 150, 52);
    bool active = state.session_id == session->id;
    c.Round(tab, 8, active ? kPrimaryLight : kCard,
            active ? kPrimary : kBorder, active ? 2 : 1);
    c.Text(Rect(tab.x + 10, tab.y + 6, 130, 20), DateOf(session->start_time),
           12, active ? kPrimary : kSubText, active);
    c.Text(Rect(tab.x + 10, tab.y + 26, 130, 20), TimeOf(session->start_time) +
               " · " + ToChinese(session->status), 11,
           active ? kPrimary : kMuted);
    ui.Hit(tab, [&state, session]() {
      state.session_id = session->id;
      state.type_id = 0;
    });
    sx += 158;
    if (sx + 150 > area.x + area.w) break;
  }

  c.Text(Rect(right_x, area.y + 140, 300, 24),
         "票种与库存（同一证件同一场次限 1 张）", 14, kText, true);
  auto types = store.TicketTypesOf(state.session_id);
  int y = area.y + 170;
  for (auto* type : types) {
    state.app.inventory.RefreshStatus(type, state.app.core.clock.Now());
    Rect row(right_x, y, right_w, 52);
    bool selected = state.type_id == type->id;
    c.Round(row, 8, selected ? RGB(247, 250, 255) : kCard,
            selected ? kPrimary : kBorder, 1);
    c.Text(Rect(row.x + 12, row.y + 6, 240, 22), type->name, 14, kText, true);
    c.Text(Rect(row.x + 12, row.y + 28, 300, 18),
           "库存 " + IntToStr(type->Available()) + " 张 · 限购 " +
               IntToStr(type->limit_per_user) + " 张 · " + ToChinese(type->status),
           11, kMuted);
    c.Text(Rect(row.Right() - 150, row.y + 6, 90, 22), Money(type->price_cents),
           15, kAccent, true, Align::kRight);
    Rect pick(row.Right() - 106, row.y + 24, 92, 22);
    bool available = type->Available() > 0 && type->status ==
                                                 TicketTypeStatus::kOnSale;
    if (available) {
      c.Text(pick, selected ? "已选择" : "选择", 12,
             selected ? kPrimary : kSubText, true, Align::kRight);
      ui.Hit(row, [&state, type]() { state.type_id = type->id; });
    } else {
      c.Text(pick, "售罄 · 候补", 11, kWarning, true, Align::kRight);
      ui.Hit(row, [&state, type]() {
        Result r = state.app.waitlist.Join(state.user->id, type->id);
        state.Toast(r.message);
      });
    }
    y += 60;
  }

  // 下单面板
  Rect panel(area.x, area.y + 400, area.w, 216);
  ui.Card(panel);
  c.Text(Rect(panel.x + 24, panel.y + 16, 300, 24), "确认观演人与数量", 15,
         kText, true);

  c.Text(Rect(panel.x + 24, panel.y + 52, 80, 20), "观演人", 12, kSubText);
  Rect name_input(panel.x + 92, panel.y + 46, 160, 34);
  ui.Input(name_input, 2, "姓名", state, 13);

  c.Text(Rect(panel.x + 270, panel.y + 52, 96, 20), "证件后四位", 12, kSubText);
  Rect tail_input(panel.x + 366, panel.y + 46, 110, 34);
  ui.Input(tail_input, 3, "2318", state, 13);

  c.Text(Rect(panel.x + 496, panel.y + 52, 60, 20), "数量", 12, kSubText);
  Rect minus(panel.x + 542, panel.y + 46, 30, 34);
  c.Round(minus, 6, kCard, kBorder);
  c.Text(minus, "−", 16, kSubText, false, Align::kCenter);
  ui.Hit(minus, [&state]() { state.quantity = std::max(1, state.quantity - 1); });
  Rect quantity(panel.x + 574, panel.y + 46, 42, 34);
  c.Round(quantity, 6, kCard, kBorder);
  c.Text(quantity, IntToStr(state.quantity), 14, kText, true, Align::kCenter);
  Rect plus(panel.x + 618, panel.y + 46, 30, 34);
  c.Round(plus, 6, kCard, kBorder);
  c.Text(plus, "+", 16, kSubText, false, Align::kCenter);
  ui.Hit(plus, [&state]() { state.quantity = std::min(4, state.quantity + 1); });

  TicketType* selected_type = store.FindTicketType(state.type_id);
  int64_t total = selected_type == nullptr
                        ? 0
                        : selected_type->price_cents * state.quantity;
  c.Text(Rect(panel.x + 24, panel.y + 104, 300, 30),
         "合计 " + Money(total), 20, kAccent, true);
  c.Text(Rect(panel.x + 24, panel.y + 140, 520, 20),
         "提交后锁定库存 15 分钟，超时未支付自动取消并释放库存", 11, kMuted);

  Rect submit(panel.Right() - 190, panel.y + 100, 166, 40);
  ui.Button(submit, "提交订单", [&state]() {
    Store& s = state.app.core.store;
    TicketType* type = s.FindTicketType(state.type_id);
    if (type == nullptr) {
      state.Toast("请先选择票种");
      return;
    }
    std::string name = state.Field(2).empty() ? "张伟" : state.Field(2);
    std::string base_tail = state.Field(3).empty() ? "2318" : state.Field(3);
    int base = StrToInt(base_tail, 0);
    std::vector<AttendeeInput> people;
    for (int i = 0; i < state.quantity; ++i) {
      AttendeeInput person;
      person.name = i == 0 ? name : name + IntToStr(i + 1);
      char tail[8];
      std::snprintf(tail, sizeof(tail), "%04d", (base + i) % 10000);
      person.id_tail = tail;
      people.push_back(person);
    }
    std::string request_no = "REQ-" + IntToStr(state.user->id) + "-" +
                             LlToStr(state.app.core.clock.Now()) + "-" +
                             IntToStr(state.type_id);
    OrderOutcome outcome = state.app.trade.CreateOrder(
        state.user->id, type->id, state.quantity, people, request_no);
    state.Toast(outcome.message);
    if (outcome.ok) {
      state.last_order_no = outcome.order->order_no;
      state.app.core.Persist();
    }
  });

  if (!state.last_order_no.empty()) {
    Rect pay(panel.Right() - 190, panel.y + 148, 166, 40);
    ui.Button(pay, "去支付（模拟）", [&state]() {
      Result result = state.app.trade.Pay(state.last_order_no);
      state.Toast(result.message);
      state.app.core.Persist();
      if (result.ok) {
        state.last_order_no.clear();
        state.view = ViewId::kParticipantTickets;
      }
    }, false);
  }
}

void DrawParticipantTickets(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  c.Text(Rect(area.x, area.y, 300, 30), "我的票夹", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 560, 22),
         "动态二维码每 30 秒刷新、有效期 60 秒；截图与转发无效", 12, kMuted);

  auto orders = state.app.trade.OrdersOfUser(state.user->id);
  std::vector<Ticket*> tickets;
  for (auto* order : orders) {
    for (auto* ticket : store.TicketsOfOrder(order->id)) tickets.push_back(ticket);
  }

  if (tickets.empty()) {
    c.Text(Rect(area.x, area.y + 120, area.w, 40),
           "还没有电子票，去“活动发现”看看正在售票的活动", 14, kMuted, false,
           Align::kCenter);
    return;
  }

  int drawn = 0;
  for (auto* ticket : tickets) {
    if (ticket->status == TicketStatus::kRefunded) continue;
    int col = drawn % 2;
    int row = drawn / 2;
    Rect card(area.x + col * 464, area.y + 70 + row * 280, 448, 264);
    if (card.Bottom() > area.Bottom()) break;
    ui.Card(card);

    const Session* session = store.FindSession(ticket->session_id);
    const TicketType* type = store.FindTicketType(ticket->ticket_type_id);
    const Activity* activity = session == nullptr
                                   ? nullptr
                                   : store.FindActivity(session->activity_id);
    c.Text(Rect(card.x + 16, card.y + 14, 260, 24),
           activity == nullptr ? "活动" : activity->name, 14, kText, true);
    c.Text(Rect(card.x + 16, card.y + 40, 300, 20),
           session == nullptr ? "" : DateTimeOf(session->start_time), 11,
           kSubText);
    ui.Badge(card.Right() - 80, card.y + 14,
             TicketStatusText(ticket->status),
             TicketStatusColor(ticket->status),
             RGB(240, 243, 248), 11);
    c.Text(Rect(card.x + 16, card.y + 62, 200, 20),
           type == nullptr ? "" : type->name, 12, kSubText);
    c.Text(Rect(card.x + 16, card.y + 84, 220, 20), "票号 " + ticket->ticket_no,
           11, kMuted);

    if (ticket->status == TicketStatus::kIssued) {
      Rect qr(card.x + 16, card.y + 110, 116, 116);
      c.Round(qr, 6, kCard, kBorder);
      ui.QrCode(qr, ticket->qr_token);
      c.Text(Rect(card.x + 146, card.y + 108, 290, 20), "入场二维码", 12, kText,
             true);
      c.Text(Rect(card.x + 146, card.y + 130, 290, 40),
             "有效期 60 秒，过期请刷新；检票时需核对证件后四位 " +
                 ticket->id_tail,
             11, kMuted);
      Rect refresh(card.x + 146, card.y + 176, 88, 28);
      c.Round(refresh, 6, kPrimaryLight);
      c.Text(refresh, "刷新二维码", 11, kPrimary, true, Align::kCenter);
      ui.Hit(refresh, [&state, ticket]() {
        state.app.trade.RefreshQr(ticket->ticket_no);
        state.Toast("二维码已刷新");
      });
      Rect refund(card.x + 242, card.y + 176, 76, 28);
      c.Round(refund, 6, kCard, kBorder);
      c.Text(refund, "申请退票", 11, kSubText, false, Align::kCenter);
      ui.Hit(refund, [&state, ticket]() {
        Result r = state.app.refund.Request(ticket->ticket_no, state.user->id,
                                            "用户申请退票");
        if (!r.ok) {
          state.Toast(r.message);
          return;
        }
        Refund* latest = state.app.core.store.refunds.empty()
                             ? nullptr
                             : &state.app.core.store.refunds.back();
        if (latest != nullptr) {
          Result done = state.app.refund.Execute(latest->refund_no);
          state.Toast(done.message);
        }
      });
    } else {
      c.Text(Rect(card.x + 16, card.y + 116, 400, 22),
             ticket->used_at == 0
                 ? "该票当前不可入场"
                 : "签到时间 " + DateTimeOf(ticket->used_at),
             12, kSubText);
      if (!ticket->review_by.empty()) {
        c.Text(Rect(card.x + 16, card.y + 140, 400, 22),
               "人工复核：" + ticket->review_reason, 11, kMuted);
      }
    }
    ++drawn;
  }
}

void DrawParticipantOrders(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  c.Text(Rect(area.x, area.y, 300, 30), "订单与候补", 20, kText, true);

  c.Text(Rect(area.x, area.y + 44, 300, 22), "我的订单", 14, kText, true);
  std::vector<Column> columns = {
      {"订单号", 170, Align::kLeft, 0}, {"活动", 220, Align::kLeft, 1},
      {"场次", 150, Align::kLeft, 2},   {"金额", 100, Align::kRight, 3},
      {"状态", 100, Align::kCenter, 4}, {"创建时间", 160, Align::kLeft, 5}};
  std::vector<std::vector<std::string>> rows;
  std::vector<std::function<void()>> actions;
  for (auto* order : state.app.trade.OrdersOfUser(state.user->id)) {
    const Activity* activity = store.FindActivity(order->activity_id);
    const Session* session = store.FindSession(order->session_id);
    rows.push_back({order->order_no,
                    activity == nullptr ? "" : activity->name,
                    session == nullptr ? "" : DateTimeOf(session->start_time),
                    Money(order->amount_cents),
                    ToChinese(order->status),
                    DateTimeOf(order->created_at)});
    std::string order_no = order->order_no;
    actions.push_back([&state, order_no]() {
      Result r = state.app.trade.Pay(order_no);
      state.Toast(r.message);
    });
  }
  if (rows.empty()) {
    c.Text(Rect(area.x, area.y + 76, 400, 30), "暂无订单", 13, kMuted);
  } else {
    ui.Table(Rect(area.x, area.y + 72, area.w, 200), columns, rows, actions);
  }

  int wait_y = area.y + 300;
  c.Text(Rect(area.x, wait_y, 300, 22), "我的候补", 14, kText, true);
  c.Text(Rect(area.x + 120, wait_y + 2, 460, 20),
         "同一“场次+票种”只能有 1 条有效候补，最多同时 3 条", 11, kMuted);

  std::vector<Column> wcols = {
      {"票种", 160, Align::kLeft, 0}, {"场次", 170, Align::kLeft, 1},
      {"排队位置", 100, Align::kCenter, 2}, {"加入时间", 160, Align::kLeft, 3},
      {"状态", 100, Align::kCenter, 4}, {"操作", 120, Align::kCenter, 5}};
  std::vector<std::vector<std::string>> wrows;
  std::vector<std::function<void()>> wactions;
  for (auto* entry : state.app.waitlist.OfUser(state.user->id)) {
    const TicketType* type = store.FindTicketType(entry->ticket_type_id);
    const Session* session = store.FindSession(entry->session_id);
    std::string position = entry->status == WaitlistStatus::kWaiting
                               ? "第 " + IntToStr(
                                     state.app.waitlist.QueuePosition(
                                         entry->id)) + " 位"
                               : "-";
    wrows.push_back({type == nullptr ? "" : type->name,
                     session == nullptr ? "" : DateTimeOf(session->start_time),
                     position, DateTimeOf(entry->joined_at),
                     ToChinese(entry->status),
                     entry->status == WaitlistStatus::kWaiting ? "取消候补" : "-"});
    int id = entry->id;
    wactions.push_back([&state, id]() {
      Result r = state.app.waitlist.Cancel(id, state.user->id);
      state.Toast(r.message);
    });
  }
  if (wrows.empty()) {
    c.Text(Rect(area.x, wait_y + 32, 400, 30), "暂无候补记录", 13, kMuted);
  } else {
    ui.Table(Rect(area.x, wait_y + 32, area.w, 180), wcols, wrows, wactions);
  }
}

}  // namespace ui
}  // namespace ticket

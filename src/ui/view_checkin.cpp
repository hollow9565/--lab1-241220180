// Copyright 2026 朱旭. All rights reserved.
// 检票端：扫码核验、人工复核与签到统计。

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "src/domain/text_util.h"
#include "src/ui/view.h"

namespace ticket {
namespace ui {

void DrawCheckerVerify(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;

  c.Text(Rect(area.x, area.y, 400, 30), "扫码核验", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 620, 22),
         "签到窗口：场次开始前 2 小时至开始后 1 小时；二维码 60 秒有效、"
         "一次性使用",
         12, kMuted);

  Rect panel(area.x, area.y + 70, 520, 420);
  ui.Card(panel);
  c.Text(Rect(panel.x + 24, panel.y + 18, 300, 24), "核验票券", 15, kText,
         true);

  c.Text(Rect(panel.x + 24, panel.y + 54, 100, 20), "票号 / 二维码", 12,
         kSubText);
  Rect ticket_input(panel.x + 24, panel.y + 76, 472, 40);
  ui.Input(ticket_input, 0, "扫码或手动输入票号", state, 13);

  c.Text(Rect(panel.x + 24, panel.y + 128, 100, 20), "证件后四位", 12,
         kSubText);
  Rect tail_input(panel.x + 24, panel.y + 150, 220, 40);
  ui.Input(tail_input, 1, "例如 2318", state, 14);

  Rect verify(panel.x + 24, panel.y + 210, 220, 42);
  ui.Button(verify, "核验并签到", [&state]() {
    Store& s = state.app.core.store;
    std::string code = state.Field(0);
    if (code.empty()) {
      state.checkin_ok = false;
      state.checkin_message = "请输入票号或扫描二维码";
      return;
    }
    CheckinOutcome outcome = state.app.checkin.Verify(
        code, state.Field(1), state.user->id, state.user->current_role);
    state.checkin_ok = outcome.ok;
    state.checkin_message = outcome.message;
    if (outcome.ticket != nullptr) {
      state.checkin_ticket = outcome.ticket->ticket_no;
    }
    state.Toast(outcome.ok ? "核验通过" : "核验未通过");
  });

  Rect simulate(panel.x + 256, panel.y + 210, 240, 42);
  ui.GhostButton(simulate, "模拟扫码（取最新有效票）", [&state]() {
    Store& s = state.app.core.store;
    for (auto it = s.tickets.rbegin(); it != s.tickets.rend(); ++it) {
      if (it->status == TicketStatus::kIssued) {
        state.SetField(0, it->qr_token);
        state.SetField(1, it->id_tail);
        state.app.trade.RefreshQr(it->ticket_no);
        state.SetField(0, it->qr_token);
        state.Toast("已填入最新有效票，可点击核验");
        return;
      }
    }
    state.Toast("当前没有可核验的票");
  });

  Rect result(panel.x + 24, panel.y + 272, 472, 124);
  COLORREF result_bg = state.checkin_message.empty()
                           ? RGB(247, 249, 252)
                           : (state.checkin_ok ? RGB(232, 248, 236)
                                               : RGB(255, 236, 236));
  c.Round(result, 10, result_bg);
  if (state.checkin_message.empty()) {
    c.Text(result, "等待核验……", 13, kMuted, false, Align::kCenter);
  } else {
    c.Text(Rect(result.x + 16, result.y + 14, 300, 24),
           state.checkin_ok ? "核验通过" : "核验未通过", 16,
           state.checkin_ok ? kSuccess : kDanger, true);
    c.Text(Rect(result.x + 16, result.y + 44, 440, 60),
           state.checkin_message, 12, kSubText);
    if (!state.checkin_ticket.empty()) {
      c.Text(Rect(result.x + 16, result.y + 92, 440, 20),
             "票号 " + state.checkin_ticket, 11, kMuted);
    }
  }

  // 右侧统计
  Rect stats(area.x + 540, area.y + 70, area.w - 540, 420);
  ui.Card(stats);
  c.Text(Rect(stats.x + 20, stats.y + 18, 300, 24), "现场进度", 15, kText,
         true);
  int issued = 0;
  int used = 0;
  for (const auto& t : store.tickets) {
    if (t.status == TicketStatus::kIssued || t.status == TicketStatus::kUsed ||
        t.status == TicketStatus::kAbsent) {
      ++issued;
    }
    if (t.status == TicketStatus::kUsed) ++used;
  }
  c.Text(Rect(stats.x + 20, stats.y + 54, 200, 40), IntToStr(used), 30,
         kSuccess, true);
  c.Text(Rect(stats.x + 20, stats.y + 96, 200, 20),
         "已签到 / 有效票 " + IntToStr(issued), 12, kSubText);
  double rate = issued == 0 ? 0.0 : static_cast<double>(used) / issued;
  ui.Progress(Rect(stats.x + 20, stats.y + 126, stats.w - 40, 8), rate,
              kSuccess);
  c.Text(Rect(stats.x + 20, stats.y + 142, stats.w - 40, 20),
         "签到率 " + LlToStr(static_cast<int64_t>(rate * 100)) + "%", 11,
         kMuted);

  c.Text(Rect(stats.x + 20, stats.y + 180, 300, 22), "最近签到记录", 13, kText,
         true);
  int y = stats.y + 210;
  int shown = 0;
  for (auto it = store.checkins.rbegin();
       it != store.checkins.rend() && shown < 4; ++it, ++shown) {
    c.Text(Rect(stats.x + 20, y, 260, 18), it->ticket_no, 11, kSubText);
    c.Text(Rect(stats.x + 20, y + 18, 260, 18),
           DateTimeOf(it->checkin_time) + " · " + ToChinese(it->method), 10,
           kMuted);
    y += 44;
  }
  if (shown == 0) {
    c.Text(Rect(stats.x + 20, stats.y + 210, 300, 20), "暂无记录", 11, kMuted);
  }
}

}  // namespace ui
}  // namespace ticket

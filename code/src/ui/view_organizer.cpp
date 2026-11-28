// Copyright 2026 朱旭. All rights reserved.
// 组织者端：活动管理、新建活动、统计报表与名单导出。

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "src/domain/text_util.h"
#include "src/ui/view.h"

namespace ticket {
namespace ui {
namespace {

COLORREF ActivityColor(ActivityStatus status) {
  switch (status) {
    case ActivityStatus::kDraft: return kMuted;
    case ActivityStatus::kPending: return kPrimary;
    case ActivityStatus::kApproved: return kSuccess;
    case ActivityStatus::kRejected: return kDanger;
    case ActivityStatus::kPublished: return kSuccess;
    case ActivityStatus::kOffline: return kWarning;
    case ActivityStatus::kEnded: return kMuted;
    case ActivityStatus::kCancelled: return kDanger;
  }
  return kMuted;
}

COLORREF ActivityBadgeBg(ActivityStatus status) {
  switch (status) {
    case ActivityStatus::kPending: return kPrimaryLight;
    case ActivityStatus::kApproved:
    case ActivityStatus::kPublished: return RGB(232, 248, 236);
    case ActivityStatus::kRejected:
    case ActivityStatus::kCancelled: return RGB(255, 236, 236);
    case ActivityStatus::kOffline: return RGB(255, 243, 230);
    default: return RGB(240, 243, 248);
  }
}

void SmallButton(Ui& ui, Canvas& c, const Rect& r, const std::string& label,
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

void DrawOrganizerActivities(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  c.Text(Rect(area.x, area.y, 400, 30), "活动管理", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 560, 22),
         "草稿 → 待审核 → 审核通过 → 已发布；发布后的核心字段变更需重新审核",
         12, kMuted);

  Rect create(area.Right() - 120, area.y, 120, 34);
  ui.Button(create, "＋ 新建活动", [&state]() {
    state.view = ViewId::kOrganizerCreate;
    state.SetField(0, "城市之光 · 新年音乐会");
    state.SetField(1, "新年音乐会，曲目包含《春之声圆舞曲》与《蓝色多瑙河》。");
    state.SetField(2, DateTimeOf(state.app.core.clock.Now() + 86400));
    state.SetField(3, "300");
    state.SetField(4, "180");
    state.SetField(5, "300");
    state.SetField(6, DateTimeOf(state.app.core.clock.Now() + 7 * 86400));
    state.Toast("已填入示例内容，可直接修改");
  });

  auto activities = state.app.activity.ByOrganizer(state.user->id);
  int y = area.y + 70;
  for (auto* activity : activities) {
    Rect row(area.x, y, area.w, 96);
    ui.Card(row);
    c.Text(Rect(row.x + 16, row.y + 12, 380, 24), activity->name, 15, kText,
           true);
    ui.Badge(row.x + 16 + c.TextWidth(activity->name, 15, true) + 10,
             row.y + 15, ToChinese(activity->status),
             ActivityColor(activity->status),
             ActivityBadgeBg(activity->status), 11);
    c.Text(Rect(row.x + 16, row.y + 40, 420, 20),
           activity->code + " · " + activity->venue + " · " +
               activity->category,
           11, kMuted);
    auto sessions = store.SessionsOf(activity->id);
    auto types = store.TicketTypesOfActivity(activity->id);
    int capacity = 0;
    int sold = 0;
    for (auto* s : sessions) capacity += s->capacity;
    for (auto* t : types) sold += t->stock_sold;
    c.Text(Rect(row.x + 16, row.y + 62, 420, 20),
           "场次 " + IntToStr(static_cast<int>(sessions.size())) + " · 票种 " +
               IntToStr(static_cast<int>(types.size())) + " · 售票 " +
               IntToStr(sold) + " / " + IntToStr(capacity),
           11, kSubText);
    if (!activity->reject_reason.empty()) {
      c.Text(Rect(row.x + 470, row.y + 12, 300, 20),
             "驳回原因：" + activity->reject_reason, 11, kDanger);
    }

    int bx = row.Right() - 250;
    if (activity->status == ActivityStatus::kDraft ||
        activity->status == ActivityStatus::kRejected) {
      int id = activity->id;
      SmallButton(ui, c, Rect(bx, row.y + 34, 96, 28), "提交审核", [&state, id]() {
        Result r = state.app.activity.SubmitAudit(id, state.user->id);
        state.Toast(r.message);
      }, true);
      bx += 104;
    } else if (activity->status == ActivityStatus::kApproved) {
      int id = activity->id;
      SmallButton(ui, c, Rect(bx, row.y + 34, 96, 28), "发布", [&state, id]() {
        Result r = state.app.activity.Publish(id, state.user->id);
        state.Toast(r.message);
      }, true);
      bx += 104;
    } else if (activity->status == ActivityStatus::kPublished) {
      int id = activity->id;
      SmallButton(ui, c, Rect(bx, row.y + 34, 96, 28), "取消活动",
                  [&state, id]() {
                    Result r = state.app.refund.CancelActivity(
                        id, state.user->id, "组织者申请取消", false);
                    state.Toast(r.message);
                  }, false);
      bx += 104;
    }
    int id = activity->id;
    SmallButton(ui, c, Rect(bx, row.y + 34, 96, 28), "名单与统计",
                [&state, id]() {
                  state.activity_id = id;
                  state.view = ViewId::kOrganizerStats;
                }, false);
    y += 106;
  }

  if (activities.empty()) {
    c.Text(Rect(area.x, area.y + 200, area.w, 40), "还没有活动，点击右上角新建",
           14, kMuted, false, Align::kCenter);
  }
}

void DrawOrganizerCreate(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  c.Text(Rect(area.x, area.y, 400, 30), "新建活动", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 620, 22),
         "填写基本信息 → 自动创建 1 个场次与 1 个票种 → 提交审核", 12, kMuted);

  Rect form(area.x, area.y + 66, 620, 520);
  ui.Card(form);

  auto label = [&c](int x, int y, const char* text) {
    c.Text(Rect(x, y, 120, 20), text, 12, kSubText);
  };
  label(form.x + 24, form.y + 20, "活动名称");
  ui.Input(Rect(form.x + 24, form.y + 42, 560, 38), 0,
           "2—60 个字符", state, 14);
  label(form.x + 24, form.y + 92, "活动介绍");
  ui.Input(Rect(form.x + 24, form.y + 114, 560, 38), 1,
           "20—5000 个字符", state, 13);
  label(form.x + 24, form.y + 164, "开售时间");
  ui.Input(Rect(form.x + 24, form.y + 186, 260, 38), 2,
           "2026-12-01 10:00", state, 14);
  label(form.x + 320, form.y + 164, "场次开始时间");
  ui.Input(Rect(form.x + 320, form.y + 186, 264, 38), 6,
           "2026-12-20 19:30", state, 14);
  label(form.x + 24, form.y + 236, "场次容量");
  ui.Input(Rect(form.x + 24, form.y + 258, 160, 38), 3, "300", state, 14);
  label(form.x + 210, form.y + 236, "票价（元）");
  ui.Input(Rect(form.x + 210, form.y + 258, 160, 38), 4, "180", state, 14);
  label(form.x + 396, form.y + 236, "票种库存");
  ui.Input(Rect(form.x + 396, form.y + 258, 160, 38), 5, "300", state, 14);

  c.Text(Rect(form.x + 24, form.y + 312, 560, 40),
         "校验规则：票种库存之和不得超过场次总容量；票价保留两位小数；"
         "提交审核前必须有封面海报。",
         12, kMuted);

  Rect submit(form.x + 24, form.y + 366, 200, 42);
  ui.Button(submit, "创建并提交审核", [&state]() {
    ActivityDraft draft;
    draft.name = state.Field(0);
    draft.intro = state.Field(1);
    draft.category = "音乐会";
    draft.city = "上海";
    draft.venue = "上海大剧院";
    draft.address = "上海市黄浦区人民大道 300 号";
    draft.organizer = "上海爱乐文化";
    draft.contact = "李娜";
    draft.phone = "13900000002";
    draft.organizer_id = state.user->id;
    draft.sale_start = ParseDateTime(state.Field(2));
    draft.poster_uploaded = true;
    int activity_id = 0;
    Result created = state.app.activity.Create(draft, &activity_id);
    if (!created.ok) {
      state.Toast(created.message);
      return;
    }
    int64_t session_time = ParseDateTime(state.Field(6));
    int session_id = 0;
    Result added = state.app.activity.AddSession(
        activity_id, session_time, StrToInt(state.Field(3), 300), &session_id);
    if (!added.ok) {
      state.Toast(added.message);
      return;
    }
    int64_t price = static_cast<int64_t>(
        std::atof(state.Field(4).c_str()) * 100.0);
    Result type_result = state.app.activity.AddTicketType(
        session_id, "普通票", price, StrToInt(state.Field(5), 300), true,
        nullptr);
    if (!type_result.ok) {
      state.Toast(type_result.message);
      return;
    }
    Result submitted = state.app.activity.SubmitAudit(activity_id,
                                                      state.user->id);
    state.Toast(submitted.ok ? "活动已创建并提交审核"
                             : submitted.message);
    if (submitted.ok) {
      state.activity_id = activity_id;
      state.view = ViewId::kOrganizerActivities;
    }
  });

  Rect tip(form.x + 24, form.y + 424, 560, 70);
  c.Round(tip, 8, RGB(247, 250, 255));
  c.Text(Rect(tip.x + 12, tip.y + 8, 540, 20), "提示", 12, kPrimary, true);
  ui.Paragraph(Rect(tip.x + 12, tip.y + 30, 536, 40),
               "发布后新增场次或票种属于重大变更，需要重新提交审核；"
               "审核期间不得修改核心字段。",
               11, kSubText);
}

void DrawOrganizerStats(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  Store& store = state.app.core.store;
  Activity* activity = store.FindActivity(state.activity_id);
  if (activity == nullptr) {
    c.Text(Rect(area.x, area.y, 400, 30), "名单与统计", 20, kText, true);
    c.Text(Rect(area.x, area.y + 60, 500, 30),
           "请先在活动管理中选择一个活动", 14, kMuted);
    return;
  }

  c.Text(Rect(area.x, area.y, 500, 30), "名单与统计", 20, kText, true);
  c.Text(Rect(area.x, area.y + 32, 700, 22),
         activity->name + " · " + activity->code, 12, kMuted);

  Rect export_button(area.Right() - 140, area.y, 140, 34);
  ui.Button(export_button, "导出名单 CSV", [&state]() {
    std::string error;
    bool ok = state.app.report.ExportCsv(
        state.activity_id, "data\\export_list.csv", &error);
    state.Toast(ok ? ("导出成功：" + error) : error);
  }, false, 13);

  ActivityStats stats = state.app.report.OfActivity(activity->id);
  struct Card {
    const char* label;
    std::string value;
    COLORREF color;
  };
  Card cards[4] = {
      {"售票数", IntToStr(stats.valid_tickets), kText},
      {"签到数", IntToStr(stats.used), kSuccess},
      {"有效签到率", LlToStr(static_cast<int64_t>(stats.checkin_rate)) + "%",
       kPrimary},
      {"收入", Money(stats.revenue_cents), kAccent},
  };
  int card_w = (area.w - 36) / 4;
  for (int i = 0; i < 4; ++i) {
    Rect card(area.x + i * (card_w + 12), area.y + 70, card_w, 92);
    ui.Card(card);
    c.Fill(Rect(card.x, card.y, 4, card.h), cards[i].color);
    c.Text(Rect(card.x + 18, card.y + 16, card_w - 30, 20), cards[i].label, 12,
           kSubText);
    c.Text(Rect(card.x + 18, card.y + 40, card_w - 30, 34), cards[i].value, 22,
           cards[i].color, true);
  }

  c.Text(Rect(area.x, area.y + 180, 300, 22), "按场次统计", 14, kText, true);
  std::vector<Column> columns = {
      {"场次", 240, Align::kLeft, 0}, {"状态", 110, Align::kCenter, 1},
      {"容量", 90, Align::kRight, 2}, {"售出", 90, Align::kRight, 3},
      {"签到", 90, Align::kRight, 4}, {"签到率", 100, Align::kRight, 5}};
  std::vector<std::vector<std::string>> rows;
  for (auto* session : store.SessionsOf(activity->id)) {
    ActivityStats s = state.app.report.OfSession(session->id);
    int sold = 0;
    for (auto* type : store.TicketTypesOf(session->id)) sold += type->stock_sold;
    char rate[32];
    std::snprintf(rate, sizeof(rate), "%.1f%%", s.checkin_rate);
    rows.push_back({DateTimeOf(session->start_time),
                    ToChinese(session->status), IntToStr(session->capacity),
                    IntToStr(sold), IntToStr(s.used), rate});
  }
  ui.Table(Rect(area.x, area.y + 208, area.w, 240), columns, rows);

  Rect note(area.x, area.y + 470, area.w, 110);
  c.Round(note, 10, RGB(247, 250, 255));
  c.Text(Rect(note.x + 16, note.y + 12, 300, 20), "统计口径", 12, kPrimary,
         true);
  ui.Paragraph(Rect(note.x + 16, note.y + 36, note.w - 32, 64),
               "有效签到率 = 已签到票数 ÷ 有效票数（已出票且未退款、未取消）；"
               "免费票计入，缺席票计入分母但不计入分子，候补不计入。"
               "导出文件为 CSV，带活动名称、组织者、导出时间与导出编号水印。",
               11, kSubText);
}

}  // namespace ui
}  // namespace ticket

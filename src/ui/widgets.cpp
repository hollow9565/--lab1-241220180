// Copyright 2026 朱旭. All rights reserved.
// 立即模式控件：绘制的同时登记命中区域，点击由主窗口统一分发。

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

int HitIndex(const std::vector<HitArea>& hits, int x, int y) {
  for (int i = static_cast<int>(hits.size()) - 1; i >= 0; --i) {
    if (hits[i].rect.Contains(x, y)) return i;
  }
  return -1;
}

}  // namespace

COLORREF StatusColor(int code) {
  switch (code) {
    case 0: return kMuted;
    case 1: return kPrimary;
    case 2: return kSuccess;
    case 3: return kDanger;
    case 4: return kSuccess;
    case 5: return kMuted;
    case 6: return kWarning;
    case 7: return kDanger;
    default: return kSubText;
  }
}

// ---------- AppState ----------
AppState::AppState() : app("data") { app.Init(); }

void AppState::Toast(const std::string& text) {
  toast = text;
  toast_until = GetTickCount64() + 4200;
}

void AppState::GoHome() {
  if (user == nullptr) {
    view = ViewId::kLogin;
    return;
  }
  switch (user->current_role) {
    case Role::kParticipant:
      view = ViewId::kParticipantDiscover;
      break;
    case Role::kOrganizer:
      view = ViewId::kOrganizerActivities;
      break;
    case Role::kChecker:
      view = ViewId::kCheckerVerify;
      break;
    case Role::kAdmin:
      view = ViewId::kAdminAudit;
      break;
  }
}

// ---------- Ui ----------
Ui::Ui(Canvas& canvas, std::vector<HitArea>& hits, int mouse_x, int mouse_y)
    : canvas_(canvas), hits_(hits), mx_(mouse_x), my_(mouse_y) {}

void Ui::Hit(const Rect& r, std::function<void()> action) {
  hits_.push_back(HitArea{r, action});
}

bool Ui::Hovered(const Rect& r) const { return r.Contains(mx_, my_); }

void Ui::Card(const Rect& r, bool shadow) {
  if (shadow) {
    canvas_.Shadow(r, kRadius);
  } else {
    canvas_.RoundFill(r, kRadius, kCard);
  }
}

void Ui::Button(const Rect& r, const std::string& label,
                std::function<void()> action, bool primary, int font_size) {
  bool hover = Hovered(r);
  COLORREF fill = primary ? (hover ? kPrimaryDark : kPrimary) : kPrimaryLight;
  COLORREF text = primary ? RGB(255, 255, 255) : kPrimary;
  canvas_.RoundFill(r, 8, fill);
  canvas_.Text(r, label, font_size, text, true, Align::kCenter);
  Hit(r, std::move(action));
}

void Ui::GhostButton(const Rect& r, const std::string& label,
                     std::function<void()> action) {
  bool hover = Hovered(r);
  canvas_.Round(r, 8, hover ? RGB(247, 249, 252) : kCard, kBorder);
  canvas_.Text(r, label, 13, kSubText, false, Align::kCenter);
  Hit(r, std::move(action));
}

void Ui::Tab(const Rect& r, const std::string& label, bool active,
             std::function<void()> action) {
  if (active) {
    canvas_.RoundFill(r, 8, kPrimaryLight);
    canvas_.Text(r, label, 13, kPrimary, true, Align::kCenter);
  } else {
    canvas_.Text(r, label, 13, kSubText, false, Align::kCenter);
  }
  Hit(r, std::move(action));
}

int Ui::BadgeWidth(const std::string& text, int font_size) const {
  return canvas_.TextWidth(text, font_size, true) + 16;
}

void Ui::Badge(int x, int y, const std::string& text, COLORREF fg,
               COLORREF bg, int font_size) {
  int width = BadgeWidth(text, font_size);
  Rect r(x, y, width, 22);
  canvas_.RoundFill(r, 11, bg);
  canvas_.Text(r, text, font_size, fg, true, Align::kCenter);
}

void Ui::Input(const Rect& r, int field_index, const std::string& placeholder,
               AppState& state, int font_size) {
  bool focus = state.focus == field_index;
  canvas_.Round(r, 8, kCard, focus ? kPrimary : kBorder, focus ? 2 : 1);
  std::string value = state.Field(field_index);
  if (value.empty()) {
    canvas_.Text(r.Inset(12, 0, 12, 0), placeholder, font_size, kMuted);
  } else {
    canvas_.Text(r.Inset(12, 0, 12, 0), value, font_size, kText);
  }
  if (focus) {
    int width = value.empty()
                    ? 0
                    : canvas_.TextWidth(value, font_size, false);
    int caret_x = r.x + 12 + width;
    canvas_.Line(caret_x, r.y + 8, caret_x, r.Bottom() - 8, kPrimary, 1);
  }
  Hit(r, [&state, field_index]() { state.focus = field_index; });
}

void Ui::Label(const Rect& r, const std::string& text, int size,
               COLORREF color, bool bold, Align align, VAlign valign) {
  canvas_.Text(r, text, size, color, bold, align, valign);
}

void Ui::Divider(int x1, int y, int x2) {
  canvas_.Line(x1, y, x2, y, kBorder, 1);
}

void Ui::Progress(const Rect& r, double ratio, COLORREF color) {
  canvas_.RoundFill(r, r.h / 2, RGB(235, 238, 245));
  int width = static_cast<int>(r.w * std::max(0.0, std::min(1.0, ratio)));
  if (width > 0) {
    canvas_.RoundFill(Rect(r.x, r.y, width, r.h), r.h / 2, color);
  }
}

int Ui::Table(const Rect& area, const std::vector<Column>& columns,
              const std::vector<std::vector<std::string>>& rows,
              const std::vector<std::function<void()>>& row_actions,
              int row_height) {
  int y = area.y;
  canvas_.RoundFill(Rect(area.x, y, area.w, 34), 6, RGB(242, 245, 250));
  int x = area.x;
  for (const auto& col : columns) {
    Rect cell(x, y, col.width, 34);
    canvas_.Text(cell.Inset(12, 0, 12, 0), col.title, 12, kSubText, true,
                 col.align);
    x += col.width;
  }
  y += 34;
  for (size_t i = 0; i < rows.size(); ++i) {
    if (i % 2 == 1) {
      canvas_.Fill(Rect(area.x, y, area.w, row_height), RGB(250, 251, 253));
    }
    x = area.x;
    for (size_t c = 0; c < columns.size(); ++c) {
      const Column& col = columns[c];
      std::string text = c < rows[i].size() ? rows[i][c] : "";
      Rect cell(x, y, col.width, row_height);
      canvas_.Text(cell.Inset(12, 0, 12, 0), text, 13, kText, false, col.align);
      x += col.width;
    }
    canvas_.Line(area.x, y + row_height, area.Right(), y + row_height,
                 RGB(237, 241, 247), 1);
    if (i < row_actions.size() && row_actions[i]) {
      Rect row(area.x, y, area.w, row_height);
      Hit(row, row_actions[i]);
    }
    y += row_height;
  }
  canvas_.RoundStroke(Rect(area.x, area.y, area.w, y - area.y), 8, kBorder);
  return y;
}

void Ui::QrCode(const Rect& r, const std::string& token) {
  const int modules = 21;
  int cell = std::min(r.w, r.h) / modules;
  int ox = r.x + (r.w - cell * modules) / 2;
  int oy = r.y + (r.h - cell * modules) / 2;
  canvas_.Fill(Rect(ox, oy, cell * modules, cell * modules), RGB(255, 255, 255));
  uint32_t hash = 2166136261u;
  for (char c : token) {
    hash ^= static_cast<unsigned char>(c);
    hash *= 16777619u;
  }
  auto is_finder = [](int row, int col) {
    return (row < 7 && col < 7) || (row < 7 && col >= 14) ||
           (row >= 14 && col < 7);
  };
  for (int row = 0; row < modules; ++row) {
    for (int col = 0; col < modules; ++col) {
      bool dark = false;
      if (is_finder(row, col)) {
        int local_row = row < 7 ? row : row - 14;
        int local_col = col < 7 ? col : col - 14;
        bool border = (local_row == 0 || local_row == 6 ||
                       local_col == 0 || local_col == 6);
        bool center = (local_row >= 2 && local_row <= 4 &&
                       local_col >= 2 && local_col <= 4);
        dark = border || center;
      } else {
        hash = hash * 1664525u + 1013904223u;
        dark = (hash >> 24) % 100 < 46;
      }
      if (dark) {
        canvas_.Fill(Rect(ox + col * cell, oy + row * cell, cell, cell),
                     RGB(17, 24, 39));
      }
    }
  }
}

}  // namespace ui
}  // namespace ticket

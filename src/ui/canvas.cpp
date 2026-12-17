// Copyright 2026 朱旭. All rights reserved.

#include "src/ui/canvas.h"

#include <algorithm>
#include <string>
#include "src/domain/text_util.h"
#include "src/ui/theme.h"

namespace ticket {
namespace ui {
namespace {

COLORREF Blend(COLORREF a, COLORREF b, int percent_b) {
  int r = (GetRValue(a) * (100 - percent_b) + GetRValue(b) * percent_b) / 100;
  int g = (GetGValue(a) * (100 - percent_b) + GetGValue(b) * percent_b) / 100;
  int bl = (GetBValue(a) * (100 - percent_b) + GetBValue(b) * percent_b) / 100;
  return RGB(r, g, bl);
}

}  // namespace

Canvas::Canvas(HDC hdc, int width, int height)
    : dc_(hdc), width_(width), height_(height) {
  SetBkMode(dc_, TRANSPARENT);
}

Canvas::~Canvas() {
  for (auto& item : fonts_) DeleteObject(item.second);
  for (auto& item : brushes_) DeleteObject(item.second);
}

HFONT Canvas::Font(int size, bool bold) {
  int key = size * 2 + (bold ? 1 : 0);
  auto it = fonts_.find(key);
  if (it != fonts_.end()) return it->second;
  HFONT font = CreateFontW(
      -size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
      CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei");
  fonts_[key] = font;
  return font;
}

HBRUSH Canvas::Brush(COLORREF color) {
  unsigned key = static_cast<unsigned>(color);
  auto it = brushes_.find(key);
  if (it != brushes_.end()) return it->second;
  HBRUSH brush = CreateSolidBrush(color);
  brushes_[key] = brush;
  return brush;
}

void Canvas::Fill(const Rect& r, COLORREF color) {
  RECT rc = {r.x, r.y, r.Right(), r.Bottom()};
  ::FillRect(dc_, &rc, Brush(color));
}

void Canvas::RoundFill(const Rect& r, int radius, COLORREF color) {
  HGDIOBJ old_brush = SelectObject(dc_, Brush(color));
  HGDIOBJ old_pen = SelectObject(dc_, GetStockObject(NULL_PEN));
  ::RoundRect(dc_, r.x, r.y, r.Right(), r.Bottom(), radius * 2, radius * 2);
  SelectObject(dc_, old_brush);
  SelectObject(dc_, old_pen);
}

void Canvas::RoundStroke(const Rect& r, int radius, COLORREF color,
                         int width) {
  HPEN pen = CreatePen(PS_SOLID, width, color);
  HGDIOBJ old_pen = SelectObject(dc_, pen);
  HGDIOBJ old_brush = SelectObject(dc_, GetStockObject(NULL_BRUSH));
  ::RoundRect(dc_, r.x, r.y, r.Right() - 1, r.Bottom() - 1, radius * 2,
              radius * 2);
  SelectObject(dc_, old_brush);
  SelectObject(dc_, old_pen);
  DeleteObject(pen);
}

void Canvas::Round(const Rect& r, int radius, COLORREF fill, COLORREF border,
                   int border_width) {
  RoundFill(r, radius, fill);
  if (border != 0xFFFFFFFF && border_width > 0) {
    RoundStroke(r, radius, border, border_width);
  }
}

void Canvas::Line(int x1, int y1, int x2, int y2, COLORREF color, int width) {
  HPEN pen = CreatePen(PS_SOLID, width, color);
  HGDIOBJ old_pen = SelectObject(dc_, pen);
  ::MoveToEx(dc_, x1, y1, nullptr);
  ::LineTo(dc_, x2, y2);
  SelectObject(dc_, old_pen);
  DeleteObject(pen);
}

void Canvas::Circle(int cx, int cy, int radius, COLORREF fill) {
  HGDIOBJ old_brush = SelectObject(dc_, Brush(fill));
  HGDIOBJ old_pen = SelectObject(dc_, GetStockObject(NULL_PEN));
  ::Ellipse(dc_, cx - radius, cy - radius, cx + radius, cy + radius);
  SelectObject(dc_, old_brush);
  SelectObject(dc_, old_pen);
}

void Canvas::CircleStroke(int cx, int cy, int radius, COLORREF color,
                          int width) {
  HPEN pen = CreatePen(PS_SOLID, width, color);
  HGDIOBJ old_pen = SelectObject(dc_, pen);
  HGDIOBJ old_brush = SelectObject(dc_, GetStockObject(NULL_BRUSH));
  ::Ellipse(dc_, cx - radius, cy - radius, cx + radius, cy + radius);
  SelectObject(dc_, old_brush);
  SelectObject(dc_, old_pen);
  DeleteObject(pen);
}

void Canvas::Shadow(const Rect& r, int radius) {
  Rect shadow = r;
  shadow.y += 2;
  RoundFill(shadow, radius, Blend(kBackground, kBorder, 55));
  RoundFill(r, radius, kCard);
}

int Canvas::Text(const Rect& r, const std::string& text, int size,
                 COLORREF color, bool bold, Align align, VAlign valign) {
  if (text.empty()) return 0;
  HGDIOBJ old_font = SelectObject(dc_, Font(size, bold));
  SetTextColor(dc_, color);
  UINT format = DT_SINGLELINE;
  if (align == Align::kLeft) format |= DT_LEFT;
  if (align == Align::kCenter) format |= DT_CENTER;
  if (align == Align::kRight) format |= DT_RIGHT;
  if (valign == VAlign::kTop) format |= DT_TOP;
  if (valign == VAlign::kMiddle) format |= DT_VCENTER;
  if (valign == VAlign::kBottom) format |= DT_BOTTOM;
  RECT rc = {r.x, r.y, r.Right(), r.Bottom()};
  std::wstring wide = ToWide(text);
  ::DrawTextW(dc_, wide.c_str(), -1, &rc, format);
  SIZE extent = {0, 0};
  ::GetTextExtentPoint32W(dc_, wide.c_str(), static_cast<int>(wide.size()),
                          &extent);
  SelectObject(dc_, old_font);
  return extent.cx;
}

void Canvas::TextAt(int x, int y, const std::string& text, int size,
                    COLORREF color, bool bold) {
  HGDIOBJ old_font = SelectObject(dc_, Font(size, bold));
  SetTextColor(dc_, color);
  std::wstring wide = ToWide(text);
  ::TextOutW(dc_, x, y, wide.c_str(), static_cast<int>(wide.size()));
  SelectObject(dc_, old_font);
}

int Canvas::TextWidth(const std::string& text, int size, bool bold) {
  HGDIOBJ old_font = SelectObject(dc_, Font(size, bold));
  std::wstring wide = ToWide(text);
  SIZE extent = {0, 0};
  ::GetTextExtentPoint32W(dc_, wide.c_str(), static_cast<int>(wide.size()),
                          &extent);
  SelectObject(dc_, old_font);
  return extent.cx;
}

void Canvas::TextBlock(const Rect& r, const std::string& text, int size,
                       COLORREF color, bool bold) {
  HGDIOBJ old_font = SelectObject(dc_, Font(size, bold));
  SetTextColor(dc_, color);
  RECT rc = {r.x, r.y, r.Right(), r.Bottom()};
  std::wstring wide = ToWide(text);
  ::DrawTextW(dc_, wide.c_str(), -1, &rc,
              DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL);
  SelectObject(dc_, old_font);
}

void Canvas::Clip(const Rect& r) {
  HRGN region = CreateRectRgn(r.x, r.y, r.Right(), r.Bottom());
  SelectClipRgn(dc_, region);
  DeleteObject(region);
}

void Canvas::ResetClip() { SelectClipRgn(dc_, nullptr); }

}  // namespace ui
}  // namespace ticket

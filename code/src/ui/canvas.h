// Copyright 2026 朱旭. All rights reserved.
// 画布：封装 GDI 绘图，提供圆角矩形、文本对齐、徽章、表格等基础能力。

#ifndef TICKET_UI_CANVAS_H_
#define TICKET_UI_CANVAS_H_

#include <string>
#include <unordered_map>
#include <windows.h>

namespace ticket {
namespace ui {

struct Rect {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;

  Rect() = default;
  Rect(int x0, int y0, int w0, int h0) : x(x0), y(y0), w(w0), h(h0) {}
  bool Contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
  int Right() const { return x + w; }
  int Bottom() const { return y + h; }
  Rect Inset(int left, int top, int right, int bottom) const {
    return Rect(x + left, y + top, w - left - right, h - top - bottom);
  }
};

enum class Align { kLeft, kCenter, kRight };
enum class VAlign { kTop, kMiddle, kBottom };

class Canvas {
 public:
  Canvas(HDC hdc, int width, int height);
  ~Canvas();

  void Fill(const Rect& r, COLORREF color);
  void RoundFill(const Rect& r, int radius, COLORREF color);
  void RoundStroke(const Rect& r, int radius, COLORREF color, int width = 1);
  void Round(const Rect& r, int radius, COLORREF fill,
             COLORREF border = 0xFFFFFFFF, int border_width = 1);
  void Line(int x1, int y1, int x2, int y2, COLORREF color, int width = 1);
  void Circle(int cx, int cy, int radius, COLORREF fill);
  void CircleStroke(int cx, int cy, int radius, COLORREF color, int width = 1);
  void Shadow(const Rect& r, int radius);

  int Text(const Rect& r, const std::string& text, int size, COLORREF color,
           bool bold = false, Align align = Align::kLeft,
           VAlign valign = VAlign::kMiddle);
  void TextAt(int x, int y, const std::string& text, int size,
              COLORREF color, bool bold = false);
  // 自动换行的段落文本（用于活动介绍、统计口径等长文本）。
  void TextBlock(const Rect& r, const std::string& text, int size,
                 COLORREF color, bool bold = false);
  int TextWidth(const std::string& text, int size, bool bold = false);
  void Clip(const Rect& r);
  void ResetClip();

  HDC hdc() const { return dc_; }

 private:
  HFONT Font(int size, bool bold);
  HBRUSH Brush(COLORREF color);

  HDC dc_ = nullptr;
  int width_ = 0;
  int height_ = 0;
  std::unordered_map<int, HFONT> fonts_;
  std::unordered_map<unsigned, HBRUSH> brushes_;
};

}  // namespace ui
}  // namespace ticket

#endif  // TICKET_UI_CANVAS_H_

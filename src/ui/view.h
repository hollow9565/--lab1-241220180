// Copyright 2026 朱旭. All rights reserved.
// 界面骨架：视图标识、全局状态与控件注册表（立即模式 GUI 的核心）。

#ifndef SRC_UI_VIEW_H_
#define SRC_UI_VIEW_H_

#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "src/app.h"
#include "src/ui/canvas.h"
#include "src/ui/theme.h"

namespace ticket {
namespace ui {

enum class ViewId {
  kLogin,
  kParticipantDiscover,
  kParticipantDetail,
  kParticipantTickets,
  kParticipantOrders,
  kOrganizerActivities,
  kOrganizerCreate,
  kOrganizerStats,
  kCheckerVerify,
  kAdminAudit,
  kAdminRefund,
  kAdminLogs,
};

struct AppState {
  AppState();
  App app;
  ViewId view = ViewId::kLogin;
  User* user = nullptr;

  int activity_id = 0;
  int session_id = 0;
  int type_id = 0;
  int quantity = 1;
  int refund_index = 0;
  std::string fields[8];
  int focus = -1;
  int pending_delete = 0;

  std::string toast;
  uint64_t toast_until = 0;
  bool checkin_ok = false;
  std::string checkin_message;
  std::string checkin_ticket;
  std::string last_order_no;

  void Toast(const std::string& text);
  std::string Field(int index) const { return fields[index]; }
  void SetField(int index, const std::string& value) {
    if (index >= 0 && index < 8) fields[index] = value;
  }
  bool IsLoggedIn() const { return user != nullptr; }
  void GoHome();
};

struct HitArea {
  Rect rect;
  std::function<void()> action;
};

struct Column {
  std::string title;
  int width = 100;
  Align align = Align::kLeft;
  int index = 0;
};

// 控件工具箱：绘制并登记可点击区域。
class Ui {
 public:
  Ui(Canvas& canvas, std::vector<HitArea>& hits, int mouse_x, int mouse_y);

  Canvas& canvas() { return canvas_; }
  void Hit(const Rect& r, std::function<void()> action);
  bool Hovered(const Rect& r) const;
  bool Pressed(const Rect& r) const { return Hovered(r); }

  void Card(const Rect& r, bool shadow = true);
  void Button(const Rect& r, const std::string& label,
              std::function<void()> action, bool primary = true,
              int font_size = 14);
  void GhostButton(const Rect& r, const std::string& label,
                   std::function<void()> action);
  void Tab(const Rect& r, const std::string& label, bool active,
           std::function<void()> action);
  void Badge(int x, int y, const std::string& text, COLORREF fg,
             COLORREF bg, int font_size = 12);
  int BadgeWidth(const std::string& text, int font_size = 12) const;
  void Input(const Rect& r, int field_index, const std::string& placeholder,
             AppState& state, int font_size = 14);
  void Paragraph(const Rect& r, const std::string& text, int size,
                 COLORREF color) {
    canvas_.TextBlock(r, text, size, color);
  }
  void Label(const Rect& r, const std::string& text, int size, COLORREF color,
             bool bold = false, Align align = Align::kLeft,
             VAlign valign = VAlign::kMiddle);
  void Divider(int x1, int y, int x2);
  void Progress(const Rect& r, double ratio, COLORREF color);
  // 表格：返回表格底部 y 坐标。
  int Table(const Rect& area, const std::vector<Column>& columns,
            const std::vector<std::vector<std::string>>& rows,
            const std::vector<std::function<void()>>& row_actions = {},
            int row_height = 44);
  void QrCode(const Rect& r, const std::string& token);

 private:
  Canvas& canvas_;
  std::vector<HitArea>& hits_;
  int mx_ = 0;
  int my_ = 0;
};

// 各视图绘制函数：只负责内容区，侧边栏与顶栏由主窗口绘制。
void DrawLogin(AppState& state, Ui& ui, const Rect& area);
void DrawParticipantDiscover(AppState& state, Ui& ui, const Rect& area);
void DrawParticipantDetail(AppState& state, Ui& ui, const Rect& area);
void DrawParticipantTickets(AppState& state, Ui& ui, const Rect& area);
void DrawParticipantOrders(AppState& state, Ui& ui, const Rect& area);
void DrawOrganizerActivities(AppState& state, Ui& ui, const Rect& area);
void DrawOrganizerCreate(AppState& state, Ui& ui, const Rect& area);
void DrawOrganizerStats(AppState& state, Ui& ui, const Rect& area);
void DrawCheckerVerify(AppState& state, Ui& ui, const Rect& area);
void DrawAdminAudit(AppState& state, Ui& ui, const Rect& area);
void DrawAdminRefund(AppState& state, Ui& ui, const Rect& area);
void DrawAdminLogs(AppState& state, Ui& ui, const Rect& area);

}  // namespace ui
}  // namespace ticket

#endif  // SRC_UI_VIEW_H_

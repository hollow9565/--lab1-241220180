// Copyright 2026 朱旭. All rights reserved.

#include "src/ui/app_window.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "src/domain/text_util.h"

namespace ticket {
namespace ui {
namespace {

const wchar_t kClassName[] = L"TicketDesktopApp";

struct NavItem {
  ViewId view;
  const char* label;
  Role role;
};

const NavItem kNavItems[] = {
    {ViewId::kParticipantDiscover, "活动发现", Role::kParticipant},
    {ViewId::kParticipantTickets, "我的票夹", Role::kParticipant},
    {ViewId::kParticipantOrders, "订单与候补", Role::kParticipant},
    {ViewId::kOrganizerActivities, "活动管理", Role::kOrganizer},
    {ViewId::kOrganizerCreate, "新建活动", Role::kOrganizer},
    {ViewId::kOrganizerStats, "统计报表", Role::kOrganizer},
    {ViewId::kCheckerVerify, "扫码核验", Role::kChecker},
    {ViewId::kAdminAudit, "审核工作台", Role::kAdmin},
    {ViewId::kAdminRefund, "退款处理", Role::kAdmin},
    {ViewId::kAdminLogs, "审计日志", Role::kAdmin},
};

void DrawNavIcon(Canvas& canvas, int x, int y, COLORREF color) {
  canvas.RoundFill(Rect(x, y, 14, 14), 4, color);
}

}  // namespace

static bool g_auto_close = false;

int AppWindow::RunSmoke(HINSTANCE instance) {
  g_auto_close = true;
  int result = Run(instance, SW_SHOW);
  g_auto_close = false;
  return result;
}

int AppWindow::Run(HINSTANCE instance, int show_command) {
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = &AppWindow::WndProc;
  wc.hInstance = instance;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(kBackground);
  wc.lpszClassName = kClassName;
  RegisterClassExW(&wc);

  RECT rect = {0, 0, kWindowWidth, kWindowHeight};
  AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
  HWND hwnd = CreateWindowExW(
      0, kClassName, L"活动票务与报名系统 · 桌面版", WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left,
      rect.bottom - rect.top, nullptr, nullptr, instance, nullptr);
  if (hwnd == nullptr) return 1;

  AppWindow* window = new AppWindow();
  SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
  window->hwnd_ = hwnd;
  ShowWindow(hwnd, show_command);
  UpdateWindow(hwnd);
  if (g_auto_close) SetTimer(hwnd, 1, 900, nullptr);

  MSG msg = {};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  delete window;
  return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK AppWindow::WndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                    LPARAM lparam) {
  AppWindow* window =
      reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (window != nullptr) {
    return window->HandleMessage(hwnd, msg, wparam, lparam);
  }
  if (msg == WM_CREATE) {
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

LRESULT AppWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wparam,
                                 LPARAM lparam) {
  switch (msg) {
    case WM_PAINT:
      Paint(hwnd);
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_LBUTTONDOWN:
      OnClick(LOWORD(lparam), HIWORD(lparam));
      return 0;
    case WM_MOUSEMOVE: {
      int x = LOWORD(lparam);
      int y = HIWORD(lparam);
      if (x != mouse_x_ || y != mouse_y_) {
        mouse_x_ = x;
        mouse_y_ = y;
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_CHAR:
      OnChar(static_cast<wchar_t>(wparam));
      return 0;
    case WM_KEYDOWN:
      OnKeyDown(static_cast<int>(wparam));
      return 0;
    case WM_TIMER:
      PostMessageW(hwnd, WM_CLOSE, 0, 0);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void AppWindow::Paint(HWND hwnd) {
  PAINTSTRUCT ps = {};
  HDC dc = BeginPaint(hwnd, &ps);
  HDC memory = CreateCompatibleDC(dc);
  HBITMAP bitmap = CreateCompatibleBitmap(dc, kWindowWidth, kWindowHeight);
  HGDIOBJ old_bitmap = SelectObject(memory, bitmap);

  Canvas canvas(memory, kWindowWidth, kWindowHeight);
  canvas.Fill(Rect(0, 0, kWindowWidth, kWindowHeight), kBackground);
  hits_.clear();

  if (!state_.IsLoggedIn()) {
    DrawContent(canvas);
  } else {
    DrawSidebar(canvas);
    DrawHeader(canvas);
    DrawContent(canvas);
  }
  DrawToast(canvas);

  BitBlt(dc, 0, 0, kWindowWidth, kWindowHeight, memory, 0, 0, SRCCOPY);
  SelectObject(memory, old_bitmap);
  DeleteObject(bitmap);
  DeleteDC(memory);
  EndPaint(hwnd, &ps);
}

void AppWindow::DrawSidebar(Canvas& canvas) {
  canvas.Fill(Rect(0, 0, kSidebarWidth, kWindowHeight), kSidebar);
  canvas.Line(kSidebarWidth - 1, 0, kSidebarWidth - 1, kWindowHeight, kBorder);

  canvas.RoundFill(Rect(20, 20, 30, 30), 8, kPrimary);
  canvas.Text(Rect(20, 20, 30, 30), "票", 16, RGB(255, 255, 255), true,
              Align::kCenter);
  canvas.Text(Rect(58, 20, 130, 30), "活动票务平台", 15, kText, true);

  int y = 84;
  Ui ui(canvas, hits_, mouse_x_, mouse_y_);
  Role role = state_.user->current_role;
  for (const auto& item : kNavItems) {
    if (item.role != role) continue;
    Rect row(10, y, kSidebarWidth - 20, 42);
    bool active = state_.view == item.view ||
                  (item.view == ViewId::kParticipantDiscover &&
                   state_.view == ViewId::kParticipantDetail);
    if (active) {
      canvas.RoundFill(row, 8, kPrimaryLight);
      canvas.Fill(Rect(10, y + 8, 3, 26), kPrimary);
    }
    DrawNavIcon(canvas, 28, y + 14, active ? kPrimary : kMuted);
    canvas.Text(Rect(52, y, 140, 42), item.label, 14,
                active ? kPrimary : kSubText, active);
    ui.Hit(row, [this, item]() {
      state_.view = item.view;
      state_.focus = -1;
    });
    y += 46;
  }

  // 底部用户信息
  canvas.Line(16, kWindowHeight - 96, kSidebarWidth - 16, kWindowHeight - 96,
              kBorder);
  canvas.Circle(38, kWindowHeight - 62, 18, kPrimaryLight);
  std::string initial = state_.user->name.substr(0, 3);
  canvas.Text(Rect(20, kWindowHeight - 80, 36, 36), initial, 13, kPrimary, true,
              Align::kCenter);
  canvas.Text(Rect(64, kWindowHeight - 80, 120, 22), state_.user->name, 13,
              kText, true);
  canvas.Text(Rect(64, kWindowHeight - 58, 120, 20), ToChinese(state_.user->
              current_role), 12, kMuted);

  Rect logout(16, kWindowHeight - 34, kSidebarWidth - 32, 24);
  canvas.Text(logout, "退出登录", 12, kSubText, false, Align::kLeft);
  ui.Hit(logout, [this]() {
    state_.user = nullptr;
    state_.view = ViewId::kLogin;
  });
}

void AppWindow::DrawHeader(Canvas& canvas) {
  int left = kSidebarWidth;
  canvas.Fill(Rect(left, 0, kWindowWidth - left, kHeaderHeight), kCard);
  canvas.Line(left, kHeaderHeight - 1, kWindowWidth, kHeaderHeight - 1, kBorder);

  canvas.Text(Rect(left + 24, 0, 420, kHeaderHeight), ViewTitle(), 20, kText,
              true);

  Ui ui(canvas, hits_, mouse_x_, mouse_y_);

  // 模拟时间与时间推进
  std::string clock_text = DateTimeOf(state_.app.core.clock.Now());
  int width = canvas.TextWidth(clock_text, 13, false);
  int clock_x = kWindowWidth - width - 300;
  canvas.Text(Rect(clock_x, 0, width + 4, kHeaderHeight), clock_text, 13,
              kSubText);

  Rect advance1(clock_x + width + 12, 16, 86, 28);
  canvas.Round(advance1, 6, kCard, kBorder);
  canvas.Text(advance1, "+10 分钟", 12, kSubText, false, Align::kCenter);
  ui.Hit(advance1, [this]() {
    state_.app.core.clock.Advance(600);
    int handled = state_.app.scheduler.Tick();
    state_.app.core.Persist();
    state_.Toast("时间推进 10 分钟，定时任务处理 " + IntToStr(handled) + " 项");
  });

  Rect advance2(clock_x + width + 104, 16, 78, 28);
  canvas.Round(advance2, 6, kCard, kBorder);
  canvas.Text(advance2, "+1 天", 12, kSubText, false, Align::kCenter);
  ui.Hit(advance2, [this]() {
    state_.app.core.clock.Advance(86400);
    int handled = state_.app.scheduler.Tick();
    state_.app.core.Persist();
    state_.Toast("时间推进 1 天，定时任务处理 " + IntToStr(handled) + " 项");
  });

  // 角色切换
  if (state_.user != nullptr && state_.user->roles.size() > 1) {
    Rect role_button(kWindowWidth - 96, 16, 76, 28);
    canvas.Round(role_button, 6, kPrimaryLight, kPrimaryLight);
    canvas.Text(role_button, "切换角色", 12, kPrimary, true, Align::kCenter);
    ui.Hit(role_button, [this]() {
      Role current = state_.user->current_role;
      Role next = current;
      for (size_t i = 0; i < state_.user->roles.size(); ++i) {
        if (state_.user->roles[i] == current) {
          next = state_.user->roles[(i + 1) % state_.user->roles.size()];
          break;
        }
      }
      state_.app.auth.SwitchRole(state_.user, next);
      state_.GoHome();
    });
  }
}

void AppWindow::DrawContent(Canvas& canvas) {
  if (!state_.IsLoggedIn()) {
    Rect area(0, 0, kWindowWidth, kWindowHeight);
    Ui ui(canvas, hits_, mouse_x_, mouse_y_);
    DrawLogin(state_, ui, area);
    return;
  }
  Rect area(kSidebarWidth + 24, kHeaderHeight + 16,
            kWindowWidth - kSidebarWidth - 48,
            kWindowHeight - kHeaderHeight - 40);
  Ui ui(canvas, hits_, mouse_x_, mouse_y_);
  switch (state_.view) {
    case ViewId::kParticipantDiscover:
      DrawParticipantDiscover(state_, ui, area);
      break;
    case ViewId::kParticipantDetail:
      DrawParticipantDetail(state_, ui, area);
      break;
    case ViewId::kParticipantTickets:
      DrawParticipantTickets(state_, ui, area);
      break;
    case ViewId::kParticipantOrders:
      DrawParticipantOrders(state_, ui, area);
      break;
    case ViewId::kOrganizerActivities:
      DrawOrganizerActivities(state_, ui, area);
      break;
    case ViewId::kOrganizerCreate:
      DrawOrganizerCreate(state_, ui, area);
      break;
    case ViewId::kOrganizerStats:
      DrawOrganizerStats(state_, ui, area);
      break;
    case ViewId::kCheckerVerify:
      DrawCheckerVerify(state_, ui, area);
      break;
    case ViewId::kAdminAudit:
      DrawAdminAudit(state_, ui, area);
      break;
    case ViewId::kAdminRefund:
      DrawAdminRefund(state_, ui, area);
      break;
    case ViewId::kAdminLogs:
      DrawAdminLogs(state_, ui, area);
      break;
    default:
      break;
  }
}

void AppWindow::DrawToast(Canvas& canvas) {
  if (state_.toast.empty()) return;
  if (GetTickCount64() > state_.toast_until) return;
  int width = canvas.TextWidth(state_.toast, 13, false) + 36;
  Rect box(kWindowWidth - width - 28, kHeaderHeight + 10, width, 36);
  canvas.RoundFill(box, 18, RGB(31, 41, 55));
  canvas.Text(box, state_.toast, 13, RGB(255, 255, 255), false,
              Align::kCenter);
}

void AppWindow::OnClick(int x, int y) {
  for (int i = static_cast<int>(hits_.size()) - 1; i >= 0; --i) {
    if (hits_[i].rect.Contains(x, y) && hits_[i].action) {
      hits_[i].action();
      state_.app.core.Persist();
      InvalidateRect(hwnd_, nullptr, FALSE);
      return;
    }
  }
}

void AppWindow::OnChar(wchar_t ch) {
  if (state_.focus < 0) return;
  if (ch == L'\r' || ch == L'\n') {
    state_.focus = -1;
    InvalidateRect(hwnd_, nullptr, FALSE);
    return;
  }
  if (ch < 32) return;
  std::string text = state_.Field(state_.focus);
  if (text.size() > 80) return;
  text += ToUtf8(std::wstring(1, ch));
  state_.SetField(state_.focus, text);
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void AppWindow::OnKeyDown(int key) {
  if (state_.focus < 0) return;
  if (key == VK_BACK) {
    std::string text = state_.Field(state_.focus);
    if (!text.empty()) {
      while (!text.empty() &&
             (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) {
        text.pop_back();
      }
      if (!text.empty()) text.pop_back();
      state_.SetField(state_.focus, text);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
  } else if (key == VK_ESCAPE) {
    state_.focus = -1;
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
}

std::string AppWindow::ViewTitle() const {
  switch (state_.view) {
    case ViewId::kParticipantDiscover: return "活动发现";
    case ViewId::kParticipantDetail: return "活动详情";
    case ViewId::kParticipantTickets: return "我的票夹";
    case ViewId::kParticipantOrders: return "订单与候补";
    case ViewId::kOrganizerActivities: return "活动管理";
    case ViewId::kOrganizerCreate: return "新建活动";
    case ViewId::kOrganizerStats: return "统计报表";
    case ViewId::kCheckerVerify: return "扫码核验";
    case ViewId::kAdminAudit: return "审核工作台";
    case ViewId::kAdminRefund: return "退款处理";
    case ViewId::kAdminLogs: return "审计日志";
    default: return "活动票务与报名系统";
  }
}

// ---------- 离屏截图 ----------
void AppWindow::PrepareShot(const char* phone, ViewId view) {
  for (int i = 0; i < 8; ++i) state_.SetField(i, "");
  state_.user = state_.app.auth.Login(phone, "123456");
  state_.view = view;
  state_.focus = -1;
  Store& store = state_.app.core.store;
  if (view == ViewId::kParticipantDetail) {
    state_.activity_id = 1;
    auto sessions = store.SessionsOf(1);
    if (!sessions.empty()) state_.session_id = sessions[0]->id;
    state_.type_id = 0;
    for (auto* type : store.TicketTypesOf(state_.session_id)) {
      if (type->Available() > 0) {
        state_.type_id = type->id;
        break;
      }
    }
  } else if (view == ViewId::kOrganizerStats) {
    state_.activity_id = 1;
  } else if (view == ViewId::kOrganizerCreate) {
    state_.SetField(0, "城市之光 · 新年音乐会");
    state_.SetField(1, "新年音乐会，曲目包含《春之声圆舞曲》与《蓝色多瑙河》。");
    state_.SetField(2, DateTimeOf(state_.app.core.clock.Now() + 86400));
    state_.SetField(3, "300");
    state_.SetField(4, "180");
    state_.SetField(5, "300");
    state_.SetField(6, DateTimeOf(state_.app.core.clock.Now() + 7 * 86400));
  } else if (view == ViewId::kCheckerVerify) {
    for (auto it = store.tickets.rbegin(); it != store.tickets.rend(); ++it) {
      if (it->status == TicketStatus::kIssued) {
        state_.SetField(0, it->qr_token);
        state_.SetField(1, it->id_tail);
        break;
      }
    }
  }
}

bool AppWindow::SaveShot(const std::string& path) {
  BITMAPINFO bmi = {};
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = kWindowWidth;
  bmi.bmiHeader.biHeight = -kWindowHeight;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  void* bits = nullptr;
  HDC dc = CreateCompatibleDC(nullptr);
  HBITMAP bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (bitmap == nullptr) {
    DeleteDC(dc);
    return false;
  }
  HGDIOBJ old = SelectObject(dc, bitmap);

  Canvas canvas(dc, kWindowWidth, kWindowHeight);
  canvas.Fill(Rect(0, 0, kWindowWidth, kWindowHeight), kBackground);
  hits_.clear();
  if (!state_.IsLoggedIn()) {
    DrawContent(canvas);
  } else {
    DrawSidebar(canvas);
    DrawHeader(canvas);
    DrawContent(canvas);
  }

  BITMAPFILEHEADER header = {};
  header.bfType = 0x4D42;
  header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
  header.bfSize = header.bfOffBits + kWindowWidth * kWindowHeight * 4;
  FILE* fp = std::fopen(path.c_str(), "wb");
  bool ok = false;
  if (fp != nullptr) {
    std::fwrite(&header, sizeof(header), 1, fp);
    std::fwrite(&bmi.bmiHeader, sizeof(BITMAPINFOHEADER), 1, fp);
    std::fwrite(bits, kWindowWidth * kWindowHeight * 4, 1, fp);
    std::fclose(fp);
    ok = true;
  }
  SelectObject(dc, old);
  DeleteObject(bitmap);
  DeleteDC(dc);
  return ok;
}

int AppWindow::CaptureShots(const std::string& output_dir) {
  struct Shot {
    const char* file;
    const char* phone;
    ViewId view;
  };
  const Shot shots[] = {
      {"01-login", "13800000001", ViewId::kLogin},
      {"02-participant-discover", "13800000001",
       ViewId::kParticipantDiscover},
      {"03-participant-detail", "13800000001", ViewId::kParticipantDetail},
      {"04-participant-tickets", "13800000001", ViewId::kParticipantTickets},
      {"05-participant-orders", "13800000001", ViewId::kParticipantOrders},
      {"06-organizer-activities", "13900000002",
       ViewId::kOrganizerActivities},
      {"07-organizer-create", "13900000002", ViewId::kOrganizerCreate},
      {"08-organizer-stats", "13900000002", ViewId::kOrganizerStats},
      {"09-checker-verify", "13700000003", ViewId::kCheckerVerify},
      {"10-admin-audit", "13600000004", ViewId::kAdminAudit},
      {"11-admin-refund", "13600000004", ViewId::kAdminRefund},
      {"12-admin-logs", "13600000004", ViewId::kAdminLogs},
  };

  AppWindow window;
  for (const auto& shot : shots) {
    if (shot.view == ViewId::kLogin) {
      window.state_.user = nullptr;
      window.state_.view = ViewId::kLogin;
    } else {
      window.PrepareShot(shot.phone, shot.view);
    }
    std::string path = output_dir + "\\" + shot.file + ".bmp";
    if (!window.SaveShot(path)) {
      std::printf("failed: %s\n", path.c_str());
      return 1;
    }
    std::printf("saved: %s\n", path.c_str());
  }
  return 0;
}

}  // namespace ui
}  // namespace ticket

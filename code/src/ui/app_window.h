// Copyright 2026 朱旭. All rights reserved.
// 主窗口：双缓冲绘制、侧边栏与顶栏、点击与键盘事件分发。

#ifndef TICKET_UI_APP_WINDOW_H_
#define TICKET_UI_APP_WINDOW_H_

#include <string>
#include <vector>
#include <windows.h>
#include "ui/view.h"

namespace ticket {
namespace ui {

class AppWindow {
 public:
  static int Run(HINSTANCE instance, int show_command);
  // 冒烟测试：创建真实窗口并自动关闭，用于验证消息循环与绘制。
  static int RunSmoke(HINSTANCE instance);
  // 以离屏渲染方式把各视图导出为 BMP，用于实验报告截图。
  static int CaptureShots(const std::string& output_dir);

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                  LPARAM lparam);
  LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
  void Paint(HWND hwnd);
  bool SaveShot(const std::string& path);
  void PrepareShot(const char* phone, ViewId view);
  void DrawSidebar(Canvas& canvas);
  void DrawHeader(Canvas& canvas);
  void DrawContent(Canvas& canvas);
  void DrawToast(Canvas& canvas);
  void OnClick(int x, int y);
  void OnChar(wchar_t ch);
  void OnKeyDown(int key);
  std::string ViewTitle() const;

  AppState state_;
  std::vector<HitArea> hits_;
  HWND hwnd_ = nullptr;
  int mouse_x_ = -1;
  int mouse_y_ = -1;
};

}  // namespace ui
}  // namespace ticket

#endif  // TICKET_UI_APP_WINDOW_H_

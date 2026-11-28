// Copyright 2026 朱旭. All rights reserved.
// 界面主题：配色、字号与间距，保证四类客户端使用同一套设计语言。

#ifndef TICKET_UI_THEME_H_
#define TICKET_UI_THEME_H_

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace ticket {
namespace ui {

const COLORREF kPrimary = RGB(47, 111, 237);
const COLORREF kPrimaryDark = RGB(30, 79, 191);
const COLORREF kPrimaryLight = RGB(234, 241, 254);
const COLORREF kAccent = RGB(255, 122, 69);
const COLORREF kWarning = RGB(255, 154, 46);
const COLORREF kDanger = RGB(245, 63, 63);
const COLORREF kSuccess = RGB(0, 180, 42);
const COLORREF kText = RGB(31, 35, 41);
const COLORREF kSubText = RGB(90, 100, 116);
const COLORREF kMuted = RGB(138, 147, 163);
const COLORREF kBorder = RGB(227, 232, 240);
const COLORREF kBackground = RGB(245, 247, 251);
const COLORREF kCard = RGB(255, 255, 255);
const COLORREF kSidebar = RGB(255, 255, 255);
const COLORREF kDark = RGB(17, 24, 39);

const int kWindowWidth = 1180;
const int kWindowHeight = 760;
const int kSidebarWidth = 200;
const int kHeaderHeight = 60;
const int kRadius = 10;

// 状态颜色：按订单/票/活动状态返回徽章配色。
COLORREF StatusColor(int status_code);

}  // namespace ui
}  // namespace ticket

#endif  // TICKET_UI_THEME_H_

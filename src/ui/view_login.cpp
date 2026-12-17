// Copyright 2026 朱旭. All rights reserved.
// 登录视图：手机号 + 密码，附演示账号，便于快速切换四类角色。

#include <functional>
#include <string>
#include <vector>
#include "src/domain/text_util.h"
#include "src/ui/view.h"

namespace ticket {
namespace ui {
namespace {

struct DemoAccount {
  const char* role;
  const char* name;
  const char* phone;
  const char* desc;
};

const DemoAccount kAccounts[] = {
    {"参与者", "张伟", "13800000001", "浏览购票、退票、候补"},
    {"组织者", "李娜", "13900000002", "创建活动、名单与统计"},
    {"检票人员", "刘洋", "13700000003", "扫码核验与人工复核"},
    {"平台管理员", "王强", "13600000004", "审核、退款与审计日志"},
};

}  // namespace

void DrawLogin(AppState& state, Ui& ui, const Rect& area) {
  Canvas& c = ui.canvas();
  c.Fill(area, RGB(245, 247, 251));

  // 左侧品牌区
  Rect left(0, 0, 560, area.h);
  c.Fill(left, kPrimary);
  c.Circle(60, 90, 160, RGB(60, 120, 245));
  c.Circle(470, 640, 200, RGB(38, 96, 220));
  c.Text(Rect(64, 120, 420, 44), "活动票务与报名系统", 30, RGB(255, 255, 255),
         true);
  c.Text(Rect(64, 176, 430, 28), "桌面版 · 实验三实现", 16, RGB(214, 226, 250));
  c.Text(Rect(64, 240, 440, 24), "创建 · 审核 · 发布 · 购票 · 候补 · 签到", 14,
         RGB(198, 214, 246));
  c.Text(Rect(64, 272, 440, 24), "四类角色 · 10 个功能模块 · 100 项单元测试",
         14, RGB(198, 214, 246));

  Rect card(620, 70, 480, 620);
  c.Shadow(card, 16);
  c.Text(Rect(660, 108, 400, 34), "登录", 24, kText, true);
  c.Text(Rect(660, 146, 400, 22), "账号由平台分配，演示账号见下方", 13,
         kMuted);

  c.Text(Rect(660, 190, 120, 20), "手机号", 13, kSubText);
  Rect phone(660, 214, 400, 44);
  ui.Input(phone, 0, "请输入手机号，例如 13800000001", state);

  c.Text(Rect(660, 274, 120, 20), "密码", 13, kSubText);
  Rect password(660, 298, 400, 44);
  ui.Input(password, 1, "请输入密码，演示账号均为 123456", state);

  Rect login_button(660, 366, 400, 44);
  ui.Button(login_button, "登 录", [&state]() {
    User* user = state.app.auth.Login(state.Field(0), state.Field(1));
    if (user == nullptr) {
      state.Toast("手机号或密码不正确");
      return;
    }
    state.user = user;
    state.GoHome();
    state.Toast(std::string("欢迎回来，") + user->name);
  });

  ui.Divider(660, 428, 1060);
  c.Text(Rect(660, 440, 400, 22), "演示账号（点击自动填入）", 13, kSubText,
         true);

  int y = 468;
  for (const auto& account : kAccounts) {
    Rect row(660, y, 400, 40);
    bool hover = ui.Hovered(row);
    if (hover) c.RoundFill(row, 8, RGB(247, 249, 252));
    ui.Badge(672, y + 9, account.role, kPrimary, kPrimaryLight, 11);
    c.Text(Rect(760, y, 120, 40), account.name, 13, kText, true);
    c.Text(Rect(820, y, 140, 40), account.phone, 13, kSubText);
    c.Text(Rect(960, y, 100, 40), account.desc, 11, kMuted, false,
            Align::kRight);
    ui.Hit(row, [&state, account]() {
      state.SetField(0, account.phone);
      state.SetField(1, "123456");
      state.Toast(std::string("已填入") + account.role + "账号");
    });
    y += 44;
  }

  c.Text(Rect(660, 660, 400, 20),
         "提示：一个用户可以拥有多个角色，登录后在右上角切换。", 11, kMuted);
}

}  // namespace ui
}  // namespace ticket

// Copyright 2026 朱旭. All rights reserved.
// 程序入口：默认打开桌面窗口；--shot 参数导出各视图截图。

#include <windows.h>
#include <cstdio>
#include <string>
#include "src/domain/text_util.h"
#include "src/ui/app_window.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command_line,
                    int show_command) {
  SetProcessDPIAware();
  if (command_line != nullptr) {
    std::wstring smoke_args(command_line);
    if (smoke_args.find(L"--smoke") != std::wstring::npos) {
      int rc = ticket::ui::AppWindow::RunSmoke(instance);
      wchar_t module_path[MAX_PATH] = {0};
      GetModuleFileNameW(nullptr, module_path, MAX_PATH);
      std::wstring exe_path(module_path);
      size_t slash = exe_path.find_last_of(L'\\');
      std::wstring out_path = (slash == std::wstring::npos)
                                  ? std::wstring(L"smoke_result.txt")
                                  : exe_path.substr(0, slash + 1) +
                                        L"smoke_result.txt";
      FILE* fp = _wfopen(out_path.c_str(), L"wb");
      if (fp != nullptr) {
        std::fprintf(fp, "window_exit_code=%d\\n", rc);
        std::fclose(fp);
      }
      return rc;
    }
    std::wstring args(command_line);
    size_t pos = args.find(L"--shot");
    if (pos != std::wstring::npos) {
      std::wstring dir = L"shots";
      size_t space = args.find(L' ', pos);
      if (space != std::wstring::npos) {
        dir = args.substr(space + 1);
        while (!dir.empty() && dir.front() == L' ') dir.erase(0, 1);
        while (!dir.empty() && dir.back() == L'"') dir.pop_back();
        if (!dir.empty() && dir.front() == L'"') dir.erase(0, 1);
      }
      CreateDirectoryW(dir.c_str(), nullptr);
      return ticket::ui::AppWindow::CaptureShots(ticket::ToUtf8(dir));
    }
  }
  return ticket::ui::AppWindow::Run(instance, show_command);
}

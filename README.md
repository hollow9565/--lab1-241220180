# 活动票务与报名系统（桌面版）

软件工程实验三：把实验二的 UML 设计实现为 C++17 桌面应用。
实验四：在同一个项目上完成静态分析、LLM 分析、形式化验证、单元/集成/模糊测试、
缺陷修复与 GitHub Actions 持续集成。

## 技术栈

- 语言：C++17（无第三方库）
- 界面：Win32 API + GDI 手写绘制（立即模式控件）
- 编译器：Visual Studio 2022 MSVC（通过 vswhere 自动定位）
- 存储：TSV 文本文件（`data/` 目录）
- 测试：原有 14 组、100 个断言；交易子功能 16 个用例；集成测试 33 个断言

## 目录结构

```
.
├── .github/workflows/ci.yml   GitHub Actions CI 配置
├── build.bat                  构建 GUI 与三个测试程序
├── CPPLINT.cfg                代码风格检查配置
├── src/
│   ├── main.cpp               入口（窗口 / --shot 截图 / --smoke 冒烟）
│   ├── app.*                  应用装配
│   ├── core.*                 核心（数据仓库 + 模拟时钟）
│   ├── domain/                领域模型、时间与字符串工具
│   ├── data/                  数据仓库、TSV 持久化、演示数据
│   ├── service/               10 个业务服务 + 缺陷评估辅助函数
│   ├── ui/                    主题、画布、控件、窗口与各角色视图
│   └── test/                  单元测试、交易子功能测试、集成测试
└── data/                      运行期数据（首次运行自动生成演示数据）
```

## 构建与运行

```bat
build.bat
build\ticket_gui.exe            :: 启动桌面应用
build\ticket_tests.exe          :: 14 组单元测试（100 断言）
build\ticket_trade_tests.exe    :: TradeService::CreateOrder 16 个用例
build\ticket_integration.exe    :: 集成测试（33 断言，跨 10 个模块）
build\ticket_gui.exe --shot shots   :: 导出各视图截图（BMP）
```

## 实验四相关

- 静态分析：Cppcheck 2.23.0（记录见 `../analyze/CppCheck`）
- 大语言模型分析：由本会话使用的 DeepSeek 完成，记录见 `../analyze/DeepSeek`
- 形式化验证：ESBMC 8.9.0，库存模型与缓冲区模型见 `../analyze/ESBMC`
- 模糊测试：libFuzzer（Clang 23 / llvm-mingw）与 ASan，用例与日志见 `../test/fuzz`
- 缺陷修复：`src/service/legacy_diagnostics.cpp` 中植入的内存安全缺陷均已修复
- 持续集成：`.github/workflows/ci.yml` 在 `lab4` 分支上自动构建并运行全部测试

## 演示账号

| 角色 | 手机号 | 密码 |
| --- | --- | --- |
| 参与者 张伟 | 13800000001 | 123456 |
| 组织者 李娜 | 13900000002 | 123456 |
| 检票人员 刘洋 | 13700000003 | 123456 |
| 平台管理员 王强 | 13600000004 | 123456 |
| 组织者+参与者 赵敏 | 13500000005 | 123456 |

## 主要功能

- 活动：草稿、字段校验、提交审核、审核通过/驳回、发布、下架、取消
- 票务：场次与票种、库存锁定、15 分钟支付、模拟支付、动态二维码（30 秒刷新/60 秒有效）
- 候补：FIFO 排队、30 分钟递补支付、开始前 2 小时停止
- 签到：扫码核验、证件后四位、重复扫码提示、人工复核、缺席标记
- 退款：按票退款、失败重试、人工处理、活动取消全额退
- 统计：售票、签到、有效签到率、收入；CSV 名单导出
- 治理：审核工作台、退款处理、审计日志（14 字段）

## 代码风格

```bat
python -m cpplint --recursive src
```
当前在项目 `CPPLINT.cfg` 配置下无告警。

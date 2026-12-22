---
Title: Platform 模块 人工测试说明
Summary: 负责人进行 REQ-0007 关卡 4 人工验收时的复验命令、检查步骤与重点确认项
ReadWhen: 人工验收 REQ-0007 时
Status: Final
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0007, PROP-0007, ADR-0006, DevelopmentReport.md, AutomatedTestReport.md
---

# Platform 模块 人工测试说明

## 1. 准备

- **运行程序**：`MJQPlatformTests`、`MJQCoreTests`、`MJQConsumerTest`（无独立交互式 GUI 示例；桌面会话下会执行隐藏 `GLFW_NO_API` 窗口与 `GWLP_HINSTANCE` 冒烟测试）。
- **环境要求**：Developer PowerShell for VS 2022（或已执行 `vcvars64.bat` 的终端），已配置 Python `.venv`。

## 2. 测试步骤

| 步骤 | 操作 | 预期结果 | 实际结果（负责人填写） |
|---|---|---|---|
| 1 | 运行 `ctest --preset test-debug --output-on-failure` 与 `ctest --preset test-shared-debug --output-on-failure` | 静态与动态两组均为 `27/27` 通过，无断言失败或崩溃 | |
| 2 | 查看安装目录 `out\i\static-debug`、`out\i\shared-debug` 中是否包含任何 `glfw` 命名文件 | `0` 个 `glfw` 命名文件，头文件仅包含 `MJQ/Core` 与 `MJQ/Platform` | |
| 3 | 使用 `dumpbin.exe /EXPORTS out\b\windows-msvc-shared\Release\MJQEngine.dll` 检查导出表 | 零 `glfw*` 导出符号，存在 `MJQ::Platform` 符号 | |
| 4 | 运行 `.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug` | `clang-format`、E1 词法扫描、`clang-tidy` 全部 `OK`（退出码 `0`） | |
| 5 | 运行 `.venv\Scripts\python.exe Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` | 退出码均为 `0`，无断链或索引偏差 | |

## 3. 重点确认项

1. **第三方隔离与单聚合 DLL**：确认 `ThirdParty/GLFW/` 仅保留 84 个精简文件，且 `MJQEngine[d].dll` 不泄漏任何 `glfw*` 符号、安装树不包含 `glfw` 头文件或 CMake 配置。
2. **核心文档与规范对齐**：审阅 [Platform.md](../../../Docs/Architecture/Modules/Platform.md) 与 [DevelopmentReport.md](DevelopmentReport.md) 的 AC1–AC8 证据及独立审查整改记录（R01–R06）。
3. **验收后状态切换与提交授权**：确认通过关卡 4 后，是否授权将 `Platform.md` 设为 `Approved`、在 `FeatureCapabilities.md` 中将 `Platform` 标记为“已实现”、将 `Work/Tasks/PlatformModule/*` 与交付报告转为 `Completed`/`Accepted`，以及是否执行 `git commit`。

## 4. 已知的不影响验收的问题

- Linux（Wayland / X11）后端按 `ADR-0006` §6 仅保留枚举预留，1.0 阶段仅在 Windows 上验证。

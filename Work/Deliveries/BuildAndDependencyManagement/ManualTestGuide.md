---
Title: 第三方库管理与 CMake 工程组织 人工测试说明
Summary: 负责人在 Visual Studio 2022/2026 IDE 中进行人工验收的步骤、预期结果和重点确认项
ReadWhen: 人工验收 REQ-0001 时
Status: Final
Owner: MJQ
Created: 2026-12-14
Updated: 2026-12-14
Related: REQ-0001, PROP-0001, ADR-0001
---

# 第三方库管理与 CMake 工程组织 人工测试说明

## 1. 准备

- **运行程序**：使用 Visual Studio 2022（17.14）“打开本地文件夹（Open a local folder）”打开仓库根目录 `e:\MJQEngine`，启动目标为 `MJQMinimalApp.exe` 与 `MJQSmokeTests.exe`（通过 `CMakePresets.json` 自动驱动）。
- **环境要求**：已安装符合 `Docs/Environment/EnvironmentRequirements.md` E02 的组件（“使用 C++ 的桌面开发” + “适用于 Windows 的 C++ CMake 工具” + Windows 11 SDK）。

## 2. 测试步骤

| 步骤 | 操作 | 预期结果 | 实际结果（负责人填写） |
|---|---|---|---|
| 1 | 在 VS 2022 中选择“打开本地文件夹”打开 `e:\MJQEngine` | IDE 自动识别 `CMakePresets.json`，在“配置”下拉框出现 `Windows x64 MSVC (Static, Ninja Multi-Config)` 与 `Shared DLL` 两个预设，配置无报错完成 | 通过（2026-12-14 负责人实测确认） |
| 2 | 在配置构型下拉框依次切换 `Debug`、`Release`、`RelWithDebInfo` 并点击“全部生成” | 无需重新创建构建目录即可切换构建，生成零警告通过 | 通过 |
| 3 | 在“启动项”选择 `MJQMinimalApp.exe`，在 `Source/Core/Src/EngineInfo.cpp`（注：REQ-0006 中已整合替换为 [BuildInfo.cpp](../../../Source/Core/Src/BuildInfo.cpp)）下断点后按 F5 | 命中断点并正常输出 `MJQEngine v0.1.0 \| C++=202002 \| Shared=...`；切换至 `Shared DLL` 预设后同样无需手动拷贝 DLL 即可 F5 运行 | 通过 |
| 4 | 打开 VS“测试资源管理器（Test Explorer）”并运行全部测试 | 能自动发现 Catch2 的 4 条测试用例并全部运行通过 | 通过 |
| 5 | （可选）在根目录新建局部 `CMakeUserPresets.json`（已被 `.gitignore` 忽略）配置 `MJQ_EXTERNAL_APP_DIR` 指向任意本地测试工程 | 重配后外部工程可出现在启动项中并按 F5 联合步入 `Source/` 源码调试，且 `git status` 不显示 `CMakeUserPresets.json` | 可选项（按需使用） |

## 3. 重点确认项

1. 确认 VS 2022 17.14 IDE 下 `Ninja Multi-Config` 的构型切换、启动项发现与 Test Explorer 集成体验符合日常开发预期（若存在阻塞体验问题，可按 `ADR-0001` 第 6 节切回单配置 `Ninja` 预设）。
2. 如在具备 VS 2026 的机器上验证，可补充确认同份 `CMakePresets.json` 无需修改即可直接打开配置。

## 4. 已知的不影响验收的问题

- 脱离 VS IDE 的普通 PowerShell/CMD 终端中直接执行 `cmake --preset windows-msvc` 时，须先在 **Developer PowerShell for VS 2022** 中运行或先执行 `vcvars64.bat` 初始化编译器与内置 `ninja.exe` 环境（符合 `ADR-0001` 设计预期）。


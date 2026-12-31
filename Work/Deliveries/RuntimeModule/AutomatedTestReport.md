---
Title: Runtime 模块自动化测试报告
Summary: REQ-0013 Runtime 模块实际执行的构建、单元测试、集成测试、SDK 消费测试及静态门禁结果
ReadWhen: 验收 REQ-0013 Runtime 模块或排查相关测试结果时
Status: Final
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0013, PROP-0013, ADR-0012, DevelopmentReport.md
---

# Runtime 模块自动化测试报告

## 1. 测试环境

- **操作系统**：Windows（x64）
- **编译器与工具链**：VS 2022 Community（MSVC `19.44.35230.0`）、CMake `3.31.6-msvc6`、Ninja（经 `vcvars64.bat` 加载；显式前置 VS 2022 CMake/Ninja 路径避开系统旧版 CMake 3.22 与 MinGW GCC 8.1）
- **代码检查工具**：`.venv` 下 `clang-format` / `clang-tidy`（LLVM `23.1.4`）

## 2. 实际执行项与结果

| 检查项 | 命令 / 预设 | 结果 | 备注 |
|---|---|---|---|
| 静态全构型编译 | `windows-msvc`（`Debug` / `Release` / `RelWithDebInfo`） | **通过** | 零编译警告、零 `C4251` |
| 共享全构型编译 | `windows-msvc-shared`（`Debug` / `Release` / `RelWithDebInfo`） | **通过** | 零编译警告、零 `C4251` |
| `MJQRuntimeTests`（静态 Debug，整改后） | `out\b\windows-msvc\bin\Debug\MJQRuntimeTests.exe` | **通过** | `125 assertions in 10 test cases` |
| `MJQRuntimeTests`（共享 Debug，整改后） | `out\b\windows-msvc-shared\bin\Debug\MJQRuntimeTests.exe` | **通过** | `125 assertions in 10 test cases` |
| 全量静态测试 | `ctest --preset test-debug` | **111/112 通过** | 10 个 `Runtime.*` 全过；唯一失败为已知技术债务 `TD-0004`（`36 - RHI.RenderPassAndReadback`） |
| 全量共享测试 | `ctest --preset test-shared-debug` | **111/112 通过** | 10 个 `Runtime.*` 全过；唯一失败为已知技术债务 `TD-0004`（`36 - RHI.RenderPassAndReadback`） |
| 静态 SDK 安装 + `ConsumerTest` | `cmake --install` + `out\b\consumer-static\Debug\MJQConsumerTest.exe` | **通过** | 消费 `<MJQ/Engine.h>` 并跑通 CPU 检查与 `Runtime::Run(headless)` 闭环 |
| 共享 SDK 安装 + `ConsumerTest` | `cmake --install` + `out\b\consumer-shared\Debug\MJQConsumerTest.exe` | **通过** | 消费 `<MJQ/Engine.h>` 并跑通 CPU 检查与 `Runtime::Run(headless)` 闭环 |
| 格式检查 | `clang-format --dry-run --Werror`（`Source/Runtime/**`、`Examples/SkyboxApp/Main.cpp`、`Tests/Runtime/*.cpp`） | **通过** | 0 格式违规 |
| E1 异常/RTTI 词法扫描 | `CheckCode.py` `scan_banned_tokens` | **通过** | 0 违禁词 |
| `clang-tidy` 静态分析 | `CheckCode.py` `run_tidy`（`Source/Runtime/**`、`Examples/SkyboxApp/Main.cpp`、`Tests/Runtime/*.cpp`） | **通过** | 整改后 0 告警 |
| 文档与索引检查 | `GenerateDocIndex.py` / `CheckDocs.py` / `GenerateDocIndex.py --check` | **通过** | 0 issues，索引最新 |

> 说明：静态/共享全量 `ctest` 均于整改前实跑（111/112）；第 1 轮代码审查整改后对受影响的 `MJQRuntime`、`MJQEngine` 与 `MJQRuntimeTests`（静态与共享 Debug）完成重编与全量复测（125 assertions / 10 test cases 全过）。未变更下层 7 个模块源码，其余 102 个下层测试未重复执行。

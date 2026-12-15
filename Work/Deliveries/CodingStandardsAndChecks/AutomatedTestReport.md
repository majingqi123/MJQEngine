---
Title: REQ-0002 自动化测试与检查报告
Summary: 记录 REQ-0002 实测环境、工具版本、CheckCode.py 全量检查/自检及双预设构建/测试/安装验证结果
ReadWhen: 验收 REQ-0002 或核查 clang-format/clang-tidy 实测证据时
Status: Final
Owner: MJQ
Created: 2026-12-15
Updated: 2026-12-15
Related: REQ-0002, ADR-0002, DevelopmentReport.md
---

# REQ-0002 自动化测试与检查报告

## 1. 实测环境

- **OS**：Windows x64
- **编译器**：Visual Studio 2022 Community 17.14（MSVC `19.44.35230.0`，`vcvars64.bat`）
- **Python**：`3.14.10`（虚拟环境 `.venv`）
- **检查工具**：`clang-format version 23.1.4`、`clang-tidy (LLVM version 23.1.4)`

## 2. 实际执行与结果汇总

| 序号 | 检查项 | 执行命令 / 范围 | 结果 |
|---|---|---|---|
| 1 | `.venv` 安装锁版工具 | `.venv\Scripts\python.exe -m pip install -r requirements.txt` | **通过**（均为 `23.1.4`） |
| 2 | `.clang-format` 配置解析 | `.venv\Scripts\clang-format.exe --style=file --dump-config` | **通过**（exit 0） |
| 3 | 检查脚本负例自检 | `.venv\Scripts\python.exe Scripts/CheckCode.py --self-test` | **通过**（异常/RTTI 命中、注释/字符串放行、格式违规拒收） |
| 4 | 全量格式/词法/静态检查 | `.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug` | **通过**（5 个文件：`clang-format OK`、`Lexical scan OK`、`clang-tidy OK`；`Tests/ConsumerTest/Main.cpp` 显式提示未纳入主编译数据库） |
| 5 | 静态预设干净配置/构建/测试 | 删除 `out/` → `cmake --preset windows-msvc` → `cmake --build --preset windows-msvc-debug` → `ctest --preset test-debug` | **通过**（4/4 测试通过，无警告） |
| 6 | 动态预设干净配置/构建/测试 | `cmake --preset windows-msvc-shared` → `cmake --build --preset windows-msvc-shared-debug` → `ctest --preset test-shared-debug` | **通过**（4/4 测试通过，无警告） |
| 7 | 安装后使用方端到端测试（静态） | `cmake --install out/b/windows-msvc --config Debug` → 构建并运行 `MJQConsumerTest.exe` | **通过**（`ConsumerTest OK \| Shared=OFF`，exit 0） |
| 8 | 安装后使用方端到端测试（动态） | `cmake --install out/b/windows-msvc-shared --config Debug` → 配置 `PATH=...\bin` 后运行 `MJQConsumerTest.exe` | **通过**（`ConsumerTest OK \| Shared=ON`，exit 0） |

## 3. 备注

- 首次运行 `CheckCode.py --all` 真实拦截了 `Examples/MinimalApp/Main.cpp`（`bugprone-exception-escape`）、`Tests/SmokeTests.cpp`（`performance-inefficient-vector-operation` 及格式）以及 `git ls-files` 漏收未跟踪新头文件问题；修复后重跑全部通过。
- 动态模式下 `MJQConsumerTest.exe` 初次未加 `PATH` 运行返回 `-1073741515`（`STATUS_DLL_NOT_FOUND`），补齐 `out\i\windows-msvc-shared\bin` 至 `PATH` 后正常运行通过。
- 独立代码审查（如有需要）可由负责人在关卡 4 前决定是否另开会话抽查；按工作流要求，本会话未自动提交 Git。

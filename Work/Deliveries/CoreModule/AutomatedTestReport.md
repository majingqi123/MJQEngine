---
Title: Core 模块 自动测试报告
Summary: REQ-0006 Core 模块实际执行的静态/动态单元测试、ConsumerTest、CheckCode 与 CheckDocs 结果记录
ReadWhen: 验收 REQ-0006 时；排查 Core 测试或门禁问题时
Status: Final
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Related: REQ-0006, PROP-0006, ADR-0005, DevelopmentReport.md, ../../Tasks/CoreModule/TestPlan.md
---

# Core 模块 自动测试报告

> 只记录实际执行过的测试与门禁命令。

## 1. 执行环境

- **构建配置**：`windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`），Debug 与 Release 双构型
- **编译器与工具链**：Visual Studio 2022 Community（MSVC 14.44.35207）、CMake 3.27.4、Ninja Multi-Config、LLVM `clang-format` / `clang-tidy` 23.1.4
- **执行命令**：
  - `cmake --preset windows-msvc` / `cmake --build --preset windows-msvc-debug` & `windows-msvc-release` / `ctest --preset test-debug` & `test-release`
  - `cmake --preset windows-msvc-shared` / `cmake --build --preset windows-msvc-shared-debug` & `windows-msvc-shared-release` / `ctest --preset test-shared-debug` & `test-shared-release`
  - `cmake --install` + `Tests/ConsumerTest`（静态与动态）
  - `.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug`
  - `.venv\Scripts\python.exe Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check`

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 单元测试（静态 Debug & Release） | 18 | 18 | 0 | 0 |
| 单元测试（动态 Debug & Release） | 18 | 18 | 0 | 0 |
| 集成测试（`ConsumerTest` 静态 & 动态） | 2 | 2 | 0 | 0 |
| 代码检查（`CheckCode.py --all`） | 30 个文件 | 30 | 0 | 0 |
| 文档与索引检查（`CheckDocs` + `GenerateDocIndex`） | 全仓 | 全通过 | 0 | 0 |
| 着色器编译 / 资源加载 / 自动化辅助测试 | — | — | — | 不适用（`Core` 无渲染或资产加载） |

## 3. 明细

| 用例 / 检查项 | 结果 | 说明 |
|---|---|---|
| `MJQSmokeTests`（4 项） | 通过 | 验证 `BuildInfo` 5 个字段、`GetEngineName()`、`GetEngineVersionString()`、C++20 concepts、UTF-8 与多线程 `CHECK` |
| `MJQCoreTests`（14 项） | 通过 | 覆盖 `Types`、位掩码、`Handle`（64/32 位）、`NativeWindowHandle`、`Error`/`Result<T>`、`Math`（含数字验收点、`TryInverse`、`LookAt`、`Orthographic` 三模式、`Aabb`/`Ray`）、`Memory`（`System`/`Linear`/`Pool`）、`Assert`、`FormatBuffer` 与 4 线程并发 `Logger` |
| `ConsumerTest`（静态 & 动态） | 通过 | 输出 `ConsumerTest OK | Shared=OFF` 与 `ConsumerTest OK | Shared=ON` |
| `CheckCode.py --all` | 通过 | `clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`（0 告警） |
| `CheckDocs.py` & `GenerateDocIndex.py --check` | 通过 | `CheckDocs PASSED: 0 issues found.` 与 `GenerateDocIndex: OK` |

## 4. 失败分析

无失败用例。

## 5. 原始输出

- `ctest --preset test-debug` / `test-shared-debug`：`100% tests passed, 0 tests failed out of 18`
- `ConsumerTest`：`ConsumerTest OK | Shared=OFF`、`ConsumerTest OK | Shared=ON`
- `CheckCode.py --all`：`clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`
- `CheckDocs.py`：`CheckDocs PASSED: 0 issues found.`

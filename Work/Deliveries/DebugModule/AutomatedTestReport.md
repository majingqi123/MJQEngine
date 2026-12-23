---
Title: Debug 模块自动测试报告
Summary: 记录 REQ-0009（MJQ::Debug）在静态/动态 6 组构型下的 Catch2 单元测试、ConsumerTest、DLL 导出检查及代码/文档门禁实际结果
ReadWhen: 验收 Debug 模块时；排查 Debug 相关测试失败时
Status: Final
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0009, PROP-0009, ADR-0008
---

# Debug 模块自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **构建配置**：Static（`windows-msvc`）与 Shared（`windows-msvc-shared`） × `Debug` / `Release` / `RelWithDebInfo`（共 6 组构型）
- **编译器与工具链**：Visual Studio 2022 Community（MSVC `14.44.35207`）、Windows SDK `10.0.26100.0`、Ninja Multi-Config、LLVM `clang-format` / `clang-tidy` `23.1.4`（`.venv`）
- **硬件与显卡**：不适用（`Debug` 模块为纯 CPU 基础设施，零 GPU 依赖）
- **驱动版本**：不适用
- **执行命令**：
  - `cmake --build --preset windows-msvc-{debug,release,relwithdebinfo}`
  - `cmake --build --preset windows-msvc-shared-{debug,release,relwithdebinfo}`
  - `ctest --preset test-debug -R "^D(0|1)" --output-on-failure`
  - `ctest --preset test-shared-debug -R "^D(0|1)" --output-on-failure`
  - `ctest --test-dir out/b/windows-msvc -C {Release,RelWithDebInfo} -R "^D(0|1)" --output-on-failure`
  - `ctest --test-dir out/b/windows-msvc-shared -C {Release,RelWithDebInfo} -R "^D(0|1)" --output-on-failure`
  - `out\consumer\windows-msvc-Debug\MJQConsumerTest.exe` 与 `out\consumer\windows-msvc-shared-Debug\MJQConsumerTest.exe`（前置 `out\i\windows-msvc-shared\bin` 至 `PATH`）
  - `dumpbin /exports out\b\windows-msvc-shared\bin\Debug\MJQEngined.dll`
  - `.venv\Scripts\python.exe Scripts/CheckCode.py --all --jobs 4 --build-dir out/b/windows-msvc --config Debug`
  - `.venv\Scripts\python.exe Scripts/CheckDocs.py` 与 `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check`

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 单元测试（Static × Debug/Release/RelWithDebInfo，`D01`–`D16`） | 48 | 48 | 0 | 0 |
| 单元测试（Shared × Debug/Release/RelWithDebInfo，`D01`–`D16`） | 48 | 48 | 0 | 0 |
| 全量回归单测（第 1 轮 Static / Shared Debug 全量 55 项） | 110 | 110 | 0 | 0 |
| SDK 消费端测试（`ConsumerTest` Static/Shared Debug） | 2 | 2 | 0 | 0 |
| 静态与文档门禁（`CheckCode` / `CheckDocs` / `GenerateDocIndex`） | 3 | 3 | 0 | 0 |
| 头文件纯 ASCII 扫描 & DLL 导出表检查 | 2 | 2 | 0 | 0 |
| 集成 / API / 着色器 / 自动化辅助测试 | — | — | — | — |

## 3. 明细

| 用例 / 门禁 | 结果 | 说明 |
|---|---|---|
| `D01` lifecycle and move safety | 通过 | 6 组构型全通过；覆盖默认构造、移动后安全与 `Reset()` |
| `D02` allocator pairing and failure injection | 通过 | 6 组构型全通过；确认帧循环零堆分配及逐次分配失败回滚零泄漏 |
| `D03` config validation and zero-capacity degeneration | 通过 | 6 组构型全通过 |
| `D04` runtime switches | 通过 | 6 组构型全通过 |
| `D05` frame state machine and illegal sequences | 通过 | 6 组构型全通过 |
| `D06` virtual clock rollback and delta clamp | 通过 | 6 组构型全通过 |
| `D07` nested scopes overflow balance and unclosed reset | 通过 | 6 组构型全通过（含 R03 帧内动态开关平衡测试） |
| `D08` metric append and ring history | 通过 | 6 组构型全通过 |
| `D09` ASCII filtering and truncation | 通过 | 6 组构型全通过 |
| `D10` nine primitives and non-finite guards | 通过 | 6 组构型全通过（含 R01 `+Inf`/`NaN` 时长、大数值溢出零泄漏及 R04 零/非单位四元数） |
| `D11` frustum clip depth modes | 通过 | 6 组构型全通过（`ZeroToOne` / `ReversedZeroToOne` / `MinusOneToOne`） |
| `D12` color endianness and vertex layout | 通过 | 6 组构型全通过 |
| `D13` dual buckets timed decay and stable compaction | 通过 | 6 组构型全通过 |
| `D14` atomic whole-primitive drop | 通过 | 6 组构型全通过 |
| `D15` frozen snapshot stability | 通过 | 6 组构型全通过 |
| `D16` summary formatting and log safety | 通过 | 6 组构型全通过（含 R02 `FormatBuffer<8U>` 截断标志与 R05 单缓冲 `LogSummary`） |
| `ConsumerTest`（Static Debug） | 通过 | 输出 `ConsumerTest OK | Shared=OFF`，退出码 `0` |
| `ConsumerTest`（Shared Debug） | 通过 | 输出 `ConsumerTest OK | Shared=ON`，退出码 `0` |
| `CheckCode.py --all --jobs 4` | 通过 | 92 目标文件：`clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`，退出码 `0` |
| `CheckDocs.py` | 通过 | `CheckDocs PASSED: 0 issues found.`，退出码 `0` |
| `GenerateDocIndex.py --check` | 通过 | `GenerateDocIndex: OK (42 entries up-to-date).`，退出码 `0` |
| 头文件纯 ASCII 扫描 & `dumpbin /exports` | 通过 | `ASCII_OK`；`MJQEngined.dll` 导出 `MJQ::Debug::DebugContext` 与 `ScopedTimer`，无异常符号泄漏 |

## 4. 失败分析

最终审查版代码无失败用例。

（过程记录：第 1 轮整改期间，Windows 默认高并发 `clang-tidy` 曾出现偶发 `Unable to create process` / `exit 101`；切换 `--jobs 4` 后稳定通过且退出码为 `0`。）

## 5. 原始输出

关键最终验证输出摘要：
- `windows-msvc-debug` / `windows-msvc-shared-debug`（复审）：`100% tests passed, 0 tests failed out of 16`（退出码 `0`）
- `windows-msvc` / `windows-msvc-shared` 的 `Release` 与 `RelWithDebInfo` 构建及测试：`ALL_RELEASE_CHECKS_OK`、`VerifyExit=0`，每组 `100% tests passed, 0 tests failed out of 16`
- `ConsumerTest`：`ConsumerTest OK | Shared=OFF`（退出码 `0`）、`ConsumerTest OK | Shared=ON`（退出码 `0`）
- `CheckCode.py --all --jobs 4 --build-dir out/b/windows-msvc --config Debug`：`CheckCodeExit=0`
- `CheckDocs.py`：`CheckDocs PASSED: 0 issues found.`
- `GenerateDocIndex.py --check`：`GenerateDocIndex: OK (42 entries up-to-date).`

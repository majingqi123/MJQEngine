---
Title: Platform 模块 自动测试报告
Summary: REQ-0007 Platform 模块实际执行的 Static/Shared 6 预设构建与单元测试、ConsumerTest、DLL 导出表审计及代码/文档门禁结果
ReadWhen: 验收 REQ-0007 时；排查 Platform 相关测试或构建失败时
Status: Final
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0007, PROP-0007, ADR-0006, ../../Tasks/PlatformModule/TestPlan.md
---

# Platform 模块 自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **操作系统**：Windows x64
- **构建配置**：Static（`windows-msvc`）与 Shared（`windows-msvc-shared`）× `Debug` / `Release` / `RelWithDebInfo`（共 6 组预设）
- **编译器与工具链**：Visual Studio 2022 Community MSVC `14.44.35207`、Windows SDK `10.0.26100.0`、CMake `3.27.4`、Ninja `1.12.1`、Python `.venv`（`clang-format` `23.1.4`、`clang-tidy` `23.1.4`）
- **硬件与显卡 / 驱动版本**：—（本任务使用 `GLFW_NO_API`，不创建图形上下文或调用 GPU API；桌面会话运行 Win32 隐藏窗口冒烟测试）
- **执行命令**：

```powershell
# 静态分析与格式化（需 VS 2022 vcvars64.bat 环境）
.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug

# 6 组预设构建与 CTest（需 VS 2022 vcvars64.bat 环境）
cmake --build --preset windows-msvc-debug && ctest --preset test-debug --output-on-failure
cmake --build --preset windows-msvc-release && ctest --preset test-release --output-on-failure
cmake --build --preset windows-msvc-relwithdebinfo && ctest --preset test-relwithdebinfo --output-on-failure
cmake --build --preset windows-msvc-shared-debug && ctest --preset test-shared-debug --output-on-failure
cmake --build --preset windows-msvc-shared-release && ctest --preset test-shared-release --output-on-failure
cmake --build --preset windows-msvc-shared-relwithdebinfo && ctest --preset test-shared-relwithdebinfo --output-on-failure

# SDK 安装与 4 组 ConsumerTest
cmake --install out/b/windows-msvc --config Debug --prefix out/i/static-debug
cmake --install out/b/windows-msvc --config Release --prefix out/i/static-release
cmake --install out/b/windows-msvc-shared --config Debug --prefix out/i/shared-debug
cmake --install out/b/windows-msvc-shared --config Release --prefix out/i/shared-release
# 分别构建并运行 out/b/consumer-{static,shared}-{debug,release}（Shared 模式前置对应 out/i/shared-*/bin 到 PATH）

# DLL 导出表审计
dumpbin.exe /EXPORTS out\b\windows-msvc-shared\Debug\MJQEngined.dll
dumpbin.exe /EXPORTS out\b\windows-msvc-shared\Release\MJQEngine.dll

# 文档与索引门禁
.venv\Scripts\python.exe Scripts/CheckDocs.py
.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check
```

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 单元测试（6 预设 × 27 用例：`Core` 18 + `Platform` 9） | 162 | 162 | 0 | 0 |
| SDK 消费端测试（`ConsumerTest`：Static/Shared × Debug/Release） | 4 | 4 | 0 | 0 |
| DLL 导出表审计（`dumpbin /EXPORTS`：`glfw*` 零泄漏 + 安装树 0 `glfw` 文件） | 3 | 3 | 0 | 0 |
| 静态与文档门禁（`CheckCode.py --all` / `CheckDocs.py` / `GenerateDocIndex.py --check`） | 3 | 3 | 0 | 0 |
| 集成 / API 测试（Linux Wayland / X11） | — | — | — | — |
| 着色器编译 / 资源加载测试 | — | — | — | — |
| 自动化辅助测试 | — | — | — | — |

> 注：1.0 仅在 Windows 平台验证（`ADR-0006` §6），Linux（Wayland/X11）后端仅保留枚举预留，不适用本阶段执行。

## 3. 明细

| 用例 | 结果 | 说明 |
|---|---|---|
| `windows-msvc-debug` / `test-debug` | 通过 | 27/27 通过（3.96s），0 编译/链接警告 |
| `windows-msvc-release` / `test-release` | 通过 | 27/27 通过（2.57s），0 编译/链接警告 |
| `windows-msvc-relwithdebinfo` / `test-relwithdebinfo` | 通过 | 27/27 通过（3.50s），0 编译/链接警告 |
| `windows-msvc-shared-debug` / `test-shared-debug` | 通过 | 27/27 通过（3.92s），0 编译/链接警告（零 `C4251`、零 `LNK4098`） |
| `windows-msvc-shared-release` / `test-shared-release` | 通过 | 27/27 通过（2.57s），0 编译/链接警告（零 `C4251`、零 `LNK4098`） |
| `windows-msvc-shared-relwithdebinfo` / `test-shared-relwithdebinfo` | 通过 | 27/27 通过（3.04s），0 编译/链接警告（零 `C4251`、零 `LNK4098`） |
| `Clock provides monotonic high-resolution timestamps` | 通过 | 验证 `Clock` 独立单调性与递增 |
| `FrameTimer deterministic tick, clamping, and monotonicity` | 通过 | 验证首帧 `0`、上限钳制与单调帧序 |
| `FileSystem UTF-8 read, write, BOM stripping, empty file, and error handling` | 通过 | 验证空文件零分配、BOM 剥离、非法 UTF-8 与覆盖写 |
| `FileSystem path normalization and decomposition` | 通过 | 验证词法规范化、UNC 共享根 `//server/share/` 保留与路径拆分 |
| `FileSystem supports Win32 paths longer than MAX_PATH` | 通过 | 验证 `> 260` 字符长路径读写与 `mjq_longpath` 临时目录清理 |
| `InputState key edge latching, repeat filtering, and bounds safety` | 通过 | 验证越界/`Unknown` 安全忽略、Repeat 过滤、边沿锁存与失焦释放 |
| `InputState cursor anchor suppression and delta accumulation` | 通过 | 验证位移累加、滚轮重置、`OnFocusLost()` 与 `ResetCursorDeltaAnchor()` 零跳变 |
| `PlatformSystem Null backend lifecycle, dual-init guard, and allocator pairing` | 通过 | 验证 CAS 双实例防护、16B 头分配器配对、`SetTitle` 非法 UTF-8/`\0` 拒收、移动赋值与 `title=nullptr` |
| `Win32 hidden GLFW_NO_API window exposes matching GWLP_HINSTANCE handle` | 通过 | Static 与 Shared DLL 双模式下均校验 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)` 一致 |
| `ConsumerTest`（Static Debug / Release） | 通过 | `ConsumerTest OK \| Shared=OFF` |
| `ConsumerTest`（Shared Debug / Release） | 通过 | `ConsumerTest OK \| Shared=ON` |
| `dumpbin /EXPORTS`（`MJQEngined.dll` / `MJQEngine.dll`） | 通过 | Debug/Release 均为 `0` 个 `glfw` 导出匹配；Release 检出 `123` 个 `MJQ::Platform` 导出符号 |
| `CheckCode.py --all`（51 个文件） | 通过 | `clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`（exit 0） |
| `CheckDocs.py` / `GenerateDocIndex.py --check` | 通过 | `CheckDocs.py` 与 `GenerateDocIndex.py --check` 均 0 问题通过（exit 0） |

## 4. 失败分析

最终版本无任何失败用例。实施与审查整改期间发现并已闭环的问题：
1. 初次 `CheckCode.py --all` 报告 `clang-format` 差异与 8 个文件中的 `clang-tidy` 告警（`bugprone-signed-bitwise`、`_udiv128` Clang 解析、`bugprone-suspicious-stringview-data-usage`、`misc-redundant-expression`、`bugprone-branch-clone`、`clang-analyzer-unix.cstring.NullArg`、`performance-no-int-to-ptr`、`readability-identifier-naming`、`EnumCastOutOfRange`、`use-after-move`），已全部修复至零告警通过。
2. 独立代码审查第 1 轮 R06 回归测试实测检出 `GetParentPath("//server/share/")` 截断为 `"//server/share"`，已在 `FileSystem.cpp` 新增 `IsUncShareRoot()` 修复并复测全绿。

## 5. 原始输出

- `CheckCode.py --all` 关键输出：
  ```text
  [1/3] clang-format (clang-format version 23.1.4)
    clang-format: OK
  [2/3] Lexical scan for banned exception/RTTI tokens in Source/ (ADR-0002 E1)
    Lexical scan: OK
  [3/3] clang-tidy (LLVM version 23.1.4)
    clang-tidy: OK
  ```
- 6 预设 CTest 关键输出（均 `0` 警告）：
  ```text
  windows-msvc-debug:               100% tests passed, 0 tests failed out of 27 (Total Test time = 3.96 sec)
  windows-msvc-release:             100% tests passed, 0 tests failed out of 27 (Total Test time = 2.57 sec)
  windows-msvc-relwithdebinfo:      100% tests passed, 0 tests failed out of 27 (Total Test time = 3.50 sec)
  windows-msvc-shared-debug:        100% tests passed, 0 tests failed out of 27 (Total Test time = 3.92 sec)
  windows-msvc-shared-release:      100% tests passed, 0 tests failed out of 27 (Total Test time = 2.57 sec)
  windows-msvc-shared-relwithdebinfo: 100% tests passed, 0 tests failed out of 27 (Total Test time = 3.04 sec)
  ```
- `ConsumerTest` 关键输出：
  ```text
  ConsumerTest OK | Shared=OFF
  ConsumerTest OK | Shared=OFF
  ConsumerTest OK | Shared=ON
  ConsumerTest OK | Shared=ON
  ```
- `dumpbin /EXPORTS` 关键输出：
  ```text
  Debug DLL glfw export matches: 0
  Release DLL glfw export matches: 0
  Release DLL MJQ::Platform export matches: 123
  ```

---
Title: RHI 抽象层与 OpenGL 后端 自动测试报告
Summary: REQ-0008 RHI 模块实际执行的 Static/Shared 6 预设构建与单元测试、GL43/GL45 双档位 GPU 实机测试、ConsumerTest、DLL 导出表审计及代码/文档门禁结果
ReadWhen: 验收 REQ-0008 时；排查 RHI 相关测试或构建失败时
Status: Final
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0008, PROP-0008, ADR-0007, ../../Tasks/RHIAndOpenGLBackend/TestPlan.md
---

# RHI 抽象层与 OpenGL 后端 自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **操作系统**：Windows x64
- **构建配置**：Static（`windows-msvc`）与 Shared（`windows-msvc-shared`）× `Debug` / `Release` / `RelWithDebInfo`（共 6 组预设）
- **编译器与工具链**：Visual Studio 2022 Community MSVC `14.44`、CMake ≥ 3.27、`Ninja Multi-Config`、Python `.venv`（`clang-format` `23.1.4`、`clang-tidy` `23.1.4`）
- **硬件与显卡 / 驱动版本**：`NVIDIA GeForce RTX 3050`（驱动 `32.0.15.6094`）
- **执行命令**：

```powershell
# 静态分析与格式化（VS 2022 vcvars64.bat 环境）
.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug --jobs 2

# 6 组预设 CTest
ctest --preset test-debug --output-on-failure
ctest --preset test-release --output-on-failure
ctest --preset test-relwithdebinfo --output-on-failure
ctest --preset test-shared-debug --output-on-failure
ctest --preset test-shared-release --output-on-failure
ctest --preset test-shared-relwithdebinfo --output-on-failure

# 独立验证 RHI 双档位（GL43 / GL45）测试与 0 跳过
out\b\windows-msvc\bin\Debug\MJQRHITests.exe

# ConsumerTest 与安装树/导出表审计
out\consumer\windows-msvc-Debug\MJQConsumerTest.exe
out\consumer\windows-msvc-shared-Debug\MJQConsumerTest.exe
dumpbin /EXPORTS out\b\windows-msvc-shared\bin\Debug\MJQEngined.dll | findstr /I glad

# 文档、索引与环境门禁
.venv\Scripts\python.exe Scripts/CheckDocs.py
.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check
.venv\Scripts\python.exe Scripts/CheckEnvironment.py --ci
```

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 单元测试（6 预设 × 39 用例：`Core` 18 + `Platform` 9 + `RHI` 12） | 234 | 234 | 0 | 0 |
| `MJQRHITests.exe` 双档位（`GL43` / `GL45`）实机断言（0 跳过） | 774 | 774 | 0 | 0 |
| SDK 消费端测试（`ConsumerTest`：Static/Shared Debug） | 2 | 2 | 0 | 0 |
| 安装树与 DLL 导出表审计（`glad`/`KHR` 零头文件、`MJQEngined.dll` 零 `glad*` 符号） | 3 | 3 | 0 | 0 |
| 代码、文档、索引与环境门禁（`CheckCode` / `CheckDocs` / `GenerateDocIndex` / `CheckEnvironment`） | 4 | 4 | 0 | 0 |
| 集成测试（CI Mesa `llvmpipe` E10 / Vulkan / DX12） | — | — | — | 独立后续任务（按 `REQ-0008` 范围不纳入本轮） |

## 3. 详细结果

1. **6 组预设 `ctest`**：`test-debug`、`test-release`、`test-relwithdebinfo`、`test-shared-debug`、`test-shared-release`、`test-shared-relwithdebinfo` 均输出 `100% tests passed, 0 tests failed out of 39`。
2. **`MJQRHITests.exe`**：`All tests passed (774 assertions in 12 test cases)`，RTX 3050 上 `OpenGLVersion::GL43` 与 `OpenGLVersion::GL45` 参数化路径均实机跑通且 **0 跳过**。
3. **`ConsumerTest` 与导出隔离**：`out/consumer/windows-msvc-Debug/MJQConsumerTest.exe`（`ConsumerTest OK | Shared=OFF`）与 `out/consumer/windows-msvc-shared-Debug/MJQConsumerTest.exe`（`ConsumerTest OK | Shared=ON`）通过；`out/i/windows-msvc` 与 `out/i/windows-msvc-shared` 均无 `glad`/`KHR` 目录；`dumpbin /EXPORTS MJQEngined.dll` 输出 `NO_GLAD_EXPORTS`。
4. **代码与文档门禁**：`CheckCode.py --all --jobs 2`（77 个文件：`clang-format: OK`、E1 词法扫描 `OK`、`clang-tidy: OK`）、`CheckDocs.py`（`CheckDocs PASSED: 0 issues found.`）、`GenerateDocIndex.py --check`（`OK`）、`CheckEnvironment.py --ci`（0 错误）全部通过。

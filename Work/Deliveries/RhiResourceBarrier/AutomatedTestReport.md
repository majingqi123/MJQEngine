---
Title: RHI 显式 Resource Barrier 自动测试报告
Summary: 记录 REQ-0015 实际执行的静态/共享双形态构建测试、ConsumerTest 及 CheckCode/CheckDocs 门禁结果
ReadWhen: 验收 REQ-0015 时；排查 RHI Barrier 相关测试或门禁问题时
Status: Final
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: REQ-0015, PROP-0015, ADR-0014
---

# RHI 显式 Resource Barrier 自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **构建配置**：Static（`windows-msvc`）Debug + Shared（`windows-msvc-shared`）Debug
- **编译器与工具链**：Windows x64、Visual Studio 2022 Community 17.14.46（MSVC 14.44.35207）、Ninja Multi-Config、LLVM 23.1.4（`clang-format` / `clang-tidy`）
- **图形后端**：OpenGL 4.3 Core（默认非 DSA）与 OpenGL 4.5 Core（可选 DSA），headless 上下文
- **核心执行命令**：
  - `cmake --preset windows-msvc && cmake --build --preset windows-msvc-debug && ctest --preset test-debug --output-on-failure`
  - `cmake --preset windows-msvc-shared && cmake --build --preset windows-msvc-shared-debug && ctest --preset test-shared-debug --output-on-failure`
  - 整改后：`ctest --preset test-debug -R ^RHI\. --output-on-failure` 与 `ctest --preset test-shared-debug -R ^RHI\. --output-on-failure`
  - SDK 安装与消费端：`cmake --install` + `Tests/ConsumerTest`（Static Debug 与 Shared Debug）
  - 门禁：`.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check`

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 单元测试与回归测试（Static Debug 全量） | 116 | 116 | 0 | 0 |
| 单元测试与回归测试（Shared Debug 全量） | 116 | 116 | 0 | 0 |
| 整改后 `RHI.*` 复测（Static / Shared Debug 各 16 项） | 32 | 32 | 0 | 0 |
| SDK 消费端测试（`ConsumerTest` Static / Shared Debug） | 2 | 2 | 0 | 0 |
| 静态与文档门禁（`CheckCode` / `CheckDocs` / `GenerateDocIndex`） | 3 | 3 | 0 | 0 |
| Release / RelWithDebInfo 配置构建与测试 | — | — | — | 未执行（留由 CI 矩阵覆盖） |
| `CopySrc` / `CopyDst` 端到端 GPU 拷贝 | — | — | — | 不适用（当前无 Copy 指令消费者，仅做预校验与编译期真值表断言） |

## 3. 明细

| 用例 / 检查项 | 结果 | 说明 |
|---|---|---|
| `RHI.BarrierTypesAndError` | 通过（Static + Shared） | 校验哨兵常量、`sizeof == 16/32`、`is_trivially_copyable_v`、`is_standard_layout_v`、`InvalidBarrier = 526` 与错误字符串 |
| `RHI.CommandListBarrierEncoding` | 通过（Static + Shared） | 混合 Texture+Buffer、仅 Buffer 调用、`std::vector` 2048 项跨 64 KB 载荷、空 span no-op、未 `Begin()` / Pass 内空 span 粘性错误、`Reset()` 恢复 |
| `ComputeTextureBarrierBits` / `ComputeBufferBarrierBits` `static_assert` | 通过（编译期） | 覆盖 `Undefined -> *`、只读→只读、同态（含写态 WAW）均为 `0U`，以及全部写态→不同合法态的目标位掩码 |
| `RHI.OpenGL.ResourceBarrierValidPaths`（GL 4.3 & GL 4.5） | 通过（Static + Shared） | `CreateDeviceOrSkip` + `CountingLogSink` 零 GL 错误；Pass 1 清屏 `colorTex` 绿色 → Barrier → Pass 2 实际采样 `colorTex` 到 `targetTex` 并读回中心像素为 `(0, 255, 0)`；覆盖 `DepthStencilWrite`/`Read`、`TexCube` 子面、Buffer 子范围及 2048 项大批量提交 |
| `RHI.OpenGL.ResourceBarrierValidation` | 通过（Static + Shared） | 覆盖无效/跨设备/已销毁 Texture 与 Buffer 句柄；`afterState` 与 `beforeState` 的 `Undefined`/`Present`/`0xFFFFU`/格式错配/Usage 错配/Buffer `ShaderRead`；`baseMipLevel`/`mipLevelCount`/`baseArrayLayer`/`arrayLayerCount`（含 `0`、`0xFFFFFFFEU`、`TexCube 4+3>6`）与 Buffer `offset`/`sizeBytes`（含 `0` 与溢出）边界 |
| `ConsumerTest`（Static Debug） | 通过 | `Barrier.h` 已安装至 `out/i/windows-msvc/include/MJQ/RHI/Barrier.h`，编译运行成功 |
| `ConsumerTest`（Shared Debug） | 通过 | `Barrier.h` 已安装至 `out/i/windows-msvc-shared/include/MJQ/RHI/Barrier.h`，编译运行输出 `ConsumerTest OK \| Shared=ON` |
| `CheckCode.py --all --build-dir out/b/windows-msvc --config Debug` | 通过 | 163 个文件，`clang-format` / E1 词法 / `clang-tidy` 均 OK（exit 0） |
| `CheckDocs.py` | 通过 | `PASSED: 0 issues found`（exit 0） |
| `GenerateDocIndex.py --check` | 通过 | `OK (56 entries up-to-date)`（exit 0） |

## 4. 失败分析

无最终失败项。实施过程早期曾遇到两类问题并已当场修复闭环：
1. `OpenGLSubmit.cpp` 编辑时产生一处重复辅助函数块，移除重复块后编译通过；
2. `Tests/RHI/` 初版 `CheckCode.py` 报 6 处 `clang-analyzer-optin.core.EnumCastOutOfRange`，通过改用 `static_cast<std::uint32_t>(ToErrorCode(...))`、复用 `MJQ::Core::operator|` 与为故意越界用例 `0xFFFFU` 添加带理由的 `NOLINTNEXTLINE` 后全量通过。

## 5. 原始输出

关键输出摘要：
- 静态全量 `ctest --preset test-debug`：`100% tests passed, 0 tests failed out of 116`（78.42 sec）
- 共享全量 `ctest --preset test-shared-debug`：`100% tests passed, 0 tests failed out of 116`（137.80 sec）
- 整改后 `ctest --preset test-debug -R ^RHI\.`：`100% tests passed, 0 tests failed out of 16`
- 整改后 `ctest --preset test-shared-debug -R ^RHI\.`：`100% tests passed, 0 tests failed out of 16`
- `ConsumerTest`：`ConsumerTest OK | Shared=ON`（静态与共享均 exit 0）
- `CheckCode.py --all`：`CheckCode PASSED: 0 issues found.`（163 个文件，exit 0）
- `CheckDocs.py`：`CheckDocs PASSED: 0 issues found.`
- `GenerateDocIndex.py --check`：`GenerateDocIndex: OK (56 entries up-to-date).`

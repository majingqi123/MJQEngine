---
Title: Renderer 轻量 Render Graph 自动测试报告
Summary: 记录 REQ-0016 实际执行的静态/共享双形态构建测试、ConsumerTest 及 clang-format/clang-tidy/CheckDocs 检查结果
ReadWhen: 验收 REQ-0016 时；排查 Render Graph 相关测试或门禁问题时
Status: Final
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: REQ-0016, PROP-0016, ADR-0015
---

# Renderer 轻量 Render Graph 自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **构建配置**：Static（`windows-msvc`）Debug + Shared（`windows-msvc-shared`）Debug
- **编译器与工具链**：Windows x64、Visual Studio 2022 Community 17.14.46（MSVC 14.44.35207）、Ninja Multi-Config、LLVM 23.1.4（`clang-format` / `clang-tidy`）
- **图形后端**：OpenGL 4.3 Core（默认非 DSA）与 OpenGL 4.5 Core（可选 DSA），headless 上下文
- **核心执行命令**：
  - `cmake --build --preset windows-msvc-debug` && `ctest --preset test-debug --output-on-failure`
  - `cmake --build --preset windows-msvc-shared-debug` && `ctest --preset test-shared-debug --output-on-failure`
  - `cmake --install` + `Tests/ConsumerTest`（`Ninja Multi-Config` Debug，Static 与 Shared）
  - `.venv\Scripts\clang-format.exe --dry-run --Werror -style=file <changed files>`
  - `.venv\Scripts\clang-tidy.exe`（针对 `ForwardPipeline.cpp`、`RenderGraph.cpp`、`RenderGraphTransientPool.cpp`、`RenderSystem.cpp`、`RenderGraphCpuTests.cpp`、`RendererGpuTests.cpp`，剥离 `/Zc:preprocessor`）
  - `.venv\Scripts\python.exe Scripts/CheckDocs.py` 与 `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check`

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 单元测试与集成测试（Static Debug 全量） | 128 | 128 | 0 | 0 |
| 单元测试与集成测试（Shared Debug 全量） | 128 | 128 | 0 | 0 |
| SDK 消费端测试（`ConsumerTest` Static / Shared Debug） | 2 | 2 | 0 | 0 |
| `clang-format --dry-run --Werror`（改动 C++ 文件） | 9 | 9 | 0 | 0 |
| `clang-tidy`（改动 `.cpp` 文件，剥离 `/Zc:preprocessor`） | 6 | 6 | 0 | 0 |
| `CheckDocs.py` & `GenerateDocIndex.py --check` | 2 | 2 | 0 | 0 |
| `Scripts/CheckCode.py` 整脚本 | — | — | — | 未通过（本机 Python→`git.exe` 触发 `0xC0000005` / `rc=3221225477`，已改用直跑 `clang-format` + `clang-tidy` 验证，CI 复核） |
| Release / RelWithDebInfo 配置构建与测试 | — | — | — | 未执行（留由 CI 矩阵覆盖） |

## 3. 明细

| 用例 / 检查项 | 结果 | 说明 |
|---|---|---|
| `RenderGraph C01 initialize validation and capacity limits` | 通过（Static + Shared） | 校验 `maxPasses == 0` / `> 64` 拒绝与资源/Pass 容量上限 `CapacityExceeded` |
| `RenderGraph C02 empty graph and single SwapChain pass` | 通过（Static + Shared） | 空图与单 Pass `SwapChain` 零 Barrier；计数分配器验证稳态 `Reset`→`Compile` 零堆分配 |
| `RenderGraph C03-C04 diamond DAG and deterministic tie-break` | 通过（Static + Shared） | 菱形 DAG 拓扑序及 `std::countr_zero` 声明序号最小优先确定性 |
| `RenderGraph C05 fan-out WAR and WAW ordering` | 通过（Static + Shared） | `A写 → B,C读 → D写` 顺序与 `ShaderRead → ColorAttachment` Barrier 衔接 |
| `RenderGraph C06 cycle detection` | 通过（Static + Shared） | 显式环路被拒并返回 `InvalidArgument` |
| `RenderGraph C07-C08 state validation and unwritten transient rejection` | 通过（Static + Shared） | 重复访问、未写瞬态读、Buffer `ShaderRead`、`Present` 与深度格式错配均返回 `InvalidArgument` |
| `RenderGraph C09-C11 dead-pass culling and readsPrevious` | 通过（Static + Shared） | 覆盖死写剔除、`readsPrevious=true` 保活上游与 WAW 同态 Barrier 保留 |
| `RenderGraph C12 SwapChain filtering and WAW barrier preservation` | 通过（Static + Shared） | Round 1 新增独立用例：`SwapChain` 零纹理 Barrier，外部连续写→写 WAW 同态保留 |
| `RenderGraph C13-C14 external finalState epilogue and ImportBuffer` | 通过（Static + Shared） | 全剔除时仍发射 `initial → final` epilogue；`ImportBuffer` 自动推导 `CopyDst → UniformBuffer` |
| `RenderGraph C15-C18 transient slot reuse, fake pool eviction, rollback and failure reset` | 通过（Static + Shared） | 帧内非重叠逻辑槽位复用、跨帧零重建、`Execute` 失败与模拟 `End()`/`Submit()` 失败重置 `Undefined`、全占用 `CapacityExceeded`、`maxIdleFrames=4` 回收、`Realize` 失败整体回滚 |
| `RenderGraph G01-G03`（`GL43` & `GL45`） | 通过（Static + Shared） | 双独立输出纹理 `outColorRed` / `outColorGreen` 验证红/绿像素回读、单槽位复用零串扰、`ClearGreen` Barrier 及 Pass 内非法 `ResourceBarrier` 粘性错误 |
| 现有 `MJQRendererTests` / `MJQRuntimeTests` 及全仓库其余单测 | 通过（Static + Shared） | 全部零回归 |
| `ConsumerTest`（Static Debug） | 通过 | `find_package(MJQEngine)` 编译运行成功 |
| `ConsumerTest`（Shared Debug） | 通过 | `ConsumerTest OK | Shared=ON` |
| `git diff Source/Renderer/Include/` | 通过 | 空输出，公共头文件零修改 |

## 4. 失败分析

无最终失败项。实施期修复的问题：
1. 初版 `RenderGraph.cpp` 误用不存在的 `MJQ_LOG_ERROR` 宏，已改为 `Log.h` 提供的 `MJQ_LOG_CRITICAL`；
2. 初版 `RenderGraphCpuTests.cpp` 假句柄 `raw = 1U`（generation 为 0）导致 `IsValid()` 返回 `false`，已补充 `MakeFakeHandle<T>`（`(1ULL << 32U) | index`）；
3. 初版 `C15-C18` 断言 `LiveAllocations() == 0` 时 `CommandList` 仍在作用域内，收紧作用域后归零通过；
4. 初版 `clang-tidy` 提示 `ArrayBound`、`EnumCastOutOfRange` 与 `bugprone-exception-escape`（测试中 `std::vector::push_back` 置于 `noexcept` 回调），已全部以干净方式修复（零 `NOLINT` 压制）。

## 5. 原始输出

- `clang-format --dry-run --Werror`：exit 0
- `clang-tidy`（Round 2 复跑 5 个改动 `.cpp`）：`TIDY ForwardPipeline.cpp rc= 0` / `RenderGraph.cpp rc= 0` / `RenderGraphTransientPool.cpp rc= 0` / `RenderGraphCpuTests.cpp rc= 0` / `RendererGpuTests.cpp rc= 0`（`RenderSystem.cpp` Round 1 亦为 `rc= 0`）
- `ctest --preset test-debug`：`100% tests passed, 0 tests failed out of 128`
- `ctest --preset test-shared-debug`：`100% tests passed, 0 tests failed out of 128`（`87.18 sec`）
- `ConsumerTest`：`=== STATIC CONSUMER OK ===`、`ConsumerTest OK | Shared=ON`、`=== SHARED CONSUMER OK ===`
- `CheckDocs.py`：`CheckDocs PASSED: 0 issues found.`
- `GenerateDocIndex.py --check`：`GenerateDocIndex: OK (57 entries up-to-date).`

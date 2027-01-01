---
Title: Renderer 轻量 Render Graph 任务列表
Summary: REQ-0016 的 6 项实施任务拆分、依赖关系、允许修改范围与当前进度
ReadWhen: 实施本功能时；中断后恢复工作时
Status: Draft
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: REQ-0016, PROP-0016, ADR-0015, ImplementationPlan.md, TestPlan.md
---

# Renderer 轻量 Render Graph 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 实现与 RHI 解耦的 `RenderGraphTransientPool` | 无 | Done |
| T02 | 实现 `RenderGraph` 核心（双位矩阵 + 三阶段 + 只读检查） | T01 | Done |
| T03 | 接入 `RenderSystem` 并迁移 `ForwardPipeline`（含 CMake） | T02 | Done |
| T04 | 编写纯 CPU 单元测试 `RenderGraphCpuTests.cpp`（C01～C18） | T03 | Done |
| T05 | 扩展 OpenGL 4.3/4.5+ GPU 集成测试 `RendererGpuTests.cpp`（G01～G05） | T03 | Done |
| T06 | 双形态构建、全量门禁、独立代码审查闭环与交付准备 | T04, T05 | Done |

## 任务详情

### T01 实现与 RHI 解耦的 `RenderGraphTransientPool`

- **输入**：`PROP-0016` v2、`ADR-0015`、`Source/RHI/Include/MJQ/RHI/{Resources,Barrier,RhiHandles}.h`。
- **输出**：`RenderGraphTransientPool.h`、`RenderGraphTransientPool.cpp`。
- **允许修改的文件**：
  - `Source/Renderer/Src/RenderGraphTransientPool.h`
  - `Source/Renderer/Src/RenderGraphTransientPool.cpp`
- **验收标准**：
  - 通过 `RgPoolBackend { create, destroy, userData }` 解耦 `RHI::Device`；
  - 精确按 `RHI::TextureDesc` 关键字段匹配跨帧池化复用；
  - 支持 `AcquireTexture` / `ReleaseFrameLeases` / `SetSlotLastState` / `ResetTouchedSlotsToUndefined` / `AdvanceFrame`；
  - `maxIdleFrames = 4` 空闲过期回收，`maxPooledTextures = 32` 上限淘汰（优先淘汰规格不同且最久空闲槽），全占用返回 `CapacityExceeded`；
  - 零异常/零 RTTI/零 STL 容器暴露，`Core::Allocator*` 预分配。
- **备注**：待关卡 3 授权 L2 后启动。

### T02 实现 `RenderGraph` 核心（双位矩阵 + 三阶段 + 只读检查）

- **输入**：`T01`、`ADR-0014`、`ADR-0015`。
- **输出**：`RenderGraph.h`、`RenderGraph.cpp`。
- **允许修改的文件**：
  - `Source/Renderer/Src/RenderGraph.h`
  - `Source/Renderer/Src/RenderGraph.cpp`
- **验收标准**：
  - 严格实现 `Reset → Setup → Compile → Realize → Execute`；
  - `static_assert(kMaxRenderGraphPasses <= 64U)` 与双 `uint64_t[64]` 位矩阵（`dataDepAdj` / `orderAdj`）；
  - 覆盖声明顺序隐式版本化、`readersOfCurrentVersion`、RAW/WAR/WAW 边、`readsPrevious` 根传播、确定性 Kahn `std::countr_zero` tie-break、成环输出涉及 Pass `debugName`；
  - `Compile` 期完成 `ADR-0014` Usage/Format 白名单提前校验，整资源粒度，同 Pass 同资源最多一条访问，读未写瞬态报错；
  - `Realize` 失败整体回滚零半录制命令，`Execute` 失败丢弃写回并将触及槽位重置为 `Undefined`；
  - 暴露只读检查接口（`GetExecutionOrder`、`IsPassAlive`、`GetPassLogicalBarriers`、`GetEpilogueLogicalBarriers`、`GetTransientLogicalSlot`）。
- **备注**：无。

### T03 接入 `RenderSystem` 并迁移 `ForwardPipeline`（含 CMake）

- **输入**：`T01`、`T02`、`Source/Renderer/Src/{RendererInternal.h,RenderSystem.cpp,ForwardPipeline.cpp}`、`Source/CMakeLists.txt`。
- **输出**：`RenderForwardFrame` 通过 `RenderGraph` `"ForwardMainPass"` 执行，CMake 收录新文件。
- **允许修改的文件**：
  - `Source/Renderer/Src/RendererInternal.h`
  - `Source/Renderer/Src/RenderSystem.cpp`
  - `Source/Renderer/Src/ForwardPipeline.cpp`
  - `Source/CMakeLists.txt`
- **验收标准**：
  - `RenderSystem::Impl` 正确初始化与逆序销毁池和图，帧末调用 `AdvanceFrame`；
  - `ForwardPipeline` 导入 `SwapChain` 或离屏目标（`LoadOp::Clear` / `initialState = Undefined` / 离屏 `hasFinalState = false`），回调内录制原 4 阶段；
  - 失败时调用 `commandList.Reset()`，零公共头文件改动。
- **备注**：无。

### T04 编写纯 CPU 单元测试 `RenderGraphCpuTests.cpp`（C01～C18）

- **输入**：`T03`、`TestPlan.md`、`Tests/CMakeLists.txt`。
- **输出**：`Tests/Renderer/RenderGraphCpuTests.cpp` 及 `Tests/CMakeLists.txt` 更新。
- **允许修改的文件**：
  - `Tests/Renderer/RenderGraphCpuTests.cpp`
  - `Tests/CMakeLists.txt`
- **验收标准**：
  - 零 GL 上下文，使用假池后端完整覆盖 `C01`～`C18`；
  - 静态与共享双形态均顺利编译并全部通过（无 ODR/导出符号冲突）。
- **备注**：无。

### T05 扩展 OpenGL 4.3/4.5+ GPU 集成测试 `RendererGpuTests.cpp`（G01～G05）

- **输入**：`T03`、`TestPlan.md`、`Tests/Renderer/RendererGpuTests.cpp`。
- **输出**：扩展后的 `Tests/Renderer/RendererGpuTests.cpp`。
- **允许修改的文件**：
  - `Tests/Renderer/RendererGpuTests.cpp`
- **验收标准**：
  - 覆盖多 Pass 离屏写→自动 Barrier→采样像素回读闭环、两张同规格不重叠瞬态纹理帧内复用不串扰、Pass 回调内误调 `ResourceBarrier` 被 RHI 粘性错误捕获，且双路径（OpenGL 4.3 / 4.5+）均通过。
- **备注**：无。

### T06 双形态构建、全量门禁、独立代码审查闭环与交付准备

- **输入**：`T04`、`T05`。
- **输出**：全量测试/门禁结果、阶段 4 独立代码审查闭环、`Work/Deliveries/RenderGraph/` 交付报告及验收后文档更新。
- **允许修改的文件**：
  - `Work/Deliveries/RenderGraph/DevelopmentReport.md`
  - `Work/Deliveries/RenderGraph/AutomatedTestReport.md`
  - `Docs/Architecture/Modules/Renderer.md`（验收后）
  - `Docs/Project/FeatureCapabilities.md`（验收后）
  - `Docs/Project/TechDebt.md`（验收后）
  - `AGENTS.md`（验收后）
- **验收标准**：
  - 静态/共享构建与 `ctest`、`Tests/ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部通过；
  - 按 `AI/Workflow.md` §4 完成独立代码审查（发起前先征得负责人同意）并闭环。
- **备注**：无。

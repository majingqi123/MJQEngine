---
Title: Renderer 轻量 Render Graph 实施计划
Summary: 在 Source/Renderer/Src 内部落地 RenderGraphTransientPool 与 RenderGraph（Compile/Realize/Execute 三阶段），迁入 ForwardPipeline 并补齐双形态 CPU/GPU 测试与交付文档
ReadWhen: 实施本功能时；中断后恢复工作时
Status: Draft
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: REQ-0016, PROP-0016, ADR-0015, TaskList.md, TestPlan.md
---

# Renderer 轻量 Render Graph 实施计划

## 1. 依据

- **需求**：[REQ-0016](../../Requests/REQ-0016-RenderGraph.md)（版本 2，`Confirmed`）
- **方案**：[PROP-0016](../../Proposals/PROP-0016-RenderGraph.md)（版本 2，`Approved`）
- **架构决策**：[ADR-0015](../../../Docs/Decisions/ADR-0015-RendererRenderGraph.md)（`Approved`）
- **授权**：待关卡 3 确认后授予 **L2** 开发权限；允许修改的范围见第 3 节。

## 2. 实施步骤

按顺序列出 6 个主要步骤（与 `TaskList.md` 的 `T01`～`T06` 一一对应）：

1. **`T01` 实现 `RenderGraphTransientPool`**：在 `Source/Renderer/Src/` 新增 `RenderGraphTransientPool.{h,cpp}`，实现与 `RHI::Device` 解耦的 `RgPoolBackend` 回调接口、按规格精确匹配池化、借出/归还租约、成功回写 `lastState` 与失败重置 `Undefined`、`maxIdleFrames = 4` 空闲回收及不同规格优先淘汰策略（全占用返回 `CapacityExceeded`）。
2. **`T02` 实现 `RenderGraph` 核心**：在 `Source/Renderer/Src/` 新增 `RenderGraph.{h,cpp}`，实现预分配内存管理（`Core::Allocator*`）、资源导入/瞬态纹理声明、声明顺序隐式版本化、双 `uint64_t[64]` 位矩阵（`dataDepAdj` / `orderAdj`）、`ADR-0014` Usage/Format 白名单提前校验、Dead-Pass 剔除、确定性 Kahn 拓扑排序（`std::countr_zero` tie-break）、`[firstOrder, lastOrder]` 帧内非重叠槽位复用、逻辑 Barrier 推导（含 WAW 保留、`SwapChain` 过滤、显式 `hasFinalState` 与全剔除 epilogue）、`Compile → Realize → Execute` 三阶段及只读检查接口。
3. **`T03` 接入 `RenderSystem` 并迁移 `ForwardPipeline`**：更新 `Source/Renderer/Src/{RendererInternal.h,RenderSystem.cpp,ForwardPipeline.cpp}` 及 `Source/CMakeLists.txt`，在 `RenderSystem::Impl` 托管池与图生命周期，将 `RenderForwardFrame` 迁入 `"ForwardMainPass"`（`LoadOp::Clear`、`initialState = Undefined`、离屏 `hasFinalState = false`），保持 1.0 公共 API、色彩空间、深度策略与渲染输出零回归。
4. **`T04` 编写纯 CPU 单元测试**：更新 `Tests/CMakeLists.txt`（增加 `Source/Renderer/Src` include 与 `if(MJQ_BUILD_SHARED)` 编译两个 `.cpp`），新增 `Tests/Renderer/RenderGraphCpuTests.cpp`，完整覆盖 `TestPlan.md` 的 `C01`～`C18`（含假池后端与逐条精确 Barrier 断言）。
5. **`T05` 扩展 OpenGL 4.3/4.5+ GPU 集成测试**：扩展 `Tests/Renderer/RendererGpuTests.cpp`，覆盖 `G01`～`G05`（多 Pass 离屏写→自动 Barrier→采样闭环、帧内非重叠复用不串扰、Pass 回调内误调 `ResourceBarrier` 被 RHI 粘性错误捕获、现有 `ForwardPipeline` / `Runtime` 回归）。
6. **`T06` 双形态构建验证、门禁检查、独立审查与交付准备**：执行静态/共享全量构建与 `ctest`、`Tests/ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py --check`，完成阶段 4 独立代码审查闭环，准备 `Work/Deliveries/RenderGraph/` 交付物及验收后文档同步（`Renderer.md`、`FeatureCapabilities.md`、`TechDebt.md`、`AGENTS.md`）。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Renderer/Src/RenderGraphTransientPool.h` | 瞬态纹理池内部头文件（`RgPoolBackend` 解耦） |
| 新增 | `Source/Renderer/Src/RenderGraphTransientPool.cpp` | 瞬态纹理池实现 |
| 新增 | `Source/Renderer/Src/RenderGraph.h` | 轻量 `RenderGraph` 内部头文件 |
| 新增 | `Source/Renderer/Src/RenderGraph.cpp` | 轻量 `RenderGraph` 实现 |
| 修改 | `Source/Renderer/Src/RendererInternal.h` | 在 `RenderSystem::Impl` 挂载 `RenderGraph` 与池 |
| 修改 | `Source/Renderer/Src/RenderSystem.cpp` | 初始化、帧末 `AdvanceFrame` 与逆序销毁 |
| 修改 | `Source/Renderer/Src/ForwardPipeline.cpp` | 迁入 `RenderGraph` 单主 Pass 录制 |
| 修改 | `Source/CMakeLists.txt` | 将 4 个内部文件加入 `MJQRenderer` 源文件列表 |
| 修改 | `Tests/CMakeLists.txt` | 为 `MJQRendererTests` 加入 `RenderGraphCpuTests.cpp`、`Src` include 与共享形态内部 `.cpp` |
| 新增 | `Tests/Renderer/RenderGraphCpuTests.cpp` | 纯 CPU 单元测试（零 GL 上下文） |
| 修改 | `Tests/Renderer/RendererGpuTests.cpp` | OpenGL 4.3/4.5+ 多 Pass 离屏 GPU 集成测试 |
| 新增（验收/交付期） | `Work/Deliveries/RenderGraph/*.md` | `DevelopmentReport.md`、`AutomatedTestReport.md` |
| 修改（验收后） | `Docs/Architecture/Modules/Renderer.md` | 同步内部 `Render Graph` 架构说明 |
| 修改（验收后） | `Docs/Project/FeatureCapabilities.md` | 登记 `v1.1` 轻量 `Render Graph` 已实现 |
| 修改（验收后） | `Docs/Project/TechDebt.md` | 登记 1.1 整资源粒度（CSM/IBL 前须扩展）已知限制 |
| 修改（验收后） | `AGENTS.md` | 更新当前任务与文档索引 |

不在此表中的文件（尤其是 `Source/Renderer/Include/MJQ/Renderer/**`、`Source/RHI/**`、`Source/Core/**`）不得修改；确需修改时，必须先停下来说明原因并申请批准。

## 4. 接口变化

- **公共 API / ABI 变化**：**无**（`Source/Renderer/Include/MJQ/Renderer/**` 零修改，100% 向后兼容 1.0）。
- **新增内部接口**（仅限 `Source/Renderer/Src/`）：
  - `RenderGraphTransientPool`：`Initialize` / `Shutdown` / `AcquireTexture` / `ReleaseFrameLeases` / `SetSlotLastState` / `ResetTouchedSlotsToUndefined` / `AdvanceFrame` / 只读统计查询。
  - `RenderGraph`：`Initialize` / `Shutdown` / `Reset` / `ImportSwapChain` / `ImportTexture` / `ImportBuffer` / `CreateTransientTexture` / `AddPass` / `Compile` / `Realize` / `Execute` / 只读检查查询（`GetExecutionOrder`、`IsPassAlive`、`GetPassLogicalBarriers`、`GetEpilogueLogicalBarriers`、`GetTransientLogicalSlot`）。

## 5. 测试

采用纯 CPU 逻辑单元测试（零 GL 上下文 + 假池后端）与 OpenGL 4.3/4.5+ 双路径 GPU 集成测试相结合，详细用例矩阵见 [TestPlan.md](TestPlan.md)。

## 6. 风险与回退

- **风险 1（OpenGL 隐式同步掩盖漏声明）**：通过 CPU 单测逐条精确断言逻辑 Barrier 序列消除盲区。
- **风险 2（帧内复用导致状态/内容串扰）**：强制后继首访为写 + `Realize` 解析真实 `lastState` + GPU 复用像素回读验证。
- **风险 3（执行失败导致状态脏污）**：丢弃回写并将触及槽位重置为 `Undefined`，调用方必须 `commandList.Reset()`。
- **风险 4（共享形态链接/ODR 问题）**：仅引用已导出 RHI/Core 符号，静态形态不重复编译内部 `.cpp`，双形态全量验证。
- **回退方案**：所有改动均隔离在 `feat/req-0016-render-graph` 分支且零公共 API 改动；若出现无法收敛的阻塞问题，可直接回退该分支而不影响 `main`。

## 7. 文档影响预估

- `Docs/Decisions/ADR-0015-RendererRenderGraph.md`（已转写为 `Approved`）
- `Docs/Architecture/Modules/Renderer.md`（验收后补充内部 `Render Graph` 章节）
- `Docs/Project/FeatureCapabilities.md`（验收后登记 `REQ-0016` 已实现）
- `Docs/Project/TechDebt.md`（验收后登记 1.1 整资源粒度已知限制）
- `AGENTS.md`（更新当前任务与自动索引）

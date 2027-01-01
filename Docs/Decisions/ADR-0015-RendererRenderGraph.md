---
ID: ADR-0015
Title: Renderer 轻量 Render Graph
Summary: 确定在 Layer 3 Renderer 内部引入声明式 DAG Render Graph（双位矩阵与 Compile/Realize/Execute 三阶段）、逻辑句柄级瞬态纹理池与自动 RHI ResourceBarrier 推导，并将 ForwardPipeline 无回归迁入
ReadWhen: 设计或实现 Renderer 多 Pass 管线（Shadow/IBL/HDR/Deferred）、瞬态纹理池或 Render Graph 自动 Barrier 推导时
Status: Approved
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: PROP-0016, REQ-0016, ADR-0002, ADR-0004, ADR-0007, ADR-0011, ADR-0014, ../Architecture/Modules/Renderer.md, ../Architecture/Modules/RHI.md, ../Project/Roadmap.md
Supersedes:
SupersededBy:
---

# ADR-0015 Renderer 轻量 Render Graph

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 1.0 已完成 Layer 3 `Renderer`（`ADR-0011`），并在 `v1.1` 首项前置需求 `REQ-0015`（`ADR-0014`）中于 Layer 1 `RHI` 落地了显式 `ResourceState` 与批量 `CommandList::ResourceBarrier` 原语。按已批准的 `Docs/Project/Roadmap.md` §3.1，现进入 `REQ-0016`：在 Layer 3 `Renderer` 构建轻量 `Render Graph` 底座并无回归迁入 `ForwardPipeline`，为后续 `v1.1`（`Shadow Mapping`、`IBL`、`HDR` 后处理）与 `v1.2`（`DeferredPipeline` 切换）奠定统一的多 Pass 编排与自动同步契约。

## 2. 要解决的问题

1. 替代 `ForwardPipeline` 中硬编码的单 `RenderPass` 录制，建立声明式多 Pass 依赖编排（RAW/WAR/WAW）、确定性拓扑排序与 Dead-Pass 剔除机制。
2. 基于 `ADR-0014` 的 Pass 外 Barrier 约束与状态白名单，实现自动、准确且兼容未来 Vulkan/DX12 的 `ResourceBarrier` 推导与合批。
3. 在不引入重型物理内存堆 aliasing 或公共 ABI 变更的前提下，实现逻辑句柄级瞬态纹理池化复用与编译/实现/执行失败零泄漏。

## 3. 候选方案

详细对比与成熟引擎对标（Google Filament `FrameGraph`、Frostbite `FrameGraph` GDC 2017、Unreal Engine 5 `RDG`）见 [PROP-0016](../../Work/Proposals/PROP-0016-RenderGraph.md)（Version 2）：

- **方案 A（v2）**：内部声明式 DAG + 声明顺序隐式版本化 + 双 `uint64_t[64]` 位矩阵（`dataDepAdj` / `orderAdj`）+ `Compile → Realize → Execute` 三阶段解耦 + 与 `RHI::Device` 解耦的逻辑句柄瞬态纹理池（瞬态 Buffer 池延后）。
- **方案 B**：固定线性 Pass 列表 + 手动 Barrier + 独立纹理池。
- **方案 C**：本期直接导出公共 `RenderGraph` API + 物理内存堆 aliasing + 自动 Subpass 合并。

## 4. 方案对比

- 方案 A（v2）在零公共头文件改动、稳态零堆分配、确定性编译校验、自动同步准确性、纯 CPU 可测性与未来演进扩展性之间取得最佳平衡，完整兼容 `ADR-0002`、`ADR-0004`、`ADR-0011` 与 `ADR-0014`。
- 方案 B 缺乏死 Pass 剔除与依赖/状态校验，随 Pass 增多极易出现同步错误；方案 C 在缺乏 Vulkan/DX12 实证前过度设计并过早冻结公共 ABI。

## 5. 决策

- **采用**：**方案 A（v2）**，冻结以下核心架构契约：
  1. **模块位置与公共 API 零改动**：
     - `RenderGraph` 与 `RenderGraphTransientPool` 均置于 `Source/Renderer/Src/` 内部；`Source/Renderer/Include/MJQ/Renderer/**` 保持 **100% 零修改**，零新增第三方库。
     - 零虚函数、零异常、零 RTTI、零 `std::function`，全部内存通过 `Core::Allocator*` 预分配（稳态零堆分配）。
     - 所有失败映射至既有 `RendererError`（`InvalidArgument` / `CapacityExceeded` / `GpuResourceCreationFailed` / `OutOfMemory` / 回调透传），并输出含 Pass `debugName`（静态字面量 `const char*`）的结构化诊断日志。
  2. **帧不缓存与 `Compile → Realize → Execute` 三阶段契约**：
     - 帧图不跨帧缓存，每帧固定执行 `Reset() → Setup → Compile() → Realize() → Execute()`。
     - `Compile()` 为纯 CPU 逻辑（生成逻辑 Barrier，不碰池、不碰 `CommandList`），并提前复用 `ADR-0014` 白名单校验 `TextureDesc`/`BufferDesc` 的 Usage 与 Format 匹配。
     - `Realize()` 统一向瞬态池借出全部活跃逻辑槽位的物理纹理并解析首次 `beforeState`；任一借出失败立即整体回滚（零半录制命令，不修改 `lastState`）。
     - `Execute()` 仅做 Barrier 解析与命令录制；**仅在全部存活 Pass 成功后**才回写池槽位 `lastState`；任一回调失败立即归还租约、丢弃状态写回并将触及槽位重置为 `Undefined`，且调用方收到错误后**必须**调用 `commandList.Reset()`，不得 `End`/`Submit`。
  3. **依赖建模、根规则与确定性拓扑排序**：
     - 采用**声明顺序隐式版本化**，每资源维护 `hasBeenWritten`、`lastWriterPass`、`uint64_t readersOfCurrentVersion`。
     - 上限 `kMaxRenderGraphPasses <= 64U`（`static_assert` 与 `Initialize` 校验），取消 `maxEdges`，改用双 `uint64_t[64]` 位矩阵：
       - `orderAdj` 记录 RAW、WAR、WAW 三类排序边；
       - `dataDepAdj` 仅记录 RAW 与 `readsPrevious == true`（`LoadOp::Load` 等读改写）的 WAW 边。
     - 读未写瞬态纹理返回 `InvalidArgument`。
     - **Dead-Pass 剔除**：写任意 `External` / `SwapChain` 的 Pass 一律为存活根，`hasSideEffect` 仅用于无外部资源输出 Pass；存活沿 `dataDepAdj` 反向可达传播。
     - **确定性 Kahn 拓扑排序**：在存活集合上基于 `orderAdj` 维护 `readyMask`，每次取 `std::countr_zero(readyMask)`（Pass 声明序号最小者优先）；成环记录涉及 Pass `debugName` 并返回 `InvalidArgument`。
  4. **1.1 整资源粒度与同 Pass 唯一访问**：
     - 1.1 期图内仅支持**整资源粒度**（`kAllMipLevels` / `kAllArrayLayers` / `kWholeBufferSize`），不引入 `subresourceRange` 或字节切片字段；接入 `v1.1` CSM 多层阴影或 IBL 逐面/逐 mip 前须扩展 `(mip, layer)` 粒度跟踪（登记至 `TechDebt.md`）。
     - 同一 Pass 对同一资源最多允许**一条**访问声明（读改写使用单条 `{isWrite = true, readsPrevious = true}`）。
  5. **`BeginRenderPass` 归属与自动 Barrier 规则**：
     - `RenderGraph` 在每个存活 Pass 回调前、于 Pass 外批量发射 `RHI::CommandList::ResourceBarrier(...)`；`BeginRenderPass` / `EndRenderPass` 留给 Pass 回调自行构造与控制，**回调内禁止再调用 `ResourceBarrier`**。
     - `SwapChain` 参与依赖与剔除根节点判断，但绝不发射 `RHI::TextureBarrier`。
     - 连续写→写（WAW）保留同态 Barrier（兼容未来 Vulkan/DX12）。
     - 外部资源使用显式 `bool hasFinalState`（禁止 `hasFinalState && finalState == Undefined`）；全剔除时仍按 `initialState → finalState` 补齐 epilogue 批次。
  6. **瞬态纹理池与解耦可测性**：
     - 本期仅实现瞬态**纹理**池（**瞬态 Buffer 池延后**，保留 `ImportBuffer` 状态跟踪与 `BufferBarrier` 推导）。
     - 跨帧按规格精确匹配池化，帧内同规格且 `prev.lastOrder < next.firstOrder` **且后继首访为写**时复用同一逻辑槽位；槽位真实 `lastState` 作为下一次复用的 `beforeState`。
     - 默认 `maxIdleFrames = 4` 自动回收、`maxPooledTextures = 32`；池满优先淘汰规格不同且 `idleFrames` 最大的空闲槽，全占用返回 `CapacityExceeded`。
     - 通过 `RgPoolBackend { create, destroy, userData }` 解耦 `RHI::Device`，并暴露 `RenderGraph` 只读检查接口供纯 CPU 单测精确断言。
  7. **`ForwardPipeline` 迁移与图外上传约定**：
     - 每帧帧初在 `RenderGraph::Execute()` 之前完成的 `device->UpdateBuffer`（`PerFrame`/`PerDraw`/`Debug`）视为恒处于只读就绪态，本期不纳入图内追踪。
     - `ForwardPipeline` 使用 `LoadOp::Clear`（与 `initialState = Undefined` 一致）；因 1.0 `RenderTargetDesc` 不含 `TextureUsage`，离屏目标保持 `hasFinalState = false`，避免对仅具 `RenderAttachment` 的纹理误发 `ShaderRead` 屏障。
  8. **静态/共享双形态内部测试策略**：
     - `RenderGraph.cpp` 与 `RenderGraphTransientPool.cpp` 加入 `Source/CMakeLists.txt` 引擎本体；`Tests/CMakeLists.txt` 为 `MJQRendererTests` 增加 `Source/Renderer/Src` include 路径并在 `if(MJQ_BUILD_SHARED)` 下直接编译这两个 `.cpp`（静态形态不重复编译，且仅依赖已导出 RHI/Core 符号）。
- **理由**：在保持 1.0 零破坏的前提下，以最小、最清晰且经交叉评审闭环的架构支撑 `v1.1`/`v1.2` 多 Pass 与未来多后端同步。

## 6. 后果

- **带来的约束**：后续 `Shadow Mapping`、`IBL`、`HDR` 后处理与 `DeferredPipeline` 均通过内部 `RenderGraph` 编排多 Pass 与瞬态纹理；Pass 回调内不得再直接调用 `ResourceBarrier`。
- **已知限制**：1.1 期不支持子资源 `(mip, layer)` 粒度跟踪、瞬态 Buffer 池、物理内存堆 aliasing 与外部公共 API 注册自定义 Pass。
- **以后可能需要重新评估的条件**：`v1.1` 接入 CSM 多层阴影或 IBL 逐面/逐 mip（需扩展子资源跟踪）；引入 Compute / SSBO 或需要瞬态 Buffer；`v1.2`/`v1.3` 需要公开 `RenderGraph` API 或跨后端物理堆 aliasing；Pass 数量需求超过 64。

## 7. 交叉评审意见摘要

- **评审模型**：`Claude Sonnet 5.5`（Medium，独立只读会话，2027-01-01），结论：**修改后通过**（17 条意见：严重 4、一般 7、建议 6）。
- **核心采纳**：补齐 `readersOfCurrentVersion` 与双位矩阵及确定性 Kahn tie-break、明确根规则与 `readsPrevious`、1.1 统一整资源粒度、拆分 `Compile → Realize → Execute` 三阶段、引入 `RgPoolBackend` 解耦与只读检查接口、`Compile` 期提前校验 Usage/Format、失败重置 `Undefined`、显式 `hasFinalState`、延后瞬态 Buffer 池及补充图外 `UpdateBuffer` 约定。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2027-01-01
- **取代的 ADR**：无

---
ID: PROP-0016
Version: 2
Title: Renderer 轻量 Render Graph 技术方案
Summary: 在 Layer 3 Renderer 内部引入声明式 DAG Render Graph（双位矩阵 + Compile/Realize/Execute 三阶段）、逻辑句柄级瞬态纹理池与自动 RHI ResourceBarrier 推导，并将 ForwardPipeline 无回归迁入
ReadWhen: 审批本方案时；实施对应任务时
Status: Approved
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Level: L
Related: REQ-0016, ADR-0002, ADR-0004, ADR-0007, ADR-0011, ADR-0014, ../../Docs/Architecture/Modules/Renderer.md, ../../Docs/Architecture/Modules/RHI.md, ../../Docs/Project/Roadmap.md
---

# PROP-0016 Renderer 轻量 Render Graph 技术方案

## 1. 问题

- **对应需求**：[REQ-0016](../Requests/REQ-0016-RenderGraph.md)（版本 2，`Confirmed`）
- **要解决的问题**：MJQEngine 1.0 的 `ForwardPipeline` 直接在 `RenderForwardFrame()` 中硬编码单个 `BeginRenderPass`～`EndRenderPass` 与附件绑定，缺乏声明式 Pass 依赖编排、瞬态 GPU 纹理生命周期复用及自动 `RHI::ResourceBarrier` 推导能力。本方案在 Layer 3 `Renderer` 内部建立轻量、确定性、零异常/零 RTTI、零新增第三方库的 `Render Graph` 底座，承接已合并的 `REQ-0015`（`ADR-0014`），并无回归迁入现有 `ForwardPipeline`，为后续 `v1.1`（`Shadow Mapping`、`IBL`、`HDR` 后处理）与 `v1.2`（`DeferredPipeline` 切换）铺路。
- **决策点**（请负责人逐条拍板）：
  1. **总体架构方案**：是否采用 **方案 A（v2）**——`Renderer` 内部声明式 DAG + 声明顺序隐式版本化 + 双 `uint64_t[64]` 位矩阵（`dataDepAdj` / `orderAdj`）+ `Compile → Realize → Execute` 三阶段解耦 + 逻辑句柄级瞬态纹理池（本期保留 `ImportBuffer` 状态跟踪，**瞬态 Buffer 池延后**）？
  2. **公共头文件零改动策略**：`RenderGraph` 与 `RenderGraphTransientPool` 均置于 `Source/Renderer/Src/` 内部，`Source/Renderer/Include/MJQ/Renderer/**` 保持 **100% 零修改**，所有失败映射至既有 `RendererError` 并配合包含 Pass `debugName` 的结构化诊断日志（详见 §4 错误码映射表）。是否确认？
  3. **`BeginRenderPass` 归属边界**：`RenderGraph` 在每个存活 Pass 回调前、于 Pass 外批量发射 `RHI::CommandList::ResourceBarrier(...)`；`BeginRenderPass` / `EndRenderPass` 留给各 Pass 回调自行构造与控制，并明确约束**回调内禁止再调用 `ResourceBarrier`**。是否确认？
  4. **瞬态池复用与同步契约**：跨帧按规格池化 + 帧内非重叠生命周期槽位复用（RHI 逻辑句柄级）；物理句柄统一在 `Realize` 阶段借出，失败整体回滚零半录制命令；执行失败丢弃本帧状态写回并将触及槽位重置为 `Undefined`（调用方须 `commandList.Reset()`）；复用后继首访必为写；保留写→写（WAW）同态 Barrier；默认 `maxIdleFrames = 4`、池满优先淘汰不同规格最久空闲槽，全占用返回 `CapacityExceeded`；池与 `RHI::Device` 通过后端回调解耦以便纯 CPU 单测。是否确认？
  5. **静态/共享双形态内部单元测试策略**：将 `RenderGraph.cpp` 与 `RenderGraphTransientPool.cpp` 加入 `Source/CMakeLists.txt` 引擎本体，并在 `Tests/CMakeLists.txt` 为 `MJQRendererTests` 增加 `Source/Renderer/Src` include 路径及 `if(MJQ_BUILD_SHARED)` 下直接编译（静态形态不重复编译，且确认仅依赖已导出的 RHI/Core 符号）。是否确认？

## 2. 现状分析

以下结论基于对当前仓库代码、CMake 与已批准 ADR 的直接实查，严格区分**事实（Fact）**与**推断（Inference）**：

### 2.1 事实（Fact）

1. **`RenderSystem` 与帧执行宿主（`Source/Renderer/Src/RendererInternal.h`、`RenderSystem.cpp`）**：
   - `RenderSystem` 采用不透明 `Impl* m_impl`（零 `C4251`）。`RenderSystem::Impl` 持有 `Core::Allocator*`、`Core::Logger*`、`RHI::Device*`、`Resource::ResourceManager*`、`Debug::DebugContext*`、`GpuResourceCache cache`、`RHI::CommandList commandList` 及预分配的帧级暂存数组。
   - `RenderSystem::RenderFrame(const RenderSceneView&)` 直接转调 `m_impl->RenderForwardFrame(view)`。
2. **现有前向渲染录制（`Source/Renderer/Src/ForwardPipeline.cpp`）**：
   - `RenderForwardFrame` 先完成事件消费、相机/目标校验、场景展开、排序、Uniform/Debug 数据暂存与 `UpdateBuffer`，随后 `commandList.Begin()` → 单个 `commandList.BeginRenderPass(passDesc)` → 依次录制 `Opaque/Mask`、`Skybox`、`Blend`、`DebugLine` 四阶段 → `commandList.EndRenderPass()` → `commandList.End()` → `device->Submit(commandList)`。
   - **已核实 `LoadOp` 与 `RenderTargetDesc` 现状**：`ForwardPipeline.cpp` 对 `SwapChain` 和离屏目标的 color/depth 附件均默认使用 `LoadOp::Clear`；`RenderTargetDesc`（公共头 `RenderSceneView.h`）**不含** `TextureUsage` 字段，仅含句柄与格式/尺寸。
   - 当前 `ForwardPipeline.cpp` 未调用 `commandList.ResourceBarrier(...)`，也无多 Pass 编排或瞬态纹理池。
3. **Layer 1 RHI 显式 Barrier 契约（`Source/RHI/Include/MJQ/RHI/Barrier.h`、`ADR-0014`）**：
   - `RHI::ResourceState` 为 `uint32_t` 枚举，共 11 个值：`Undefined (0)`、`ColorAttachment (1)`、`DepthStencilWrite (2)`、`DepthStencilRead (3)`、`ShaderRead (4)`、`CopySrc (5)`、`CopyDst (6)`、`Present (7)`、`VertexBuffer (8)`、`IndexBuffer (9)`、`UniformBuffer (10)`。
   - `TextureSubresourceRange`（`16B`）、`TextureBarrier`（`32B`）、`BufferBarrier`（`32B`）均为纯 POD，带布局静态断言。
   - `CommandList::ResourceBarrier(std::span<const TextureBarrier>, std::span<const BufferBarrier> = {}) noexcept` 要求处于 `Recording` 且**在 `BeginRenderPass`～`EndRenderPass` 之外**调用，否则触发粘性 `CommandListInvalidState`。
   - `Present` 在 1.1 期**禁止**用于 `TextureBarrier`（返回 `InvalidBarrier`）；Buffer 在 1.1 期**禁止**使用 `ShaderRead`（返回 `InvalidBarrier`）。
   - OpenGL 4.3/4.5+ 后端在 `Submit` 阶段执行 O(n) 白名单预校验，并仅在 `beforeState` 为写态（`ColorAttachment`、`DepthStencilWrite`、`CopyDst`）且 `beforeState != afterState` 时累加保守 `glMemoryBarrier` 位掩码；`Undefined -> *`、只读→只读、同态在 OpenGL 下返回 `0`。
4. **RHI 资源与 RenderPass 描述（`Source/RHI/Include/MJQ/RHI/Resources.h`、`RenderPass.h`）**：
   - `RHI::TextureDesc` 含 `width`、`height`、`mipLevels`、`dimension`（`Tex2D` / `TexCube`）、`format`、`usage`（`Sampled` / `RenderAttachment` / `CopySrc` / `CopyDst`）。
   - `RHI::BufferDesc` 含 `sizeBytes`、`usage`（`Vertex` / `Index` / `Uniform` / `CopySrc` / `CopyDst`）、`initialData`。
   - `RHI::RenderPassBeginDesc` 支持 `swapChain` 或最多 4 个 `ColorAttachmentDesc` + 1 个可选 `DepthStencilAttachmentDesc`。
5. **共享库下测试内部模块的既有先例（`Tests/CMakeLists.txt`）**：
   - `MJQSceneTests` 与 `MJQRuntimeTests` 均通过 `target_include_directories(... "${PROJECT_SOURCE_DIR}/Source/<Mod>/Src")` 并在 `if(MJQ_BUILD_SHARED)` 下直接添加纯实现 `.cpp`（`SceneMath.cpp`、`SceneFrameExtractor.cpp`），避免为内部工具类暴露多余 DLL 符号。
6. **相关已批准 ADR**：`ADR-0002`（E1 禁异常/RTTI）、`ADR-0004`（Layer 3 仅依赖 `Core`/`RHI`/`Resource`/`Debug`）、`ADR-0007`（RHI）、`ADR-0011`（Renderer）、`ADR-0014`（RHI Barrier）。

### 2.2 推断（Inference）

- 将 `RenderGraph` 定位为 `Source/Renderer/Src/` 内部模块后，无需变动 `MJQ::Engine` 公共导出面，`ConsumerTest` 与外部 1.0 SDK 应用零适配成本。
- 当前 1.0 `ForwardPipeline` 为单主目标渲染，迁入后典型帧图含 1 个外部目标导入与 1 个主前向 Pass；但配套的纯 CPU 单测（含假池后端）与 OpenGL 4.3/4.5+ 多 Pass 离屏 GPU 集成测试能完整验证多 Pass DAG、WAR/WAW/RAW、Dead-Pass 剔除、自动 Barrier 合批与瞬态纹理池复用，确保后续 `Shadow` / `IBL` / `HDR` / `Deferred` 直接复用无需返工。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| 将渲染帧组织为 Setup → Compile（DAG 依赖、剔除、资源生命周期与逻辑屏障）→ Execute（命令录制）三阶段，可将管线特性与同步/内存管理彻底解耦 | Frostbite GDC 2017 *FrameGraph: Extensible Rendering Architecture in Frostbite*（Yuriy O'Donnell） | A |
| 在 OpenGL 4.3/4.5 中常规 FBO 写入后在后续 Pass 采样已由驱动隐式保证一致性，`glMemoryBarrier` 仅约束特定异步/非固定功能写入；因此 `Render Graph` 仍须按跨后端语义推导并提交 `RHI::ResourceBarrier`，且通过 CPU 断言防止 OpenGL 掩盖漏声明 | OpenGL 4.3/4.5 Core Specification；本仓库 `ADR-0014` | A |
| Vulkan `Synchronization2` 与 DX12 `Enhanced Barriers` 均要求在 Render Pass 外执行资源布局/状态转换与内存屏障，且同态连续写（WAW）在现代后端仍需执行依赖；因此 `Render Graph` 应保留写→写 Barrier 并在 Pass 外批量发射 | Vulkan 1.3 Spec（`Synchronization2`）；Direct3D 12 `Enhanced Barriers` 规范；本仓库 `ADR-0014` | A |

### 3.2 成熟引擎对标分析

| 引擎（含版本） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Google Filament**（`FrameGraph`，Apache-2.0） | 零虚函数核心；双节点模型（`PassNode` / `ResourceNode`）；资源每次写入生成新版本；通过 `readerCount` 引用计数执行 Dead-Pass 剔除，并计算 `[firstPass, lastPass]` 区间进行虚拟资源实例化（类比本方案的逻辑槽位借用） | 优点：轻量、CPU 开销极低、结构清晰。缺点：强绑定自研 `DriverApi` 与虚拟资源类型体系 | **借鉴**：零虚函数、轻量整型索引句柄、版本化依赖、剔除与 `[firstPass, lastPass]` 生命周期分析。**不照搬**：不绑定私有后端驱动、暂不引入复杂子资源虚拟切片树 | Filament 官方文档与源码架构说明（[google.github.io/filament](https://google.github.io/filament/FrameGraph.html)） / A |
| **Frostbite FrameGraph**（GDC 2017） | Setup / Compile / Execute 三阶段分离；声明式读写自动构建 DAG、推导同步屏障、剔除无输出 Pass，并利用物理内存堆 aliasing 复用瞬态资源 | 优点：易扩展大型多管线（Forward/Deferred/Post）与工具可视化。缺点：完整实现含物理堆 aliasing、Async Compute 与多级调试工具，复杂度高 | **借鉴**：声明式依赖边、自动剔除与自动屏障推导。**不照搬**：本期不做物理内存堆 aliasing、Async Compute 多队列调度与图可视化 UI | GDC 2017 Yuriy O'Donnell 演讲及官方摘要 / A |
| **Unreal Engine 5 RDG**（`FRDGBuilder`，UE 5.x） | 提供 `RegisterExternalTexture` / `QueueTextureExtraction` 桥接外部资源与图内状态缝合；Pass 外集中合并提交屏障 | 优点：工业级稳健，能精准处理图内外状态衔接（RDG–Legacy Seam）。缺点：宏反射参数结构体与多线程并行编译管线非常重型 | **借鉴**：外部资源显式 `initialState` / `finalState` 边界声明与 Pass 外批量 `ResourceBarrier` 合批。**不照搬**：不使用宏反射参数结构体、不做重型并行图编译与物理 RHI 堆别名 | Epic UE5 RDG 官方文档（[dev.epicgames.com](https://dev.epicgames.com/documentation/en-us/unreal-engine/render-dependency-graph-in-unreal-engine)） / A |

## 4. 候选方案

### 方案 A（v2）：内部轻量声明式 DAG + 双位矩阵 + Compile/Realize/Execute 三阶段 + 逻辑句柄瞬态纹理池（推荐）

- **模块边界与文件**：
  - 仅在 `Source/Renderer/Src/` 新增 4 个内部文件：
    - `RenderGraphTransientPool.h` / `RenderGraphTransientPool.cpp`：与 `RHI::Device` 解耦的瞬态**纹理**槽位池（跨帧按规格复用 + 空闲回收 + 容量淘汰）。
    - `RenderGraph.h` / `RenderGraph.cpp`：声明式建图、纯 CPU 编译、物理资源 `Realize`、Pass 外屏障与命令 `Execute`。
  - **瞬态 Buffer 池延后**：1.1/1.2 路线（`Shadow` / `IBL` / `HDR` / `Deferred`）均为纹理瞬态，本期只提供 `ImportBuffer`（状态跟踪与 Barrier 推导），减少约 1/4 冗余代码与测试面。
  - **帧不缓存契约**：图不跨帧缓存，每帧固定执行 `Reset() → Setup → Compile() → Realize() → Execute()`。
  - 零修改 `Source/Renderer/Include/MJQ/Renderer/**` 公共头文件，零新增第三方库，零虚函数、零异常、零 RTTI、零 `std::function`，全部内存通过 `Core::Allocator*` 预分配（稳态零堆分配）。
- **核心数据结构与容量边界**：
  - **常量与预分配**：`inline constexpr std::uint32_t kMaxRenderGraphPasses = 64U;`（`static_assert(kMaxRenderGraphPasses <= 64U)`，确保 `uint64_t` 位集单字覆盖）。默认上限：`maxPasses = 64`、`maxResources = 128`、`maxAccesses = 512`、`maxBarriers = 256`、`maxPooledTextures = 32`、`maxIdleFrames = 4`。`Initialize` 严格校验 `limits`（`maxPasses` 在 `1..64` 内等），运行期超限统一返回 `CapacityExceeded`。**取消不可靠的 `maxEdges = 512`**，改用两个固定大小 `uint64_t dataDepAdj[64]` 与 `uint64_t orderAdj[64]` 位矩阵（天然去重、确定性、无边数溢出风险）。
  - **资源句柄**：`struct RgResourceId { std::uint16_t index = 0U; };`（`kInvalidRgResourceId = 0xFFFFU`）。采用**声明顺序隐式版本化**：内部 `RgResourceEntry` 维护 `hasBeenWritten`、`lastWriterPass`、`std::uint64_t readersOfCurrentVersion`。
  - **资源分类与外部边界**：
    - `ImportSwapChain(RHI::SwapChainHandle)`：标记 `isSwapChain = true`（参与依赖与根节点判断，绝不发射 `RHI::TextureBarrier`）。
    - `ImportTexture(handle, desc, initialState, hasFinalState, finalState)`：外部纹理，使用显式 `bool hasFinalState` 区分“无 epilogue”与“目标终态”（`hasFinalState == true` 时禁止 `finalState == Undefined`）。
    - `ImportBuffer(handle, desc, initialState, hasFinalState, finalState)`：外部缓冲，仅做状态跟踪与 `BufferBarrier` 推导。
    - `CreateTransientTexture(desc)`：瞬态纹理描述符，仅在编译存活后于 `Realize()` 阶段向池借出物理句柄。
  - **Pass 节点（`RgPassNode`）**：
    - `const char* debugName`（静态字面量指针，非空否则默认 `"UnnamedPass"`）。
    - `bool hasSideEffect`：仅用于**无外部资源输出**但必须保活的 Pass（如统计/回读）。写任意 `External` / `SwapChain` 的 Pass 一律视为存活根。
    - 纯 C 函数指针回调：`using RgPassExecuteFn = Core::Result<void> (*)(void* userData, RHI::CommandList& cmd, const RgPassResources& resources) noexcept;`；约束：**回调内禁止再调用 `commandList.ResourceBarrier`**（误调将被 RHI 粘性 `CommandListInvalidState` 捕获）。
  - **访问声明（`RgAccess`）— 1.1 期仅支持整资源粒度**：
    - 包含 `RgResourceId resource`、`RHI::ResourceState state`、`bool isWrite`、`bool readsPrevious`（对应 `LoadOp::Load` 等读改写访问）。
    - **移除** `subresourceRange` / `bufferOffset` / `bufferSize` 字段，图内统一按全范围（`kAllMipLevels` / `kAllArrayLayers` / `kWholeBufferSize`）跟踪与发射 Barrier；在 `ADR-0015` / `TechDebt.md` 中显式登记为已知限制：`v1.1` 接入 CSM 多层阴影或 IBL 逐面/逐 mip 前再扩展 `(mip, layer)` 粒度跟踪。
    - **强制约束**：同一 Pass 对同一资源**最多允许一条访问声明**；读改写统一用单条 `{isWrite = true, readsPrevious = true}` 表达，避免模糊的“重复冲突声明”。
- **三阶段核心执行流程（`Compile → Realize → Execute`）**：
  1. **`Compile()`（纯 CPU 逻辑，不碰池、不碰 `CommandList`）**：
     - **步骤 1（合法性与兼容性校验）**：
       - 拒绝越界 `RgResourceId`、同 Pass 重复访问同一资源、目标态 `Undefined`、`hasFinalState && finalState == Undefined`。
       - 复用 `ADR-0014` 白名单，同时在 `Compile()` 提前校验 `TextureDesc` / `BufferDesc` 的格式（深度/非深度）与 `Usage` 匹配：`ColorAttachment` 需非深度格式 + `RenderAttachment`；`DepthStencilWrite`/`Read` 需深度格式 + `RenderAttachment`；`ShaderRead` 需 `Sampled`（且仅限纹理，Buffer 禁 `ShaderRead`）；`CopySrc`/`CopyDst` 需对应 `CopySrc`/`CopyDst` usage；`Present` 全面禁止。
       - 校验 `isWrite` 与状态一致（写态：`ColorAttachment`、`DepthStencilWrite`、`CopyDst`；读态：`DepthStencilRead`、`ShaderRead`、`CopySrc`、`VertexBuffer`、`IndexBuffer`、`UniformBuffer`）。
       - **拒绝读取从未被写入的瞬态纹理**（返回 `InvalidArgument`）。
     - **步骤 2（依赖边构建 — 完备覆盖 RAW / WAR / WAW）**：
       - 记当前 Pass 为 `p`。
       - 若为**写访问**（`isWrite == true`）：
         - 对 `readersOfCurrentVersion` 中的每个旧读者 `r`（`r != p`）添加 `r → p` 到 `orderAdj`（**WAR** 边，确保新写不会排在旧读之前）。
         - 若 `hasBeenWritten && lastWriterPass != p`：添加 `lastWriterPass → p` 到 `orderAdj`（**WAW** 边）；若 `readsPrevious == true`，**同时**添加到 `dataDepAdj`（确保 `LoadOp::Load` 等读改写保活上游写入）。
         - 更新 `hasBeenWritten = true`、`lastWriterPass = p`、`readersOfCurrentVersion = 0U`。
       - 若为**读访问**（`isWrite == false`）：
         - 若 `hasBeenWritten && lastWriterPass != p`：添加 `lastWriterPass → p` **同时**到 `dataDepAdj` 与 `orderAdj`（**RAW** 边）。
         - 置位 `readersOfCurrentVersion |= (1ULL << p)`。
     - **步骤 3（Dead-Pass 剔除）**：
       - 种子集合：所有 `hasSideEffect == true` 的 Pass，以及所有写入任意 `External` / `SwapChain` 资源的 Pass。
       - 沿 **`dataDepAdj` 反向可达**标记 `aliveMask`（WAW/WAR 不传播存活，因此“被后续整体覆盖的死写”会被正确剔除，而 `readsPrevious` 链会被正确保活）。
     - **步骤 4（确定性 Kahn 拓扑排序）**：
       - 仅在 `aliveMask` 集合内基于 `orderAdj` 计算入度，维护 `uint64_t readyMask`。
       - 每次取 `std::countr_zero(readyMask)`（**按 Pass 声明序号最小者优先**，完全确定性）。
       - 若输出数量 `< popcount(aliveMask)`，判定成环，记录未出队节点（涉及环）的 `debugName` 并返回 `InvalidArgument`。
     - **步骤 5（生命周期分析、逻辑槽位复用与逻辑 Barrier 推导）**：
       - 对每个存活瞬态纹理计算 `[firstOrder, lastOrder]`（在存活拓扑序上的下标区间）。
       - 按规格精确匹配（`width, height, mipLevels, dimension, format, usage`），若两个同规格瞬态纹理满足 `prev.lastOrder < next.firstOrder` **且 `next` 的首次访问为写（`isWrite == true`）**，则复用同一个逻辑槽位号 `logicalSlotIndex`；否则分配新逻辑槽位。
       - 生成**逻辑 Barrier 批次**（只存 `resourceIndex` / `logicalSlotIndex` + `beforeState` + `afterState`，此时不填物理句柄）：
         - 外部资源以 `initialState` 为起始态；瞬态逻辑槽位首次使用时 `beforeState` 标记为“由 `Realize()` 从所借物理槽位的 `lastState` 解析”（避免在 Compile 期依赖物理句柄）。
         - 同一逻辑槽位每次访问若 `prevState != access.state` 或为连续写→写（`IsWriteState(prevState) && IsWriteState(access.state)`），生成逻辑 Barrier 放入当前 Pass 前置批次（过滤 `SwapChain`）。
         - Epilogue 规则：对每个 `hasFinalState == true` 的外部资源，若其末态（被全部剔除时即 `initialState`）不等于 `finalState`，在末尾 epilogue 批次补齐一条逻辑 Barrier。
  2. **`Realize(transientPool)`（统一借出物理资源，尚未录制任何命令）**：
     - 依次为每个活跃逻辑槽位向 `RenderGraphTransientPool` 借出匹配规格的物理纹理（`AcquireTexture(key)`）。
     - 若任一借出失败（如 `CapacityExceeded` 或 `GpuResourceCreationFailed`），**立即整体回滚已借出槽位**（调用 `ReleaseFrameLeases()`，不修改 `lastState`）并返回错误——此时 `commandList` 尚未录制任何命令。
     - 将逻辑槽位中标记为“待解析”的首次 `beforeState` 解析为所借物理槽位真实记录的 `lastState`（首次创建为 `Undefined`，跨帧/帧内复用为上一使用者的真实末态）。
  3. **`Execute(commandList)`（纯命令录制与提交状态）**：
     - 按存活拓扑序执行每个 Pass：
       - 若该 Pass 前置 Barrier 批次非空，在 Pass 外一次性调用 `commandList.ResourceBarrier(...)`。
       - 填充 `RgPassResources` 并调用 Pass 回调。
       - 若回调返回错误：**中止执行、归还本帧全部池租约、丢弃状态写回并将本帧触及的池槽位 `lastState` 重置为 `Undefined`**（调用方收到错误后必须调用 `commandList.Reset()`，不得 `End`/`Submit`）。
     - 全部存活 Pass 成功后，发射 epilogue 批次（若非空），归还本帧池租约，并将各逻辑槽位的真实末态回写至对应物理槽位 `lastState`。
- **只读检查接口与池后端解耦**：
  - `RenderGraph` 提供只读查询：`GetExecutionOrder()`、`IsPassAlive(passIndex)`、`GetPassLogicalBarriers(orderIndex)`、`GetEpilogueLogicalBarriers()`、`GetTransientLogicalSlot(resourceId)`，供纯 CPU 单测逐条精确断言。
  - `RenderGraphTransientPool` 通过 `RgPoolBackend { CreateTextureFn create; DestroyTextureFn destroy; void* userData; }` 解耦 `RHI::Device`：生产环境注入 `Device::CreateTexture`/`DestroyTexture`，CPU 单测注入假创建器（无需 GL 上下文即可 100% 覆盖跨帧复用、空闲回收、容量淘汰与全占用 `CapacityExceeded`）。
  - 池满淘汰规则：新建槽位且已达 `maxPooledTextures` 时，优先淘汰**规格与当前请求不同且 `idleFrames` 最大**的空闲槽位；若所有槽位均被本帧占用，则返回 `CapacityExceeded`（绝不淘汰使用中槽位）。
- **错误码映射表（复用既有 `RendererError`）**：

| 阶段 | 失败场景 | 返回错误码 |
|---|---|---|
| `Initialize` | `allocator == nullptr` 或 `limits` 非法（如 `maxPasses == 0` 或 `> 64`） | `InvalidArgument` |
| `Initialize` | 预分配失败 | `OutOfMemory` |
| `Setup` | Pass / Resource / Access 计数超出上限 | `CapacityExceeded` |
| `Compile` | 越界句柄、重复冲突访问、非法状态、Usage/Format 不匹配、读未写瞬态资源、复用首访非写、环路 | `InvalidArgument` |
| `Compile` | 逻辑 Barrier 计数超出 `maxBarriers` | `CapacityExceeded` |
| `Realize` | 池内所有槽位均被占用且无法淘汰 | `CapacityExceeded` |
| `Realize` | 后端 `CreateTexture` 失败 | `GpuResourceCreationFailed` |
| `Execute` | Pass 回调返回错误 | 透传回调错误码 |

- **`ForwardPipeline` 迁移与图外上传约定**：
  - **图外上传约定**：每帧帧初在 `RenderGraph::Execute()` 之前完成的 `device->UpdateBuffer`（`PerFrame`/`PerDraw`/`Debug` UBO/VB）视为恒处于只读就绪态，本期不纳入图内追踪（已在 `ADR-0015` 显式声明，避免日后歧义）。
  - `ForwardPipeline` 对 `SwapChain` 调用 `ImportSwapChain`；对离屏目标导入 `colorTexture`（及可选 `depthStencilTexture`），`initialState = Undefined`（与已核实的 `LoadOp::Clear` 完全一致），因 1.0 `RenderTargetDesc` 不含 `TextureUsage` 字段，离屏目标显式传 `hasFinalState = false`（避免对仅具 `RenderAttachment` 而无 `Sampled` 的纹理误发 `ShaderRead` 屏障；后续若需自动终态推导，可通过扩展 `RenderTargetDesc` 单独评审）。
  - 添加唯一 `"ForwardMainPass"`（写入目标即自动为根），回调内录制现有 `BeginRenderPass` → `Opaque/Mask` → `Skybox` → `Blend` → `DebugLine` → `EndRenderPass`。
- **优点**：
  - 完整覆盖 RAW/WAR/WAW、Dead-Pass 剔除、确定性拓扑序、逻辑屏障与三阶段失败零泄漏，无过度设计。
  - 零公共头文件改动、零第三方依赖、稳态零堆分配，严格契合 `ADR-0002` 与 `ADR-0004`。
  - 纯 CPU 单测可完整断言拓扑序、逐条 Barrier、瞬态池复用与淘汰逻辑。
- **缺点**：
  - 本期不提供物理内存堆 aliasing、子资源 `(mip, layer)` 细粒度状态跟踪与瞬态 Buffer 池（已在已知限制中明确触发条件）。
  - 本期 `RenderGraph` 为内部基础设施，外部应用暂无法注册自定义 Pass。

### 方案 B：固定线性 Pass 列表 + 手动 Barrier + 独立纹理池

- **做法**：不实现 DAG、拓扑排序和自动剔除，仅按注册顺序执行并手写 `ResourceBarrier`。
- **优点**：短期代码量最少。
- **缺点**：无法自动剔除死 Pass，无法检测环路与状态冲突，随 Pass 数量增加极易产生同步错误并在 `Deferred`/`Vulkan` 时大面积返工。

### 方案 C：公共 `RenderGraph` API + 物理内存堆别名 + Subpass 自动合并

- **做法**：本期直接导出公共 `RenderGraph.h` 并实现物理内存堆 aliasing 与自动 Subpass 合并。
- **优点**：理论显存峰值更低，外部可扩展自定义 Pass。
- **缺点**：当前仅 OpenGL 后端，尚无 Vulkan/DX12 堆与 Subpass 实证，过早冻结公共 ABI 容易抽象失真并违背反过度设计原则。

## 5. 方案对比

| 维度 | 方案 A（v2，推荐） | 方案 B | 方案 C |
|---|---|---|---|
| **性能** | 稳态零堆分配、逻辑句柄池化 + Dead-Pass 剔除，CPU 开销极低 | 零编译开销，但无剔除易浪费 GPU 工作 | 显存峰值理论最优，但图编译复杂且 OpenGL 无堆别名收益 |
| **开发成本** | 中等（约 5～6 个聚焦任务，单模块可控） | 低 | 很高（需跨层改造 RHI 与导出 ABI） |
| **维护成本** | 低（声明式依赖集中校验，新增 Pass 成本极低） | 高（手动 Barrier 随 Pass 数二次增长） | 很高（过度设计维护负担重） |
| **与现有架构兼容性** | 100% 兼容 1.0 公共 API、E1、DAG 与 `ADR-0014` | 兼容 1.0，但无法承载长期架构 | 破坏 1.0 公共 API 最小面原则 |
| **对后续扩展的影响** | 平滑支撑 `v1.1`/`v1.2` 多 Pass 与管线切换；Barrier 语义直通 Vulkan/DX12 | 扩展至 Deferred/Vulkan 易推翻重写 | 缺少多后端实证易抽象失真 |

## 6. 推荐方案

- **推荐**：**方案 A（v2）**
- **理由**：完整吸收了独立交叉评审的 17 项意见，以最小复杂度实现完备的 RAW/WAR/WAW 依赖图、确定性拓扑序、Dead-Pass 剔除、`Compile → Realize → Execute` 三阶段零泄漏与可脱离 GL 上下文测试的逻辑句柄瞬态纹理池，并保持零公共头文件改动与零第三方依赖。
- **风险及应对**：
  1. **OpenGL 隐式同步掩盖漏声明风险**：在 `RenderGraphCpuTests.cpp` 中通过只读检查接口对拓扑序与逐条 Barrier 精确断言；在 `RendererGpuTests.cpp` 验证真实 OpenGL 4.3/4.5+ 多 Pass 写→采样闭环。
  2. **帧内复用状态/内容串扰**：强制后继首访为写，并在 `Realize` 阶段以所借物理槽位的真实 `lastState` 解析首次 `beforeState`；GPU 测试构造两张同规格不重叠瞬态纹理复用场景验证像素正确性。
  3. **执行中途失败导致状态脏污**：失败时丢弃状态写回并将触及槽位统一重置为 `Undefined`，调用方必须 `commandList.Reset()`。
  4. **窗口 resize 抖动**：`maxIdleFrames = 4` + `maxPooledTextures = 32` 优先淘汰不同规格最久空闲槽，全占用返回 `CapacityExceeded`。

## 7. 实施概要

- **涉及的模块和文件**：
  - 新增：`Source/Renderer/Src/RenderGraphTransientPool.h`、`RenderGraphTransientPool.cpp`、`RenderGraph.h`、`RenderGraph.cpp`
  - 修改：`Source/Renderer/Src/RendererInternal.h`、`RenderSystem.cpp`、`ForwardPipeline.cpp`
  - 构建：`Source/CMakeLists.txt`（加入引擎本体目标）、`Tests/CMakeLists.txt`（`MJQRendererTests` 加 `Source/Renderer/Src` include 与 `if(MJQ_BUILD_SHARED)` 编译）
  - 测试：新增 `Tests/Renderer/RenderGraphCpuTests.cpp`；扩展 `Tests/Renderer/RendererGpuTests.cpp`
  - 文档（验收后同步）：`Docs/Architecture/Modules/Renderer.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/TechDebt.md`（登记整资源粒度已知限制）、`AGENTS.md`、`Docs/Decisions/ADR-0015-RendererRenderGraph.md`
- **对公共 API 的影响**：**无**（`Source/Renderer/Include/MJQ/Renderer/**` 零修改，100% 向后兼容 1.0）。
- **是否引入第三方库**：**否**（纯 C++20 零第三方库）。
- **测试思路**：
  - **纯 CPU 单元测试（零 GL 上下文）**：空图、单 Pass、线性/菱形 DAG、确定性最小序号 tie-break、扇入/扇出 WAR+WAW 排序、环路拒绝（含 Pass 名日志）、Usage/Format 不匹配拦截、读未写瞬态资源拒绝、同 Pass 重复访问拒绝、被覆盖死写剔除、`readsPrevious`（`LoadOp::Load`）链保活、`SwapChain` 过滤、Buffer 禁 `ShaderRead`、外部 `hasFinalState` 与全剔除 epilogue、WAW 同态 Barrier 保留、帧内复用首访必写 + `ShaderRead → ColorAttachment` 衔接、假池后端跨帧复用 / `maxIdleFrames = 4` 回收 / 不同规格优先淘汰 / 全占用 `CapacityExceeded` / `Realize` 失败整体回滚 / `Execute` 失败重置 `Undefined`、resize 抖动用例。
  - **OpenGL 4.3/4.5+ 双路径 GPU 集成测试**：多 Pass 离屏写→自动 Barrier→采样像素回读闭环、两张同规格不重叠瞬态纹理帧内复用不串扰、Pass 回调内误调 `ResourceBarrier` 被 RHI 粘性错误捕获、现有 `Renderer` 与 `Runtime` 测试零回归。
- **预计工作量**：中等偏大（L 级单模块增量，拆分为 5～6 个实施任务）。

## 8. 交叉评审意见（L 级）

- **评审模型**：`Claude Sonnet 5.5`（Medium，独立只读会话，2027-01-01）
- **总体结论**：**修改后通过**（方向与方案 A 正确，提出 4 项严重、7 项一般、6 项建议，共 17 条意见）
- **对意见的处理**（已在 Version 2 全部落实）：

| 编号 | 级别 | 意见摘要 | 处理结论与理由 |
|---|---|---|---|
| 1 | 严重 | 缺 `readersOfCurrentVersion`，WAR/fan-in/fan-out 漏边，版本语义与读未写未定义 | **采纳**：明确声明顺序隐式版本，引入 `readersOfCurrentVersion`（`uint64_t`）与双 `uint64_t[64]` 位矩阵（取消 `maxEdges`），读未写瞬态返回 `InvalidArgument` |
| 2 | 严重 | Dead-Pass 根规则矛盾，缺 `readsPrevious` 语义，同 Pass 重复访问模糊 | **采纳**：写任意 External/SwapChain 一律为根，`hasSideEffect` 仅限无资源输出；`dataDepAdj` 仅含 RAW 与 `readsPrevious` 的 WAW；同 Pass 同资源限一条访问 |
| 3 | 严重 | `subresourceRange` 与整资源跟踪自相矛盾 | **采纳（选项 A）**：1.1 期移除子资源/字节范围字段，图内统一整资源粒度，并在 `ADR-0015`/`TechDebt.md` 登记 CSM/IBL 前须扩展 |
| 4 | 严重 | Compile 生成 Barrier 句柄与 Execute 借出存在时序矛盾 | **采纳**：拆分为 `Compile`（纯逻辑屏障）→ `Realize`（统一借出并解析 `lastState`，失败整体回滚）→ `Execute`（纯录制） |
| 5 | 一般 | CPU 单测无法覆盖依赖 `RHI::Device` 的池逻辑，缺只读检查接口 | **采纳**：引入 `RgPoolBackend` 创建/销毁回调解耦，并暴露 `RenderGraph` 只读检查方法 |
| 6 | 一般 | Kahn 确定性 tie-break 与环路日志未明确 | **采纳**：`readyMask` + `std::countr_zero`（声明序号最小者优先），成环输出涉及 Pass `debugName` |
| 7 | 一般 | `Compile` 期未提前校验 `TextureDesc`/`BufferDesc` 与状态兼容性 | **采纳**：在 `Compile()` 复用 `ADR-0014` 白名单与 Usage/Format 匹配提前拦截 |
| 8 | 一般 | 执行中途失败不应回写 `lastState` | **采纳**：失败时丢弃状态写回并将触及槽位重置为 `Undefined`，调用方须 `commandList.Reset()` |
| 9 | 一般 | 外部资源 `hasFinalState`、全剔除 epilogue、核对 `LoadOp` 与 `finalState` | **部分采纳（已核实）**：新增显式 `hasFinalState` 并明确全剔除 epilogue 规则；已实查 `ForwardPipeline.cpp` 使用 `LoadOp::Clear`（与 `initialState=Undefined` 一致）；关于 9(d)，因 1.0 公共头 `RenderTargetDesc` **不含** `TextureUsage` 字段，强行默认 `ShaderRead` 会破坏仅含 `RenderAttachment` 的离屏目标，故 `ForwardPipeline` 离屏目标保持 `hasFinalState = false` 并在方案与 ADR 显式说明原因 |
| 10 | 一般 | 池复用首访须为写、`ShaderRead→ColorAttachment` 衔接、全占用 `CapacityExceeded`、优先淘汰不同规格 | **采纳**：全部写入 §4 与 §7 测试计划 |
| 11 | 一般 | 容量上限校验、`maxPasses <= 64` 断言与完整错误码映射表 | **采纳**：补充 `static_assert`、`Initialize` 校验与完整错误码表 |
| 12 | 建议 | 瞬态 Buffer 池属过度设计 | **采纳**：本期只保留 `ImportBuffer`，瞬态 Buffer 池延后 |
| 13 | 建议 | 统一 `debugName` 为静态字面量 `const char*` | **采纳** |
| 14 | 建议 | 声明图外帧初 `UpdateBuffer` 视为恒只读约定 | **采纳** |
| 15 | 建议 | 补充回调内误调 `ResourceBarrier` 被 RHI 粘性错误捕获的约束与测试 | **采纳** |
| 16 | 建议 | 声明“图不缓存，每帧 Reset→Setup→Compile” | **采纳** |
| 17 | 建议 | 校正 Filament devirtualize 表述为“类比” | **采纳** |

## 9. 审批结论（负责人）

- **结论**：批准
- **日期**：2027-01-01
- **意见**：批准方案 A（v2）及 §1 全部 5 项决策点；先转写 `ADR-0015` 与实施计划，待关卡 3 确认后授予 L2 权限进入实施。
- **授权**：待关卡 3 确认（当前仅完成 ADR 转写与实施方案编制）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2027-01-01 | 初版 | 基于已确认的 `REQ-0016` v2、现状实查与 3 个成熟引擎对标，起草 `PROP-0016` 技术方案并提交交叉评审 |
| 2 | 2027-01-01 | 吸收 `Claude Sonnet 5.5` 交叉评审全部 17 条意见：引入双位矩阵与 `readersOfCurrentVersion`、明确 `readsPrevious` 与根规则、1.1 统一整资源粒度、拆出 `Compile→Realize→Execute` 三阶段、引入 `RgPoolBackend` 解耦与只读检查接口、延后瞬态 Buffer 池、补齐错误码映射与 `ForwardPipeline` 核实事实 | 完成交叉评审闭环；已于 2027-01-01 获负责人批准（状态置为 `Approved`） |

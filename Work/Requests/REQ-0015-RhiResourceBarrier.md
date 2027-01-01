---
ID: REQ-0015
Version: 2
Title: RHI 显式 Resource Barrier 与资源状态抽象
Summary: 为 Layer 1 RHI 新增跨后端语义对齐的资源状态枚举与批量 Texture/Buffer Barrier 录制原语，为 Render Graph、Vulkan 与 DX12 奠定底层同步契约
ReadWhen: 处理 REQ-0015 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-31
Updated: 2026-12-31
Level: L
Related: ADR-0004, ADR-0007, ../../Docs/Project/Roadmap.md, ../../Docs/Project/Scope.md, ../../Docs/Architecture/Modules/RHI.md
---

# REQ-0015 RHI 显式 Resource Barrier 与资源状态抽象

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 拆分，先做 RHI Resource Barrier。并且我现在代码已经合并了，你同步最新状态，建分支，然后开始工作。

## 2. 需求理解（AI 复述）

- **要解决的问题**：MJQEngine 1.0 的 `RHI`（`ADR-0007`）已具备现代显式 `Device`、`CommandList`、动态 `RenderPass` 与 `4×8 BindGroup`，但尚无显式 `ResourceState` 与 `ResourceBarrier` 抽象。若不在 Layer 1 `RHI` 补齐该原语，后续 `REQ-0016`（`Renderer` 轻量 `Render Graph`）以及 `v1.3` Vulkan / `v2.0` DirectX 12 后端将无法表达跨 Pass 资源状态转换与内存同步依赖。
- **背景**：按已批准的 `Docs/Project/Roadmap.md` §3.1，将 `v1.1` 首项底座拆分为先后衔接的两个需求：先在 Layer 1 `RHI` 落地显式 `Resource Barrier`（本需求 `REQ-0015`），再在 Layer 3 `Renderer` 基于该稳定原语实现轻量 `Render Graph`（`REQ-0016`）。
- **目标**：在 `Source/RHI/` 定义纯 POD、零 STL、零异常、语义对齐 Vulkan（`Synchronization2`）与 DX12（`Enhanced Barriers` / `ResourceBarrier`）的资源状态枚举、子资源范围、`TextureBarrier`/`BufferBarrier` 与批量 `CommandList::ResourceBarrier(...)`；在 OpenGL 4.3/4.5+ 双路径完成精准 `glMemoryBarrier` 映射与 `Device::Submit` O(n) 预校验，并保持与 1.0 现有调用方完全向后兼容。

## 3. 范围

- **包含**：
  1. 在 `RHI` 公共头文件新增：资源状态枚举（覆盖 `Undefined`、`ColorAttachment`、`DepthStencilWrite`/`Read`、`ShaderRead`、`CopySrc`/`Dst`、`Present`、`VertexBuffer`/`IndexBuffer`/`UniformBuffer` 等）、子资源范围（Mip/ArrayLayer 粒度）、`TextureBarrier`、`BufferBarrier` 描述体及批量录制接口 `CommandList::ResourceBarrier(...)`。
  2. 在 `CommandList` CPU 字节流中新增 Barrier 指令编码与录制期状态校验（如禁止在 `BeginRenderPass`～`EndRenderPass` 之间调用，触发粘性 `CommandListInvalidState`）。
  3. 在 `Device::Submit` O(n) 预校验阶段校验 Barrier 句柄有效性、设备标签匹配、子资源范围不越界及状态组合合法性（失败整条拒绝且零 GL 调用）。
  4. 在 OpenGL 4.3（非 DSA）与 OpenGL 4.5+（DSA）双路径后端将状态转换映射为精准的 `glMemoryBarrier` 位掩码（不引入重型隐式状态机）。
  5. 编写完整的 CPU 录制/预校验单元测试与 OpenGL 4.3/4.5+ GPU 集成测试（`Tests/RHI/`）。
  6. 验收后同步更新 `Docs/Architecture/Modules/RHI.md`、`Docs/Project/FeatureCapabilities.md`（按需）、`AGENTS.md` 及 `Work/Deliveries/RhiResourceBarrier/`。
- **不包含**：
  1. `Renderer` 轻量 `Render Graph` 实现与 `ForwardPipeline` 迁移（归属后续 `REQ-0016`）。
  2. 修改 `Source/Renderer/`、`Source/Scene/`、`Source/Runtime/` 任何现有代码。
  3. Vulkan 或 DirectX 12 后端实现（归属 `v1.3` / `v2.0`）。
  4. GPU Timestamp Query / `GPU Profiler`（后续 `v1.1` 独立需求）。
  5. Compute Shader / Compute Pass 管线抽象（后续按需扩展）。
- **是否在 `Scope.md` 范围内**：是。严格对应已批准的 `Docs/Project/Roadmap.md` §3.1（`v1.1` 第 1 项前置原语）。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 完成技术方案 `Work/Proposals/PROP-0015-RhiResourceBarrier.md`（含成熟引擎对标与异源交叉评审）并获批，转写 `ADR-0014`（关卡 2）。
3. 公共头文件（`Source/RHI/Include/MJQ/RHI/**`）保持 100% 纯 ASCII、零平台/第三方头泄漏、零 STL 成员（零 `C4251`）、全部 `noexcept` 且符合 `ADR-0002` E1。
4. `Source/Renderer/`、`Source/Scene/`、`Source/Runtime/`、`Source/Core/`、`Source/Platform/`、`Source/Debug/`、`Source/Resource/` 均零修改，1.0 现有渲染与示例行为保持向后兼容。
5. 新增的 CPU 单元测试与 OpenGL 4.3/4.5+ 双路径 GPU 测试覆盖正常批量转换、非法状态/越界子资源/悬空句柄拒绝、Pass 内禁调粘性错误等场景并全部通过。
6. 静态与共享双形态全量构建、`ctest --preset test-debug`、`ctest --preset test-shared-debug`、`Tests/ConsumerTest`、`CheckCode.py`、`CheckDocs.py` 与 `GenerateDocIndex.py --check` 全部通过，并通过阶段 4 独立代码审查闭环与阶段 5 交付。

## 5. 约束与影响

- **技术约束**：严格遵循 `ADR-0004`（Layer 1 仅依赖 `MJQ::Core`）、`ADR-0007`（OpenGL 4.3/4.5 双路径隔离、`Submit` O(n) 预校验、零新增隐式全局状态）、`ADR-0002`（E1 禁异常/RTTI）。
- **受影响的模块**：仅 `Source/RHI/`、`Tests/RHI/`、`Docs/`、`Work/`（零新增第三方库）。
- **性能要求**：`CommandList::ResourceBarrier` 保持纯 CPU 连续字节流追加、稳态零堆分配；`Submit` 预校验保持 O(n)。
- **任务级别**：**L 级**。理由：扩展 Layer 1 `RHI` 公共 API 并确立跨 `OpenGL` / `Vulkan` / `DX12` 与 `Render Graph` 的长期核心同步契约，按 `AI/Workflow.md` 建议走完整四道关卡、异源交叉评审并转写 `ADR-0014`。

## 6. 待澄清的问题

1. **任务级别确认**：建议按 **L 级**执行（完整四道关卡 + 异源交叉评审 + 转写 `ADR-0014`）。是否确认？
2. **与 1.0 既有代码的向后兼容策略**：
   - **(a) 推荐**：`ResourceBarrier` 在 1.0→1.1 过渡期为**可选显式原语**（`Submit` 不强制要求现有未迁移代码先调用 Barrier，避免破坏 `Source/Renderer/` 和既有测试；同时在 API 文档中明确未来 Vulkan/DX12 与 `Render Graph` 要求显式转换）；
   - **(b)**：立即在 OpenGL `Submit` 中对所有纹理/缓冲强制启用严格状态追踪并拒绝未转换绘制（会破坏既有 `Source/Renderer/`，不建议）。
3. **Barrier 粒度与子资源范围**：
   - **(a) 推荐**：支持**批量** `CommandList::ResourceBarrier(std::span<const TextureBarrier>, std::span<const BufferBarrier>)`（纯 POD 描述体，避免每资源一次虚/导出调用），其中 `TextureBarrier` 支持指定 `baseMipLevel`/`mipLevelCount` 与 `baseArrayLayer`/`arrayLayerCount`（默认覆盖全部子资源），`BufferBarrier` 支持 `offset`/`sizeBytes`（默认覆盖整缓冲）；
   - **(b)**：仅支持整资源粒度（未来 CSM 多层阴影或 mip 链生成时需二次改 API）。
4. **Render Pass 内调用约束**：
   - **(a) 推荐**：与 Vulkan / DX12 一致，**禁止**在 `BeginRenderPass`～`EndRenderPass` 之间调用 `ResourceBarrier`（触发 `CommandListInvalidState` 粘性错误），所有 Pass 间状态转换必须在 Pass 外录制；
   - **(b)**：允许在 Pass 内调用。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2026-12-31
- **意见**：按第 6 节全部 4 项推荐方案确认：（1）L 级流程（四道关卡 + 异源交叉评审 + `ADR-0014`）；（2）1.0→1.1 过渡期作为可选显式原语向后兼容；（3）批量 `CommandList::ResourceBarrier` 支持 Texture Mip/ArrayLayer 与 Buffer Offset/Size 子资源范围；（4）禁止在 `BeginRenderPass`～`EndRenderPass` 之间调用，触发粘性 `CommandListInvalidState`。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-31 | 初版 | 按 `Roadmap.md` §3.1 拆分方案，起草 `REQ-0015` 需求卡并提交关卡 1 确认 |
| 2 | 2026-12-31 | 确认关卡 1 全部 4 项推荐决策，状态置为 `Confirmed` | 负责人确认按推荐方案推进并进入阶段 2 设计 |

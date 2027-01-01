---
ID: REQ-0016
Version: 2
Title: Renderer 轻量 Render Graph
Summary: 在 Layer 3 Renderer 引入轻量 Render Graph 帧图编排、瞬态资源池化复用与自动 Resource Barrier 推导，并将 ForwardPipeline 迁入其上运行
ReadWhen: 处理 REQ-0016 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Level: L
Related: ADR-0004, ADR-0007, ADR-0011, ADR-0014, ../../Docs/Project/Roadmap.md, ../../Docs/Project/Scope.md, ../../Docs/Architecture/Modules/Renderer.md, ../../Docs/Architecture/Modules/RHI.md
---

# REQ-0016 Renderer 轻量 Render Graph

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 开始做轻量 Render Graph

（按已批准的 `Docs/Project/Roadmap.md` §3.1，承接已验收合并的 `REQ-0015` / `ADR-0014` RHI 显式 Resource Barrier，继续建设 `v1.1` 渲染底座。）

## 2. 需求理解（AI 复述）

- **要解决的问题**：MJQEngine 1.0 的 `ForwardPipeline` 直接硬编码单 `RenderPass` 与附件绑定，缺乏声明式 Pass 依赖管理、瞬态纹理生命周期复用以及自动 `RHI::ResourceBarrier` 推导能力。若直接在此基础上叠加 `v1.1` 的 `Shadow Mapping`、`IBL`、`HDR` 后处理以及 `v1.2` 的 `DeferredPipeline`，FBO 管理、瞬态资源生命周期与跨后端同步逻辑将散落各处，难以维护与演进。
- **背景**：按已批准的 `Docs/Project/Roadmap.md` §3.1，前置底层原语 `REQ-0015`（`ADR-0014`，Layer 1 `RHI` 显式 `ResourceBarrier` 与 `ResourceState`）已验收合并至 `main`，现按既定顺序进入 Layer 3 `Renderer` 轻量 `Render Graph` 建设。
- **目标**：在 Layer 3 `Renderer` 建立轻量、确定性、零异常/零 RTTI、零新增第三方库的 `Render Graph` 基础设施，支持外部资源导入、瞬态资源声明与池化复用、Pass DAG 依赖编译与 Dead-Pass 剔除、基于 `ADR-0014` 的自动 `ResourceBarrier` 推导与合并，以及 `ForwardPipeline` 无回归迁移，为后续 `v1.1` 多 Pass 渲染特性与 `v1.2` 延迟渲染切换奠定稳定底座。

## 3. 范围

- **包含**：
  1. **轻量 `Render Graph` 核心模型**：帧内 Pass 声明（读写资源与目标 `RHI::ResourceState`）、外部资源导入（`SwapChain` / 外部离屏 `Texture`）、瞬态资源（纹理/按需缓冲）描述符声明。
  2. **确定性图编译与校验**：DAG 依赖分析与拓扑排序、环路检测、非法状态或非法读写冲突检测、基于输出根节点的 Dead-Pass 剔除、编译失败可诊断返回错误。
  3. **自动同步推导**：根据 Pass 间资源读写状态转换自动推导并合并 `RHI::TextureBarrier` / `RHI::BufferBarrier`，严格遵守 `ADR-0014` 约束（Pass 外录制、`SwapChain` 不发 `Present` 纹理屏障、1.1 缓冲不发 `ShaderRead`）。
  4. **瞬态资源生命周期与池化复用**：跨帧按规格池化缓存与帧内非重叠生命周期槽位复用（RHI 逻辑句柄级），含空闲过期回收上限，稳态避免每帧重复创建/销毁 GPU 纹理。
  5. **`ForwardPipeline` 迁移**：将现有 `ForwardPipeline` 迁入 `Render Graph` 执行，保持 1.0 全部公共 API（`RenderSystem::RenderFrame(const RenderSceneView&)`）、色彩空间、深度策略与渲染结果 100% 向后兼容。
  6. **完整自动化测试**：纯 CPU 图编译 / 剔除 / 屏障推导 / 池复用单元测试 + OpenGL 4.3/4.5+ 双路径多 Pass 离屏 GPU 集成测试（验证跨 Pass 写入→屏障→采样闭环及现有 `Renderer` / `Runtime` 测试零回归）。
  7. **文档与交付同步**：验收后更新 `Docs/Architecture/Modules/Renderer.md`、`Docs/Project/FeatureCapabilities.md`、`AGENTS.md` 及 `Work/Deliveries/RenderGraph/`。
- **不包含**：
  1. `Shadow Mapping`、`IBL`、`HDR` Tone Mapping / Bloom / MSAA 等具体渲染特性（归属 `v1.1` 后续独立需求）。
  2. `DeferredPipeline` 与启动时管线切换实现（归属 `v1.2`）。
  3. `GPU Profiler` / Timestamp Query（`v1.1` 独立需求）。
  4. Compute Pass / Async Compute 多队列调度、Vulkan/DX12 底层物理内存堆别名（Heap Aliasing）、RenderPass/Subpass 自动合并。
  5. 修改 `Source/RHI/`、`Source/Core/`、`Source/Platform/`、`Source/Resource/`、`Source/Scene/`、`Source/Debug/`、`Source/Runtime/` 既有公共契约（除非阶段 2 实查发现必须改动并经单独批准）。
- **是否在 `Scope.md` 范围内**：是。严格对应已批准的 `Docs/Project/Roadmap.md` §3.1（`v1.1` 第 1 项核心底座）。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 完成技术方案 `Work/Proposals/PROP-0016-RenderGraph.md`（含现状实查、2～3 个成熟引擎对标与异源交叉评审）并获批，转写 `ADR-0015`（关卡 2）。
3. 严格遵守 `ADR-0002` E1（禁异常/RTTI）、`ADR-0004`（Layer 3 仅依赖 `Core`/`RHI`/`Resource`/`Debug`，公共头零 `C4251` 风险）与零新增第三方库约束。
4. `ForwardPipeline` 迁入 `Render Graph` 后，1.0 公共 API、色彩空间、深度策略与现有渲染行为保持 100% 向后兼容且零回归。
5. 新增纯 CPU 单元测试（图构建、DAG 拓扑排序、环/冲突检测、Dead-Pass 剔除、自动 `ResourceBarrier` 推导与合并、瞬态资源池复用与回收）及 OpenGL 4.3/4.5+ 双路径多 Pass 离屏 GPU 集成测试全部通过。
6. 静态与共享双形态全量构建、`ctest --preset test-debug`、`ctest --preset test-shared-debug`、`Tests/ConsumerTest`、`Scripts/CheckCode.py`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过，并通过阶段 4 独立代码审查闭环与阶段 5 交付。

## 5. 约束与影响

- **技术约束**：严格遵循 `ADR-0004`（Layer 3 `Renderer` 仅依赖 `Core`/`RHI`/`Resource`/`Debug`，严禁依赖 `Scene`/`Platform`/`Runtime`）、`ADR-0002`（E1 禁异常/RTTI）、`ADR-0011`（`RenderSystem` 显式 `Impl*` 与既有公共契约兼容）、`ADR-0014`（Barrier Pass 外录制与状态白名单约束）。
- **受影响的模块**：主要为 `Source/Renderer/`、`Tests/Renderer/`、`Docs/`、`Work/`（零新增第三方库）。
- **性能要求**：稳态每帧图构建/编译复用预分配容器（尽量零堆分配或有界分配），瞬态资源跨帧池化避免每帧创建销毁 GPU 对象。
- **任务级别**：**L 级**。理由：在 Layer 3 `Renderer` 引入核心渲染编排架构，确立后续多 Pass 渲染特性（`Shadow` / `IBL` / `HDR`）与延迟渲染管线（`DeferredPipeline`）的长期底层契约，按 `AI/Workflow.md` 应走完整四道关卡、异源交叉评审并转写 `ADR-0015`。

## 6. 待澄清的问题

1. **任务级别确认**：
   - **(a) 推荐**：按 **L 级**执行（完整四道关卡 + 异源交叉评审 + 转写 `ADR-0015`）。
   - **(b)**：按 M 级执行（不强制异源交叉评审与 ADR）。
2. **`Render Graph` 的可见性边界（内部基础设施 vs 公共 API）**：
   - **(a) 推荐**：`v1.1` 作为 `Renderer` 内部架构基础设施（不暴露给应用层公共头文件，保持 1.0 `RenderSystem` 公共 API 100% 兼容，待 `Shadow`/`IBL`/`HDR`/`Deferred` 实战检验后再决定是否公开）；
   - **(b)**：本期即公开 `RenderGraph.h` 给应用层自定义 Pass。
3. **`ForwardPipeline` 迁移与验证范围**：
   - **(a) 推荐**：本期将现有 `ForwardPipeline` 迁入 `Render Graph` 运行（视觉与行为零回归），并补齐纯 CPU 图编译/屏障/池复用单测 + OpenGL 4.3/4.5+ 多 Pass 离屏 GPU 集成测试；
   - **(b)**：仅落地独立 `RenderGraph` 类与单元测试，暂不迁移 `ForwardPipeline`。
4. **瞬态资源与优化深度（轻量边界）**：
   - **(a) 推荐**：支持外部导入 + 瞬态纹理/缓冲声明、DAG 拓扑排序与环检测、Dead-Pass 剔除、自动 `ResourceBarrier` 推导合并、跨帧规格池化 + 帧内非重叠槽位复用（RHI 逻辑句柄级）；不做 Async Compute、物理堆内存 aliasing 与 Subpass 自动合并；
   - **(b)**：仅做最简线性 Pass 列表与每帧新建/销毁瞬态纹理。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2027-01-01
- **意见**：按第 6 节全部 4 项推荐方案确认：（1）L 级流程（四道关卡 + 异源交叉评审 + `ADR-0015`）；（2）`v1.1` 作为 `Renderer` 内部基础设施，保持 1.0 `RenderSystem` 公共 API 100% 兼容；（3）本期将 `ForwardPipeline` 迁入 `Render Graph` 运行并补齐 CPU 单测与 OpenGL 4.3/4.5+ 多 Pass 离屏 GPU 集成测试；（4）支持外部导入 + 瞬态纹理/缓冲、DAG 拓扑排序与环检测、Dead-Pass 剔除、自动 `ResourceBarrier` 推导合并、跨帧规格池化 + 帧内非重叠槽位复用（RHI 逻辑句柄级）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2027-01-01 | 初版 | 按 `Roadmap.md` §3.1 承接 `REQ-0015` / `ADR-0014`，起草 `REQ-0016` 需求卡并提交关卡 1 确认 |
| 2 | 2027-01-01 | 确认关卡 1 全部 4 项推荐决策，状态置为 `Confirmed` | 负责人确认按推荐方案推进并进入阶段 2 设计 |

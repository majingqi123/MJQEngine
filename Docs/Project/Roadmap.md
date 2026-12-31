---
Title: 项目路线图与里程碑
Summary: 记录 MJQEngine 阶段 0 至 v1.0.0 已达成里程碑，以及阶段 4（v1.1 Render Graph 与现代前向渲染、v1.2 延迟渲染切换与任务/序列化、v1.3 Vulkan 与多线程、v2.0 DX12）演进规划与暂不排期边界
ReadWhen: 规划阶段 4 新需求、评估功能优先级或核对版本里程碑顺序时
Status: Approved
Owner: MJQ
Created: 2026-12-31
Updated: 2026-12-31
Related: ProjectOverview.md, Scope.md, FeatureCapabilities.md, TechDebt.md
---

# MJQEngine 项目路线图与里程碑

## 1. 定位与演进原则

- 本文档受 [ProjectOverview.md](ProjectOverview.md) 与 [Scope.md](Scope.md) 约束，用于明确阶段 4 之后的版本演进顺序与聚焦边界。
- 阶段 4 各里程碑仅为演进规划，不构成未经审批的实现授权。每一项具体功能启动前，仍须按 `AI/Workflow.md` 完成需求确认、技术方案审批与 ADR 转写。
- **架构优先原则**：先打好通用底座（`Render Graph`、`Resource Barrier`、`GPU Profiler`）再叠加渲染特性，避免硬编码 FBO 与同步逻辑后推翻返工；保留现有 `ForwardPipeline` 逐步增强，再以可切换管线方式接入 `DeferredPipeline`。
- **独立 Sample 验证驱动**：每个主要里程碑配套一个独立 SDK Sample（复用 `UserApp` 模板），同时作为功能验收、回归测试与面向 AI 开发应用（目标 G3 / G4）的知识库范例。

## 2. 已达成里程碑（阶段 0 ～ 阶段 3 / `v1.0.0`）

| 阶段 / 版本 | 核心目标 | 关键交付与决策 | 状态 |
|---|---|---|---|
| 阶段 0 | AI 研发体系 | 顶层规范、协作流程、角色与模板建立并跑通首轮闭环 | 已完成 |
| 阶段 1 | 架构与工程基础 | CMake 构建与预设（`ADR-0001`）、编码规范与检查（`ADR-0002`）、CI 门禁（`ADR-0003`）、8 模块 DAG 架构（`ADR-0004`） | 已完成 |
| 阶段 2 | 运行时核心 | `Core`（`ADR-0005`）、`Platform`（`ADR-0006`）、`RHI` + OpenGL 后端（`ADR-0007`）、`Debug`（`ADR-0008`）、`Resource`（`ADR-0009`）、`Scene`（`ADR-0010`）、`Renderer`（`ADR-0011`）、`Runtime`（`ADR-0012`） | 已完成 |
| 阶段 3 / `v1.0.0` | 1.0 正式发布 | SDK 双形态打包与 `SkyboxTemplate`（`ADR-0013`）、`TD-0001`/`TD-0004` 闭环、AI 零源码依赖示例应用验证、MIT `LICENSE`、MSVC `/Zc:preprocessor` 导出与 `v1.0.0` 标签发布 | 已完成 |

> 注：1.0 已具备基础 `PBR Metallic-Roughness`、多类型基础光照（方向光 / 点光 / 聚光）、`BindGroup` 分组、`GpuResourceCache` / Pipeline 缓存、CPU 统计与 `ScopedTimer`。阶段 4 在其上增量演进，不重复建设已有能力。

## 3. 阶段 4 演进里程碑（规划中）

先在稳定的 OpenGL 后端上把现代渲染管线与性能观测底座跑稳，再推进延迟渲染切换、任务系统/序列化，随后依次落地 Vulkan 多线程与 DirectX 12：

### 3.1 `v1.1` — `Render Graph` 底座与现代前向渲染（首选）

- **目标**：先搭建轻量 `Render Graph` 与 GPU 性能观测底座，再在现有 `ForwardPipeline` 上补齐现代实时渲染核心画质能力。
- **规划范围**：
  1. **轻量 `Render Graph` + 显式 `Resource Barrier` / 状态转换抽象**：统一管理 Pass 依赖、瞬态资源生命周期与执行顺序，隔离 OpenGL 状态细节，为 Vulkan / DX12 铺路。
  2. **`Shadow Mapping`**：方向光级联阴影贴图（CSM）与 PCF 滤波。
  3. **`IBL` 环境光照**：HDR 环境图导入、漫反射辐照度（Irradiance）、镜面预过滤（Prefilter）与 BRDF LUT。
  4. **`HDR` 渲染与后处理管线**：Tone Mapping、Bloom、MSAA 等。
  5. **`GPU Profiler` 基础**：RHI Timestamp Query 与逐 Pass GPU 耗时统计，为后续跨后端性能对比建立基准。
  6. **验收与配套**：独立 `PbrLightingSample`、渲染一致性回归测试、SDK 文档同步。

### 3.2 `v1.2` — 延迟渲染切换、任务系统与场景持久化

- **目标**：验证 `Scope.md` 预留的可切换渲染管线与多线程扩展约束，补齐异步加载与场景持久化能力。
- **规划范围**：
  1. **`Deferred Pipeline` + 启动时管线切换机制**：作为 `Render Graph` 下的新管线接入，与 `ForwardPipeline` 并存切换。
  2. **`Job System` 与后台异步资源加载**：实现线程池、任务队列与依赖同步，**复核并闭环技术债务 `TD-0003`**（评估升级 `ResourceManager::DrainEvents` 的自旋锁）。
  3. **轻量场景序列化（`Scene Serialization`）**：支持以文本格式（如 JSON）保存与加载 `SceneWorld`，支撑复杂场景与 AI 应用开发。
  4. **验收与配套**：前向/延迟切换回归测试、异步加载与场景序列化验证示例。

### 3.3 `v1.3` — `Vulkan` 图形后端与多线程渲染

- **目标**：按 `ProjectOverview.md` §6 既定顺序接入 `Vulkan`，实战检验 `RHI` 显式抽象并落地多线程渲染。
- **规划范围**：
  1. **RHI `Vulkan` 后端**：Device、SwapChain、Descriptor、Pipeline 与 Resource Barrier 对接 `Render Graph`。
  2. **统一着色器跨后端编译方案**：建立 GLSL → SPIR-V 编译与资产管线。
  3. **多线程渲染分阶段落地**：`Render Thread` 分离（主线程与渲染线程解耦）→ `Vulkan` 并行命令录制与统一提交。
  4. **验收与配套**：OpenGL vs Vulkan 双后端画面一致性回归与 `GPU Profiler` 性能对比。

### 3.4 `v2.0` — `DirectX 12` 后端与架构收口

- **目标**：完成 OpenGL / Vulkan / DirectX 12 三后端完备运行时。
- **规划范围**：
  1. **RHI `DirectX 12` 后端**：与 OpenGL / Vulkan 完成三端渲染一致性回归验证。
  2. **进阶渲染按需补齐**：如 `SSAO`、`TAA`、`Clustered Forward` 等。
  3. **面向远期目标 G4 的多后端沉淀**：完善多后端 SDK 知识库与综合 Sample 集。

## 4. 当前暂不排期的候选方向

为保持阶段 4 聚焦于现代渲染架构、多后端与多线程能力，以下候选方向**当前暂不排入上述里程碑**：

- 骨骼动画（glTF Skinning / Animation）
- 物理系统（接入第三方物理库）
- 音频系统（接入第三方音频库）
- 粒子系统
- 模型 LOD / 遮挡剔除（Occlusion Culling）
- 重型 Asset Streaming
- Plugin / Module 扩展系统
- Crash Reporting
- Linux 等其他平台支持

后续若实际应用需求触发上述能力，再按 `Scope.md` §5 范围变更与需求流程单独评估并排期。

## 5. 变更记录

| 日期 | 内容 |
|---|---|
| 2026-12-31 | 初版草案：汇总阶段 0～`v1.0.0` 已达成里程碑，确立阶段 4 初稿。 |
| 2026-12-31 | 结合 1.0 真实能力现状与外部建议评审修订：将 `Render Graph` 与 `GPU Profiler` 前置至 `v1.1`（先建底座再挂 Shadow/IBL/HDR），延迟渲染切换调整至 `v1.2` 并纳入轻量 `Scene Serialization`、`Job System` 与 `TD-0003` 闭环，`Vulkan` 与多线程渲染合并为 `v1.3`，`DX12` 保持 `v2.0`。 |
| 2026-12-31 | 经项目负责人批准，状态置为 `Approved` 正式生效。 |

---
ID: REQ-0011
Version: 2
Title: Scene 模块设计与实现
Summary: 设计并实现 MJQEngine Layer 3 Scene 模块（场景、实体、数据组件、变换层级与只读帧提取视图）
ReadWhen: 处理 REQ-0011 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Level: L
Related: ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0008, ADR-0009, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/Debug.md, ../../Docs/Architecture/Modules/Resource.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Testing/TestingStrategy.md
---

# REQ-0011 Scene 模块设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 开始任务REQ-0011（Scene 模块设计与实现）
>
> **关卡 1 补充确认（2026-12-24）**：
> 1. 任务级别确认为 **L 级**；
> 2. 组件模型采用 **(a) 纯数据组件**（逻辑统一由 `Application::OnUpdate(dt)` 驱动，不在 1.0 引入组件级 `OnStart`/`OnUpdate` 生命周期回调）；
> 3. 1.0 内置组件清单确认为 **Transform（含父子层级）+ Camera + Model/Mesh 引用 + 基础光照（Directional/Point/Spot）+ 场景级天空盒与环境光配置**，并采用**单实体挂载 `ModelHandle` 与 `InstantiateModel` 辅助展开 `Resource::ModelView` 节点树两者兼顾**；
> 4. 1.0 **不支持**场景文件序列化/反序列化（纯 C++ API 程序化构建），支持同时创建多个独立 `Scene` 实例；
> 5. 1.0 采用**纯 C++20 零第三方库自研**（借鉴 ECS 紧凑数组/稀疏集布局，不引入 EnTT 等第三方 ECS 库）。

## 2. 需求理解（AI 复述）

- **要解决的问题**：引擎已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）与 `Resource`（`ADR-0009`）。上层 Layer 3 `Renderer`（无 `Scene` 依赖）、Layer 4 `Runtime` 以及应用层需要 Layer 3 `Scene` 模块提供场景、实体、组件、变换层级管理以及面向帧提取的只读遍历视图，而目前仓库尚无 `Source/Scene/` 实现与 `Docs/Architecture/Modules/Scene.md` 规范。
- **背景**：
  - `Scope.md` 第 2 节规定 1.0 `Scene` 包含：**场景、实体、组件、变换层级**；同时要求多线程渲染设计约束下的逻辑与渲染数据分离——`Renderer` 不直接读写场景对象，而是基于每帧提取出的渲染数据工作。
  - `SystemArchitecture.md` / `ADR-0004` 定义 `MJQScene` / `MJQ::Scene` 位于 Layer 3：
    - CMake 目标 `MJQScene` / `MJQ::Scene`，**`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::Resource`、`MJQ::Debug`**；**严禁依赖 `RHI`、`Renderer`、`Platform` 或 `Runtime`**（用户输入仅由应用在 `Application::OnUpdate` 读取 `Platform`）；
    - 仅存储 `Core` 数学类型、`ResourceHandle` 及轻量 POD 渲染属性，对外暴露只读遍历视图供 `Runtime` 提取到 `Renderer::RenderSceneView`；
    - `SystemArchitecture.md` 第 2 节明确说明：**组件生命周期（`Start`/`Update`）留待阶段 2 `Scene` 模块单独设计**。
  - `Core/Error.h`（`ADR-0005`）已预留 `Core::ErrorCode::SceneBase = 1280`（码段 `1280..1535`），并提供 `Core::Handle`、`Core::Result<T>`、`Core::Logger`、`Core::Allocator`、`Core::Math` 可直接复用。
  - `Resource.md`（`ADR-0009`）提供 64 位强类型世代句柄（`ModelHandle`、`ImageHandle`、`ShaderHandle`、`BlobHandle`）及 `ModelView`（含 `ModelNodeView` 父先于子拓扑序、`hasNegativeScale`、材质/纹理引用）；`Debug.md`（`ADR-0008`）提供显式 `DebugContext` 注入与 9 类调试线框图元。
- **目标**：明确并冻结跨模块边界清晰的 `MJQ::Scene` 公共 API 与零 `C4251` 动态库 ABI，完成场景、实体（64 位世代句柄）、父子变换层级（脏标记增量更新）、1.0 基础数据组件与场景环境属性、面向帧提取的只读遍历视图及可选调试可视化辅助；在静态/动态双模式下通过 Catch2 单元测试与 `ConsumerTest` 验证，交付 `Docs/Decisions/ADR-0010-SceneModule.md`、`Docs/Architecture/Modules/Scene.md` 及配套台账与交付报告。

## 3. 范围

- **包含**：
  1. **显式 `Scene` 对象与生命周期管理**：
     - 无隐式全局可变单例，支持显式创建与销毁；显式注入 `Core::Logger*`、`Core::Allocator*`、`Debug::DebugContext*` 等非拥有依赖；
     - 复用 `Core::ErrorCode::SceneBase = 1280` 码段及 `Core::Result<T>`，所有公共 API 遵守 `noexcept` 与零 `C4251` ABI 边界。
  2. **实体（64 位世代句柄）与父子变换层级**：
     - 基于 `Core::Handle` 的强类型世代实体句柄，支持创建、销毁、有效性查询、可选名称/标签与层级激活状态；
     - 局部 TRS 变换、父子挂接/解绑与环检测、脏标记传播与按需世界矩阵更新。
  3. **1.0 基础数据组件与场景环境属性**：
     - 采用**纯数据组件**（无组件级 `OnStart`/`OnUpdate` 生命周期回调，逻辑统一由 `Application::OnUpdate(dt)` 驱动）；
     - 覆盖相机组件、网格/模型引用组件、基础光照组件（Directional/Point/Spot）、场景级天空盒与环境光配置；
     - 兼顾单实体挂载 `ModelHandle` 与 `InstantiateModel` 辅助展开 `Resource::ModelView` 节点树为实体层级两种方式；
     - 支持同时创建多个独立 `Scene` 实例，采用**纯 C++20 零第三方库自研**（借鉴 ECS 紧凑数组/稀疏集布局）。
  4. **只读帧提取遍历视图与调试辅助**：
     - 面向 `Runtime` 帧提取的缓存友好只读遍历视图与只读统计信息 `GetStats()`（实体数、活跃数、组件数、脏节点数等）；
     - 可选向注入的 `Debug::DebugContext` 提交基础调试线框（如变换坐标轴、包围盒、相机视锥）。
  5. **CMake 目标、自动化测试与文档交付**：
     - 在 `Source/Scene/` 实现 `MJQScene` / `MJQ::Scene`（静态库 / 动态 `OBJECT` 库合入单一 `MJQEngine.dll`），更新 `Source/CMakeLists.txt` 及相关配置（保持 `MJQ::Engine` 为唯一对外安装入口）；
     - 编写 `Tests/Scene/**` Catch2 单元测试（实体世代失效、父子变换层级与环检测、脏标记更新、组件增删查、只读遍历视图、边界与错误处理）及 `Tests/ConsumerTest` 最小消费验证；
     - 交付 `Docs/Decisions/ADR-0010-SceneModule.md`、`Docs/Architecture/Modules/Scene.md`，并更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/SceneModule/` 交付报告。
- **不包含**：
  1. 任何 `RHI`、`Renderer` 或 `Platform` 依赖（不做 GPU 资源上传/绘制，不直接读取键盘/鼠标输入）。
  2. 编辑器场景图 UI、Gizmo 交互、Undo/Redo、Prefab 编辑器工作流（`Scope.md` 第 4 节）。
  3. 物理刚体/碰撞体、音频源、骨骼动画、脚本系统（`Scope.md` 第 3 节后续版本候选方向）。
  4. 场景文件序列化/反序列化（1.0 已确认仅支持 C++ API 程序化构建）。
  5. `Renderer`、`Runtime` 模块本体实现与 `Scene → RenderSceneView` 桥接代码（在后续各自模块需求中实现）。
- **是否在 `Scope.md` 范围内**：是。严格对应 `Scope.md` 第 2 节 1.0 `Scene`（场景、实体、组件、变换层级）及 `SystemArchitecture.md` 第 2、5 节模块职责边界。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0011-SceneModule.md`，完成现状实查、2～3 个成熟引擎横向对标（含借鉴点与不照搬边界）与候选方案公平对比，经异源独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0010-SceneModule.md`。
3. 在 `Source/Scene/` 实现 `MJQScene` / `MJQ::Scene`，严守单向 DAG（`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::Resource`、`MJQ::Debug`，零依赖 `RHI`/`Renderer`/`Platform`/`Runtime`），零隐式全局可变单例，纯 C++20 零第三方库自研。
4. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release/RelWithDebInfo 构型下零警告编译通过（零 MSVC `C4251`，遵守 E1 无异常/RTTI 契约，全部公共 API `noexcept`）。
5. 公共头文件（`Source/Scene/Include/MJQ/Scene/**`）100% 纯 ASCII、自包含，所有公共 API 具备符合 `CodingStandards.md` 第 6 节的英文 Doxygen 注释。
6. 静态与动态 Catch2 单元测试（`Tests/Scene/**`）及安装后 `ConsumerTest` 全部通过；`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过。
7. 交付 `Docs/Architecture/Modules/Scene.md`，同步更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/SceneModule/` 交付报告，并通过关卡 4 验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`、`ADR-0002`、`ADR-0004`、`ADR-0005`、`ADR-0008`、`ADR-0009` 全部硬性约束（单聚合 DLL、`MJQ::Engine` 唯一安装入口、E1 禁异常/RTTI、全 `noexcept`、零 `C4251`、无 `C`/`F`/`I` 前缀、复用 `Core::ErrorCode::SceneBase = 1280` 且不擅自改动 `Source/Core/`）。
  - 遵守 `Core::Math` 左手坐标系（`+X` 右、`+Y` 上、`+Z` 前，列主序 `T * R * S`、`M * v`、`FromEulerYxz`）约定。
  - 满足多线程渲染设计约束：逻辑与渲染数据分离，`Scene` 对外暴露只读遍历视图，避免隐式全局可变状态，为 `Runtime` 提取帧快照隔离 `Renderer`。
- **受影响的模块**：`Source/Scene/`、`Source/CMakeLists.txt`、`Tests/`（新增 `Tests/Scene/**` 及更新 `Tests/ConsumerTest`）、`Docs/Architecture/Modules/Scene.md`、`Docs/Decisions/ADR-0010-SceneModule.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/`。
- **性能要求**：实体句柄查找与组件访问均摊 O(1)；变换层级基于脏标记按需增量更新，避免每帧全量重算未变化子树；面向帧提取的只读遍历视图缓存友好且热路径零堆分配。
- **任务级别**：**L 级（已确认）**。理由：新增 Layer 3 运行时模块 `MJQ::Scene`，冻结供 `Runtime` 与应用层依赖的公共 API/ABI、实体/组件数据模型与帧提取遍历契约；按 `AI/Workflow.md` 第 3 节强制升级规则须按 L 级执行完整四道关卡、异源模型交叉评审并转写 `ADR-0010`。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认按 L 级执行**（完整四道关卡 + 2～3 个成熟引擎横向对标 + 异源模型交叉评审 + 转写 `ADR-0010`）。
2. **组件模型与生命周期边界**：**已确认采用 (a) 纯数据组件**（Data-Only Components），应用逻辑统一在 `Application::OnUpdate(dt)` 中读取输入并批量更新 `Scene`，不在 1.0 引入组件级 `OnStart`/`OnUpdate` 生命周期回调。
3. **1.0 内置组件清单与模型实例化方式**：**已确认** 1.0 内置数据组件清单为 **Transform（含父子层级）+ Camera + Model/Mesh 引用 + 基础光照（Directional/Point/Spot）+ 场景级天空盒与环境光配置**；模型挂载采用**单实体挂载 `ModelHandle` 与 `InstantiateModel` 辅助展开 `Resource::ModelView` 节点树两者兼顾**。
4. **场景序列化与多场景边界**：**已确认** 1.0 **不包含**场景文件序列化/反序列化（纯 C++ API 程序化构建），且支持同时存在多个独立 `Scene` 实例。
5. **第三方库预期**：**已确认** 1.0 `Scene` 采用**纯 C++20 零第三方库自研**（借鉴 ECS 紧凑数组/稀疏集布局，直接复用 `Core::Handle`、`Core::Math`、`Core::Allocator`，不引入 EnTT 等第三方 ECS 库）。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-24
- **意见**：1. L 级；2. 采用 (a) 纯数据组件；3. 内置组件清单确认，并兼顾单实体挂载 `ModelHandle` 与 `InstantiateModel` 辅助展开；4. 1.0 不支持序列化，支持多 `Scene` 实例；5. 纯 C++20 零第三方库自研（吸收 ECS 紧凑数组/稀疏集思想）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-24 | 初版 | 启动阶段 2 REQ-0011，起草需求卡并提交关卡 1 确认 |
| 2 | 2026-12-24 | 记录关卡 1 确认结论，锁定 L 级、纯数据组件、内置组件清单与两者兼顾的模型实例化方式、无序列化支持多实例及纯 C++20 零第三方库自研，状态设为 Confirmed | 负责人确认全部 5 项澄清问题，通过需求关卡 |

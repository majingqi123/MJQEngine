---
ID: REQ-0010
Version: 2
Title: Resource 模块设计与实现
Summary: 设计并实现 MJQEngine Layer 2 Resource 模块（CPU 侧资产加载、世代句柄缓存、生命周期与失效事件队列，支持通用模型、常见图片与着色器字节块）
ReadWhen: 处理 REQ-0010 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Level: L
Related: ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/Platform.md, ../../Docs/Architecture/Modules/RHI.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/ThirdPartyPolicy.md, ../../Docs/Testing/TestingStrategy.md
---

# REQ-0010 Resource 模块设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 承接 `AGENTS.md` 当前任务登记（“REQ-0010（Resource 模块设计与实现），级别 L（暂定，待启动阶段 1 需求卡）”）及负责人指令“开始当前任务”。
>
> **关卡 1 补充确认（2026-12-23）**：
> 1. 任务级别确认为 **L 级**；
> 2. 1.0 模型格式锁定 **glTF 2.0（`.gltf` + `.glb`）**，图片覆盖常见 LDR（**PNG、JPEG、BMP、TGA**），**1.0 暂不支持 HDR**；
> 3. 加载模式采用推荐 **(a)**：1.0 同步加载为核心闭环，并在架构/接口与失效队列中预留异步及 `Shutdown()` 汇合点；
> 4. 重载边界确认为仅提供**显式卸载与显式手动 `Reload` API**，不包含 OS 文件系统监听（File Watcher）自动热重载；
> 5. 第三方库选型须**综合考虑后续支持更多常用格式（如 OBJ/FBX/HDR/KTX2 等）的扩展能力**，在阶段 2 客观对比多格式聚合库与轻量单格式库 + 可插拔解码器架构后再拍板。

## 2. 需求理解（AI 复述）

- **要解决的问题**：引擎已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）。上层 Layer 3 `Scene`、`Renderer` 与 Layer 4 `Runtime` 均依赖 Layer 2 `Resource` 模块提供统一的 CPU 侧资产加载、世代句柄缓存、卸载与失效事件队列，而目前仓库尚无 `Source/Resource/` 实现与 `Docs/Architecture/Modules/Resource.md` 规范。
- **背景**：
  - `Scope.md` 第 2 节规定 1.0 `Resource` 包含：**资源加载、缓存、生命周期管理；至少支持一种通用模型格式和常见图片格式**；第 4 节明确图片解码等已有成熟开源方案的底层能力优先接入第三方开源库而非自研。
  - `SystemArchitecture.md` / `ADR-0004` 定义 `MJQResource` / `MJQ::Resource` 位于 Layer 2：
    - CMake 目标 `MJQResource` / `MJQ::Resource`，**`PUBLIC` 仅依赖 `MJQ::Core`**，**`PRIVATE` 依赖 `MJQ::Platform`**；**严禁依赖 `RHI`**，不创建 GPU 对象，不做场景管理。
    - 持有显式资源管理对象（零隐式全局可变单例）。
  - `SystemArchitecture.md` 第 5 节规定跨模块闭环：
    - 资产负载统一为“字节块 + 格式标签”（1.0 着色器源码文本为其中一种格式，兼容后续 SPIR-V/DXIL）；
    - `ResourceHandle` 采用带世代（Generation）的强类型句柄；
    - CPU 资产加载完成后对消费侧保持逻辑不可变；卸载或重载时写入“失效/更新句柄事件队列”，**仅由 `Renderer` 在渲染线程帧初消费**；
    - `Renderer` 所需内置着色器统一通过 `Resource` 从 `Shaders/` 读取。
  - `Core/Error.h`（`ADR-0005`）已预留 `Core::ErrorCode::ResourceBase = 768`（`768..1023`）错误码段，并提供 `Core::Handle`、`Core::Result<T>`、`Core::Logger`、`Core::Allocator`、`Core::Math` 可直接复用；`Platform::FileSystem`（`ADR-0006`）提供无异常 UTF-8 文件读写与纯词法路径规范化；`RHI`（`ADR-0007`）约定 `UpdateTexture` 像素字节流为 **top-down（row 0 = 顶部）**、`TexCube` 6 面顺序为 `+X/-X/+Y/-Y/+Z/-Z`、坐标系为**左手坐标系 + 屏幕正面 CW**。
- **目标**：明确并冻结跨模块边界清晰的 `MJQ::Resource` 公共 API 与零 `C4251` 动态库 ABI，完成资产根路径/虚拟路径解析、图片/3D 模型/着色器与原始字节块加载、带世代句柄的 CPU 资产缓存与引用/卸载生命周期管理、失效/更新事件队列，在静态/动态双模式下通过单元测试与 `ConsumerTest` 验证，交付 `Docs/Decisions/ADR-0009-ResourceModule.md`、`Docs/Architecture/Modules/Resource.md` 及配套台账更新。

## 3. 范围

- **包含**：
  1. **显式 `ResourceManager`（或 `ResourceSystem`）与生命周期管理**：
     - 无隐式全局可变单例，支持显式初始化/销毁，注入 `Core::Logger*`、`Core::Allocator*` 与资源根目录；
     - 复用 `Core::ErrorCode::ResourceBase = 768` 码段及 `Core::Result<T>`，所有公共 API 遵守 `noexcept` 与零 `C4251` 边界。
  2. **世代句柄、资产缓存与生命周期管理**：
     - 基于 `Core::Handle` 的强类型世代句柄，按规范化路径去重缓存；
     - CPU 资产数据加载完成后对消费侧保持逻辑不可变；
     - 支持显式卸载/重载，并在失效或更新时写入“失效/更新句柄事件队列”，供 `Renderer` 在渲染线程帧初消费；
     - 提供只读统计信息 `GetStats()`（缓存条目数、占用字节数、加载/命中/失败计数等）。
  3. **1.0 资产类型与加载能力**（通过 `PRIVATE` 依赖 `Platform::FileSystem` 读取，第三方解析库完全隔离在 `Src/`）：
     - **常见图片解码**（1.0 已确认覆盖常见 LDR：**PNG、JPEG、BMP、TGA**，暂不支持 HDR），输出与 `RHI` 对齐的 top-down CPU 像素字节块及格式、尺寸、通道元数据；
     - **通用 3D 模型格式**（1.0 已确认锁定 **glTF 2.0（`.gltf` + `.glb`）**），提取 CPU 侧网格几何（顶点/索引/子网格/包围盒）与基础材质/纹理引用数据，明确与左手坐标系的转换契约；
     - **着色器与原始字节块加载**（“字节块 + 格式标签”，支持 1.0 GLSL 源码文本并预留 SPIR-V/DXIL 枚举，支撑 `Renderer` 从 `Shaders/` 加载）。
  4. **第三方解码/解析库隔离接入**：
     - 按 `ThirdPartyPolicy.md` 提交独立第三方库评估报告 `Work/Proposals/PROP-0010-ThirdParty-<Lib>.md`，经批准后以裁剪源码合入 `ThirdParty/<Lib>/`，严格隔离在 `Source/Resource/Src/`，严禁泄漏至 `Include/`、安装树或动态库导出表。
  5. **CMake 目标、自动化测试与文档交付**：
     - 在 `Source/Resource/` 实现 `MJQResource` / `MJQ::Resource`（静态库 / 动态 `OBJECT` 库合入 `MJQEngine.dll`），更新 `CMake/Dependencies.cmake`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`（保持 `MJQ::Engine` 为唯一对外安装入口）；
     - 编写 `Tests/Resource/**` Catch2 单元测试（含真实测试资产夹具、路径解析、缓存去重、世代失效、失效事件队列及损坏输入错误处理）与 `Tests/ConsumerTest` 最小消费验证；
     - 交付 `Docs/Decisions/ADR-0009-ResourceModule.md`、`Docs/Architecture/Modules/Resource.md`，并更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/ResourceModule/` 交付报告。
- **不包含**：
  1. 任何 `RHI` GPU 对象创建、上传、绑定或释放（由 `Renderer` 消费 `Resource` CPU 数据完成）。
  2. 骨骼动画、蒙皮权重播放、物理碰撞体构建、音频解码（属于 1.0 之后候选方向，`Scope.md` 第 3 节）。
  3. 编辑器资产导入管线、资产浏览器、离线打包/压缩工具链（除非后续单独审批）。
  4. HDR 图片格式（`.hdr`/`.exr`）与 OBJ/FBX 等其他模型格式（1.0 暂不实现，但架构与第三方库选型需为后续扩展留出空间）。
  5. OS 文件系统自动监听（File Watcher）热重载（1.0 已确认仅做显式手动重载）。
  6. 1.0 后台工作线程池异步加载（已确认仅在接口与 `Shutdown()` 预留汇合点，真正异步线程池留待多线程/任务系统阶段）。
  7. `Scene`/`Renderer`/`Runtime` 中对 `Resource` 的具体业务对接代码（在各自模块需求中实现）。
- **是否在 `Scope.md` 范围内**：是。严格对应 `Scope.md` 第 2 节 1.0 `Resource`（资源加载、缓存、生命周期管理；至少支持一种通用模型格式和常见图片格式）及 `SystemArchitecture.md` 第 2、5 节模块职责边界。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0010-ResourceModule.md` 及配套第三方库评估报告 `Work/Proposals/PROP-0010-ThirdParty-<Lib>.md`，完成现状实查、2～3 个成熟引擎横向对标（含借鉴点与不照搬边界）与候选方案公平对比，经异源独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0009-ResourceModule.md`。
3. 在 `Source/Resource/` 实现 `MJQResource` / `MJQ::Resource`，严守单向 DAG（`PUBLIC` 仅依赖 `MJQ::Core`，`PRIVATE` 仅依赖 `MJQ::Platform` 及经批准的私有第三方库，零依赖 `RHI`/`Debug`/`Scene`/`Renderer`/`Runtime`），零隐式全局可变单例，安装树与动态库导出表零第三方头文件或符号泄漏。
4. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release/RelWithDebInfo 构型下零警告编译通过（零 MSVC `C4251`，遵守 E1 无异常/RTTI 契约，全部公共 API `noexcept`）。
5. 公共头文件（`Source/Resource/Include/MJQ/Resource/**`）100% 纯 ASCII、自包含，所有公共 API 具备符合 `CodingStandards.md` 第 6 节的英文 Doxygen 注释。
6. 静态与动态 Catch2 单元测试（`Tests/Resource/**`，覆盖路径解析、缓存去重、世代失效、失效事件队列、图片/模型/着色器加载与损坏输入错误处理）及安装后 `ConsumerTest` 全部通过；`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过。
7. 交付 `Docs/Architecture/Modules/Resource.md`，同步更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/ResourceModule/` 交付报告，并通过关卡 4 验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`、`ADR-0002`、`ADR-0004`、`ADR-0005`、`ADR-0006`、`ADR-0007` 与 `ThirdPartyPolicy.md` 全部硬性约束（单聚合 DLL、`MJQ::Engine` 唯一安装入口、E1 禁异常/RTTI、全 `noexcept`、零 `C4251`、无 `I` 前缀、复用 `Core::ErrorCode::ResourceBase = 768` 且不擅自改动 `Source/Core/`、复用 `Platform::FileSystem` 且不反向依赖 `RHI`）。
  - 图片像素数据默认输出为 top-down（row 0 = 顶部）以直接对接 `RHI::UpdateTexture`；模型几何需明确与 `Core::Math` 左手坐标系及 `RHI` 正面 CW 绕序的转换契约。
  - 必须满足多线程渲染设计约束：CPU 资产加载完成后逻辑不可变，卸载/重载经失效事件队列隔离给 `Renderer` 帧初消费，避免隐式全局可变状态。
- **受影响的模块**：`Source/Resource/`、`ThirdParty/<Libs>/`、`CMake/Dependencies.cmake`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/`、`Docs/Architecture/Modules/Resource.md`、`Docs/Decisions/`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/`。
- **性能要求**：同路径资产缓存命中为均摊 O(1)，无重复磁盘读取与解码；大文件、越界路径或损坏文件须安全拒绝且无内存泄漏；提供只读内存与条目统计查询。
- **任务级别**：**L 级（已确认）**。理由：新增 Layer 2 运行时模块 `MJQ::Resource`、冻结供 `Scene`/`Renderer`/`Runtime` 依赖的公共 API/ABI 与资产数据契约，且涉及引入第三方图片解码/模型解析开源库；按 `AI/Workflow.md` 第 3 节强制升级规则须按 L 级执行完整四道关卡、异源模型交叉评审、第三方库评估并转写 `ADR-0009`。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认按 L 级执行**（完整四道关卡 + 异源模型交叉评审 + 第三方库评估附件 + 转写 `ADR-0009`）。
2. **1.0 模型与图片格式范围**：**已确认**。模型格式聚焦 **glTF 2.0（`.gltf` + `.glb`）**，暂不支持 OBJ / FBX；图片覆盖常见 LDR（**PNG、JPEG、BMP、TGA**），**1.0 暂不支持 HDR**。
3. **加载模式与异步边界**：**已确认采用推荐 (a)**：1.0 同步加载为核心闭环 + 架构/接口预留异步与线程安全失效队列（`Shutdown()` 预留汇合点，真正后台线程池留待多线程/任务系统阶段）。
4. **重载与热更新边界**：**已确认** 1.0 仅提供**显式卸载与显式手动 `Reload` API**（写入失效/更新事件队列供 `Renderer` 帧初消费），**不包含 OS 文件系统监听（File Watcher）自动热重载**。
5. **第三方库选型方向**：**已确认需求约束**——不预先排除多格式库，须结合**后续会支持更多常用格式**的演进需求，在阶段 2 客观对比多格式聚合库（如 Assimp）与轻量单格式库 + 可插拔解码器架构（覆盖体积门槛、E1 无异常/RTTI 兼容性、编译开销与格式扩展性）后再拍板。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-23
- **意见**：1. L 级；2. 模型聚焦 glTF 2.0（`.gltf`/`.glb`），图片覆盖常见 LDR（PNG/JPEG/BMP/TGA）且暂不支持 HDR；3. 采用推荐 (a)（同步为核心闭环并预留异步与 `Shutdown()` 汇合点）；4. 仅显式卸载与手动 `Reload`，不含自动文件监听；5. 第三方库选型须考虑后续支持更多常用格式。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-23 | 初版 | 启动阶段 2 REQ-0010，起草需求卡并提交关卡 1 确认 |
| 2 | 2026-12-23 | 记录关卡 1 确认结论，锁定 L 级、glTF 2.0 + LDR 图片（无 HDR）、推荐 (a) 同步+预留异步、手动 Reload 及第三方库多格式扩展评估要求，状态设为 Confirmed | 负责人确认全部 5 项澄清问题，通过需求关卡 |

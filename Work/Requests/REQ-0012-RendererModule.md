---
ID: REQ-0012
Version: 2
Title: Renderer 模块设计与实现
Summary: 设计并实现 MJQEngine Layer 3 Renderer 模块（管线无关的 RenderSceneView、可切换 RenderPipeline 与 1.0 ForwardPipeline、Resource 到 RHI GPU 资源缓存映射、内置着色器、天空盒、基础光照与 Debug 线框渲染）
ReadWhen: 处理 REQ-0012 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-25
Level: L
Related: ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0007, ADR-0008, ADR-0009, ADR-0010, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/RHI.md, ../../Docs/Architecture/Modules/Resource.md, ../../Docs/Architecture/Modules/Debug.md, ../../Docs/Architecture/Modules/Scene.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Project/TechDebt.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Testing/TestingStrategy.md
---

# REQ-0012 Renderer 模块设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 承接 `AGENTS.md` 当前任务登记（“REQ-0012（Renderer 模块设计与实现），级别 L（暂定，待启动阶段 1 需求卡）”）及负责人指令“继续任务”。
>
> **关卡 1 补充确认（2026-12-25）**：
> 1. 任务级别确认为 **L 级**；
> 2. 基础光照采用 **(a) 直接光照 Metallic-Roughness PBR（Cook-Torrance）+ 常量环境光（不含 IBL）**，有效顶点切线走顶点 TBN、退化或占位切线在片元着色器用 `dFdx`/`dFdy` 偏导构建切线基以零新增依赖闭环 `TD-0002`，单帧前向渲染采用有界 UBO 光源上限（如 `4` 盏方向光 + `32` 盏点光/聚光灯）；
> 3. 材质与着色器开放边界采用 **(a)**：聚焦内置标准材质模型（受光 PBR + 无光照 Unlit 变体）与材质参数/纹理覆盖，内置着色器由 `Renderer` 经 `ResourceManager` 统一管理，1.0 不对外开放任意用户自定义 GLSL Shader 动态反射与自定义 `BindGroup` 材质绑定；
> 4. 内置着色器加载采用 **(a)**：`RendererConfig` 提供可配置虚拟路径前缀（默认 `"Shaders"`），严格经 `ResourceManager` 读取磁盘 `Shaders/` 文件，缺失直接返回明确的 `RendererError`（不设编译期内置 GLSL 字符串回退）；
> 5. 程序化网格与渲染目标边界**两项均同意**：1.0 提供轻量程序化网格创建/销毁 API（传入 `Resource::ModelVertex` 与 `uint32_t` 索引），且 `RenderFrame` 同时支持窗口 `RHI::SwapChainHandle` 与调用方指定的离屏 `RHI::TextureHandle`（颜色 + 深度附件）；
> 6. 第三方库与色彩空间**两项均确认**：1.0 `Renderer` 采用**纯 C++20 + GLSL 430 core 零新增第三方库**；在主 Pass 内完成线性空间光照（支持 `exposure` 与轻量色调映射开关）并直接写入目标帧缓冲，不额外引入独立 HDR 离屏帧缓冲与后处理 Pass。

## 2. 需求理解（AI 复述）

- **要解决的问题**：引擎已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）与 `Resource`（`ADR-0009`）、Layer 3 `Scene`（`ADR-0010`）。目前仓库尚无 Layer 3 `Renderer` 模块（`Source/Renderer/`、`Shaders/` 内置着色器及 `Docs/Architecture/Modules/Renderer.md`），尚未建立从 CPU 资产（`Resource`）、调试线框快照（`Debug`）与每帧只读渲染输入（`RenderSceneView`）到 `RHI` GPU 资源缓存映射、命令录制与提交的完整 3D 渲染闭环。
- **背景**：
  - `Scope.md` 第 2 节规定 1.0 `Renderer` 包含：**前向渲染管线、相机、网格、材质、纹理、着色器管理、天空盒、基础光照**；并明确两项硬性演进约束：
    1. **可切换渲染管线预留**：1.0 只实现前向渲染（`ForwardPipeline`），但后续确定支持延迟渲染并允许项目启动时指定管线，1.0 设计不得将前向渲染写死，须预留 `RenderPipeline` 扩展边界；
    2. **多线程渲染预留**：逻辑与渲染数据分离（`Renderer` 不直接读写 `Scene` 对象，仅基于每帧提取的渲染快照工作）、命令经 `RHI::CommandList` 录制再统一提交、严守 `RHI::Device` 渲染线程归属、零隐式全局可变状态。
  - `SystemArchitecture.md` / `ADR-0004` 定义 `MJQRenderer` / `MJQ::Renderer` 位于 Layer 3：
    - CMake 目标 `MJQRenderer` / `MJQ::Renderer`，**`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::RHI`、`MJQ::Resource`、`MJQ::Debug`**；**严禁依赖 `Scene`、`Platform` 或 `Runtime`**；
    - 核心职责：定义管线无关的 `RenderSceneView`；维护资产世代句柄到 `RHI` GPU 资源的映射缓存，并在渲染线程帧初唯一消费 `Resource::ResourceManager::DrainEvents` 释放/重建对应 `RHI` 资源、跳过世代失配绘制项；提供可切换 `RenderPipeline` 抽象（1.0 实现 `ForwardPipeline`）；所需内置着色器统一经 `Resource` 从 `Shaders/` 读取；消费 `Debug::DebugDrawSnapshot` 绘制双深度桶调试线框。
  - 上下游已冻结契约：
    - `Core`（`ADR-0005`）：已预留 `Core::ErrorCode::RendererBase = 1536`（码段 `1536..1791`），提供左手列主序数学库（`+X` 右、`+Y` 上、`+Z` 前，`T * R * S`、`M * v`）与三种 `ClipDepthMode`；
    - `RHI`（`ADR-0007`）：固定 `4 × 8` `BindGroup`（OpenGL `#version 430 core` 映射 `layout(binding = group * 8 + binding)`）、动态 `RenderPass`（支持 `SwapChainHandle` 或离屏纹理附件）、`DeviceCapabilities::supportsZeroToOneClipDepth` 能力位、top-down 纹理上传、`TexCube` `+X/-X/+Y/-Y/+Z/-Z` 6 面顺序及 `{0, 0}` 最小化窗口安全空操作；
    - `Resource`（`ADR-0009`）与 `TechDebt.md` `TD-0002`：提供 48B `ModelVertex`、`MeshPrimitiveView`、`MaterialDataView`（metallic-roughness 因子、5 类可选纹理、`AlphaMode` `Opaque`/`Mask`/`Blend`、`doubleSided`）、`ModelNodeView`（父先于子拓扑序与 `hasNegativeScale` 绕序翻转契约），并登记 `TD-0002`（无 `TANGENT` 的 glTF 网格暂以 `(1, 0, 0, 1)` 占位，接入法线贴图时需明确切线计算策略）；
    - `Debug`（`ADR-0008`）：提供 `DebugDrawSnapshot`（`depthTested` 与 `overlay` 两桶 16B `DebugLineVertex`）及性能指标/作用域记录接口；
    - `Scene`（`ADR-0010`）：虽与 `Renderer` 互不依赖，但已确定后续 `Runtime` 帧提取的数据语义（透视/正交相机、整模型 `kAllModelNodes` 与单节点两种挂载、`tintColor`、Directional/Point/Spot 光源、None/SolidColor/Cubemap 天空盒与环境光/曝光、世界变换负缩放标记），`RenderSceneView` 需在零依赖 `Scene` 的前提下无损承接上述语义。
- **目标**：明确并冻结跨模块边界清晰的 `MJQ::Renderer` 公共 API 与零 `C4251` 动态库 ABI，完成管线无关的 `RenderSceneView`、显式渲染宿主与可切换 `RenderPipeline` 抽象（1.0 实现 `ForwardPipeline`）、`Resource → RHI` GPU 资源缓存与帧初失效队列同步、轻量程序化网格与标准材质管理、`Shaders/` 内置着色器、相机/网格/材质/纹理/天空盒/直接光照 PBR 与 `Debug` 线框渲染；在静态/动态双模式下通过自动化测试与 `ConsumerTest` 验证，交付 `Docs/Decisions/ADR-0011-RendererModule.md`、`Docs/Architecture/Modules/Renderer.md` 及配套台账与交付报告。

## 3. 范围

- **包含**：
  1. **显式渲染宿主、错误码与可切换 `RenderPipeline` 扩展边界**：
     - 无隐式全局可变单例，支持显式创建与销毁，注入非拥有依赖（`RHI::Device*`、`Resource::ResourceManager*`、可选 `Debug::DebugContext*`、`Core::Logger*`、`Core::Allocator*`）；
     - 占用 `Core::ErrorCode::RendererBase = 1536`（`1536..1791`）定义 `RendererError` 及 `Core::Result<T>` 错误返回，全部公共 API 遵守 `noexcept` 与零 `C4251` ABI 边界；
     - 定义启动期管线类型枚举（`PipelineType::Forward`，预留 `Deferred` 返回明确不支持错误）与 `RenderPipeline` 抽象边界（遵守 E1 禁异常/RTTI，不使用 `dynamic_cast`/`typeid`），1.0 完整实现 `ForwardPipeline`。
  2. **管线无关的只读帧输入 `RenderSceneView`**：
     - 零依赖 `Scene`，全部采用纯 POD、`Core::Math` 类型、`Resource` 世代句柄、`Renderer` 网格/材质句柄、`RHI` 目标句柄与 `Debug::DebugDrawSnapshot`；
     - 覆盖渲染目标描述（同时支持窗口 `RHI::SwapChainHandle` 与离屏 `RHI::TextureHandle` 颜色+深度附件）、相机视图/投影参数、绘制项列表（支持 `Resource::ModelHandle` 整模型/单节点与程序化 `MeshHandle` 绘制、世界矩阵、负缩放标记、`tintColor` 与材质覆盖句柄）、有界基础光源列表（Directional / Point / Spot）、天空盒与环境光/曝光/色调映射参数（None / SolidColor / 6 面 Cubemap）及可选 `Debug::DebugDrawSnapshot`。
  3. **`Resource → RHI` GPU 资源缓存、程序化网格/标准材质池与失效事件消费闭环**：
     - 按需将 `Resource` 的模型、图片、着色器上传并缓存为 `RHI` 缓冲区、2D/Cube 纹理、默认占位回退纹理、采样器、着色器与图形管线（PSO）；
     - 提供轻量程序化网格（传入 `Resource::ModelVertex` 与 `uint32_t` 索引）与内置标准材质（受光 Metallic-Roughness PBR + Unlit 变体）的创建/更新/销毁世代句柄 API；
     - 在渲染线程帧初唯一调用 `ResourceManager::DrainEvents` 处理卸载与重载事件，安全释放或更新对应 `RHI` 资源；遇到无效或世代失配句柄时安全跳过该绘制项且不触发崩溃或未定义行为。
  4. **1.0 `ForwardPipeline` 渲染功能与 `Shaders/` 内置着色器**：
     - **深度模式协商**：依据 `RHI::DeviceCapabilities::supportsZeroToOneClipDepth` 自动选择裁剪深度模式（支持时优先 `ReversedZeroToOne`，不支持时回退 `MinusOneToOne`），统一投影矩阵、深度比较与清屏值；
     - **几何、材质与正反面绕序**：处理模型节点展开、`doubleSided` 双面绘制及负缩放（实体世界负缩放与模型节点负缩放组合）下的绕序翻转，支持 `AlphaMode`（`Opaque` / `Mask` / `Blend` 透明从后往前排序与混合）；
     - **直接光照 PBR、导数切线（`TD-0002`）与天空盒**：在主 Pass 线性空间内完成 Cook-Torrance（GGX + Schlick + Smith）直接光照 + 常量环境光（`ambientColor * ambientIntensity * occlusion`）+ 自发光与可选轻量色调映射；法线贴图对有效顶点切线走顶点 TBN、对退化或 `(1, 0, 0, 1)` 占位切线走片元 `dFdx`/`dFdy` 偏导切线基；支持纯色背景与 6 面 Cubemap 天空盒渲染；
     - **内置着色器管理**：在仓库 `Shaders/` 下提供内置 GLSL `#version 430 core` 着色器（遵守 `layout(binding = group * 8 + binding)`），按 `RendererConfig` 可配置前缀（默认 `"Shaders"`）严格经 `ResourceManager` 读取编译（缺失直接返回 `RendererError`）并随 SDK 安装导出；
     - **`Debug` 线框绘制与统计**：消费 `DebugDrawSnapshot` 绘制 `depthTested` 与 `overlay` 两桶 16B `LineList` 线框，提供只读 `GetStats()` 并可选向 `DebugContext` 记录渲染指标与耗时作用域。
  5. **CMake 目标、自动化测试与文档交付**：
     - 在 `Source/Renderer/` 实现 `MJQRenderer` / `MJQ::Renderer`（静态库 / 动态 `OBJECT` 库合入 `MJQEngine.dll`，纯 C++20 零新增第三方库），更新 `Source/CMakeLists.txt` 与 `CMake/PackageConfig.cmake`（保持 `MJQ::Engine` 唯一对外安装入口）；
     - 编写 `Tests/Renderer/**` Catch2 测试（含纯 CPU 参数校验/排序/状态测试，以及基于离屏纹理渲染与 `RHI::Device::ReadbackTexture` 的像素级渲染验证；无可用 OpenGL 4.3+ 环境时如实识别报告，严禁伪造通过）及 `Tests/ConsumerTest` 消费端验证；
     - 交付 `Docs/Decisions/ADR-0011-RendererModule.md`、`Docs/Architecture/Modules/Renderer.md`，同步更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`（更新 `TD-0002`）、`AGENTS.md` 与 `Work/Deliveries/RendererModule/` 交付报告。
- **不包含**：
  1. 延迟渲染管线（`DeferredPipeline`）实现及运行期热切换管线机制（`Scope.md` §2–3）。
  2. 阴影（Shadow Mapping）、IBL 预滤波环境光照、独立 HDR 离屏后处理链（Bloom/SSAO/AA 等）及通用 Render Graph（`Scope.md` §3 后续版本候选方向）。
  3. 任意用户自定义 GLSL Shader 动态反射与自定义 `BindGroup` 材质系统（1.0 已确认聚焦内置标准材质 + 参数/纹理覆盖）。
  4. 编译期内置 GLSL 源码字符串回退（1.0 已确认严格走 `ResourceManager` 磁盘 `Shaders/` 加载）。
  5. 多线程并行命令录制或独立渲染线程运行时调度（`Scope.md` §2–3：1.0 单线程执行，仅做架构与数据隔离预留）。
  6. 任何对 `Scene` 或 `Platform` 的依赖，以及 `SceneWorld → RenderSceneView` 提取桥接与主循环编排（归属 Layer 4 `Runtime`）。
  7. SPIR-V / DXIL 离线着色器编译工具链与调试 UI 界面（`ADR-0008` 已锁定 1.0 仅 1.0px `LineList` 线框）。
- **是否在 `Scope.md` 范围内**：是。严格对应 `Scope.md` 第 2 节 1.0 `Renderer` 功能清单及可切换管线、多线程渲染两项设计约束，且符合 `SystemArchitecture.md` 第 2、5、6、7 节模块职责边界。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0012-RendererModule.md`，完成现状实查、2～3 个成熟引擎横向对标（含借鉴点与不照搬边界）与候选方案公平对比，经异源独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0011-RendererModule.md`。
3. 在 `Source/Renderer/` 实现 `MJQRenderer` / `MJQ::Renderer` 并在 `Shaders/` 落地内置着色器，严守单向 DAG（`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::RHI`、`MJQ::Resource`、`MJQ::Debug`，零依赖 `Scene`/`Platform`/`Runtime`），零隐式全局可变单例，纯 C++20 零新增第三方库。
4. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release/RelWithDebInfo 构型下零警告编译通过（零 MSVC `C4251`，遵守 E1 无异常/RTTI 契约，全部公共 API `noexcept`）。
5. 公共头文件（`Source/Renderer/Include/MJQ/Renderer/**`）100% 纯 ASCII、自包含，所有公共 API 具备符合 `CodingStandards.md` 第 6 节的英文 Doxygen 注释；内置着色器随 `cmake --install` 完整导出至安装树 `share/MJQEngine/Shaders`。
6. 静态与动态 Catch2 自动化测试（`Tests/Renderer/**`，覆盖 `RenderSceneView` 校验、`Shaders/` 缺失明确报错、`Resource` 失效队列消费与 GPU 缓存回收、程序化网格与材质覆盖、正/反向深度、直接光照 PBR / 法线贴图导数切线 / 透明排序 / 负缩放绕序、天空盒及 `Debug` 双深度桶线框的离屏渲染读回验证）与安装后 `ConsumerTest` 全部通过；`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过。
7. 完成阶段 4 异源模型或独立新会话正式代码审查与整改闭环，交付 `Docs/Architecture/Modules/Renderer.md`，同步更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`、`AGENTS.md` 及 `Work/Deliveries/RendererModule/` 交付物（含人工验收指南及必要的渲染结果截图），并通过关卡 4 验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`、`ADR-0002`、`ADR-0004`、`ADR-0005`、`ADR-0007`、`ADR-0008`、`ADR-0009` 全部硬性约束（单聚合 DLL、`MJQ::Engine` 唯一安装入口、E1 禁异常/RTTI、全 `noexcept`、零 `C4251`、无 `C`/`F`/`I` 前缀、复用 `Core::ErrorCode::RendererBase = 1536` 且不擅自改动下层已验收模块公共 API）。
  - 严格对齐 `Core::Math` 左手坐标系（`+X` 右、`+Y` 上、`+Z` 前，相机/方向光/聚光灯朝向世界 `+Z`）、`RHI` 正面 `Clockwise` 绕序、`4 × 8` `BindGroup` 槽位约束与 `Device` 渲染线程独占规则。
  - `Resource` 失效/更新事件队列仅由 `Renderer` 在帧初消费，所有 `RHI` GPU 对象仅在渲染线程创建与销毁。
- **受影响的模块**：`Source/Renderer/`、`Shaders/`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/`（新增 `Tests/Renderer/**` 及更新 `Tests/ConsumerTest`）、`Docs/Architecture/Modules/Renderer.md`、`Docs/Decisions/ADR-0011-RendererModule.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`、`AGENTS.md` 与 `Work/`。
- **性能要求**：稳定帧渲染热路径零未预期堆分配（内部排序/批处理/动态 UBO 暂存缓冲预分配或按高水位复用）；`Resource` 句柄到 GPU 缓存查询均摊 O(1)；按管线/材质排序减少冗余状态切换，单帧 Draw Call 与 GPU 资源占用可通过 `GetStats()` 精确观测。
- **任务级别**：**L 级（已确认）**。理由：新增 Layer 3 核心运行时模块 `MJQ::Renderer`，冻结供 `Runtime` 与应用层依赖的公共 API/ABI、`RenderSceneView` 跨模块帧快照契约、`RenderPipeline` 扩展边界与 `Shaders/` 内置着色器布局；按 `AI/Workflow.md` 第 3 节强制升级规则按 L 级执行完整四道关卡、成熟引擎横向对标、异源模型交叉评审并转写 `ADR-0011`。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认按 L 级执行**（完整四道关卡 + 2～3 个成熟引擎横向对标 + 异源模型交叉评审 + 转写 `ADR-0011`）。
2. **1.0 基础光照着色模型与 `TD-0002` 法线贴图切线策略**：**已确认采用 (a)** 直接光照 Metallic-Roughness PBR（Cook-Torrance）+ 常量环境光（不含 IBL）；有效顶点切线走顶点 TBN，退化或占位切线在片元着色器用 `dFdx`/`dFdy` 偏导构建切线基，零第三方库闭环 `TD-0002`；单帧最大活动光源采用有界 UBO 常量符合预期。
3. **1.0 材质与着色器对应用层的开放边界**：**已确认采用 (a)** 内置标准材质模型（受光 PBR + Unlit 变体）+ 参数/纹理覆盖为主，内置着色器由 `Renderer` 经 `ResourceManager` 统一管理，1.0 不对外开放任意用户自定义 GLSL Shader 动态反射与自定义 `BindGroup` 材质绑定。
4. **内置着色器（`Shaders/`）的路径配置与缺失处理**：**已确认采用 (a)** 在 `RendererConfig` 提供可配置虚拟路径前缀（默认 `"Shaders"`），严格经注入的 `ResourceManager` 读取磁盘文件，缺失直接返回明确的 `RendererError`（无编译期内置字符串回退）。
5. **程序化网格支持与离屏渲染目标边界**：**已确认两项均纳入 1.0**：(a) 提供轻量程序化网格创建/销毁 API（传入 `Resource::ModelVertex` 与 `uint32_t` 索引）；(b) `RenderFrame` 同时支持窗口 `RHI::SwapChainHandle` 与调用方指定的离屏 `RHI::TextureHandle`（颜色 + 深度附件）。
6. **第三方库与色彩空间 / 色调映射预期**：**已确认** 1.0 采用纯 C++20 + GLSL 430 core 零新增第三方库；在主 Pass 内完成线性空间光照（支持 `exposure` 与轻量色调映射开关）并直接写入目标帧缓冲，不额外引入独立 HDR 离屏帧缓冲与后处理 Pass。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-25
- **意见**：1. L 级；2. 采用 (a) 直接光照 PBR + 导数切线闭环 `TD-0002`，有界 UBO 光源上限符合预期；3. 采用 (a) 内置标准材质 + 参数/纹理覆盖；4. 采用 (a) 严格经 `ResourceManager` 读取 `Shaders/`，缺失直接报错；5. 程序化网格与离屏渲染目标两项均同意；6. 零新增第三方库与主 Pass 线性光照 + 轻量色调映射直写目标两项均确认。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-25 | 初版 | 启动阶段 2 REQ-0012，起草需求卡并提交关卡 1 确认 |
| 2 | 2026-12-25 | 记录关卡 1 全部 6 项确认结论，锁定 L 级、直接光照 PBR 与导数切线、内置标准材质、严格 `ResourceManager` 加载 `Shaders/`、程序化网格与离屏目标支持、零第三方库及主 Pass 色调映射边界，状态设为 Confirmed | 负责人确认全部澄清问题，通过需求关卡 |

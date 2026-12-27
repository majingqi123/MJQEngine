---
Title: 术语表
Summary: 统一 MJQEngine 文档中已使用的核心架构、构建、测试与 AI 研发体系术语定义及权威出处
ReadWhen: 撰写或阅读项目文档、确认专有名词统一叫法或新增术语时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-27
Related: ../Project/ProjectOverview.md, ../Standards/DocumentationRules.md, ../Architecture/SystemArchitecture.md, ADR-0001, ADR-0002, ADR-0003, ADR-0004, ADR-0005, ADR-0006, ADR-0007, ADR-0008, ADR-0009, ADR-0010, ADR-0011
---

# MJQEngine 术语表

> 本台账依据 [DocumentationRules.md](../Standards/DocumentationRules.md) 第 8 节维护：同一概念全项目使用同一叫法，专有名词保留英文原文。本表仅收录已在已批准文档中出现的概念并链接其权威出处，不在术语表内新增规范条款。

| 术语 | 含义 | 权威出处 |
|---|---|---|
| **RHI**（Rendering Hardware Interface） | 自研现代显式风格图形 API 抽象层，1.0 先实现 OpenGL 后端，后续扩展 Vulkan 与 DirectX 12 | [ProjectOverview.md](ProjectOverview.md) |
| **SDK** | 引擎最终对外交付形态之一，包含头文件、库文件、着色器与内置资源及 API 文档 | [ProjectOverview.md](ProjectOverview.md)、`ADR-0001` |
| **Preset**（CMakePresets） | 通过根目录 `CMakePresets.json` 统一管理的 Configure / Build / Test 预设组合 | `ADR-0001`、[BuildAndRun.md](../Environment/BuildAndRun.md) |
| **Static / Shared（单聚合动态库）** | 通过 `MJQ_BUILD_SHARED` 切换的两种链接形态；Shared 模式下内部模块以 `OBJECT` 库合成为单一 `MJQEngine.dll` | `ADR-0001` |
| **ConsumerTest** | 位于 `Tests/ConsumerTest/` 的独立外部消费者测试工程，通过 `find_package(MJQEngine REQUIRED)` 验证安装后的 SDK | `ADR-0001`、[TestingStrategy.md](../Testing/TestingStrategy.md) |
| **E1 策略** | 运行时源码（`Source/`）禁止使用 C++ 异常与 RTTI，通过规范约束 + `Scripts/CheckCode.py` 词法扫描 + `bugprone-exception-escape` 保障 | `ADR-0002`、[CodingStandards.md](../Standards/CodingStandards.md) |
| **Front Matter** | Markdown 文件开头的 `---` 扁平键值元数据区块，包含 `Title`、`Summary`、`ReadWhen`、`Status` 等字段 | [DocumentationRules.md](../Standards/DocumentationRules.md) |
| **`ci-gate`** | `.github/workflows/CI.yml` 中的失败关闭汇总门禁作业，作为 GitHub 分支保护建议配置的唯一 Required Status Check | `ADR-0003`、[GitWorkflow.md](../Standards/GitWorkflow.md) |
| **L1 / L2 / L3 权限** | AI 研发体系的三级操作权限：L1 只读调研、L2 开发与测试（不含提交）、L3 集成（经同意后提交/推送/PR） | [Workflow.md](../../AI/Workflow.md) |
| **`EngineContext`** | 由 `Runtime` 独占持有的显式引擎上下文容器，用于聚合各模块实例并消除引擎对象图的隐式全局单例 | `ADR-0004`、[SystemArchitecture.md](../Architecture/SystemArchitecture.md) |
| **`RenderSceneView`** | `Renderer` 定义的管线无关只读帧渲染快照，由 `Runtime` 每帧从 `Scene` 与 `Debug` 提取填充以实现逻辑与渲染隔离 | `ADR-0004`、[SystemArchitecture.md](../Architecture/SystemArchitecture.md) |
| **`RenderPipeline`** | `Renderer` 的可切换渲染管线抽象接口（1.0 实现 `ForwardPipeline`，预留延迟管线扩展） | `ADR-0004`、[SystemArchitecture.md](../Architecture/SystemArchitecture.md) |
| **`NativeWindowHandle`** | 定义于 `Core` 的纯 POD 原生窗口句柄结构体，用于解耦 `Platform` 窗口系统与 `RHI` 交换链表面创建 | `ADR-0004`、[SystemArchitecture.md](../Architecture/SystemArchitecture.md) |
| **`ClipDepthMode`** | 定义于 `Core::Math` 的投影裁剪空间深度模式枚举（`ZeroToOne`、`ReversedZeroToOne`、`MinusOneToOne`），用于兼容不同图形后端 | `ADR-0005`、[Core.md](../Architecture/Modules/Core.md) |
| **Reversed-Z** | 将近平面映射到深度 `1.0`、远平面映射到 `0.0`（`[1, 0]`）的深度映射策略，利用浮点在 `0` 附近的高精度消除远距离 Z-fighting | `ADR-0005`、[Core.md](../Architecture/Modules/Core.md) |
| **`Result<T>`** | 定义于 `Core` 的无异常返回值容器，在 E1 策略下通过值语义传递结果或纯 POD `Error` | `ADR-0005`、[Core.md](../Architecture/Modules/Core.md) |
| **`Handle<Tag>`** | 定义于 `Core` 的强类型世代句柄模板（默认 64 位：低 32 位索引 + 高 32 位世代，`0` 为无效值） | `ADR-0005`、[Core.md](../Architecture/Modules/Core.md) |
| **`PlatformSystem`** | `Platform` 模块的显式平台子系统生命周期宿主，独占管理底层窗口后端初始化、事件泵（`PollEvents`）与逆序销毁 | `ADR-0006`、[Platform.md](../Architecture/Modules/Platform.md) |
| **`InputState`** | 附着于 `Window` 的帧级双态输入快照，提供 121 项引擎自有 `KeyCode`、鼠标按键、光标位移与滚轮轮询查询 | `ADR-0006`、[Platform.md](../Architecture/Modules/Platform.md) |
| **`FrameTimer`** | 定义于 `Platform` 的独立单调帧计时器，跟踪原始与上限钳制后的帧间隔（`deltaSeconds`）、累计运行时间与帧序号 | `ADR-0006`、[Platform.md](../Architecture/Modules/Platform.md) |
| **`ByteBuffer` / `Utf8String`** | 定义于 `Platform` 的自持 `Core::Allocator*` 移动独占字节与 UTF-8 字符串缓冲区，用于跨 DLL ABI 安全返回动态内容 | `ADR-0006`、[Platform.md](../Architecture/Modules/Platform.md) |
| **`BindGroup` / `BindGroupLayout`** | 定义于 `RHI` 的分频资源绑定分组模型（4 组 × 8 槽），统一映射 OpenGL `binding` 槽位与未来 Vulkan `DescriptorSet` | `ADR-0007`、[RHI.md](../Architecture/Modules/RHI.md) |
| **`CommandList`** | `RHI` 的纯 CPU 连续字节流延迟命令录制器，录制期零图形 API 调用，提交时由 `Device::Submit` 整体预校验并回放 | `ADR-0004`、`ADR-0007`、[RHI.md](../Architecture/Modules/RHI.md) |
| **`GraphicsPipeline`** | `RHI` 的不可变图形管线句柄，封装着色器、绑定组布局、顶点输入、光栅化、深度、`ClipDepthMode` 与附件格式签名 | `ADR-0007`、[RHI.md](../Architecture/Modules/RHI.md) |
| **`SwapChain`** | `RHI` 基于 `Core::NativeWindowHandle` 管理的窗口呈现交换链句柄，负责尺寸重建、VSync 与 `Present` | `ADR-0004`、`ADR-0007`、[RHI.md](../Architecture/Modules/RHI.md) |
| **`DebugContext`** | `Debug` 模块的显式调试宿主（仅含 `Impl*`），提供帧状态机、有界预分配性能统计、CPU 作用域计时、双深度桶线段快照与结构化摘要输出 | `ADR-0004`、`ADR-0008`、[Debug.md](../Architecture/Modules/Debug.md) |
| **`DebugDrawSnapshot` / `DebugStatsSnapshot`** | `Debug` 输出的纯 POD 冻结绘制与归档统计只读快照视图，用于隔离逻辑写入与渲染/摘要消费 | `ADR-0008`、[Debug.md](../Architecture/Modules/Debug.md) |
| **`ResourceManager`** | `Resource` 模块的显式 CPU 资产管理器（仅含 `Impl*`），提供路径安全校验、缓存去重、引用计数、`retireList` 延迟回收与槽位合并事件队列 | `ADR-0009`、[Resource.md](../Architecture/Modules/Resource.md) |
| **`ResourceHandle`** | `Resource` 的类型标签 POD 句柄（含 `ResourceKind` 与 64 位世代原始值），用于事件载荷与跨模块资产引用 | `ADR-0004`、`ADR-0009`、[Resource.md](../Architecture/Modules/Resource.md) |
| **`ResourceEvent`** | `Resource` 槽位合并队列输出的 POD 失效/更新事件（`Loaded`/`Reloaded`/`Unloaded`），仅由 `Renderer` 在渲染线程帧初通过 `DrainEvents` 消费 | `ADR-0004`、`ADR-0009`、[Resource.md](../Architecture/Modules/Resource.md) |
| **`SceneWorld`** | `Scene` 模块的显式场景宿主（仅含 `Impl*`），以稀疏集唯一存储纯数据组件并用双向侵入式深度脏桶维护变换层级 | `ADR-0010`、[Scene.md](../Architecture/Modules/Scene.md) |
| **`Entity`** | `Scene` 模块的 64 位世代强类型实体句柄（`Core::Handle<EntityTag, std::uint64_t>`），支持级联销毁与世代上限槽位退役 | `ADR-0010`、[Scene.md](../Architecture/Modules/Scene.md) |
| **`InstantiateModel`** | `SceneWorld` 将 `Resource::ModelView` 拓扑节点树原子展开为父子实体层级（兼顾单根/多根与单节点 `ModelComponent`）的辅助接口 | `ADR-0010`、[Scene.md](../Architecture/Modules/Scene.md) |
| **`RenderSystem`** | `Renderer` 模块的显式渲染宿主（仅含 `Impl*`），负责加载内置着色器、消费 `ResourceManager::DrainEvents`、录制并提交 `RenderSceneView` | `ADR-0011`、[Renderer.md](../Architecture/Modules/Renderer.md) |
| **`GpuResourceCache`** | `Renderer` 内部的管线无关 GPU 资源缓存层，管理 2D/Cubemap 纹理槽、模型/程序化网格/材质世代池、占位回退与按附件签名懒缓存的 PSO 池 | `ADR-0011`、[Renderer.md](../Architecture/Modules/Renderer.md) |

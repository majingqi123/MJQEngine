---
ID: PROP-0013
Version: 3
Title: Runtime 模块设计与实现方案
Summary: 设计 MJQEngine Layer 4 Runtime 模块与 <MJQ/Engine.h> 聚合头，推荐采用方式 A 托管入口 + 不透明 EngineContext + 预分配 SceneFrameExtractor + headless 离屏闭环方案
ReadWhen: 审批 PROP-0013 时；实施 REQ-0013 Runtime 模块时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Level: L
Related: REQ-0013, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007, ADR-0008, ADR-0009, ADR-0010, ADR-0011
---

# PROP-0013 Runtime 模块设计与实现方案

> 陈述分级说明：本文严格区分 **事实（Fact）**（已通过仓库源码、构建配置、测试或官方规范/文档核实）、**推断（Inference）**（基于事实的工程推演，标注依据）与 **建议（Recommendation）**（待负责人拍板的方案设计）。

## 1. 问题

- **对应需求**：[REQ-0013](../Requests/REQ-0013-RuntimeModule.md)（版本 2，已通过关卡 1 确认）
- **要解决的问题**：MJQEngine 阶段 2 的 Layer 0～Layer 3 共 7 个下层模块（`Core`、`Platform`、`RHI`、`Debug`、`Resource`、`Scene`、`Renderer`）均已批准并实现，但尚缺 Layer 4 `Runtime` 编排模块（`Source/Runtime/`）、全引擎聚合头 `<MJQ/Engine.h>` 及可运行的 `Examples/SkyboxApp` 示例。本方案需在不修改任何已验收下层模块公共 API、不新增第三方依赖的前提下，确定 `MJQ::Runtime` 的公共 API/ABI、`EngineContext` 封装、`Scene → RenderSceneView` 帧提取桥接、方式 A 生命周期与 5 阶段主循环、`headless` 离屏测试闭环、`Examples/SkyboxApp` 形态及 SDK 安装面扩展方式。
- **决策点**（请负责人逐条确认）：
  1. **总体方案选择**：是否批准 **方案 A**（方式 A `Run(const EngineConfig&, Application&)` 托管入口 + 不透明 `EngineContext`（`Impl*`）+ 预分配 `SceneFrameExtractor` + `headless` 离屏闭环）？
  2. **`EngineConfig` 配置复用与顶层字段策略**：是否认可 `EngineConfig` 直接复用下层模块既有 POD 配置结构（`Platform::WindowDesc`、`Debug::DebugConfig`、`Resource::ResourceConfig`、`Scene::SceneConfig`、`Renderer::RendererConfig`），其中启动管线类型 `PipelineType` 统一由 `config.renderer.pipeline`（默认 `Forward`）承载（不设重复顶层字段），顶层补充 `exposure`（默认 `1.0F`）与 `toneMapMode`（默认 `AcesApprox`）用于帧提取填充 `RenderEnvironmentView`，并由 Runtime 装配阶段统一覆写全部借用指针、`debug.clockFn`/`clockUserData` 与 `debug.maxDeltaSeconds`？
  3. **错误传播与防重入守卫契约**：是否认可下层模块失败时原样透传其 `Core::Error`，`RuntimeError`（占用码段 `1792..1797`）仅覆盖 Runtime 自身错误（`InvalidConfig`、`NotInitialized`、`AlreadyRunning`、`OffscreenTargetFailed`、`OutOfMemory`、`InternalFailure`），且将无业务状态的进程级 `std::atomic_flag` 重入守卫（RAII 释放，与 `PlatformSystem` 的 GLFW 单实例 CAS 守卫同类）作为 `SystemArchitecture.md` §7“零隐式全局可变单例”约束的显式例外，禁止同进程嵌套/并发重入 `Run()`？
  4. **`headless = true` 离屏运行契约**：是否认可 `headless = true` 时强制选用 `PlatformBackend::Null` + 不可见虚拟 `Window`（保证 `EngineContext::GetWindow()` 恒有效）+ `RHI::Device`（`headless = true`）+ Runtime 内部创建的固定初始尺寸离屏纹理目标（颜色 `RGBA8Unorm` / `RenderAttachment | CopySrc | Sampled`，深度 `Depth24PlusStencil8` / `RenderAttachment`，忽略 `vsync`，跳过 `Present()`），以便 CI 与自动化测试在无真实显示窗口条件下确定性跑通完整 5 阶段主循环？
  5. **`Examples/SkyboxApp` 形态**：是否认可 `Examples/SkyboxApp` 通过 `<MJQ/Engine.h>` 和方式 A `Application` 启动窗口、配置纯色天空盒背景、相机与调试辅助线并支持 ESC 退出（不向仓库提交大体积二进制天空盒贴图），而 `Cubemap` 天空盒 6 面贴图加载与提取全链路在 `Tests/Runtime/` 中使用轻量临时测试图自动验证？

## 2. 现状分析

以下均为已通过当前仓库源码与配置文件核实的 **事实（Fact）**：

1. **构建目标与安装面现状**：
   - `Source/CMakeLists.txt` 目前定义了 7 个模块目标：`MJQCore`、`MJQPlatform`、`MJQRHI`、`MJQDebug`、`MJQResource`、`MJQScene`、`MJQRenderer` 以及聚合目标 `MJQEngine`（`MJQ_BUILD_SHARED=ON` 时各模块为 `OBJECT` 库，合入单一 `MJQEngine.dll`；`OFF` 时为独立 `STATIC` 库，`MJQEngine` 为 `INTERFACE`）。
   - `Source/CMakeLists.txt` 共享分支实核细节（第 381–422 行）：`MJQEngine` 的 `TARGET_OBJECTS` 列表包含 `glfw`、`glad`、`MJQRHI`、`MJQDebug`、`MJQResource`、`MJQScene`、`MJQRenderer`（未列出 `MJQCore`、`MJQPlatform`）；二者通过随后的 `PRIVATE` 链接并入 `MJQEngine.dll`。接入 `MJQRuntime` 时，沿用 `PRIVATE` 链接 `MJQRuntime`（并入 DLL）+ 静态分支 `MJQEngine` 的 `INTERFACE` 链接 + `PUBLIC` include 目录补齐 `Source/Runtime/Include`。
   - `CMake/PackageConfig.cmake` 在静态模式下导出 7 个模块目标与 `MJQEngine`，动态模式下仅导出 `MJQEngine`，并逐个安装 `Source/<Module>/Include/` 与生成头 `GeneratedInclude/MJQ/EngineExport.h`。目前尚无 `Source/Runtime/Include/` 安装规则。
   - `Examples/CMakeLists.txt` 仅包含 `MJQMinimalApp`（链接 `MJQ::Engine`，调用 `MJQ::Core::GetBuildInfo()`）。仓库根与 `Examples/CMakeLists.txt` 当前均不复制 `Shaders/` 目录。
   - `Tests/ConsumerTest/Main.cpp` 目前手动 `#include` 7 个模块各自的聚合头，先完成 `Core`/`Platform`/`RHI` CPU/`Debug`/`Resource`/`Scene` 检查，再于 `Device::Create`（`headless = true`）失败返回 `ContextCreationFailed`/`UnsupportedVersion` 时打印 SKIP 并返回 0，否则使用 `MJQ_CONSUMER_ASSET_ROOT` 创建 `ResourceManager` 与 `RenderSystem` 完成验证。

2. **下层模块关键接口与生命周期约束（Fact）**：
   - **`Core`**（`Source/Core/Include/MJQ/Core/Error.h`、`Log.h`）：已预留 `Core::ErrorCode::RuntimeBase = 1792`（码段 `1792..2047`）；`Logger` 为显式对象，支持 `ConsoleLogSink`（需在 `Logger` 销毁前 `RemoveSink`）。
   - **`Platform`**（`PlatformSystem.h`、`Window.h`、`Time.h`）：
     - `PlatformSystem::Create` 独占进程级 GLFW 生命周期，使用原子 CAS 拒绝双实例（返回 `AlreadyInitialized`）。
     - `Window` 以 `GLFW_NO_API` 创建，提供 `GetNativeHandle()`（`PlatformBackend::Null` 下返回无效句柄）、`GetFramebufferSize()`、`ConsumeFramebufferResize(UInt2&)`、`IsMinimized()`、`ShouldClose()`、`RequestClose()`、`GetInput()`。
     - `Clock::GetMonotonicNanoseconds()` 为无参静态函数，独立于 GLFW 状态、线程安全；`FrameTimer` 默认 `kDefaultMaxDeltaSeconds = 0.25`，提供 `Reset()`、`SetMaxDeltaSeconds(double)` 与 `Tick()`。
   - **`Debug`**（`DebugContext.h`、`DebugTypes.h`）：
     - `DebugConfig` 含 `allocator`、`logger`、`DebugClockFn clockFn`、`clockUserData` 与 `maxDeltaSeconds`（默认 `0.25`）。其中 `DebugClockFn` 签名为 `std::uint64_t (*)(void* userData) noexcept`，与无参的 `Platform::Clock::GetMonotonicNanoseconds()` 不直接兼容，必须通过无状态静态 thunk 函数转发。`clockFn == nullptr` 时 Debug 回退 `std::chrono::steady_clock`。
     - 提供 `BeginFrame(deltaSeconds)`、`EndFrame()`、`BeginScope()`/`EndScope()`、`RecordCounter()`、`RecordGauge()`、`RecordTimingMs()`、`ExtractDrawSnapshot()` 与 `LogSummary()`。
   - **`RHI`**（`Device.h`、`SwapChain.h`、`Resources.h`）：
     - `DeviceDesc::headless = true` 创建离屏设备（自建隐藏 dummy WGL 窗口，不依赖 Platform HWND），并明确拒绝 `CreateSwapChain`。
     - `Device::ResizeSwapChain(swapChain, width, height)` 传入 `{0, 0}` 标记最小化并成功返回；`Device::Present(swapChain)` 对 `{0, 0}` 最小化状态作为安全 no-op 成功返回。
     - `SwapChainDesc` 含 `vsync`（默认 `true`），亦可通过 `Device::SetSwapChainVsync` 调整。
     - `Device::WaitIdle()` 必须在资源与模块销毁前执行；`Device` 析构时释放资源并销毁上下文，因此所有 `SwapChain` 和离屏纹理必须在 `Device` 销毁前显式释放。
   - **`Resource`**（`ResourceManager.h`、`ResourceTypes.h`）：
     - `ResourceConfig::assetRoot` 默认为 `nullptr`；`ResourceManager::Create` 在 `assetRoot == nullptr` 或空串时返回 `InvalidArgument`，创建时内部拷贝该路径。
     - `DrainEvents()` 是单消费者线程安全接口；`FlushRetired()` 注释明确要求在 `Renderer` 完成本帧 `DrainEvents` 之后于主线程调用。
     - `ResourceManager::Shutdown()` 注释写明为未来工作线程预留汇合点（1.0 无后台工作线程）。
     - `GetStats()` 返回 `ResourceStats`。
   - **`Scene`**（`SceneWorld.h`、`SceneComponents.h`、`SceneViews.h`）：
     - 相机与方向光/聚光灯均沿实体世界 `+Z` 轴朝向/发射（在 `Core::Math::Mat4` 列主序下为 `Core::Math::Vec3{worldMatrix.columns[2].x, worldMatrix.columns[2].y, worldMatrix.columns[2].z}`）。
     - `UpdateTransforms()` 更新脏变换并刷新组件条目缓存；`GetCameras()`、`GetModels()`、`GetLights()` 返回只读连续视图，`GetMainCamera()` 按首选主相机 → 激活且启用 → 优先级降序 → 最小 `entity.Index()` 回退；`GetEnvironment()` 返回 `SceneEnvironment`（仅含 `skyboxExposure`，不含 `exposure`/`toneMapMode`）。
     - `SubmitDebugDraw(options, resourceManager)` 可向注入的 `DebugContext` 提交调试辅助线。
     - `GetStats()` 返回 `SceneStats`。
   - **`Renderer`**（`RenderSystem.h`、`RenderSceneView.h`、`RendererTypes.h`、`Src/RenderSystem.cpp`、`Src/ForwardPipeline.cpp`、`Shaders/ForwardPbr.frag`）：
     - `RendererConfig::device` 与 `resourceManager` 必填且须比 `RenderSystem` 存活更久；`RendererConfig` 已包含 `PipelineType pipeline = PipelineType::Forward`（`Deferred` 返回 `UnsupportedPipeline`）；`shaderPathPrefix` 默认 `"Shaders"`，`ValidateShaderPathPrefix` 校验非空、长度 `<= 128`、无前导 `/`、无 `\`/`:`/`.`/`..` 段。
     - `RenderFrame(view)` 帧初（第 182 行，早于目标尺寸检查）先调用 `cache.ProcessResourceEvents(stats)` 消费 `ResourceManager::DrainEvents()`；随后仅在 `swapChain` 有效且 `{width, height} == {0, 0}` 时安全返回 `Result<void>::Ok()`。
     - `ValidateCamera` 严格要求 `viewMatrix` 可逆且有限、`camera.position` 有限、3×3 行列式绝对值 `> kEpsilon`、`aspect > 0`、`nearPlane > 0`、`farPlane > nearPlane`、透视 `0 < verticalFovRadians < kPi`、正交 `orthoHalfHeight > 0`。
     - `Shaders/ForwardPbr.frag` 对方向光取 `normalize(-direction)`，与 `RenderDirectionalLight::direction`（入射光传播方向）一致。
     - `RenderEnvironmentView` 含 `exposure`（默认 `1.0F`）与 `toneMapMode`（默认 `AcesApprox`）。
     - `RenderSystem::RenderFrame` 不调用 `Present()`，由调用方负责呈现。
     - `GetStats()` 返回 `RendererStats`。

3. **文档与既有规范约束（Fact）**：
   - `Docs/Architecture/SystemArchitecture.md` / `ADR-0004` 锁定：8 模块严格单向 DAG、`MJQ::Runtime` `PUBLIC` 依赖全部 7 个下层模块、`EngineContext` 不得透出至低层模块头文件、方式 A 生命周期与帧内 5 阶段调度。
   - `ADR-0001` §5.4 / `ADR-0002` E1：零 `C4251`（带 `MJQ_ENGINE_API` 的类不得含 STL 成员）、禁异常与 RTTI、全部公共 API 与用户回调 `noexcept`、公共头文件纯 ASCII 自包含且含英文 Doxygen 注释。
   - `Docs/Project/TechDebt.md`：`TD-0004` 记录 `RHI.RenderPassAndReadback` 的已知 1px 线段采样差异，与 `Runtime` 无直接冲突。

4. **受影响的模块与文件**：
   - 新增：`Source/Runtime/Include/MJQ/{Engine.h, Runtime/*.h}`、`Source/Runtime/Src/*.cpp`、`Tests/Runtime/**`、`Examples/SkyboxApp/**`。
   - 修改：`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Examples/CMakeLists.txt`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp`。
   - 零修改：`Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Renderer/` 全部源码与公共头文件。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| C++ 动态库跨边界 ABI 稳定实践：使用 Pimpl（不透明 `Impl*`）隔离内部 STL 容器与实现细节，避免 MSVC `C4251` 与跨运行时堆释放问题；导出类中仅保留 POD、强类型句柄与 `Impl*` | MSVC C4251 文档及 C++ Core Guidelines（I.27 / ABI 稳定建议）；本项目 `ADR-0001` §5.4 | A（官方规范 / 已批准 ADR） |
| GLFW 窗口最小化与帧缓冲尺寸变化：最小化时 `glfwGetFramebufferSize` 返回 `{0, 0}`，图形后端应跳过渲染与交换链重建/呈现，并在恢复非零尺寸时调用 `Resize` | GLFW 3.5 官方文档（Window guide: Buffer size / iconification）；本项目 `ADR-0006`、`ADR-0007` | A（官方规范 / 已批准 ADR） |
| 数据驱动与渲染解耦的帧提取（Extract / Render 分离）：在逻辑更新完成后，将场景世界状态扁平化提取为只读帧快照（仅含 POD 与资源句柄），再提交给渲染系统执行，为未来多线程双缓冲流水线留出无锁边界 | 本项目 `ADR-0004` §6–7、`ADR-0010`、`ADR-0011` | A（已批准架构决策） |
| 单体运行时宿主防重入与资源逆序释放：全局唯一 OS 窗口后端初始化状态（如 GLFW）应通过原子状态守卫拒绝同进程嵌套初始化，且所有 GPU 对象/上下文与资源缓存必须按依赖拓扑严格逆序销毁 | GLFW 初始化/终止契约（主线程独占）与本项目 `PlatformSystem` / `Device` 契约 | A（官方规范 / 源码实核） |

### 3.2 成熟引擎对标分析

按 `AI/Workflow.md` 第 4 节与 `AI/Roles/Researcher.md` 要求，横向对标 3 个代表性成熟引擎（**Google Filament**、**Godot Engine 4**、**Unreal Engine 5**）：

| 引擎（含版本） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Google Filament（`v1.54.5`）** | 显式 `Engine::create()` / `Engine::destroy()` 持有核心上下文与模块对象；无隐式全局单例；`SwapChain`、`Renderer`、`Scene`、`View` 分离，`Renderer::beginFrame(swapChain)` / `render(view)` / `endFrame()` 驱动单帧渲染 | **优点**：API 极简、嵌入式友好、生命周期完全可追踪、多线程/无头测试天然友好。<br>**缺点**：宿主需自行维护窗口循环与主循环编排（`filamentapp` 层额外封装）。 | **借鉴**：显式 `EngineContext`、零隐式全局可变单例、无头离屏测试支持、`Scene` 与 `Renderer` 经只读视图解耦。<br>**不照搬**：其独立的 `Engine::Builder` 动态反射式扩展与内置材质编译器链路。 | Google Filament `v1.54.5` 官方源码头文件：`filament/include/filament/Engine.h`、`Renderer.h`、`View.h`（GitHub `google/filament`） / **A–B 级** |
| **Godot Engine 4（`4.3-stable`）** | `Main` 作为运行时编排入口（`setup` → `iteration` → `cleanup`），集中按序初始化 `OS`、`DisplayServer`、`RenderingServer`、`SceneTree` 等子系统；`MainLoop` 抽象回调驱动帧步进，支持 `--headless` 模式（使用 Dummy 显示/渲染驱动） | **优点**：初始化/销毁顺序集中审计，无头模式便于 CI/服务端运行，平台/渲染解耦清晰。<br>**缺点**：依赖大量全局单例（`Engine`、`RenderingServer::get_singleton()`），与编辑器模式深度耦合。 | **借鉴**：集中式初始化/失败回滚/逆序销毁编排、`headless` 测试运行模式、统一 `Application` 生命周期回调。<br>**不照搬**：全局单例注册表、`SceneTree` 节点脚本驱动体系及编辑器相关运行分支。 | Godot Engine `4.3-stable` 官方源码 `main/main.cpp`、`core/os/main_loop.h` 及官方文档 Headless mode / **A–B 级** |
| **Unreal Engine 5（`5.4`）** | `FEngineLoop`（`PreInit` → `Init` → `Tick` → `Exit`）编排引擎核心模块与 RHI；逻辑世界（GameThread）与渲染场景快照（`FSceneView` / RenderThread）严格分离，以帧提取/同步点传递只读渲染数据 | **优点**：工业级可扩展性，清晰隔离逻辑更新与渲染录制，天然支持多线程渲染与复杂管线。<br>**缺点**：框架体量庞大、宏与模块动态加载体系复杂、构建与心智成本高。 | **借鉴**：`Scene → RenderSceneView` 单向只读帧快照提取边界、稳定的 `Pre/Update/Extract/Render/Present` 阶段划分。<br>**不照搬**：动态模块热加载管理器、反射/GC 体系（`UObject`）、完整 `FEngineLoop` 多线程任务图与编辑器集成。 | Unreal Engine `5.4` 官方源码 `Engine/Source/Runtime/Launch/Private/LaunchEngineLoop.cpp` 及官方文档 Rendering Architecture / **A–B 级** |

> **对标结论（Inference）**：综合三者优点并匹配 MJQEngine 1.0 “轻量、显式、无编辑器、零隐式单例”的定位，最合适的组合是：**Godot `Main` 式的集中编排与 `headless` 开关 + Filament 式的显式无全局上下文 + UE5 式的 `Scene → RenderSceneView` 扁平快照提取边界**。

## 4. 候选方案

### 方案 A：方式 A `Run` 托管入口 + 不透明 `EngineContext`（`Impl*`）+ 预分配 `SceneFrameExtractor` + `headless` 离屏闭环（推荐）

- **头文件布局**（`Source/Runtime/Include/`）：
  - `MJQ/Engine.h`：全引擎聚合头，统一 `#include` 全部 8 个模块的公共聚合头（`Core.h`、`Platform.h`、`RHI.h`、`Debug.h`、`Resource.h`、`Scene.h`、`Renderer.h`、`Runtime.h`）。
  - `MJQ/Runtime/Runtime.h`：`Runtime` 模块聚合头。
  - `MJQ/Runtime/RuntimeError.h`：定义 `RuntimeError`（码段 `1792..1797`）与 `ToErrorCode`、`RuntimeErrorToString`、`MakeRuntimeError`。
  - `MJQ/Runtime/RuntimeTypes.h`：定义 `EngineConfig` 与 `RuntimeStats`。
  - `MJQ/Runtime/EngineContext.h`：定义不透明 `EngineContext final`（唯一成员 `Impl* m_impl = nullptr`）及只读/可变子系统访问器。
  - `MJQ/Runtime/Application.h`：定义 `Application` 抽象基类（`OnInitialize`/`OnUpdate`/`OnShutdown`，全 `noexcept`）与入口函数 `Run(const EngineConfig&, Application&)`。

- **错误码定义（`RuntimeError`）**：
  - 占用 `Core::ErrorCode::RuntimeBase = 1792`：
    - `InvalidConfig = 1792`（配置非法，如 `assetRoot` 显式为空串、窗口尺寸为 0、`maxDeltaSeconds` 非法、非 `headless` 选用 `Null` 后端等）
    - `NotInitialized = 1793`（对未初始化/空 `EngineContext` 的受保护操作）
    - `AlreadyRunning = 1794`（同一进程嵌套或并发重入 `Runtime::Run`）
    - `OffscreenTargetFailed = 1795`（`headless` 模式下创建离屏纹理目标失败）
    - `OutOfMemory = 1796`（`Impl` 或帧提取缓冲分配失败）
    - `InternalFailure = 1797`（非预期的内部状态不变量违背）
  - 下层模块返回的 `Core::Error` 原样透传，不做有损重映射。

- **核心配置 `EngineConfig` 与统计结构 `RuntimeStats`**：
  ```cpp
  struct EngineConfig
  {
      // Core / Logging / Memory
      Core::Allocator* allocator = nullptr;          // 借用；nullptr 时使用内部 SystemAllocator
      Core::LogLevel logLevel = Core::LogLevel::Info;
      bool enableConsoleLog = true;                  // 是否挂载默认 ConsoleLogSink

      // Window / Loop
      Platform::WindowDesc window{};                 // 默认 1280x720, "MJQEngine"
      Platform::PlatformBackend platformBackend = Platform::PlatformBackend::Auto;
      bool headless = false;                         // true 时强制 Null backend + 不可见 Window + offscreen RHI
      bool vsync = true;                             // 传入 SwapChainDesc::vsync；headless 下忽略
      std::uint32_t maxFrames = 0U;                  // 0 = 无限循环；> 0 在完成指定帧数后正常退出
      double maxDeltaSeconds = 0.25;                 // 统一覆盖 FrameTimer 与 DebugConfig::maxDeltaSeconds

      // RHI
      RHI::OpenGLVersion openGLVersion = RHI::OpenGLVersion::GL43;
      bool enableValidation = false;

      // Environment / Post defaults (used during Scene -> RenderSceneView extraction)
      float exposure = 1.0F;
      Renderer::ToneMapMode toneMapMode = Renderer::ToneMapMode::AcesApprox;

      // Subsystem configs (Runtime fills borrowed pointers automatically)
      // Startup PipelineType is carried by renderer.pipeline (default PipelineType::Forward).
      Debug::DebugConfig debug{};
      Resource::ResourceConfig resource{};           // nullptr assetRoot defaults to "."; explicit "" fails InvalidConfig
      Scene::SceneConfig scene{};
      Renderer::RendererConfig renderer{};

      // Frame extraction / Debug draw
      bool submitSceneDebugDraw = false;
      Scene::SceneDebugDrawOptions sceneDebugDraw{};
      bool logDebugSummaryOnExit = false;
  };

  struct RuntimeStats
  {
      std::uint64_t frameCount = 0U;
      float deltaSeconds = 0.0F;
      double elapsedSeconds = 0.0;
      std::uint32_t framebufferWidth = 0U;
      std::uint32_t framebufferHeight = 0U;
      std::uint32_t extractedDrawItemCount = 0U;
      std::uint32_t extractedDirectionalLightCount = 0U;
      std::uint32_t extractedPunctualLightCount = 0U;
      std::uint32_t clippedDrawItemCount = 0U;
      std::uint32_t clippedLightCount = 0U;
      bool usedFallbackCamera = false;
      bool isMinimized = false;
      int exitCode = 0;
  };
  ```
  > 注：Runtime 装配阶段强制覆盖以下字段，避免外部传入悬空指针或状态分叉：
  > - `debug.logger`、`debug.allocator`、`debug.clockFn`（内部静态 thunk `PlatformClockThunk`）、`debug.clockUserData`（`nullptr`）、`debug.maxDeltaSeconds`（`config.maxDeltaSeconds`）；
  > - `resource.logger`、`resource.allocator`（`resource.assetRoot == nullptr` 时填充 `"."`）；
  > - `scene.logger`、`scene.allocator`、`scene.debugContext`；
  > - `renderer.device`、`renderer.resourceManager`、`renderer.debugContext`、`renderer.logger`、`renderer.allocator`。

- **公共 API 草案：`EngineContext`（零 `C4251`）**：
  - 仅含 `struct Impl; Impl* m_impl = nullptr;` 单个成员；禁拷贝与移动（仅由 `Runtime::Run` 栈上创建并独占生命周期，借用指针仅在本次 `Run()` 回调期间有效）。
  ```cpp
  class MJQ_ENGINE_API EngineContext final
  {
  public:
      EngineContext(const EngineContext&) = delete;
      EngineContext& operator=(const EngineContext&) = delete;
      EngineContext(EngineContext&&) = delete;
      EngineContext& operator=(EngineContext&&) = delete;

      [[nodiscard]] Core::Logger& GetLogger() noexcept;
      [[nodiscard]] const Core::Logger& GetLogger() const noexcept;
      [[nodiscard]] Debug::DebugContext& GetDebugContext() noexcept;
      [[nodiscard]] const Debug::DebugContext& GetDebugContext() const noexcept;
      [[nodiscard]] Platform::PlatformSystem& GetPlatformSystem() noexcept;
      [[nodiscard]] const Platform::PlatformSystem& GetPlatformSystem() const noexcept;
      [[nodiscard]] Platform::Window& GetWindow() noexcept;
      [[nodiscard]] const Platform::Window& GetWindow() const noexcept;
      [[nodiscard]] Platform::InputState& GetInput() noexcept;
      [[nodiscard]] const Platform::InputState& GetInput() const noexcept;
      [[nodiscard]] RHI::Device& GetDevice() noexcept;
      [[nodiscard]] const RHI::Device& GetDevice() const noexcept;
      /// Window mode returns the live swap chain handle valid for this Run(); headless returns Invalid().
      [[nodiscard]] RHI::SwapChainHandle GetSwapChain() const noexcept;
      /// Headless mode returns the internal offscreen color texture handle for optional readback; window mode returns Invalid().
      [[nodiscard]] RHI::TextureHandle GetOffscreenColorTexture() const noexcept;
      [[nodiscard]] Resource::ResourceManager& GetResourceManager() noexcept;
      [[nodiscard]] const Resource::ResourceManager& GetResourceManager() const noexcept;
      [[nodiscard]] Scene::SceneWorld& GetScene() noexcept;
      [[nodiscard]] const Scene::SceneWorld& GetScene() const noexcept;
      [[nodiscard]] Renderer::RenderSystem& GetRenderer() noexcept;
      [[nodiscard]] const Renderer::RenderSystem& GetRenderer() const noexcept;

      [[nodiscard]] RuntimeStats GetStats() const noexcept;
      [[nodiscard]] std::uint64_t GetFrameIndex() const noexcept;
      [[nodiscard]] double GetElapsedSeconds() const noexcept;
      [[nodiscard]] float GetDeltaSeconds() const noexcept;
      [[nodiscard]] Core::Math::UInt2 GetFramebufferSize() const noexcept;
      [[nodiscard]] bool IsHeadless() const noexcept;

      void RequestExit(int exitCode = 0) noexcept;
      [[nodiscard]] bool IsExitRequested() const noexcept;
      [[nodiscard]] int GetExitCode() const noexcept;

  private:
      struct Impl;
      explicit EngineContext(Impl* impl) noexcept : m_impl(impl) {}
      ~EngineContext() noexcept = default;
      Impl* m_impl = nullptr;
      friend Core::Result<int> Run(const EngineConfig& config, Application& application) noexcept;
  };
  ```

- **方式 A 入口与 `Application`**：
  ```cpp
  class MJQ_ENGINE_API Application
  {
  public:
      virtual ~Application() noexcept = default;
      Application(const Application&) = delete;
      Application& operator=(const Application&) = delete;
      Application(Application&&) = delete;
      Application& operator=(Application&&) = delete;

      [[nodiscard]] virtual Core::Result<void> OnInitialize(EngineContext& context) noexcept = 0;
      virtual void OnUpdate(EngineContext& context, float deltaSeconds) noexcept = 0;
      virtual void OnShutdown(EngineContext& context) noexcept = 0;

  protected:
      Application() noexcept = default;
  };

  [[nodiscard]] MJQ_ENGINE_API Core::Result<int> Run(const EngineConfig& config, Application& application) noexcept;
  ```

- **防重入守卫与严格配置校验**：
  1. **进程级防重入守卫**：`Runtime.cpp` 内部匿名命名空间持有无业务状态的 `std::atomic_flag s_isRunning = ATOMIC_FLAG_INIT`，并用局部 RAII 守卫在 `Run()` 任何成功/失败返回路径上自动 `clear(std::memory_order_release)`。该旗标仅用于拦截嵌套或并发 `Run()`（与 `PlatformSystem` 独占 GLFW 的原子 CAS 守卫同类），是 `SystemArchitecture.md` §7“零隐式全局可变单例”约束的显式例外，已在 §1 决策点 3 提交负责人确认。
  2. **配置校验**（返回 `RuntimeError::InvalidConfig`）：
     - `config.maxDeltaSeconds` 必须有限且 `> 0.0`；
     - `config.exposure` 必须有限且 `> 0.0F`；
     - `config.toneMapMode` 必须为合法枚举值（`Disabled` / `Reinhard` / `AcesApprox`），非法值返回 `InvalidConfig`；
     - `config.window.width > 0U && config.window.height > 0U`；
     - 若 `!config.headless && config.platformBackend == Platform::PlatformBackend::Null`，拒绝并返回 `InvalidConfig`（因 `Null` 后端无法提供有效原生窗口句柄创建交换链）；
     - `config.resource.assetRoot`：为 `nullptr` 时 Runtime 默认填充 `"."`；若为显式空串 `""` 返回 `InvalidConfig`；其他路径合法性交由 `ResourceManager::Create` 校验并原样透传错误；
     - `config.renderer.shaderPathPrefix`：为 `nullptr` 或空串 `""` 时返回 `InvalidConfig`；其他前缀规则（长度、前导 `/`、非法字符等）透传 `RenderSystem::Create` 校验并原样返回其 `RendererError`。

- **严格初始化、失败回滚与正常销毁顺序**（与 `ADR-0004` §6 完全一致）：
  1. **按序初始化**（每步失败立即逆序回滚已创建组件，**不进入主循环、不调用 `OnUpdate`/`OnShutdown`**）：
     - ① `Core`：`Logger` + 按 `enableConsoleLog` 挂载 `ConsoleLogSink` + 解析 `Allocator*`；
     - ② `Debug`：`DebugContext::Create`（覆写 `clockFn = &PlatformClockThunk`、`clockUserData = nullptr`、`maxDeltaSeconds = config.maxDeltaSeconds`，`PlatformClockThunk` 内部转发 `Platform::Clock::GetMonotonicNanoseconds()`）；
     - ③ `Platform`：`PlatformSystem::Create`（`headless` 时强制 `PlatformBackend::Null`）+ `Window::Create`（`headless` 时强制 `visible = false`）；非 `headless` 下校验 `window.GetNativeHandle()` 有效；
     - ④ `RHI`：`Device::Create`（`headless` 时 `headless = true`）：
       - 非 `headless`：创建 `SwapChainHandle`（`SwapChainDesc::vsync = config.vsync`、`RGBA8Unorm` / `Depth24PlusStencil8`、尺寸取 `window.GetFramebufferSize()`）；
       - `headless`：忽略 `vsync`，按固定初始尺寸 `config.window.width × config.window.height` 创建离屏颜色纹理（`RGBA8Unorm`，`usage = RenderAttachment | CopySrc | Sampled`）与深度模板纹理（`Depth24PlusStencil8`，`usage = RenderAttachment`）；1.0 `headless` 固定初始尺寸，不随虚拟窗口调整重建；失败返回 `RuntimeError::OffscreenTargetFailed`；
     - ⑤ `Resource`：`ResourceManager::Create`；
     - ⑥ `Scene`：`SceneWorld::Create`；
     - ⑦ `Renderer`：`RenderSystem::Create` + 预分配内部 `SceneFrameExtractor` 暂存缓冲（`RenderDrawItem[max(scene.maxModelCount, 1)]`、`RenderDirectionalLight[4]`、`RenderPunctualLight[32]`）；
     - ⑧ `FrameTimer` 重置（`SetMaxDeltaSeconds(config.maxDeltaSeconds)` + `Reset()`）→ `application.OnInitialize(context)`。
  2. **正常销毁顺序**：
     - ① `application.OnShutdown(context)`；
     - ② `device.WaitIdle()`；
     - ③ `renderer.Shutdown()`（须在 `resourceManager.Shutdown()` 之前，确保释放 GPU 缓存并完成最后一次 `DrainEvents`）；
     - ④ `scene.Shutdown()`；
     - ⑤ `resourceManager.FlushRetired()` → `resourceManager.Shutdown()`（**1.0 无后台工作线程，此处即 `ADR-0004` 预留的 Resource 工作线程汇合点**）；
     - ⑥ 销毁 `SwapChain` 或离屏颜色/深度纹理 → 销毁 `Device`；
     - ⑦ 销毁 `Window` → 销毁 `PlatformSystem`；
     - ⑧ 若 `config.logDebugSummaryOnExit` 为真则调用 `debugContext.LogSummary()` → 销毁 `DebugContext`；
     - ⑨ 若挂载了 `ConsoleLogSink` 则 `logger.RemoveSink(&consoleSink)` → 销毁 `Logger`；
     - ⑩ 释放 `SceneFrameExtractor` 缓冲、`Impl` 与原子重入守卫。

- **帧内 5 阶段主循环**（退出条件为 `IsExitRequested() || window.ShouldClose() || (config.maxFrames > 0 && frameCount >= config.maxFrames)`）：
  1. **事件与窗口同步**：`platform.PollEvents()`；计算 `dt = frameTimer.Tick()`；`debug.BeginFrame(dt)`；若非 `headless`，**仅当 `window.ConsumeFramebufferResize(newSize)` 返回 `true` 时**调用 `device.ResizeSwapChain(swapChain, newSize.x, newSize.y)`（失败则记录错误并在结束本帧后退出，不使用未消费成功的 `outSize`）；目标宽高始终取 `window.GetFramebufferSize()`，并据此记录 `isMinimized`（非 `headless` 下 `framebufferSize == {0, 0}` 或 `window.IsMinimized()`）。
  2. **逻辑更新**：`debug.BeginScope("Runtime.Update")` → `application.OnUpdate(context, dt)` → `debug.EndScope()`。**契约**：`RequestExit()` 与 `window.ShouldClose()` 仅置位退出标志，不中途跳出循环，本帧继续完整走完阶段 3～5（保证 `DrainEvents`、`FlushRetired` 与 `EndFrame` 成对闭环），并在帧末检查退出条件后退出。
  3. **变换更新与帧提取**：`debug.BeginScope("Runtime.Extract")` → `scene.UpdateTransforms()` → 若 `config.submitSceneDebugDraw` 为真则调用 `scene.SubmitDebugDraw(config.sceneDebugDraw, &resourceManager)` → `SceneFrameExtractor::Extract(...)` → `debug.EndScope()`。
  4. **渲染录制与提交**：`debug.BeginScope("Runtime.Render")` → **无论窗口是否最小化，均调用 `renderer.RenderFrame(view)`**（因为 `RenderFrame` 在检查目标尺寸 `{0, 0}` 早退之前先执行 `DrainEvents()`；最小化时由 Renderer 在消费事件后安全空操作返回 `Ok()`）；**无论 `RenderFrame` 成功或失败，只要本帧已调用 `RenderFrame`，均执行 `resourceManager.FlushRetired()`**。若 `RenderFrame` 返回错误，则记录 Critical 日志、置位错误状态并在结束本帧 `debug.EndFrame()` 后退出主循环、向上返回该错误。
  5. **呈现与统计归档**：若非 `headless` 且非最小化，调用 `device.Present(swapChain)`；收集 `ResourceStats`、`SceneStats`、`RendererStats` 写入 `DebugContext` 指标（`RecordCounter`/`RecordGauge`）→ `debug.EndFrame()` → 更新 `RuntimeStats` 与帧计数 → 若满足退出条件则跳出循环进入正常销毁。

- **`Scene → RenderSceneView` 完整字段映射规则（`SceneFrameExtractor`）**：
  - **预分配与零堆分配**：初始化时按 `maxDrawItems = max(scene.maxModelCount, 1)`、`kMaxDirectionalLights = 4`、`kMaxPunctualLights = 32` 一次性分配连续数组，稳态帧零堆分配。
  - **逐字段映射表**：

  | `RenderSceneView` 目标字段 | 来源 / 转换规则 |
  |---|---|
  | `target.swapChain` | 窗口模式填当前 `SwapChainHandle`；`headless` 填 `Invalid()` |
  | `target.colorTexture` / `depthStencilTexture` | `headless` 填内部离屏纹理句柄；窗口模式填 `Invalid()` |
  | `target.width` / `height` | 窗口模式填 `window.GetFramebufferSize()`；`headless` 填固定初始离屏宽高 |
  | `target.colorFormat` / `depthStencilFormat` | `RHI::Format::RGBA8Unorm` / `RHI::Format::Depth24PlusStencil8` |
  | `camera.viewMatrix` | 先调 `scene.GetMainCamera()`，再在 `scene.GetCameras()` 中按 `entity` 定位 `CameraEntry`；命中时调用 `Renderer::MakeViewMatrixFromWorld(entry.worldMatrix)`，找不到或求逆失败则走无主相机兜底并填 `Mat4::Identity()` |
  | `camera.position` | 选中主相机时填 `entry.worldPosition`；兜底时 `{0, 0, 0}` |
  | `camera.projection` / `verticalFovRadians` / `orthoHalfHeight` / `nearPlane` / `farPlane` / `clearColor` | 选中主相机时由 `CameraComponent` 逐项映射；`camera.aspectRatio <= 0` 时用 `targetWidth / targetHeight`（`targetHeight > 0`）；兜底时用 `Perspective`、`60°`、`near = 0.1`、`far = 1000`、`clearColor = {0.1, 0.1, 0.1, 1.0}` |
  | `drawItems[0..N)` | 过滤 `activeInHierarchy && model.visible && model.model.IsValid()`；映射 `model`、`nodeIndex`、`worldMatrix`、`tintColor`、`worldNegativeScale`（`materialOverride` 默认无效句柄）；超容量截断并记入 `clippedDrawItemCount` |
  | `directionalLights[0..M)` | 过滤 `activeInHierarchy && light.enabled && light.type == Directional`；`direction` 取 `Normalize(Core::Math::Vec3{entry.worldMatrix.columns[2].x, entry.worldMatrix.columns[2].y, entry.worldMatrix.columns[2].z})`（列主序世界 `+Z` 轴），**若归一化结果为零向量（退化缩放）则跳过该灯并计入 `clippedLightCount`**；`color`、`intensity` 原样拷贝；超 `4` 截断并记入 `clippedLightCount` |
  | `punctualLights[0..K)` | 过滤 `activeInHierarchy && light.enabled && (Point || Spot)`；`type` 映射，`position = entry.worldPosition`；`Point` 写入有限默认方向 `{0.0F, 0.0F, 1.0F}`；`Spot` 的 `direction` 取 `Normalize(Core::Math::Vec3{entry.worldMatrix.columns[2].x, entry.worldMatrix.columns[2].y, entry.worldMatrix.columns[2].z})`，**若为零向量则跳过该灯并计入 `clippedLightCount`**；`range`/`color`/`intensity`/`innerConeAngleRadians`/`outerConeAngleRadians` 原样拷贝；超 `32` 截断并记入 `clippedLightCount` |
  | `environment` | `Scene::SkyboxMode` → `Renderer::RenderSkyboxMode` 一一映射；拷贝 `solidBackgroundColor`、`skyboxFaces[6]`、`ambientColor`、`ambientIntensity`、`skyboxExposure`；`exposure = config.exposure`、`toneMapMode = config.toneMapMode`（无主相机兜底时 `skyboxMode = None`） |
  | `debugDraw` | 调用 `debugContext.ExtractDrawSnapshot()` 填入 |

  - **无有效主相机兜底**：当 `scene.GetMainCamera()` 返回无效实体、在 `scene.GetCameras()` 中未找到对应 `CameraEntry` 或 `MakeViewMatrixFromWorld` 失败时，仍填充有效 `target` 与默认透视清屏相机，绘制与光源列表置空，`usedFallbackCamera = true`，且仅首次输出 `MJQ_LOG_WARNING`（恢复有效主相机后重置告警标志，避免每帧刷屏）。

- **优点**：
  - 100% 严格遵守 `ADR-0004` 方式 A 生命周期与架构边界。
  - 外部应用仅需 `#include <MJQ/Engine.h>` 并实现 3 个 `noexcept` 回调即可启动完整 3D 运行时。
  - `EngineContext` 为纯不透明 `Impl*`，零 `C4251`，未来可无痛扩展内部双缓冲帧快照或工作线程调度。
  - `SceneFrameExtractor` 与 `Runtime::Run` 职责清晰，CPU 提取逻辑可独立编写纯单元测试（无需 OpenGL 上下文）。
  - `headless = true` 使 CI 和单测能确定性跑通完整 5 阶段主循环与离屏渲染验证。
- **缺点**：
  - 宿主程序必须将主循环控制权交给 `Runtime::Run()`，无法直接由外部 GUI/测试框架自行 `while` 调用单步 `Tick()`（若未来出现该需求需另立变更评审）。
  - `EngineConfig` 聚合了 5 个子模块配置结构体，头文件依赖面相对较宽（作为 Layer 4 `Runtime` 模块本身即 `PUBLIC` 依赖全部 7 个模块，可接受）。

### 方案 B：暴露显式 `EngineInstance`（`Init` / `Tick` / `Shutdown`）+ `Run` 薄包装

- **做法**：除 `Run(const EngineConfig&, Application&)` 外，额外公开 `EngineInstance` 类及其 `Initialize()`、`StepFrame()`、`Shutdown()` 方法，允许外部调用方手动驱动每一帧。
- **优点**：
  - 外部宿主（如未来编辑器视口或自定义测试框架）更容易将引擎嵌入既有事件循环。
- **缺点**：
  - **直接偏离 `ADR-0004` §6 锁定的方式 A 唯一入口契约**，且需在 `REQ-0013` 关卡 1 已确认“保持单一入口 `Run`”的情况下回退决策。
  - 暴露多阶段状态机（未初始化 / 已初始化 / 运行中 / 已出错 / 已退出），增加跨帧悬空引用、重复调用 `StepFrame` 或漏调 `Shutdown` 的误用风险。
  - 增加额外的公共 API/ABI 冻结面与测试用例成本。

### 方案 C：裸指针 POD `EngineContext` + 帧提取期按需动态分配

- **做法**：将 `EngineContext` 定义为包含各模块裸指针成员的普通 POD `struct`（直接暴露 `Logger*`、`Device*` 等），帧提取阶段使用 `std::vector` 局部动态构建 `RenderDrawItem` 列表。
- **优点**：
  - 初版实现代码量最少，省去 `Impl*` 转发与预分配逻辑。
- **缺点**：
  - 违反 `REQ-0013` 第 5 节“稳定帧提取阶段零未预期堆分配”的性能要求。
  - 暴露内部可变指针，外部代码可误重置或越权绕过生命周期状态，后续引入多线程双缓冲快照或统计汇总时必须破坏公共 ABI 重构。

## 5. 方案对比

| 维度 | 方案 A（推荐） | 方案 B（暴露 `StepFrame`） | 方案 C（裸 POD + 动态分配） |
|---|---|---|---|
| **性能** | 优（预分配暂存缓冲，稳态帧零堆分配） | 优（同方案 A） | 差（每帧存在堆分配与拷贝抖动） |
| **开发成本** | 中（约 10 个源文件 + 提取器/生命周期单测） | 高（需维护双入口与状态机边界测试） | 低 |
| **维护成本** | 低（职责集中，ABI 稳定，Pimpl 隔离实现） | 中高（两套生命周期路径易漂移） | 高（ABI 僵化，易误用） |
| **与现有架构的兼容性** | 极高（完全匹配 `ADR-0004`、`ADR-0001`、关卡 1 结论） | 低（偏离 `ADR-0004` 与关卡 1 决策） | 中（违背零堆分配与强封装原则） |
| **对后续扩展的影响（Vulkan/DX12、延迟渲染、多线程渲染）** | 优（`EngineContext` `Impl*` 可无痛容纳双缓冲快照、线程池与管线切换；RHI/Renderer 边界无耦合） | 良（但外部手写 `StepFrame` 循环会限制内部流水线重叠） | 差（裸指针直连阻碍多线程与双缓冲隔离） |

## 6. 推荐方案

- **推荐**：**方案 A**（方式 A `Run` 托管入口 + 不透明 `EngineContext`（`Impl*`）+ 预分配 `SceneFrameExtractor` + `headless` 离屏闭环）。
- **理由**：
  1. 完全契合已批准的 `ADR-0004` 架构决策、关卡 1 的 5 项确认结论与 `REQ-0013` 全部验收标准。
  2. 以最小、最稳固的 Layer 4 公共 API/ABI 冻结面（`EngineConfig`、`EngineContext`、`Application`、`Run`、`<MJQ/Engine.h>`）闭环全部 7 个下层模块。
  3. 兼顾性能（稳态帧零堆分配）、可测试性（CPU 提取器单测 + `headless` 离屏闭环）与未来多线程/延迟渲染演进空间。
- **风险及应对**：
  1. **销毁顺序倒置或最小化帧跳过 `DrainEvents` 导致悬空访问**：**应对**：`Runtime::Impl::Shutdown()` 严格按逆序执行，并在初始化失败分支复用同一清理函数；最小化帧仍调用 `RenderFrame(view)` 以在早退前消费事件，再执行 `FlushRetired()`。
  2. **CI 或无 GPU 驱动机器无法创建 OpenGL 4.3 上下文**：**应对**：`Tests/Runtime/` GPU/Headless 用例与 `ConsumerTest` 沿用 `Tests/Renderer` 模式，仅当 `Device::Create` 返回 `ContextCreationFailed` 或 `UnsupportedVersion` 时优雅跳过；CPU 提取器与配置/防重入用例始终执行。
  3. **同一进程内连续运行多个 `Run()` 用例**：**应对**：局部 RAII 守卫确保任何退出路径均清理 `std::atomic_flag` 并完整销毁 `PlatformSystem`。
  4. **无主相机或脏变换帧**：**应对**：提取前强制执行 `scene.UpdateTransforms()`；无主相机时安全清屏且仅首次输出 `Warning`。

## 7. 实施概要

- **涉及的模块、构建与文档交付**：
  - **新增 `Source/Runtime/`**：
    - `Include/MJQ/Engine.h`（全引擎聚合头）
    - `Include/MJQ/Runtime/Runtime.h`
    - `Include/MJQ/Runtime/RuntimeError.h`
    - `Include/MJQ/Runtime/RuntimeTypes.h`
    - `Include/MJQ/Runtime/EngineContext.h`
    - `Include/MJQ/Runtime/Application.h`
    - `Src/RuntimeInternal.h`（内部声明 `SceneFrameExtractor`、`PlatformClockThunk` 与 `EngineContext::Impl`）
    - `Src/RuntimeError.cpp`
    - `Src/SceneFrameExtractor.cpp`
    - `Src/EngineContext.cpp`
    - `Src/Runtime.cpp`
  - **更新构建与安装配置**：
    - `Source/CMakeLists.txt`（新增 `MJQRuntime` / `MJQ::Runtime`，`PUBLIC` 依赖全部 7 个下层模块；共享分支 `MJQEngine` 补 `PRIVATE` 链接与 `PUBLIC` include；静态分支 `MJQEngine` 补 `INTERFACE` 链接）
    - `CMake/PackageConfig.cmake`（静态导出追加 `MJQRuntime`，安装 `Source/Runtime/Include/`）
  - **新增测试与更新示例（含 `assetRoot` 定位约定）**：
    - `Tests/Runtime/RuntimeCpuTests.cpp`（配置校验、`RuntimeError` 映射、`SceneFrameExtractor` 逐字段映射/主相机回退/无主相机/负缩放/光源 `columns[2]` 方向与裁剪/天空盒/`exposure`+`toneMapMode`/截断）
    - `Tests/Runtime/RuntimeLifecycleTests.cpp`（`headless` 方式 A 初始化/更新/销毁顺序、失败逆序回滚、`RequestExit` 帧末闭环、`maxFrames`、嵌套重入拒绝、统计归档、`Cubemap` 天空盒 6 面贴图加载与提取链路；以及**需非 `headless` Win32 窗口**的最小化 `{0, 0}` 仍走 `RenderFrame` + `FlushRetired` 专项用例——无显示环境时优雅 SKIP，不得以 `headless` 假装覆盖）
    - `Tests/CMakeLists.txt`（新增 `MJQRuntimeTests`，通过 CMake 注入 `MJQ_RUNTIME_REPO_ROOT` 定位仓库根 `Shaders/`）
    - `Tests/ConsumerTest/Main.cpp`（改用 `#include <MJQ/Engine.h>`，保留既有全部 CPU 模块消费检查，并新增复用 `MJQ_CONSUMER_ASSET_ROOT` 的 `Runtime::Run(headless)` GPU 闭环验证，沿用 `ContextCreationFailed`/`UnsupportedVersion` 跳过策略）
    - `Examples/SkyboxApp/Main.cpp` 与 `Examples/CMakeLists.txt`（新增 `MJQSkyboxApp`，通过 CMake 注入仓库根宏定位 `Shaders/` 并支持当前工作目录回退；显示纯色天空盒背景、相机与调试辅助线，支持 ESC 退出）
  - **文档交付清单（关卡 4 验收前完成）**：
    - 新增 `Docs/Decisions/ADR-0012-RuntimeModule.md`（方案批准后同步转写）
    - 新增 `Docs/Architecture/Modules/Runtime.md`
    - 更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md`
    - 交付 `Work/Deliveries/RuntimeModule/{DevelopmentReport.md, AutomatedTestReport.md, ManualTestGuide.md}`
  - **零修改文件**：`Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Renderer/` 全部保持不变。
- **对公共 API 的影响**：新增 `MJQ::Runtime` 公共 API 及全引擎聚合头 `<MJQ/Engine.h>`；零修改既有 7 个下层模块公共 API/ABI。
- **是否引入第三方库**：否（纯 C++20，零新增第三方依赖）。
- **测试思路**：
  1. 静态（`windows-msvc`）与单聚合动态库（`windows-msvc-shared`）Debug/Release/RelWithDebInfo 构型编译通过，零警告、零 `C4251`、遵守 E1 无异常/RTTI。
  2. 运行 `MJQRuntimeTests` 与全量 `ctest`（记录已知 `TD-0004` 情况并确认零新增回归）。
  3. 执行安装 + `Tests/ConsumerTest`（消费 `<MJQ/Engine.h>` 验证静态与共享 SDK）。
  4. 执行 `Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check`。
  5. 编译并人工核验 `MJQSkyboxApp`（窗口显示天空盒、ESC 正常退出）。
- **预计工作量**：中（1 轮方案批准 + 1 轮实施与单测 + 1 轮独立代码审查闭环）。

## 8. 交叉评审意见（L 级）

- **第 1 轮评审模型**：Grok 4.7（2026-12-27，独立只读交叉评审）
- **第 1 轮评审结论**：不通过（3 项必须修改：R01–R03；16 项建议修改：R04–R19；3 项仅供参考：R20–R22）
- **对第 1 轮意见的处理（Version 2 逐项落实）**：
  - **R01（必须修改）** — 采纳：明确窗口最小化 `{0, 0}` 时仍调用 `renderer.RenderFrame(view)`（在早退前消费 `DrainEvents`），`FlushRetired()` 仅在本帧已执行 `RenderFrame` 后调用；已纳入 `Tests/Runtime` 最小化用例。
  - **R02（必须修改）** — 采纳：修正 §2 与 §4 初始化第 ② 步，通过匹配 `DebugClockFn` 签名的无状态静态 `PlatformClockThunk` 转发 `Platform::Clock::GetMonotonicNanoseconds()`。
  - **R03（必须修改）** — 采纳：`EngineContext` 增加 `GetSwapChain()`（窗口模式返回有效句柄，`headless` 返回 `Invalid()`）及 `GetOffscreenColorTexture()`。
  - **R04（建议修改）** — 采纳：明确 `PipelineType` 由 `config.renderer.pipeline` 承载，不增重复顶层字段。
  - **R05（建议修改）** — 采纳：在 `EngineConfig` 顶层显式提供 `exposure = 1.0F` 与 `toneMapMode = AcesApprox`，并写入提取映射表。
  - **R06（建议修改）** — 采纳：固定规则为 `assetRoot == nullptr` 填 `"."`，显式 `""` 返回 `InvalidConfig`，其余交 `ResourceManager::Create`。
  - **R07（建议修改）** — 采纳：Runtime 装配阶段统一用 `config.maxDeltaSeconds` 覆写 `FrameTimer` 与 `debug.maxDeltaSeconds`。
  - **R08（建议修改）** — 采纳：显式写出 `SwapChainDesc::vsync = config.vsync`，`headless` 忽略该开关。
  - **R09（建议修改）** — 采纳：补全 `Scene → RenderSceneView` 逐字段映射表，明确方向取列主序 `worldMatrix.columns[2].xyz` 归一化，无主相机兜底仍填有效目标。
  - **R10（建议修改）** — 采纳：`RequestExit()` 与 `window.ShouldClose()` 仅置位退出标志，本帧完整走完阶段 3～5 后退出。
  - **R11（建议修改）** — 采纳：明确 `headless` 离屏纹理初始尺寸取 `window.width × window.height`、颜色 `RenderAttachment | CopySrc | Sampled`、深度 `RenderAttachment`，1.0 固定初始尺寸。
  - **R12（建议修改）** — 采纳：非 `headless` 选用 `PlatformBackend::Null` 返回 `InvalidConfig`。
  - **R13（建议修改）** — 采纳：明确 `MJQ_RUNTIME_REPO_ROOT`、`MJQ_CONSUMER_ASSET_ROOT` 与 `SkyboxApp` 回退策略。
  - **R14（建议修改）** — 采纳：补齐 `EngineContext` 全部访问器签名与 `RuntimeStats` 完整字段。
  - **R15（建议修改）** — 采纳：在销毁顺序中显式标明 `resourceManager.Shutdown()` 为 `ADR-0004` 预留的 Resource 汇合点。
  - **R16（建议修改）** — 采纳：单列 `std::atomic_flag` 防重入守卫与 RAII 清理契约，并列入 §1 决策点 3。
  - **R17（建议修改）** — 采纳：对标表钉扎 Filament `v1.54.5`、Godot `4.3-stable`、UE `5.4` 与对应官方源码/文档路径。
  - **R18（建议修改）** — 采纳：§7 补齐文档交付清单与 `ConsumerTest` 资产根约定。
  - **R19（建议修改）** — 采纳：明确 `shaderPathPrefix` 空串/空指针返回 `InvalidConfig`，其余前缀规则透传 `RenderSystem::Create`。
  - **R20（仅供参考）** — 采纳：修正 §2 对共享模式 `MJQEngine` 的 `TARGET_OBJECTS` 描述。
  - **R21（仅供参考）** — 采纳：`ConsumerTest` 保留既有 CPU 模块检查，`Runtime::Run(headless)` 单独作为 GPU 路径。
  - **R22（仅供参考）** — 保持现有方案对比口径。

- **第 2 轮复审结果**：Grok 4.7（2026-12-27，独立只读复审，结论：**修改后通过**）。第 1 轮 R01–R03 必须修改与 R04–R21 建议/参考项全部闭环，未发现新的必须修改项；残余建议/参考项（R23–R30）已于 **Version 3** 全部吸收：
  - **R23（建议修改）** — 采纳：仅当 `ConsumeFramebufferResize(newSize)` 返回 `true` 时调用 `ResizeSwapChain`，目标宽高始终取 `window.GetFramebufferSize()`。
  - **R24（建议修改）** — 采纳：`Point` 灯显式写入有限默认方向 `{0.0F, 0.0F, 1.0F}`。
  - **R25（建议修改）** — 采纳：方向光与聚光灯归一化后若为零向量（退化缩放）则跳过并计入 `clippedLightCount`。
  - **R26（建议修改）** — 采纳：补回“先 `GetMainCamera()`，再在 `GetCameras()` 中按 `entity` 定位 `CameraEntry`”的查找步骤。
  - **R27（建议修改）** — 采纳：无论 `RenderFrame` 成功或失败，只要本帧已调用 `RenderFrame` 均执行 `FlushRetired()` 后再 `EndFrame()` 返回错误。
  - **R28（仅供参考）** — 采纳：`.xyz` 简写统一改为 `Core::Math::Vec3{columns[2].x, columns[2].y, columns[2].z}`。
  - **R29（建议修改）** — 采纳：明确最小化 `{0, 0}` 用例需非 `headless` Win32 窗口，无显示环境时 SKIP。
  - **R30（仅供参考）** — 采纳：增加 `config.toneMapMode` 枚举白名单校验，非法值返回 `InvalidConfig`。
- 临时交叉评审中转文件 `Work/Proposals/.CrossReview-PROP-0013.md` 已按流程删除。

## 9. 审批结论（负责人）

- **结论**：批准
- **意见**：方案 A 及第 1 节全部决策点批准执行；同步转写 `Docs/Decisions/ADR-0012-RuntimeModule.md`。
- **授权**：授予 L2 开发权限，允许修改 `Source/Runtime/**`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Examples/**`、`Tests/Runtime/**`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp`、`Docs/**`、`AGENTS.md`、`Work/**`（零修改 `Source/Core`～`Source/Renderer`）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-27 | 初版 | 基于已通过关卡 1 的 REQ-0013 v2 起草阶段 2 技术方案，提交初审与交叉评审前确认 |
| 2 | 2026-12-27 | 全面吸收第 1 轮交叉评审意见（R01–R21）：修正最小化帧 `RenderFrame`+`FlushRetired`、`DebugClockFn` thunk、`GetSwapChain()`/`GetOffscreenColorTexture()`，补齐 `EngineContext`/`RuntimeStats` 公共 API 草案、完整帧提取映射表、`headless` 纹理用途、`assetRoot`/`vsync`/`maxDeltaSeconds`/`exposure` 契约、引擎版本钉扎与文档交付清单 | 响应 Grok 4.7 第 1 轮交叉评审结论，提交第 2 轮复审 |
| 3 | 2026-12-27 | 吸收第 2 轮复审残余项（R23–R30）：`ConsumeFramebufferResize` 条件同步、Point 默认方向、退化零方向光源跳过、`GetMainCamera`→`GetCameras` 查找、`RenderFrame` 失败路径仍 `FlushRetired`、`Vec3` 分量构造写法、最小化测试非 headless 前提、`toneMapMode` 枚举白名单校验；记录第 2 轮“修改后通过”结论并清理临时评审文件 | 响应 Grok 4.7 第 2 轮交叉评审，提交关卡 2 审批 |

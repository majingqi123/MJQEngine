---
ID: ADR-0012
Title: Runtime 模块设计与方式 A 生命周期决策
Summary: 确定 MJQEngine Layer 4 Runtime 模块的显式不透明 EngineContext（Impl*）、方式 A 托管入口 Run、预分配 SceneFrameExtractor、headless 离屏闭环与 <MJQ/Engine.h> 聚合头方案（纯 C++20 零第三方库）
ReadWhen: 设计或实现 Runtime 模块，以及上层应用通过 <MJQ/Engine.h> 对接 EngineConfig、EngineContext、Application 与主循环时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: PROP-0013, REQ-0013, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007, ADR-0008, ADR-0009, ADR-0010, ADR-0011
Supersedes:
SupersededBy:
---

# ADR-0012 Runtime 模块设计与方式 A 生命周期决策

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）与 `Resource`（`ADR-0009`）、Layer 3 `Scene`（`ADR-0010`）与 `Renderer`（`ADR-0011`）。按 `ADR-0004` 与 `SystemArchitecture.md` 的单向 DAG，Layer 4 `Runtime`（`MJQRuntime` / `MJQ::Runtime`）`PUBLIC` 依赖全部 7 个下层模块，并提供全引擎聚合头 `<MJQ/Engine.h>`，编排初始化、失败回滚、5 阶段帧主循环、`Scene → RenderSceneView` 帧提取与逆序销毁。

`REQ-0013`（版本 2）锁定 1.0 范围：L 级；零修改下层 7 个模块公共 API；纯 C++20 零新增第三方库；显式 `EngineContext` 回调传参；方式 A 单一入口 `Run(const EngineConfig&, Application&)` 支持 `headless` 与 `maxFrames`；保持 `OnInitialize`/`OnUpdate`/`OnShutdown` 3 个 `noexcept` 回调；无有效激活主相机时清屏并单次 `Warning` 告警；新增轻量 `Examples/SkyboxApp` 验证阶段 2 完成标志。

## 2. 要解决的问题

1. 在严守零 `C4251`、E1 无异常/RTTI、全 `noexcept`、纯 ASCII 公共头与 `ADR-0004` 方式 A 边界下，冻结 `MJQ::Runtime` 公共 API/ABI 与全引擎聚合头 `<MJQ/Engine.h>`。
2. 明确初始化顺序、失败逆序回滚（不调 `OnUpdate`/`OnShutdown`）、正常销毁顺序（含 `Resource` 汇合点、`WaitIdle` 与 `RenderSystem` 先于 `ResourceManager` 销毁）、以及最小化 `{0, 0}` 帧仍执行 `RenderFrame` + `FlushRetired` 的生命周期契约。
3. 提供稳态帧零堆分配的 `Scene → RenderSceneView` 帧提取桥接，并在无真实显示窗口的 CI/单测环境下以 `headless = true` 确定性跑通完整 5 阶段主循环。

## 3. 候选方案

详细对比与成熟引擎对标（Google Filament `v1.54.5`、Godot Engine `4.3-stable`、Unreal Engine `5.4`）见 [PROP-0013](../../Work/Proposals/PROP-0013-RuntimeModule.md)：

- **方案 A（采用）**：方式 A `Run` 托管入口 + 不透明 `EngineContext`（`Impl*`）+ 预分配 `SceneFrameExtractor` + `headless` 离屏闭环。
- **方案 B**：暴露显式 `EngineInstance`（`Init` / `Tick` / `Shutdown`）+ `Run` 薄包装。
- **方案 C**：裸指针 POD `EngineContext` + 帧提取期按需动态分配。

## 4. 方案对比

| 维度 | 方案 A（采用） | 方案 B（暴露 `StepFrame`） | 方案 C（裸 POD + 动态分配） |
|---|---|---|---|
| 性能 | 优（预分配暂存缓冲，稳态帧零堆分配） | 优 | 差（每帧堆分配抖动） |
| 开发与维护成本 | 低～中（职责集中，ABI 稳定） | 高（双入口状态机易漂移） | 低但 ABI 僵化易误用 |
| 架构合规性 | 极高（严守 `ADR-0004` 方式 A） | 低（偏离 `ADR-0004` 与关卡 1） | 中（违背零堆分配与强封装） |
| 后续扩展性 | 优（`Impl*` 可无痛容纳双缓冲快照与线程池） | 良（受限于外部手写循环） | 差（裸指针阻碍多线程隔离） |

## 5. 决策

- **采用**：**方案 A**（显式 `MJQ::Runtime` 方式 A 托管入口 + 不透明 `EngineContext`（`Impl*`）+ 预分配 `SceneFrameExtractor` + `headless` 离屏闭环）。
- **核心架构与契约**：
  1. **公共头文件布局（6 个纯 ASCII、自包含、零 STL 成员头）**：
     - `Source/Runtime/Include/MJQ/Engine.h`（全引擎聚合头，包含全部 8 模块聚合头）；
     - `Source/Runtime/Include/MJQ/Runtime/Runtime.h`（模块聚合头）；
     - `Source/Runtime/Include/MJQ/Runtime/RuntimeError.h`（`RuntimeError` 占用 `Core::ErrorCode::RuntimeBase` 码段 `1792..1797`：`InvalidConfig`、`NotInitialized`、`AlreadyRunning`、`OffscreenTargetFailed`、`OutOfMemory`、`InternalFailure`；下层错误原样透传）；
     - `Source/Runtime/Include/MJQ/Runtime/RuntimeTypes.h`（`EngineConfig`、`RuntimeStats`；启动 `PipelineType` 统一由 `renderer.pipeline` 承载；顶层提供 `exposure = 1.0F` 与 `toneMapMode = AcesApprox`）；
     - `Source/Runtime/Include/MJQ/Runtime/EngineContext.h`（`EngineContext final`，唯一成员 `Impl* m_impl = nullptr`，提供 7 个下层模块 const/非 const 访问器、`GetSwapChain()`、`GetOffscreenColorTexture()`、`GetStats()`、`RequestExit(int)` 等）；
     - `Source/Runtime/Include/MJQ/Runtime/Application.h`（`Application` 抽象基类：`OnInitialize`/`OnUpdate`/`OnShutdown` 全 `noexcept`；入口函数 `Run(const EngineConfig&, Application&) noexcept`）。
  2. **防重入守卫与装配覆写契约**：
     - 进程级无业务状态 `std::atomic_flag` + 局部 RAII 守卫（与 `PlatformSystem` 独占 GLFW 的原子 CAS 守卫同类）作为 `SystemArchitecture.md` §7“零隐式全局可变单例”的显式例外，拦截同进程嵌套或并发 `Run()` 返回 `AlreadyRunning`。
     - Runtime 装配阶段统一覆写 `debug`（`logger`/`allocator`/静态 thunk `PlatformClockThunk` 适配 `DebugClockFn`/`clockUserData`/`maxDeltaSeconds`）、`resource`（`logger`/`allocator`；`assetRoot == nullptr` 默认 `"."`，显式 `""` 返回 `InvalidConfig`）、`scene`（`logger`/`allocator`/`debugContext`）、`renderer`（`device`/`resourceManager`/`debugContext`/`logger`/`allocator`；`shaderPathPrefix` 空指针/空串返回 `InvalidConfig`，其余前缀校验透传 `RenderSystem::Create`）。
     - 校验 `maxDeltaSeconds` 有限且 `> 0`、`exposure` 有限且 `> 0`、`toneMapMode` 枚举白名单、`window.width/height > 0`、非 `headless` 禁止 `PlatformBackend::Null`。
  3. **初始化、失败回滚与正常销毁顺序**：
     - 初始化：`Core` → `Debug` → `Platform` → `RHI`（窗口模式创建 `SwapChain` 并传入 `SwapChainDesc::vsync = config.vsync`；`headless` 模式忽略 `vsync` 并创建固定初始尺寸离屏颜色纹理 `RGBA8Unorm` / `RenderAttachment | CopySrc | Sampled` 与深度模板纹理 `Depth24PlusStencil8` / `RenderAttachment`）→ `Resource` → `Scene` → `Renderer`（+ 预分配 `SceneFrameExtractor` 缓冲）→ `FrameTimer::Reset()` → `app.OnInitialize(context)`。任一步失败立即逆序回滚，不进主循环、不调用 `OnUpdate`/`OnShutdown`。
     - 正常销毁：`app.OnShutdown(context)` → `device.WaitIdle()` → `renderer.Shutdown()` → `scene.Shutdown()` → `resourceManager.FlushRetired()` → `resourceManager.Shutdown()`（1.0 预留的 `ADR-0004` Resource 汇合点）→ 销毁 `SwapChain`/离屏纹理与 `Device` → 销毁 `Window` 与 `PlatformSystem` → 可选 `debugContext.LogSummary()` → 销毁 `DebugContext` → `logger.RemoveSink` → 销毁 `Logger` → 释放 `SceneFrameExtractor`/`Impl`/重入守卫。
  4. **帧内 5 阶段主循环**：
     - 阶段 1：`PollEvents()`、`FrameTimer::Tick()`、`debug.BeginFrame(dt)`；非 `headless` 下仅当 `ConsumeFramebufferResize(newSize)` 返回 `true` 时调用 `ResizeSwapChain`，目标尺寸始终取 `window.GetFramebufferSize()`。
     - 阶段 2：`app.OnUpdate(context, dt)`（`RequestExit()` 与 `ShouldClose()` 仅置位退出标志，不中途跳出本帧）。
     - 阶段 3：`scene.UpdateTransforms()`、可选 `scene.SubmitDebugDraw`、`SceneFrameExtractor::Extract(...)`（稳态帧零堆分配）。
     - 阶段 4：无论窗口是否最小化均调用 `renderer.RenderFrame(view)`（`RenderFrame` 在 `{0,0}` 早退前先消费 `DrainEvents`）；无论 `RenderFrame` 成功或失败，只要本帧已调用 `RenderFrame` 即执行 `resourceManager.FlushRetired()`。
     - 阶段 5：非 `headless` 且非最小化时调用 `device.Present(swapChain)`；归档 `ResourceStats`/`SceneStats`/`RendererStats` 至 `DebugContext` → `debug.EndFrame()` → 更新 `RuntimeStats` 与帧计数 → 帧末检查退出条件。
  5. **`Scene → RenderSceneView` 映射约定**：
     - 先 `GetMainCamera()` 再在 `GetCameras()` 中按 `entity` 定位 `CameraEntry`；缺失或求逆失败时仍填充有效 `RenderTargetDesc` 与默认清屏相机，绘制与光源列表置空并仅首次 `Warning`（恢复有效主相机后重置）。
     - 方向光与聚光灯方向取列主序 `Core::Math::Vec3{columns[2].x, columns[2].y, columns[2].z}` 归一化，退化零向量跳过并计入 `clippedLightCount`；点光默认写入有限方向 `{0.0F, 0.0F, 1.0F}`；超 `4`/`32` 上限确定性截断并计数。
  6. **构建与安装面**：
     - `Source/CMakeLists.txt` 新增 `MJQRuntime` / `MJQ::Runtime`（`PUBLIC` 依赖全部 7 个下层模块），静态模式与动态单聚合 `MJQEngine.dll` 均完整接入。
     - `CMake/PackageConfig.cmake` 静态导出追加 `MJQRuntime`，安装 `Source/Runtime/Include/`（含 `<MJQ/Engine.h>`）。
     - `Tests/ConsumerTest` 保留既有 CPU 模块检查并追加 `Runtime::Run(headless)` GPU 闭环验证。

## 6. 影响与权衡

- **优点**：严格闭合 `ADR-0004` 8 模块单向 DAG 与方式 A 生命周期；零修改下层 7 个模块公共 API；零新增第三方依赖；`headless` 离屏闭环与预分配提取器兼顾 CI 可测性与运行性能。
- **权衡**：方式 A 要求宿主交出主循环控制权，不提供外部手动单步 `Tick()`；若未来编辑器宿主需要嵌入式步进，须另立 ADR 评估。

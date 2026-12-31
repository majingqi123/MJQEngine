---
Title: Runtime 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 4 Runtime 模块的显式不透明 EngineContext（Impl*）、方式 A 托管入口 Run、预分配 SceneFrameExtractor、headless 离屏闭环与 <MJQ/Engine.h> 聚合头方案（纯 C++20 零第三方库）
ReadWhen: 使用 Runtime 模块，或上层应用通过 <MJQ/Engine.h> 对接 EngineConfig、EngineContext、Application 与主循环时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: ADR-0012, ADR-0011, ADR-0010, ADR-0009, ADR-0008, ADR-0007, ADR-0006, ADR-0005, ADR-0004, ADR-0002, ADR-0001, ../SystemArchitecture.md, Core.md, Platform.md, RHI.md, Debug.md, Resource.md, Scene.md, Renderer.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md
---

# Runtime 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0012`（`REQ-0013` v2 / `PROP-0013` v3）编写，已于 2026-12-27 随 `REQ-0013` 关卡 4 验收通过正式生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 4，`MJQRuntime` / `MJQ::Runtime`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：`PUBLIC` 依赖全部 7 个下层模块（`Core`、`Platform`、`RHI`、`Debug`、`Resource`、`Scene`、`Renderer`）；纯 C++20 零新增第三方库；零修改任何下层模块公共 API。
- **公共头文件纯洁性**：`Source/Runtime/Include/**`（含 `<MJQ/Engine.h>`）保持 100% 纯 ASCII、自包含，不包含 `<windows.h>`、OpenGL 头、第三方头或内部实现头。
- **ABI 与异常契约**：严格遵守 `ADR-0002` E1（禁用异常与 RTTI，公共 API 与用户回调全 `noexcept`）与 `ADR-0004` 零 `C4251` 边界（`EngineContext` 仅含 `Impl* m_impl`；`EngineConfig` 与 `RuntimeStats` 均为纯 POD / 借用指针 / 句柄，零 STL 成员）。
- **线程归属与防重入例外**：`Runtime::Run` 仅限主线程调用。内部匿名命名空间以无业务状态的进程级 `std::atomic_flag g_isRunning` + 局部 RAII 守卫拦截同进程嵌套或并发重入（返回 `RuntimeError::AlreadyRunning`），作为 `SystemArchitecture.md` §7“零隐式全局可变单例”的显式例外（与 `PlatformSystem` 独占 GLFW 的原子 CAS 守卫同类）。

## 2. 公共头文件布局

全引擎聚合入口为 `<MJQ/Engine.h>`（按层序包含全部 8 个模块聚合头）；模块聚合入口为 `<MJQ/Runtime/Runtime.h>`（命名空间 `MJQ::Runtime`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `MJQ/Engine.h` | — | 全引擎聚合头，统一 `#include` 8 个模块聚合头 |
| `MJQ/Runtime/Runtime.h` | — | `Runtime` 模块聚合头 |
| `MJQ/Runtime/RuntimeError.h` | `enum class RuntimeError : std::uint32_t`（`1792..1797`）、`ToErrorCode`、`RuntimeErrorToString`、`MakeRuntimeError` | 占用 `Core::ErrorCode::RuntimeBase`（`1792..2047`）；下层错误原样透传 |
| `MJQ/Runtime/RuntimeTypes.h` | `EngineConfig`、`RuntimeStats` | 复用 5 个子模块 POD 配置结构，集中顶层开关与运行时统计 |
| `MJQ/Runtime/EngineContext.h` | `class EngineContext final`（仅含 `Impl* m_impl`） | 显式上下文，聚合 7 个下层模块访问、`GetSwapChain()`、`GetOffscreenColorTexture()`、`RequestExit()` |
| `MJQ/Runtime/Application.h` | `class Application`、`Core::Result<int> Run(const EngineConfig&, Application&)` | 方式 A 应用程序 3 回调接口（`OnInitialize`/`OnUpdate`/`OnShutdown`）与托管主循环入口 |

## 3. 错误码、配置校验与装配覆写

- **`RuntimeError`（`1792..1797`）**：`InvalidConfig`、`NotInitialized`、`AlreadyRunning`、`OffscreenTargetFailed`、`OutOfMemory`、`InternalFailure`。下层模块返回的 `Core::Error` 原样透传。
- **配置校验（失败返回 `RuntimeError::InvalidConfig`）**：
  - `maxDeltaSeconds` 有限且 `> 0.0`；`exposure` 有限且 `> 0.0F`；`toneMapMode` 限于 `Disabled` / `Reinhard` / `AcesApprox`；
  - `window.width > 0U && window.height > 0U`；非 `headless` 下拒绝 `PlatformBackend::Null`；
  - `resource.assetRoot`：为 `nullptr` 时默认填充 `"."`；显式 `""` 返回 `InvalidConfig`；其余路径规则透传 `ResourceManager::Create`；
  - `renderer.shaderPathPrefix`：为 `nullptr` 或 `""` 时返回 `InvalidConfig`；其余规则透传 `RenderSystem::Create`。
- **装配期强制覆写**：
  - `debug`：`allocator`、`logger`、`clockFn`（无状态静态 `PlatformClockThunk` 转发 `Platform::Clock::GetMonotonicNanoseconds()`）、`clockUserData = nullptr`、`maxDeltaSeconds = config.maxDeltaSeconds`；
  - `resource`：`allocator`、`logger`（及 `assetRoot` 空指针默认 `"."`）；
  - `scene`：`allocator`、`logger`、`debugContext`；
  - `renderer`：`device`、`resourceManager`、`debugContext`、`logger`、`allocator`（启动 `PipelineType` 由 `renderer.pipeline` 承载）。

## 4. 方式 A 生命周期与帧内 5 阶段主循环

- **初始化顺序**（任一步失败立即逆序回滚，不进入主循环、不调用 `OnUpdate`/`OnShutdown`）：
  1. `Core`（`Logger` + 可选 `ConsoleLogSink` + 栈局部 `SystemAllocator` 或外部借用 `Allocator*`）
  2. `Debug`（`DebugContext::Create`）
  3. `Platform`（`PlatformSystem::Create` + `Window::Create`；`headless` 强制 `Null` 与 `visible = false`）
  4. `RHI`（`Device::Create`；窗口模式创建 `SwapChain` 并透传 `SwapChainDesc::vsync = config.vsync`；`headless` 忽略 `vsync` 并创建固定初始尺寸离屏颜色 `RGBA8Unorm` / `RenderAttachment | CopySrc | Sampled` 与深度 `Depth24PlusStencil8` / `RenderAttachment`）
  5. `Resource`（`ResourceManager::Create`）
  6. `Scene`（`SceneWorld::Create`）
  7. `Renderer`（`RenderSystem::Create` + 预分配 `SceneFrameExtractor` 缓冲）
  8. `FrameTimer::Reset()` → `application.OnInitialize(context)`
- **正常销毁顺序**：
  `application.OnShutdown(context)` → `device.WaitIdle()` → `renderer.Shutdown()` → `scene.Shutdown()` → `resourceManager.FlushRetired()` → `resourceManager.Shutdown()`（`ADR-0004` 预留 Resource 汇合点）→ 销毁 `SwapChain`/离屏纹理与 `Device` → 销毁 `Window` 与 `PlatformSystem` → 可选 `debug.LogSummary()` → 销毁 `DebugContext` → `logger.RemoveSink` → 销毁 `Logger` → 释放 `SceneFrameExtractor`/`Impl`/重入守卫。
- **帧内 5 阶段流**：
  1. **事件与窗口同步**：`PollEvents()`、`FrameTimer::Tick()`、`debug.BeginFrame(dt)`；非 `headless` 下仅当 `ConsumeFramebufferResize(resizedSize)` 返回 `true` 时调用 `ResizeSwapChain`（单轴零尺寸归一为 `{0, 0}`），目标尺寸始终取 `window.GetFramebufferSize()`。
  2. **逻辑更新**：`application.OnUpdate(context, dt)`（`RequestExit()` 与 `ShouldClose()` 仅置位退出条件，本帧仍完整走完阶段 3～5）。
  3. **变换更新与帧提取**：`scene.UpdateTransforms()`、可选 `scene.SubmitDebugDraw`、`SceneFrameExtractor::Extract(...)`；非 `headless` 且最小化时显式设 `target.width = 0U; target.height = 0U`。
  4. **渲染录制与提交**：无论是否最小化均调用 `renderer.RenderFrame(view)`（`RenderFrame` 在 `{0,0}` 早退前先执行 `DrainEvents()`）；无论 `RenderFrame` 成功或失败，只要本帧已调用 `RenderFrame` 即执行 `resourceManager.FlushRetired()`。
  5. **呈现与统计归档**：非 `headless` 且非最小化且无错误时调用 `device.Present(swapChain)`；归档 `ResourceStats`/`SceneStats`/`RendererStats` 与 `RuntimeStats`（存量指标用 `RecordGauge`，计数用 `RecordCounter`）→ `debug.EndFrame()` → 递增 `frameCount` → 帧末检查退出条件。

## 5. `Scene → RenderSceneView` 提取与 `headless` 离屏闭环

- **稳态零堆分配**：`SceneFrameExtractor` 在初始化时按 `max(scene.maxModelCount, 1)`、`kMaxDirectionalLights = 4`、`kMaxPunctualLights = 32` 一次性分配连续缓冲，稳态帧零堆分配。
- **主相机与兜底**：先调 `scene.GetMainCamera()`，再在 `scene.GetCameras()` 中按 `entity` 查找 `CameraEntry`；缺失或 `MakeViewMatrixFromWorld` 失败时仍填充有效 `RenderTargetDesc` 与默认透视清屏相机，绘制与光源列表为空、`skyboxMode = None`，仅首次输出 `Warning`（恢复有效主相机后重置）。
- **绘制项与光源映射**：过滤 `activeInHierarchy && visible && model.IsValid()` 并透传 `nodeIndex` 与 `worldNegativeScale`；方向光与聚光灯方向取列主序 `Core::Math::Vec3{columns[2].x, columns[2].y, columns[2].z}` 归一化，退化零向量跳过并计入 `clippedLightCount`；点光写入有限默认方向 `{0.0F, 0.0F, 1.0F}`；超上限确定性截断并计数。
- **`headless = true` 契约**：强制 `PlatformBackend::Null` + 不可见 `Window` + `RHI::Device` 离屏模式 + 内部固定初始尺寸离屏纹理目标（可通过 `EngineContext::GetOffscreenColorTexture()` 访问），跳过 `Present()`，支持 CI 与单测确定性跑通完整 5 阶段闭环。

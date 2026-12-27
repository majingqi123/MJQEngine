---
Title: MJQEngine 总体架构与模块依赖
Summary: 定义 MJQEngine 8 个运行时模块的严格单向 DAG、职责边界、CMake 目标与安装面约定、公共 API/ABI 规则、方式 A 生命周期及线程与管线扩展预留
ReadWhen: 设计或实现任何引擎运行时模块、检查模块依赖方向、编写公共头文件或规划渲染与多线程扩展时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-27
Related: ADR-0004, ADR-0001, ADR-0002, ADR-0008, ../Project/ProjectOverview.md, ../Project/Scope.md, ../Project/FeatureCapabilities.md, ../Standards/CodingStandards.md, ../Standards/NamingConventions.md
---

# MJQEngine 总体架构与模块依赖

> **状态声明**：本文档依据 `ADR-0004` 定义 MJQEngine 的总体架构与模块约束，**不代表各业务模块已实现**。引擎当前实际已验证能力请以 [FeatureCapabilities.md](../Project/FeatureCapabilities.md) 为准。

## 1. 总体分层与模块依赖（DAG）

MJQEngine 运行时由 8 个模块组成，严格按 5 个层级保持**有向无环依赖（DAG）**。禁止任何循环依赖、逆向依赖或同层互赖；内部模块严禁链接全量聚合目标 `MJQ::Engine`（`ADR-0001` 第 5.4 节）。

```mermaid
flowchart TD
    Runtime["Layer 4: Runtime (编排 / 方式 A 主循环 / EngineContext)"]
    Scene["Layer 3: Scene (场景 / 实体 / 数据组件 / 变换层级)"]
    Renderer["Layer 3: Renderer (管线 / GPU 缓存映射 / 帧渲染)"]
    Resource["Layer 2: Resource (CPU 资产加载 / 缓存 / 生命周期)"]
    Debug["Layer 2: Debug (性能统计 / 调试几何收集)"]
    Platform["Layer 1: Platform (GLFW_NO_API 窗口 / 输入 / 时间 / FS)"]
    RHI["Layer 1: RHI (显式图形抽象 / OpenGL 后端)"]
    Core["Layer 0: Core (数学 / 容器 / 日志 / Result / NativeWindowHandle)"]

    Runtime --> Scene
    Runtime --> Renderer
    Runtime --> Resource
    Runtime --> Debug
    Runtime --> Platform
    Runtime --> RHI
    Runtime --> Core

    Scene --> Resource
    Scene --> Debug
    Scene --> Core

    Renderer --> RHI
    Renderer --> Resource
    Renderer --> Debug
    Renderer --> Core

    Resource --> Platform
    Resource --> Core

    Platform --> Core
    RHI --> Core
    Debug --> Core
```

## 2. 模块职责边界与负面清单

| 模块 | CMake 目标 / `ALIAS` | 直接依赖 | 核心职责（做什么） | 明确边界（不做什么） |
|---|---|---|---|---|
| `Core` | `MJQCore` / `MJQ::Core` | 无 | 数学类型、基础容器/视图、内存与分配器接口、日志器（显式注入）、断言、`Result`/错误码、POD `NativeWindowHandle` | 不含窗口、图形 API、文件 I/O、业务资产或隐式全局可变单例 |
| `Platform` | `MJQPlatform` / `MJQ::Platform` | `PUBLIC`: `Core` | 无 API 窗口（`GLFW_NO_API`）与 `NativeWindowHandle` 提取、键盘/鼠标输入、高精度时间、文件系统读取 | 不创建 OpenGL 上下文，不调用图形 API，不管理资产语义 |
| `RHI` | `MJQRHI` / `MJQ::RHI` | `PUBLIC`: `Core` | 显式图形抽象（`Device`、`SwapChain`、`Buffer`、`Texture`、`PipelineState`、`CommandList`、`Fence`）及 1.0 OpenGL 后端（通过 `NativeWindowHandle` 管理 WGL 上下文与 `Present`/`Resize`） | 不依赖 `Platform`（不碰窗口事件/输入），不理解材质/相机/场景 |
| `Resource` | `MJQResource` / `MJQ::Resource` | `PUBLIC`: `Core`；`PRIVATE`: `Platform` | 资产加载（统一为“字节块 + 格式标签”）、CPU 侧资产数据与世代句柄缓存、卸载与变更事件队列 | **不依赖 `RHI`**，不创建 GPU 对象，不做场景管理 |
| `Debug` | `MJQDebug` / `MJQ::Debug` | `PUBLIC`: `Core` | 显式 `DebugContext`（仅注入 `Scene`/`Renderer`/`Runtime`）、帧性能统计汇总、调试线框收集缓冲与结构化摘要输出（`Scope.md` 的调试绘制由 `Debug` 收集、`Renderer` 消费快照绘制） | **不包含调试界面（UI）**，不反向依赖 `Renderer` 或 `RHI` |
| `Scene` | `MJQScene` / `MJQ::Scene` | `PUBLIC`: `Core`、`Resource`、`Debug` | 场景、实体、变换层级、引用 `ResourceHandle` 与 POD 参数的基础数据组件，提供只读遍历视图供帧提取 | 不依赖 `RHI`/`Renderer`/`Platform`（输入仅由应用在 `OnUpdate` 读取 `Platform`）；**组件生命周期（`Start`/`Update`）留待阶段 2 `Scene` 模块单独设计** |
| `Renderer` | `MJQRenderer` / `MJQ::Renderer` | `PUBLIC`: `Core`、`RHI`、`Resource`、`Debug` | 管线无关的 `RenderSceneView`、资产句柄到 `RHI` GPU 资源映射缓存、可切换 `RenderPipeline` 抽象（1.0 实现 `ForwardPipeline`）、相机/材质/天空盒/基础光照、`Shaders/` 经 `Resource` 获取、消费 `Debug` 几何快照 | **不依赖 `Scene`**，不直接读取 `Scene` 对象，不直接调用 `Platform` 文件系统 |
| `Runtime` | `MJQRuntime` / `MJQ::Runtime` | 全部 7 个下层模块 | 持有显式 `EngineContext`、按序初始化与逆序销毁、方式 A `Application` 回调托管主循环、帧内 5 阶段调度与 `Scene → RenderSceneView` 提取桥接 | 不含游戏业务逻辑或编辑器功能；`EngineContext` 不得透出至低层模块头文件 |

## 3. CMake 目标、安装面与单测约定

1. **目录与聚合入口**：模块源码统一置于 `Source/<Module>/{Include/MJQ/<Module>/,Src/}`（平台实现置于 `Src/Platform/<Platform>/`）；聚合头文件 `<MJQ/Engine.h>` 置于 `Source/Runtime/Include/MJQ/Engine.h`。
2. **单一对外安装入口**：`MJQ::Engine` 是面向外部消费者的**唯一官方消费入口**（模板与文档均禁止示例直接链接 `MJQ::Core`～`MJQ::Runtime`）。注：当前静态模式下 `MJQEngine` 为 `INTERFACE` 聚合目标，按 CMake 导出规则，8 个模块目标（`MJQ::Core`～`MJQ::Runtime`）作为静态链接传递闭包仍存在于 `MJQEngineTargets.cmake` 中，详见 `ADR-0013`（决策 D7(a)）。
3. **动态与静态构建形态**：
   - `MJQ_BUILD_SHARED=ON` 时，8 个模块均以 `OBJECT` 库构建，最终由 `MJQEngine` 目标统一链接各模块的私有第三方依赖（如 GLFW、GL 加载器），合成为单一 `MJQEngine.dll`。
   - 仓库内静态单元测试（`Tests/`）须显式链接被测模块的**完整依赖闭包**（例如测试 `Resource` 须链接 `MJQ::Resource` 与 `MJQ::Platform`）；动态模式下测试链接 `MJQ::Engine` 并验证 `MJQ_ENGINE_API` 导出符号（`MJQEngine.dll` 加载时零隐式图形初始化）。
4. **头文件与第三方隔离**：所有第三方底层库头文件（GLFW、解码库、GL 加载器等）必须严格隔离在 `Source/<Module>/Src/`（或 `ThirdPartyAdapters/`），严禁进入 `Include/`。阶段 2 引入 `Platform`/`RHI` 时，将当前挂在 `MJQCore` 上的 `MJQPlatformOptions` 迁至 `Platform` 与 `RHI` 后端的 `PRIVATE` 链接。

## 4. 公共 API 与 ABI 边界总约定

1. **异常与 RTTI（`ADR-0002` E1）**：`Source/` 禁用异常与 RTTI；公共 API 与用户回调一律 `noexcept`；管线选择仅通过 `EngineConfig` 枚举与对应工厂函数完成，禁止使用 `dynamic_cast` 或 `typeid`。
2. **MSVC `C4251` 零警告边界（`ADR-0001` §5.4）**：凡类型带有**任一** `MJQ_ENGINE_API` 函数（无论标在类声明还是成员方法上），其数据成员**只能**是 POD、原始不透明指针（`Impl*`，`.cpp` 内成对分配释放）或强类型句柄，严禁包含任何 STL 成员（包括 `std::vector`、`std::unique_ptr`、`std::span`、`std::string_view`）。
3. **视图与枚举规范**：`std::span` 与 `std::string_view` 仅作函数参数使用，且生命周期约定仅限本次同步调用期间有效。公共类与纯虚接口不使用 `C`/`F`/`I` 前缀（`NamingConventions.md` 第 1 节）。跨 ABI `enum class` 须显式指定底层类型并避开平台宏冲突词（`CodingStandards.md` 第 5 节）。
4. **头文件纯洁性**：`Include/` 公共头文件限纯 ASCII，保持自包含，禁止包含 `<windows.h>`、`<GL/...>` 等平台原生头或第三方头。

## 5. 跨模块关键接口闭环

1. **`Platform` 与 `RHI` 表面闭环**：`Core` 定义纯 POD `NativeWindowHandle`（仅含 `void*`/`std::uintptr_t` 原生句柄）。`Platform` 以 `GLFW_NO_API` 创建纯 OS 窗口并输出只读 `NativeWindowHandle`；`Runtime` 将其传入 `RHI::SwapChainDesc` 创建交换链。窗口尺寸变化由 `Platform` 事件传回 `Runtime`，再调用 `RHI::SwapChain::Resize()`。
2. **`Resource` 与 `Renderer` 同步闭环**：`ResourceHandle` 采用带世代（Generation）的强类型句柄，资产负载定义为“字节块 + 格式标签”（1.0 着色器源码文本为其中一种格式，兼容后续 SPIR-V/DXIL）。CPU 资产加载完成后对消费侧保持逻辑不可变；卸载或重载时写入“失效/更新句柄事件队列”。该队列**仅由 `Renderer` 在渲染线程的帧初消费**，释放/重建对应 `RHI` 资源；若刚提取的 `RenderSceneView` 仍带世代不匹配的句柄，直接跳过绘制录制。GPU 对象仅在渲染线程释放。
3. **`Scene → Renderer` 帧提取与输入归属**：`Scene` 仅存储 `Core` 数学类型、`ResourceHandle` 及轻量 POD 渲染属性，对外暴露只读遍历视图；`Renderer` 独立定义管线无关的 `RenderSceneView`，零依赖 `Scene`。`Runtime` 在帧提取阶段完成映射填充；`Renderer` 所需内置着色器统一通过 `Resource` 从 `Shaders/` 读取；用户输入仅由应用在 `Application::OnUpdate` 中通过 `Platform` 读取。

## 6. 方式 A 生命周期与帧主循环

- **入口契约**：应用层构造 `EngineConfig`（含窗口参数、资源根目录及预留的启动管线类型槽 `PipelineType`）并继承 `Application`（`OnInitialize()` 返回 `Core::Result<void>`、`OnUpdate(float dt)` 返回 `void`、`OnShutdown()` 返回 `void`，全部 `noexcept`），调用 `Runtime::Run(config, app)`（返回 `Core::Result<int>`）。
- **管线扩展预留边界**：本架构仅保留 `PipelineType` 启动配置槽与 `RenderPipeline` 接口边界（1.0 仅开放 `ForwardPipeline`，延迟管线保持未实现）；具体管线运行期切换、回退与资源重建机制留待后续专题设计（`Scope.md` §2–3）。
- **初始化与失败回滚**：
  - 顺序：`Core` → `Debug` → `Platform`（`GLFW_NO_API` 窗口）→ `RHI`（`Device` + `SwapChain`）→ `Resource` → `Scene` → `Renderer`（创建默认 `ForwardPipeline`）→ `app.OnInitialize()`。
  - 规则：若任一引擎模块或 `app.OnInitialize()` 失败，则**不进入主循环、不调用 `OnUpdate`、不调用 `OnShutdown`**（`OnInitialize` 须在返回错误前自行清理应用态半成品），引擎按已初始化模块的逆序回滚并返回错误。
- **正常销毁顺序**：退出主循环后，依次执行 `app.OnShutdown()` → **停止并汇合 `Resource` 工作线程** → **`RHI::WaitIdle()`** → 逆序销毁 `Renderer` → `Scene` → `Resource` → `RHI` → `Platform` → `Debug` → `Core`。
- **帧内 5 阶段流**：
  1. **输入与窗口事件**：`Platform` 轮询事件与时间；处理关闭请求与 `SwapChain::Resize()`。
  2. **逻辑更新**：调用 `app.OnUpdate(dt)`（读取 `Platform` 输入、更新 `Scene`、向 `Debug` 提交调试图元）。
  3. **帧数据提取**：`Runtime` 从 `Scene` 只读遍历视图与 `Debug` 缓冲提取管线无关的 `RenderSceneView` 快照。
  4. **渲染录制与提交**：`Renderer` 帧初消费失效队列、跳过失配项、驱动 `RenderPipeline` 录制 `RHI::CommandList` 并统一提交至 `RHI` 队列。
  5. **呈现与统计归档**：`RHI::SwapChain::Present()`；`Runtime` 收集各模块只读 `GetStats()` 写入 `Debug`。

## 7. 线程归属模型与上下文隔离

| 线程角色 | 1.0 实际执行线程 | 归属模块与约束 |
|---|---|---|
| 主线程（Window/Input） | 主线程 | `Platform` 窗口创建、事件轮询与输入状态更新（GLFW 全局状态由 `Platform` 独占封装） |
| 渲染线程（Render/GPU） | 1.0 同主线程（独立阶段） | `RHI` 上下文绑定、`CommandList` 录制与 `Submit`、`SwapChain::Present`/`Resize`、`Renderer` 失效队列消费与 GPU 资源释放（OpenGL 上下文由 `RHI` 独占封装） |
| 逻辑线程（Simulation） | 1.0 同主线程（独立阶段） | `Application::OnUpdate`、`Scene` 实体/层级读写、`Debug` 调试图元写入（通过快照与渲染隔离） |
| 工作线程（Worker） | 1.0 可选/未来独立线程池 | `Core` 无状态工具、`Resource` 磁盘 I/O 与 CPU 解码（不可变数据）；1.0 `RHI::CommandList` 采用 **CPU 侧延迟命令录制**（不在录制期调用 OpenGL，仅在 `Submit` 时于渲染线程回放），1.0 仅单线程录制提交，预留未来多线程并行录制 |

- **零隐式全局状态约束**：引擎自身对象图禁止隐式可变全局状态或单例；`EngineContext` 仅存在于 `Runtime` 内，低层模块只接收其已依赖的具体对象（如 `Core` 日志器/分配器）；`DebugContext` 仅注入 `Scene`、`Renderer`、`Runtime`。底层 GLFW 与 OpenGL 固有的线程级全局状态由 `Platform` 与 `RHI` 独占封装，其他模块严禁触碰。

## 8. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-17 | 初版批准（REQ-0005 / PROP-0005 v3 / ADR-0004）：确立 8 模块严格单向 DAG、无 `C4251` 风险的 ABI 边界、方式 A 生命周期与线程/管线扩展预留。 |
| 2026-12-23 | 随 REQ-0009 / PROP-0009 v2 / ADR-0008 获批，将 `Debug` 模块职责措辞由“调试线框/文本收集缓冲”修订为“调试线框收集缓冲与结构化摘要输出”。 |
| 2026-12-27 | 随 `REQ-0014` / `ADR-0013`（D7(a)）批准，如实修订第 3.2 节对静态 SDK 导出 `MJQ::Core`～`MJQ::Runtime` 传递闭包的说明。 |

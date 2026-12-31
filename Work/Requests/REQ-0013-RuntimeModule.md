---
ID: REQ-0013
Version: 2
Title: Runtime 模块设计与实现
Summary: 设计并实现 MJQEngine Layer 4 Runtime 模块（显式 EngineContext、方式 A 生命周期与 5 阶段帧主循环、Scene 到 RenderSceneView 帧提取桥接、全引擎聚合头 <MJQ/Engine.h> 及最小天空盒运行验证）
ReadWhen: 处理 REQ-0013 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Level: L
Related: ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007, ADR-0008, ADR-0009, ADR-0010, ADR-0011, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/Platform.md, ../../Docs/Architecture/Modules/RHI.md, ../../Docs/Architecture/Modules/Debug.md, ../../Docs/Architecture/Modules/Resource.md, ../../Docs/Architecture/Modules/Scene.md, ../../Docs/Architecture/Modules/Renderer.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Testing/TestingStrategy.md
---

# REQ-0013 Runtime 模块设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 下一个做 Runtime 模块的设计与实现。

## 2. 需求理解（AI 复述）

- **要解决的问题**：阶段 2（运行时核心）的前 7 个模块（Layer 0 `Core`、Layer 1 `Platform` 与 `RHI`、Layer 2 `Debug` 与 `Resource`、Layer 3 `Scene` 与 `Renderer`）已全部验收实现。目前仓库尚无 Layer 4 `Runtime` 模块（`Source/Runtime/`、`<MJQ/Engine.h>` 聚合头及 `Docs/Architecture/Modules/Runtime.md`），无法以统一入口编排 7 个下层模块并跑通“初始化 → 5 阶段帧主循环 → `Scene → RenderSceneView` 帧提取 → 呈现 → 逆序销毁”的完整运行时闭环。
- **背景**：
  - `Scope.md` 第 2 节规定 1.0 `Runtime` 包含：**引擎初始化、主循环、应用程序入口、模块生命周期**。
  - `ProjectOverview.md` 第 7 节规定阶段 2（运行时核心）的完成标志为：**天空盒模板项目可运行**。
  - `SystemArchitecture.md` / `ADR-0004` 定义 `MJQRuntime` / `MJQ::Runtime` 位于 Layer 4：
    - CMake 目标 `MJQRuntime` / `MJQ::Runtime`，`PUBLIC` 依赖全部 7 个下层模块；聚合头文件 `<MJQ/Engine.h>` 置于 `Source/Runtime/Include/MJQ/Engine.h`；
    - 持有显式 `EngineContext`（`EngineContext` 不得透出至低层模块头文件），零隐式全局可变单例；
    - 采用**方式 A 生命周期**：应用构造 `EngineConfig`（含窗口参数、资源根目录及预留启动管线类型 `PipelineType`）并实现 `Application`（`OnInitialize`/`OnUpdate`/`OnShutdown`，全 `noexcept`），调用 `Runtime::Run(config, app)`；
    - 严格遵守初始化顺序、失败逆序回滚（不进入主循环、不调用 `OnUpdate`/`OnShutdown`）、正常销毁顺序与帧内 5 阶段调度。
  - `Core::ErrorCode::RuntimeBase = 1792`（码段 `1792..2047`）已在 `Core/Error.h` 中预留，可零修改 `Source/Core/` 定义 `RuntimeError`。
- **目标**：设计并实现零 `C4251`、遵守 E1 禁异常/RTTI 与全 `noexcept` 契约的 `MJQ::Runtime` 模块及全引擎聚合头 `<MJQ/Engine.h>`，打通 `EngineContext`、方式 A `Application` 托管主循环、`Scene → RenderSceneView` 帧提取桥接、窗口最小化/Resize 同步 `SwapChain::Resize` 与 `Debug` 统计整合，完成自动化测试、`ConsumerTest`、最小天空盒运行验证及文档交付。

## 3. 范围

- **包含**：
  1. **错误码、配置与显式 `EngineContext`**：
     - 占用 `Core::ErrorCode::RuntimeBase = 1792` 定义 `RuntimeError` 及 `Core::Result<T>` 错误返回，全公共 API `noexcept` 与零 `C4251` ABI 边界；
     - 提供 `EngineConfig`（窗口参数、`assetRoot`、`shaderPathPrefix`、各模块容量参数、启动管线类型 `PipelineType` 等）与显式 `EngineContext`（聚合 `Core::Logger` / `DebugContext` / `PlatformSystem` / `Window` / `RHI::Device` / `RHI::SwapChain` / `ResourceManager` / `SceneWorld` / `RenderSystem` 的只读/可变访问与 `RequestExit(int exitCode)`）。
  2. **方式 A 应用程序入口、生命周期与帧内 5 阶段主循环**：
     - 定义 `Application` 抽象基类（无 `I` 前缀、全 `noexcept`、`OnInitialize`/`OnUpdate`/`OnShutdown`）与 `Run(const EngineConfig&, Application&)` 入口函数；
     - 严格按 `ADR-0004` 执行初始化顺序（`Core` → `Debug` → `Platform` → `RHI` → `Resource` → `Scene` → `Renderer` → `app.OnInitialize()`）、任一环节失败逆序回滚（不进主循环、不调用 `OnUpdate`/`OnShutdown`）与正常退出逆序销毁；
     - 帧内 5 阶段调度：① `Platform` 事件与 `FrameTimer` 轮询、关闭请求与 `SwapChain::Resize`（最小化 `{0,0}` 安全跳过渲染/呈现）→ ② `app.OnUpdate(dt)` → ③ `SceneWorld::UpdateTransforms()` 及 `Scene → RenderSceneView` 帧快照提取（含 `DebugDrawSnapshot`）→ ④ `RenderSystem::RenderFrame(view)` → ⑤ `SwapChain::Present()` 与模块只读 `GetStats()` 归档至 `DebugContext`。
  3. **`Scene → RenderSceneView` 帧提取桥接**：
     - 零改动 `Scene` 与 `Renderer` 公共 API，在 `Runtime` 内完成 `CameraEntryView`、`ModelEntryView`、`LightEntryView`、`SceneEnvironment` 到 `RenderSceneView` 的映射（含主相机选择、负缩放标志、整模型/单节点挂载、方向/点/聚光灯、纯色/Cubemap 天空盒与曝光参数），内部暂存缓冲预分配复用。
  4. **CMake 目标、聚合头 `<MJQ/Engine.h>`、自动化测试与文档交付**：
     - 在 `Source/Runtime/` 实现 `MJQRuntime` / `MJQ::Runtime`（静态库 / 动态 `OBJECT` 库合入 `MJQEngine.dll`，纯 C++20 零新增第三方库），更新 `Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`（安装 `Source/Runtime/Include/`）；
     - 编写 `Tests/Runtime/**` Catch2 测试与更新 `Tests/ConsumerTest`（验证消费 `<MJQ/Engine.h>`）；
     - 按需提供最小天空盒可运行示例（待第 6 节问题 5 确认）；
     - 交付 `Docs/Decisions/ADR-0012-RuntimeModule.md`、`Docs/Architecture/Modules/Runtime.md`，更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/RuntimeModule/`。
- **不包含**：
  1. 游戏逻辑框架（关卡、任务、状态机、脚本、UI 等）与编辑器功能（`Scope.md` §4）。
  2. 多线程独立渲染线程调度与双缓冲渲染线程队列（1.0 仍按 `ADR-0004` 单线程分阶段执行，仅保证提取快照与渲染隔离）。
  3. 延迟渲染管线实现与运行期热切换管线机制（仅保留 `PipelineType` 配置透传）。
  4. 阶段 3 完整 SDK 打包脚本与外部项目模板生成脚手架（归属阶段 3）。
  5. 修改已验收下层模块（`Core`～`Renderer`）的公共 API 或行为。
- **是否在 `Scope.md` 范围内**：是。严格对应 `Scope.md` 第 2 节 1.0 `Runtime` 职责清单与 `SystemArchitecture.md` / `ADR-0004` 编排契约。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0013-RuntimeModule.md`，完成现状实查、2～3 个成熟引擎横向对标（含借鉴点与不照搬边界）与候选方案公平对比，经异源独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0012-RuntimeModule.md`。
3. 在 `Source/Runtime/` 实现 `MJQRuntime` / `MJQ::Runtime` 及 `<MJQ/Engine.h>` 聚合头，严守单向 DAG（`PUBLIC` 依赖 7 个下层模块，零修改下层模块公共 API），零隐式全局可变单例，纯 C++20 零新增第三方库。
4. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release/RelWithDebInfo 构型下零警告编译通过（零 MSVC `C4251`，遵守 E1 无异常/RTTI 契约，全部公共 API `noexcept`）。
5. `Source/Runtime/Include/**` 全部公共头文件（含 `<MJQ/Engine.h>`）100% 纯 ASCII、自包含，具备符合 `CodingStandards.md` 第 6 节的英文 Doxygen 注释并随 `cmake --install` 完整导出。
6. Catch2 自动化测试（覆盖配置校验、初始化顺序与失败逆序回滚、正常退出顺序、`RequestExit`、无主相机兜底、`Scene → RenderSceneView` 提取映射、最小化/Resize、`headless` 帧循环与统计归档）、安装后 `ConsumerTest`（消费 `<MJQ/Engine.h>`）及 `Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check` 全部通过。
7. 完成阶段 4 异源模型或独立新会话正式代码审查与整改闭环，交付 `Docs/Architecture/Modules/Runtime.md`，同步更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 及 `Work/Deliveries/RuntimeModule/` 交付物，并通过关卡 4 验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`、`ADR-0002`、`ADR-0004`～`ADR-0011` 全部约束（单聚合 DLL、`MJQ::Engine` 唯一对外安装入口、E1 禁异常/RTTI、全 `noexcept`、零 `C4251`、无 `C`/`F`/`I` 前缀、复用 `Core::ErrorCode::RuntimeBase = 1792`）。
  - 严格对齐 `SystemArchitecture.md` §6–7 的方式 A 初始化/回滚/销毁顺序与线程归属规则。
- **受影响的模块**：`Source/Runtime/`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/`（新增 `Tests/Runtime/**` 及更新 `Tests/ConsumerTest`）、`Examples/`（视问题 5 确认）、`Docs/Architecture/Modules/Runtime.md`、`Docs/Decisions/ADR-0012-RuntimeModule.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/`。
- **性能要求**：稳定帧提取阶段（`Scene → RenderSceneView`）零未预期堆分配（内部绘制项与光源数组预分配或按高水位复用）。
- **任务级别**：**L 级（暂定）**。理由：新增 Layer 4 核心编排模块 `MJQ::Runtime` 及全引擎聚合头 `<MJQ/Engine.h>`，冻结面向所有上层应用与 SDK 用户的 `EngineConfig`、`EngineContext`、`Application` 与 `Runtime::Run` 公共 API/ABI；按 `AI/Workflow.md` 第 3 节须走完整四道关卡、成熟引擎对标、异源交叉评审并转写 `ADR-0012`。

## 6. 待澄清的问题

1. **任务级别确认**：建议按 **L 级**执行（完整四道关卡 + 2～3 个成熟引擎横向对标 + 异源交叉评审 + 转写 `ADR-0012`）。是否确认？
2. **`Application` 回调与 `EngineContext` 传递方式**：
   - **(a) 推荐**：`OnInitialize(EngineContext&)`、`OnUpdate(EngineContext&, float dt)`、`OnShutdown(EngineContext&)` 显式传递上下文引用，无隐式状态；退出请求通过 `EngineContext::RequestExit(int exitCode)` 触发；
   - **(b)**：`Application` 基类内部持有受保护指针成员。
3. **主循环入口与自动化测试无头模式**：
   - **(a) 推荐**：保持 `ADR-0004` 锁定的方式 A 单一入口 `Run(const EngineConfig&, Application&)`，在 `EngineConfig` 中支持 `headless`（无窗口离屏测试模式）与 `maxFrames`（`0` 为无限循环），既守住方式 A 边界又方便 CI/单测确定性运行；
   - **(b)**：除方式 A 外，同时暴露手动 `Tick()` 步进宿主 API（需评估是否偏离 `ADR-0004`）。
4. **`Application` 回调集合与无主相机行为**：
   - **(a) 推荐**：严格保持 `ADR-0004` 锁定的 3 个回调（`OnInitialize`/`OnUpdate`/`OnShutdown`）；当场景中无有效激活主相机时，清屏并单次 `Warning` 告警而不崩溃；
   - **(b)**：额外增加可选 `OnPreRender` 钩子。
5. **阶段 2 完成标志“天空盒可运行示例”的归属**：
   - **(a) 推荐**：在 `REQ-0013` 内新增轻量 `Examples/SkyboxApp`（窗口显示天空盒、支持 ESC 退出），直接验证阶段 2 完成标志；
   - **(b)**：留待阶段 3 SDK 打包与项目模板阶段再创建。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2026-12-27
- **意见**：5 项待澄清问题全部按推荐选项确认：1）按 **L 级**执行完整四道关卡、2～3 个成熟引擎横向对标、异源交叉评审并转写 `ADR-0012`；2）`Application` 回调显式传递 `EngineContext&` 并通过 `EngineContext::RequestExit(int)` 触发退出；3）维持方式 A 单一入口 `Run(const EngineConfig&, Application&)`，在 `EngineConfig` 中支持 `headless` 与 `maxFrames`；4）严格保持 `OnInitialize`/`OnUpdate`/`OnShutdown` 3 个回调，无有效激活主相机时清屏并单次 `Warning` 告警不崩溃；5）在 `REQ-0013` 内新增轻量 `Examples/SkyboxApp` 验证阶段 2 完成标志。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-27 | 初版 | 启动阶段 2 REQ-0013，起草需求卡并提交关卡 1 确认 |
| 2 | 2026-12-27 | 状态更新为 `Confirmed`，回填关卡 1 确认结论 | 负责人通过需求关卡，5 项待澄清问题全部按推荐选项确认 |

---
ID: ADR-0004
Title: 引擎总体架构与模块依赖设计
Summary: 确定采用数据-渲染解耦的 8 模块严格单向 DAG、无 C4251 风险的 C++20 句柄/接口 ABI 边界、显式 EngineContext 与方式 A 生命周期及多线程/管线扩展预留
ReadWhen: 设计或实现任何运行时模块、调整模块间依赖、定义公共 API/ABI 边界或规划渲染/多线程扩展时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: PROP-0005, REQ-0005, ADR-0001, ADR-0002, ADR-0003
Supersedes:
SupersededBy:
---

# ADR-0004 引擎总体架构与模块依赖设计

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成阶段 1 的 CMake 工程骨架（`ADR-0001`）、C++20 编码与 E1 无异常/RTTI 规范（`ADR-0002`）及 CI 文档/代码门禁（`ADR-0003`），即将进入阶段 2 运行时核心模块开发。`Scope.md` 第 2 节规定 1.0 包含 `Core`、`Platform`、`RHI`、`Renderer`、`Resource`、`Scene`、`Runtime`、`Debug` 8 个运行时模块，并强制要求预留可切换渲染管线（前向/延迟）与多线程渲染（逻辑与渲染数据分离、命令录制与提交分离、线程归属明确、无隐式全局可变状态）。

在需求关卡 1 中，项目负责人已明确：
- 采用 **方式 A（应用回调托管主循环）**，关闭方式 B（应用显式 `while (engine.Tick())`）；
- 维持 8 模块划分；
- 组件级生命周期（如 `Start`/`Update`）留待阶段 2 `Scene` 模块单独设计。

## 2. 要解决的问题

确立 8 个运行时模块的职责边界与严格单向依赖图（DAG），避免阶段 2 开发时出现循环依赖、全局状态耦合、破坏 `MJQ::Engine` 单聚合动态库 ABI（`C4251`）或无法满足后续延迟渲染/多线程渲染/Vulkan/DX12 扩展的返工风险。

## 3. 候选方案

详细设计与调研来源见 `PROP-0005`（v3）第 3～4 节，3 个正交决策点候选如下：

1. **决策点 A（模块分层与依赖拓扑）**：
   - **A1（数据-渲染解耦拓扑）**：`Resource` 仅负责 CPU 资产加载与缓存，不依赖 `RHI`；`Core` 持有 POD `NativeWindowHandle` 使 `Platform`（`GLFW_NO_API`）与 `RHI`（WGL/后端上下文）解耦；`Debug` 置于低层纯数据收集层。
   - **A2（传统一体化对照基线）**：`Resource` 依赖 `RHI` 直接创建 GPU 对象，`Debug` 依赖 `Renderer`，`Platform` 耦合默认 GL 上下文。
2. **决策点 B（公共 API 与单聚合动态库 ABI 边界）**：
   - **B1（C++20 句柄/值类型/纯虚接口 + `C4251` 严格隔离）**：分模块头文件 + `<MJQ/Engine.h>` 聚合，全 `noexcept`（E1），凡带任一 `MJQ_ENGINE_API` 函数的类型禁放任何 STL 成员。
   - **B2（纯 C 风格 ABI 包装层）**：`MJQEngine.dll` 仅导出 `extern "C"` 函数，另附 Header-only C++ 包装。
3. **决策点 C（上下文持有与 `Scene → Renderer` 桥接）**：
   - **C1（显式 `EngineContext` + 帧快照桥接）**：`EngineContext` 仅存于 `Runtime`，`Runtime` 从 `Scene` 只读遍历视图与 `Debug` 提取管线无关 `RenderSceneView` 快照喂给 `Renderer`。
   - **C2（`Renderer` 直读 `Scene` / 全局单例）**：`Renderer` 直接读写 `Scene` 或通过全局服务定位器访问子系统。

## 4. 方案对比

| 决策点 | 对比结论 |
|---|---|
| 决策点 A（A1 vs A2） | A1 在无头单元测试隔离性（`Resource`/`Scene`/`Debug` 零图形依赖）和多线程异步解码/多后端扩展性上明显优于 A2；代价是 `Renderer` 需维护 GPU 资源映射表且 `RHI` 需自行管理 WGL 上下文，1.0 开发成本可控。 |
| 决策点 B（B1 vs B2） | B1 完全契合 `ADR-0001`（同源 `/MD[d]` 与单聚合 DLL）及 `ADR-0002`（E1 + C++20 API），维护与文档成本显著低于 B2 双层包装。 |
| 决策点 C（C1 vs C2） | C1 满足 `Scope.md` §2“逻辑与渲染数据分离”与“无隐式全局可变状态”，每帧仅一次只读遍历与轻量 POD 拷贝；C2 存在多线程数据竞争且违反 `Scope.md`。 |

## 5. 决策

- **采用**：**A1（数据-渲染解耦 8 模块 DAG）+ B1（C++20 句柄/接口 ABI 隔离）+ C1（显式 `EngineContext` + 帧快照桥接 + 方式 A 主循环）**。核心约束如下（完整规范见 `Docs/Architecture/SystemArchitecture.md`）：
  1. **8 模块严格单向 DAG**：`Core`（Layer 0）→ `Platform` / `RHI`（Layer 1）→ `Resource` / `Debug`（Layer 2）→ `Scene` / `Renderer`（Layer 3）→ `Runtime`（Layer 4）。`EngineContext` 仅存在于 `Runtime` 内部；`DebugContext` 仅注入 `Scene`/`Renderer`/`Runtime`；内部模块严禁链接 `MJQ::Engine`。
  2. **CMake 与安装面**：应用安装面维持单一对外入口 `MJQ::Engine`；仓库内静态单测须链接完整依赖闭包；阶段 2 将 `MJQPlatformOptions` 从 `MJQCore` 迁至 `Platform`/后端 `PRIVATE`；第三方头文件严禁进入 `Include/`。
  3. **ABI 与 E1 契约**：凡类型带有任一 `MJQ_ENGINE_API` 函数，其成员仅限 POD、原始不透明指针或句柄（禁放任何 STL 成员）；`std::span`/`std::string_view` 仅作调用期参数；无 `I` 前缀；禁用 `dynamic_cast`/`typeid`，管线选择采用枚举 + 工厂函数。
  4. **跨模块闭环与生命周期**：`Resource` 负载为“字节块 + 格式标签”，失效队列仅由 `Renderer` 在渲染线程帧初消费并跳过失配绘制项；`Application::OnInitialize` 返回 `Core::Result<void>`，失败不进主循环、不调 `OnUpdate` 且不调 `OnShutdown`（引擎逆序回滚）；正常销毁前先停止并汇合 `Resource` 工作线程 → `RHI::WaitIdle()` → 逆序销毁。
  5. **扩展预留**：`EngineConfig` 仅预留 `PipelineType` 启动配置槽与 `RenderPipeline` 接口边界（1.0 仅前向，延迟保持未实现）；`RHI::CommandList` 采用 CPU 侧延迟命令录制（1.0 单线程录制提交，预留未来并行录制）。
- **理由**：在 1.0 开发成本可控的前提下，从架构源头消除循环依赖、全局状态污染、MSVC `C4251` 编译隐患，并为阶段 2～4 的延迟渲染、多线程渲染及 Vulkan/DX12 后端留出清晰边界。

## 6. 后果

- **带来的约束**：后续阶段 2～3 所有模块设计文档（`Docs/Architecture/Modules/<Module>.md`）、公共头文件、CMake 目标组织与单元测试必须严格遵守 `SystemArchitecture.md` 与本 ADR。
- **风险**：
  1. `Renderer` 维护资产句柄到 GPU 资源的映射与失效同步会增加少量胶水代码；
  2. `Platform` 使用 `GLFW_NO_API` 后，`RHI` OpenGL 后端需自行封装 WGL 上下文初始化与像素格式管理。
- **以后可能需要重新评估的条件**：
  1. 若后续引入 Render Graph 需要深度统一管理跨 Pass 瞬态资源与资产资源生命周期，可新增 ADR 评估 `Resource` 与 `Renderer` 边界微调；
  2. 若未来引入非 `Application` 回调驱动的外部嵌入宿主需求（需重启方式 B），须新增 ADR 评估多驱动模式共存。

## 7. 交叉评审意见摘要

- **第一轮（同源内部只读子代理）**：Gemini Pro（结论：修改后通过，R01–R15），已于 `PROP-0005` v2 中全部采纳修订。
- **第二轮（外部异构模型独立只读审查）**：Grok 4.7（结论：修改后通过，R01–R09），已于 `PROP-0005` v3 中全部采纳修订，包括：`EngineContext` 仅限 `Runtime` 内部与 `DebugContext` 注入范围防头文件成环（R01）、维持 `MJQ::Engine` 唯一安装出口与静态单测完整闭包链接（R02）、收紧 `MJQ_ENGINE_API` 类型禁放任何 STL 成员与禁 RTTI 工厂规则（R03）、定死 `OnInitialize` 失败不调 `OnShutdown` 及销毁前先汇合 `Resource` 工作线程再 `WaitIdle`（R04）、修正调研来源可信度等级（R05）、澄清对比表与 1.0 单线程录制提交及 GLFW/GL 状态独占封装（R06）、定义资源字节块负载与输入/调试绘制归属（R07）、对齐流程路径与范围边界（R08–R09）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-17
- **取代的 ADR**：无

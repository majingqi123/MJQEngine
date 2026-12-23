---
ID: REQ-0009
Version: 2
Title: Debug 模块设计与实现
Summary: 设计并实现 MJQEngine Layer 2 Debug 模块（显式 DebugContext、帧性能统计汇总、调试几何与文本收集快照及调试信息输出，不含调试界面）
ReadWhen: 处理 REQ-0009 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-23
Level: L
Related: ADR-0001, ADR-0002, ADR-0004, ADR-0005, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Testing/TestingStrategy.md
---

# REQ-0009 Debug 模块设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 承接 `AGENTS.md` 当前任务登记（“REQ-0009（Debug 模块设计与实现），级别 L（暂定，待启动阶段 1 需求卡）”）及负责人指令“启动任务REQ-0009（Debug 模块设计与实现）”。
>
> **关卡 1 补充确认（2026-12-23）**：
> 1. 任务级别确认为 **L 级**；
> 2. 调试绘制采用“上层提供 Line / Ray / AABB / Box / Sphere / Circle / Axes / Grid 等便捷接口，在 `Debug` 内部统一展开为线段列表快照供 `Renderer` 绘制”；
> 3. 调试信息输出仅聚焦“结构化调试信息输出至 `Core::Logger` / 格式化摘要”，不包含屏幕/世界调试文本条目收集缓冲；
> 4. 性能统计与计时采用推荐方案 (a)：`Debug` 内部允许使用 `std::chrono::steady_clock` 做轻量作用域计时（如 `MJQ_DEBUG_SCOPE`），同时由调用方显式传入帧 `deltaSeconds` 与模块 `GetStats()`，并提供可选测试时钟注入函数指针以支持确定性单测；
> 5. 1.0 `Debug` 模块确认为纯 C++20 + `Core` 自研实现，不引入任何第三方库。

## 2. 需求理解（AI 复述）

- **要解决的问题**：目前引擎已完成 Layer 0 `Core`（`ADR-0005`）与 Layer 1 `Platform`（`ADR-0006`）、`RHI`（`ADR-0007`），即将进入 Layer 2/3/4（`Resource`、`Scene`、`Renderer`、`Runtime`）的建设。上层 `Scene`、`Renderer` 与 `Runtime` 均依赖 Layer 2 `Debug` 模块提供统一的性能统计汇总、调试几何收集与调试信息输出能力，而目前仓库尚无 `Source/Debug/` 实现与 `Docs/Architecture/Modules/Debug.md` 规范。
- **背景**：
  - `Scope.md` 第 2 节规定 1.0 `Debug` 包含：**性能统计、调试绘制、调试信息输出；不包含调试界面**（第 4 节明确 1.0 不做 UI 框架及调试界面）。
  - `SystemArchitecture.md` / `ADR-0004` 定义 `Debug` 为 Layer 2 模块：
    - CMake 目标 `MJQDebug` / `MJQ::Debug`，**`PUBLIC` 仅依赖 `MJQ::Core`**，**不反向依赖 `Renderer`、`RHI`、`Platform`、`Resource`、`Scene` 或 `Runtime`**。
    - 持有显式 `DebugContext`（零隐式全局可变单例；仅注入 `Scene`、`Renderer`、`Runtime`）。
    - **帧内 5 阶段协同契约**：
      - 逻辑更新阶段：应用在 `OnUpdate(dt)` 或 `Scene` 向 `Debug` 提交调试图元；
      - 帧数据提取阶段：`Runtime` 从 `Debug` 收集缓冲提取只读快照（与逻辑写入隔离，为后续多线程渲染预留）；
      - 渲染录制阶段：`Renderer` 消费 `Debug` 几何快照完成实际绘制（`Debug` 本身只负责收集与生成快照，不触碰 `RHI`）；
      - 呈现与统计归档阶段：`Runtime` 收集各模块只读 `GetStats()` 写入 `Debug` 进行帧性能统计汇总。
  - `Core/Error.h`（`ADR-0005`）已预留 `Core::ErrorCode::DebugBase = 1024`（`1024..1279`）错误码段，并提供 `Core::Math`（`Vec3`、`Mat4`、`Aabb`、`Ray` 等）、`Core::Logger`、`Core::Allocator`、`Core::FormatBuffer` 与 `Core::Result<T>` 可直接复用。
- **目标**：明确并冻结跨模块边界清晰的 `MJQ::Debug` 公共 API 与零 `C4251` 动态库 ABI，完成显式 `DebugContext`、帧性能统计与历史汇总、CPU 侧调试几何/文本收集与快照提取、调试信息输出（桥接 `Core::Logger` 及只读查询视图），在静态/动态双模式下通过单元测试与 `ConsumerTest` 验证，交付 `Docs/Decisions/ADR-0008-DebugModule.md`、`Docs/Architecture/Modules/Debug.md` 及配套台账更新。

## 3. 范围

- **包含**：
  1. **显式 `DebugContext` 与生命周期管理**：
     - 无隐式全局可变状态或单例，支持显式初始化/销毁与可选注入 `Core::Logger*`、`Core::Allocator*`；
     - 复用 `Core::ErrorCode::DebugBase = 1024` 码段及 `Core::Result<T>`，所有公共 API 遵守 `noexcept` 与零 `C4251` 边界。
  2. **帧性能统计收集与汇总（Frame & Module Profiling Stats）**：
     - 帧周期边界（如 `BeginFrame(deltaSeconds)` / `EndFrame()`）、帧时间 / FPS / 滑动窗口统计；帧主耗时 `deltaSeconds` 由 `Runtime` 从 `Platform::FrameTimer` 读取后显式传入；
     - `Debug` 内部使用 C++20 标准库 `std::chrono::steady_clock` 支持轻量 CPU 作用域计时（`ScopedTimer` / `MJQ_DEBUG_SCOPE`），并在配置中支持注入可选自定义时钟函数指针以实现确定性单元测试；
     - 通用命名作用域/模块只读统计条目与计数/耗时记录（供 `Runtime` 汇总各模块 `GetStats()` 及应用记录轻量 CPU 计时/计数器），提供只读查询视图与固定长度历史环形记录。
  3. **调试几何收集与快照提取（Debug Draw Collection & Snapshot）**：
     - 在 CPU 侧收集常见 3D 调试图元（Line、Ray、AABB、Box、Sphere、Circle、Axes、Grid、Frustum 等），在 `Debug` 内部统一展开为线段顶点列表（Line-list），支持颜色、深度测试开关（深度测试 / 覆盖叠加分桶）及持续时间（单帧或有界寿命）；
     - 提供线程/帧阶段友好的只读几何快照提取接口，供 `Renderer` 消费绘制并按帧生命周期自动清理过期图元；`Debug` 自身零 `RHI`/`Renderer` 依赖。
  4. **调试信息输出（Debug Info Output）**：
     - 仅聚焦结构化调试信息输出：将帧性能与模块统计摘要格式化至 `Core::FormatBuffer` / ABI 安全字符缓冲，并支持直接输出至注入的 `Core::Logger*`，用于无 UI 情况下的控制台/文件诊断；不包含屏幕/世界调试文本条目收集缓冲。
  5. **CMake 目标、自动化测试与文档交付**：
     - 在 `Source/Debug/` 实现 `MJQDebug` / `MJQ::Debug`（静态库 / 动态 `OBJECT` 库合入 `MJQEngine.dll`），更新 `Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`（保持 `MJQ::Engine` 为唯一对外安装入口）；
     - 编写 `Tests/Debug/**` Catch2 单元测试（统计汇总精度、环形历史、图元收集与生命周期过期、快照提取与内存上限防护、错误处理与零全局状态隔离）及 `Tests/ConsumerTest` 最小消费验证；
     - 交付 `Docs/Decisions/ADR-0008-DebugModule.md`、`Docs/Architecture/Modules/Debug.md`，并更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/DebugModule/` 交付报告。
- **不包含**：
  1. 任何调试界面（ImGui 等可视化面板、窗口控件、鼠标交互调试菜单，见 `Scope.md` 第 4 节）。
  2. 实际 GPU 绘制、着色器、字体渲染器或 `RHI` 命令录制（调试几何的 GPU 绘制由后续 `Renderer` 模块消费 `Debug` 快照完成）。
  3. 屏幕/世界调试文本条目收集缓冲与字体光栅化/文本渲染（关卡 1 已确认 1.0 仅聚焦结构化 `Core::Logger` / 格式化摘要输出）。
  4. 外部第三方库或 Profiler 协议集成（如 Tracy/RenderDoc SDK；关卡 1 已确认 1.0 `Debug` 为纯 C++20 + `Core` 自研，不引入第三方库）。
  5. `Scene`/`Renderer`/`Runtime` 内部对 `Debug` 的具体接入调用代码（在各自模块需求中实现）。
- **是否在 `Scope.md` 范围内**：是。严格对应 `Scope.md` 第 2 节 1.0 `Debug`（性能统计、调试绘制、调试信息输出；不包含调试界面）及 `SystemArchitecture.md` 第 2 节模块职责边界。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0009-DebugModule.md`，完成现状实查、2～3 个成熟引擎横向对标（含借鉴点与不照搬边界）与候选方案公平对比，经异源独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0008-DebugModule.md`。
3. 在 `Source/Debug/` 实现 `MJQDebug` / `MJQ::Debug`，严守单向 DAG（`PUBLIC` 仅依赖 `MJQ::Core`，零依赖 `Platform`/`RHI`/`Resource`/`Scene`/`Renderer`/`Runtime`），零隐式全局可变单例，无任何第三方头文件或平台原生头文件泄漏。
4. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release/RelWithDebInfo 构型下零警告编译通过（零 MSVC `C4251`，遵守 E1 无异常/RTTI 契约，全部公共 API `noexcept`）。
5. 公共头文件（`Source/Debug/Include/MJQ/Debug/**`）100% 纯 ASCII、自包含，所有公共 API 具备符合 `CodingStandards.md` 第 6 节的英文 Doxygen 注释。
6. 静态与动态 Catch2 单元测试（`Tests/Debug/**`）及安装后 `ConsumerTest` 全部通过；`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过。
7. 交付 `Docs/Architecture/Modules/Debug.md`，同步更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/DebugModule/` 交付报告，并通过关卡 4 验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`、`ADR-0002`、`ADR-0004`、`ADR-0005` 全部硬性约束（单聚合 DLL、`MJQ::Engine` 唯一安装入口、E1 禁异常/RTTI、全 `noexcept`、零 `C4251`、无 `I` 前缀、复用 `Core::ErrorCode::DebugBase = 1024` 且不擅自改动 `Source/Core/`、复用 `Core::Math` 与 `Core::Logger`）。
  - 必须满足多线程渲染设计约束：逻辑阶段写入与帧提取快照分离，避免隐式全局可变状态，保证有界内存与单帧 O(N) 线性收集/清理开销（不产生无界内存增长）。
- **受影响的模块**：`Source/Debug/`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/`、`Docs/Architecture/Modules/Debug.md`、`Docs/Decisions/`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/`。
- **性能要求**：关闭调试收集或无调试图元提交时接近零开销；调试图元与统计收集支持预分配/容量上限控制，避免每帧高频小对象堆分配。
- **任务级别**：**L 级（已确认）**。理由：新增 Layer 2 运行时模块 `MJQ::Debug`、冻结供 `Scene`/`Renderer`/`Runtime` 依赖的公共 API/ABI 与帧快照契约，按 `AI/Workflow.md` 第 3 节强制升级规则须按 L 级执行完整四道关卡、异源模型交叉评审并转写 `ADR-0008`。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认维持 L 级**（完整四道关卡 + 异源模型交叉评审 + 转写 `ADR-0008`）。
2. **调试几何图元与展开职责边界**：**已确认**在 `Debug` 内部将 Line / Ray / AABB / Box / Sphere / Circle / Axes / Grid / Frustum 等便捷接口统一展开为线段列表（Line-list）快照供 `Renderer` 绘制。
3. **调试文本收集缓冲的取舍**：**已确认**仅聚焦“结构化调试信息输出至 `Core::Logger` / 格式化摘要”，1.0 不包含屏幕/世界调试文本条目收集缓冲。
4. **性能统计与 CPU 计时方式**：**已确认选择 (a)**，`Debug` 内部允许使用标准库单调时钟（`std::chrono::steady_clock`）做轻量作用域计时（如 `MJQ_DEBUG_SCOPE`），同时支持调用方显式传入帧 `deltaSeconds`、模块 `GetStats()` 及可选测试时钟注入函数指针。
5. **第三方库约束**：**已确认** 1.0 `Debug` 模块纯 C++20 + `Core` 自研实现，不引入任何第三方库。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-23
- **意见**：1. L 级；2. 是（Debug 内部展开为统一线段列表快照）；3. 仅聚焦“结构化调试信息输出至 Core::Logger / 格式化摘要”；4. 认可推荐方案 (a)（内置 `steady_clock` + 外部显式 `deltaSeconds` / 模块统计 + 可选测试时钟注入）；5. 认可纯 C++20 + `Core` 自研、不引入第三方库。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-22 | 初版 | 启动阶段 2 REQ-0009，起草需求卡并提交关卡 1 确认 |
| 2 | 2026-12-23 | 记录关卡 1 确认结论，锁定 L 级、统一线段列表展开、去除调试文本收集缓冲、采用内置单调时钟+可选测试时钟注入及零第三方库边界，状态设为 Confirmed | 负责人确认全部 5 项澄清问题，通过需求关卡 |

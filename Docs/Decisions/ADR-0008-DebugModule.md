---
ID: ADR-0008
Title: Debug 模块设计与公共 API 契约
Summary: 确定 MJQEngine Layer 2 Debug 模块的显式 DebugContext（Impl*）、双深度桶 16 字节 LineList 冻结快照、有界预分配性能统计与结构化 Logger 摘要方案（纯 C++20 零第三方库）
ReadWhen: 设计或实现 Debug 模块，以及上层 Scene/Renderer/Runtime 对接性能统计、调试绘制快照或摘要输出时
Status: Approved
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: PROP-0009, REQ-0009, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007
Supersedes:
SupersededBy:
---

# ADR-0008 Debug 模块设计与公共 API 契约

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 Layer 1 `RHI`（`ADR-0007`），现进入 Layer 2 `Debug` 模块的设计与实现，为后续 `Scene`、`Renderer` 与 `Runtime` 提供统一的帧性能统计汇总、CPU 侧调试几何收集快照与结构化调试信息输出。

在关卡 1 需求确认（`REQ-0009` v2）中，项目负责人已明确：
- 任务级别为 **L 级**；
- 调试绘制在 `Debug` 内部统一展开为线段列表（`LineList`）快照供 `Renderer` 绘制；
- 调试信息输出仅聚焦“结构化调试信息输出至 `Core::Logger` / 格式化摘要”，不包含屏幕/世界调试文本条目收集缓冲与 UI；
- `Debug` 内部允许使用 `std::chrono::steady_clock` 做轻量 CPU 作用域计时（`MJQ_DEBUG_SCOPE`），同时由调用方显式传入帧 `deltaSeconds` 与模块统计，并提供可选测试时钟注入函数指针；
- 1.0 `Debug` 模块为纯 C++20 + `Core` 自研实现，不引入任何第三方库。

## 2. 要解决的问题

1. 确立严守 `ADR-0004` 单向 DAG（仅 `PUBLIC` 依赖 `MJQ::Core`）、零隐式全局可变单例、零 `C4251` 与 E1 无异常/RTTI（全 `noexcept`）的 `MJQ::Debug` 公共 API/ABI。
2. 确立明确的帧生命周期状态机、逻辑写入与渲染/统计快照的指针有效期、1.0 线程归属契约与未来多线程升级路径。
3. 确立调试几何顶点布局、双深度分桶、定时图元衰减、原子整图元丢弃及 9 类常见几何体的展开规格。
4. 确立有界预分配性能统计、作用域栈平衡、时钟回退防护、定长可见 ASCII 过滤与结构化摘要输出契约。

## 3. 候选方案

详细设计与调研证据见 [PROP-0009](../../Work/Proposals/PROP-0009-DebugModule.md)（Version 2）：

- **方案 A**：拆分多个独立无上下文工具（`FrameStats` + `DebugDrawBuffer`）。
- **方案 B（采用）**：统一显式 `DebugContext`（`Impl*` PIMPL）+ 内部 `Stats`/`Draw`/`Summary` 职责分离 + 有界预分配与冻结帧快照。
- **方案 C**：互斥锁动态容器 + 延迟原始图元命令流（由 `Renderer` 展开）。

## 4. 方案对比

| 维度 | 方案 A（拆分无上下文） | 方案 B（采用：统一 `DebugContext` + 有界快照） | 方案 C（锁 + 无界延迟命令流） |
|---|---|---|---|
| 性能 | 中～高（无锁，但生命周期分散） | **高**（预分配、热路径零堆分配；最坏快照拷贝 `384 KiB`） | 低～中（锁开销、动态分配、`Renderer` 端展开） |
| 开发与维护成本 | 低～中（两套生命周期与配置入口） | **低～中**（单一边界，内部 4 个 `.cpp` 清晰拆分） | 高（跨模块命令协议与无界内存治理） |
| 架构与需求兼容性 | 中（偏离 `ADR-0004` `DebugContext` 约定） | **高**（完全匹配 `ADR-0004`/`ADR-0005`/`REQ-0009` v2） | 低（违背关卡 1 确认的统一线段展开边界） |
| 多线程渲染演进 | 一般 | **好**（1.0 明确单线程契约，可无 ABI 破坏升级至 N 缓冲环） | 一般（锁竞争不利于高并发录制） |

## 5. 决策

- **采用**：**方案 B**，核心契约冻结如下：
  1. **架构、错误码与零第三方依赖**：
     - 唯一宿主类 `MJQ::Debug::DebugContext`（仅含 `Impl* m_impl`，禁拷贝、可 `noexcept` 移动），纯 C++20 + `MJQ::Core` 实现，零第三方库。
     - `DebugError` 复用 `Core::ErrorCode::DebugBase = 1024`（`InvalidConfig = 1024`、`InvalidArgument = 1025`、`InvalidState = 1026`、`OutOfMemory = 1027`、`NotInitialized = 1028`，无 `Ok = 0`，对齐 `PlatformError`/`RhiError`），零修改 `Source/Core/`。
     - `MJQ_DEBUG_SCOPE(debugContextPtr, scopeName)` 作为 1.0 固定宏名保留在 `ScopedTimer.h` 中。
     - 默认容量（`120 / 256 / 512 / 32 / 8192 / 4096`）为可调经验值，**非 ABI 契约**。
  2. **调试几何顶点、分桶、原子丢弃与定时衰减**：
     - `DebugLineVertex` 为 16 字节紧凑 POD（`Core::Math::Vec3 position` + `std::uint32_t colorRgba8`），`static_assert` 锁定 `is_trivially_copyable`、`sizeof == 16`、`offsetof`（0 / 12）。
     - `colorRgba8` 采用小端内存序 `[R, G, B, A]`（对应 `RHI::Format::Rgba8Unorm`）；拓扑为 `LineList`（每 2 连续顶点一线段）；1.0 固定 1.0px 线宽。
     - 分为 `depthTested` 与 `overlay` 双深度桶，每桶内部**分离单帧数组与定时数组**（共享该桶线段配额）。
     - 定时图元采用**先显示后衰减**与**稳定前移压实（禁用 swap-remove）**；图元写入采用**整体原子写入/丢弃**（按线段数计入 `droppedLines`）。
     - 提供 9 类便捷绘制接口：`DrawLine`、`DrawRay`、`DrawAabb`、`DrawBox`（2 重载）、`DrawSphere`、`DrawCircle`、`DrawAxes`、`DrawGrid`、`DrawFrustum`（基于 `inverseViewProjection` + `Core::Math::ClipDepthMode`）。
  3. **有界性能统计、作用域计时与状态机**：
     - `frameIndex` 初始为 `0`，首次 `BeginFrame()` 递增为 `1`；状态机严格区分 `Uninitialized/MovedFrom`、`Idle`、`InFrame`；允许在 `ExtractDrawSnapshot()` 之后、`EndFrame()` 之前调用 `Record*` 与 `BeginScope/EndScope`（对齐 `ADR-0004` 帧内第 5 阶段）。
     - `maxDeltaSeconds` 默认 `0.25` 钳制异常帧时间；默认使用 `std::chrono::steady_clock`，支持注入可选 `DebugClockFn`；时钟回退钳制为 `0.0` 并递增 `clockRollbackCount`。
     - `DebugFrameStatsSummary` 包含 `last/average/min/max/fps/historyCount` 及 `dropped*`/`unclosedScopeCount`/`clockRollbackCount`（不包含 P95）。
     - 作用域溢出通过 `ignoredScopeDepth` 保持父子栈平衡；定长 `char[]` 仅保留可见 ASCII（`[0x20, 0x7E]`，其余替换为 `'?'`）并保证 `'\0'` 结尾；同名指标 O(1) 追加。
  4. **快照有效期与 1.0 线程契约**：
     - 1.0 中 `DebugContext` **非线程安全**，仅限逻辑/主线程调用。
     - `DebugDrawSnapshot` 指针有效至下次 `ExtractDrawSnapshot()`、`Reset()` 或销毁；`DebugStatsSnapshot` 指针由独立归档缓冲支撑，有效至下次 `EndFrame()`、`Reset()` 或销毁。
  5. **摘要输出、开关与文档同步**：
     - 提供 `SetEnabled`/`SetDrawEnabled`/`SetStatsEnabled` 及对应 getter。
     - `FormatSummary(char*, std::size_t)` 返回写入字节数（不含 `'\0'`），溢按 `Core::FormatBuffer` 语义附加 `"..."`；提供头文件内联 `Core::FormatBuffer<Capacity>` 重载。
     - `LogSummary(Core::LogLevel, std::string_view)` 通过 `Core::FormatBuffer<1024U>` + `Core::Logger::LogMessage` 输出，绝不将用户名称作为 `{}` 格式串二次解析。
     - 同步将 `Docs/Architecture/SystemArchitecture.md` 第 64 行“调试线框/文本收集缓冲”修订为“调试线框收集缓冲与结构化摘要输出”。
- **理由**：方案 B 唯一完整满足 `ADR-0004`、`ADR-0005`、`REQ-0009` v2 与全部跨模块 ABI 约束，以约 `1.29 MiB` 的确定性预分配内存换取热路径零堆分配、稳定快照契约与简洁可测的公共 API。

## 6. 后果

- **带来的约束**：
  - `MJQDebug` 严禁依赖 `Platform`、`RHI`、`Resource`、`Scene`、`Renderer` 或 `Runtime`，公共头文件严禁包含平台原生头或第三方头，保持 100% 纯 ASCII、自包含与全 `noexcept`。
  - 传入 `DebugConfig` 的非拥有 `allocator`/`logger` 指针生命周期必须长于 `DebugContext`。
  - 未来若引入宽线渲染，应通过新增图元类型/通道扩展，不得破坏 `DebugLineVertex`（16B POD）布局。
- **风险**：
  - 固定容量下极端调试绘制会导致整个图元被原子丢弃（通过 `droppedLines` 显式暴露，应用可调大 `DebugConfig`）。
  - 1.0 快照为单份冻结缓冲，严禁跨线程并发调用 `DebugContext` 与读取快照指针。
- **以后可能需要重新评估的条件**：
  - 启动多线程渲染（需将单份冻结快照升级为 N 缓冲快照环或由 `Runtime` 深拷进 `RenderSceneView`）。
  - 1.0 之后明确需要接入 Tracy 等外部 Profiler 或屏幕调试文本渲染。

## 7. 交叉评审意见摘要

- **评审模型**：Claude Sonnet 5.5（独立只读交叉评审，`2026-12-23`）
- **总体结论**：**修改后批准**。
- **处理情况**：共提出 7 项必须修改（R01–R07）、9 项建议修改（R08–R16）及 4 项备注（N1–N4），已全部在 `PROP-0009` v2 中逐条采纳并闭环（见 `PROP-0009` 第 8 节）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-23
- **取代的 ADR**：无

---
Title: Debug 模块开发报告
Summary: REQ-0009（MJQ::Debug Layer 2 模块）实际完成内容、改动清单、偏差说明、两轮独立代码审查闭环记录及文档影响评估
ReadWhen: 验收 Debug 模块时；追溯 REQ-0009 实施过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0009, PROP-0009, ADR-0008
---

# Debug 模块开发报告

## 1. 完成情况

| 验收标准（`REQ-0009` v2） | 结果 | 证据 |
|---|---|---|
| 1. 需求卡经负责人确认，通过关卡 1 | 满足 | `Work/Requests/REQ-0009-DebugModule.md`（v2，`Status: Confirmed`，2026-12-23） |
| 2. 方案经异源交叉评审与负责人批准，并转写 `ADR-0008` | 满足 | `Work/Proposals/PROP-0009-DebugModule.md`（v2，`Status: Approved`，Claude Sonnet 5.5 交叉评审 R01–R16 全闭环）与 `Docs/Decisions/ADR-0008-DebugModule.md`（`Approved`） |
| 3. `Source/Debug/` 实现全部已批准能力，严守单向 DAG、零隐式全局可变单例、零第三方/平台头泄漏 | 满足 | `MJQDebug` / `MJQ::Debug` 仅 `PUBLIC` 依赖 `MJQCore`；无第三方库；`Source/Debug/Include/**` 字节扫描 100% 纯 ASCII（`ASCII_OK`） |
| 4. 静态与动态全构型零警告编译（零 `C4251`、遵守 E1、全 `noexcept`） | 满足 | `windows-msvc` 与 `windows-msvc-shared` 的 `Debug`、`Release`、`RelWithDebInfo` 共 6 组构型构建全通过（退出码 `0`）；`CheckCode.py` E1 词法扫描与 `clang-tidy` OK |
| 5. 公共头文件 100% 纯 ASCII、自包含、英文 Doxygen 注释 | 满足 | 7 个公共头文件字节扫描 `ASCII_OK`；`clang-format` 与 `clang-tidy` 全通过 |
| 6. 静态与动态 Catch2 单测、`ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全通过 | 满足 | 详见 `AutomatedTestReport.md`（6 组构型 `D01`–`D16` 全通过，静态/动态 `ConsumerTest OK`，`CheckCode`、`CheckDocs`、`GenerateDocIndex` 退出码均为 `0`） |
| 7. 交付 `Docs/Architecture/Modules/Debug.md`，同步更新台账与交付报告并通过关卡 4 验收 | 满足 | `Docs/Architecture/Modules/Debug.md`（`Approved`）、`FeatureCapabilities.md`、`Glossary.md`、`AGENTS.md` 与本交付包已同步更新 |

## 2. 改动内容

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Debug/Include/MJQ/Debug/Debug.h` | `Debug` 模块聚合头文件 |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugError.h` | `DebugError`（`1024..1028`，复用 `Core::ErrorCode::DebugBase`）及转换函数 |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugTypes.h` | `DebugClockFn` 与 `DebugConfig`（默认容量与零容量退化约定） |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugDrawTypes.h` | `PackColorRgba8`（小端 `[R,G,B,A]`）、`DebugDrawOptions`、`DebugLineVertex`（16B POD + `static_assert`）、`DebugDrawSnapshot` |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugStatsTypes.h` | `DebugMetricKind`、`DebugMetricSample`、`DebugScopeSample`、`DebugFrameSample`、`DebugFrameStatsSummary`、`DebugStatsSnapshot` |
| 新增 | `Source/Debug/Include/MJQ/Debug/ScopedTimer.h` | `ScopedTimer` RAII 计时器与 `MJQ_DEBUG_SCOPE` 宏 |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugContext.h` | `DebugContext`（`Impl*` PIMPL）完整公共 API |
| 新增 | `Source/Debug/Src/DebugInternal.h` | 内部 `DebugContext::Impl`、桶/分配记录与辅助函数声明 |
| 新增 | `Source/Debug/Src/DebugError.cpp` | `DebugErrorToString` 与 `MakeDebugError` |
| 新增 | `Source/Debug/Src/DebugContext.cpp` | 生命周期、溢出校验、分配回滚、帧状态机、三级开关、摘要格式化与 `LogSummary` |
| 新增 | `Source/Debug/Src/DebugStats.cpp` | 帧历史环形缓冲、作用域嵌套与溢出栈平衡、时钟回退防护、指标追加与可见 ASCII 过滤 |
| 新增 | `Source/Debug/Src/DebugDraw.cpp` | 双深度桶、单帧/定时分离、稳定前移压实、先显示后衰减、原子整图元丢弃、9 类图元展开与冻结快照 |
| 新增 | `Tests/Debug/DebugLifecycleAndOutputTests.cpp` | `D01`–`D05`、`D09`、`D16` 单元测试 |
| 新增 | `Tests/Debug/DebugStatsTests.cpp` | `D06`–`D08` 单元测试 |
| 新增 | `Tests/Debug/DebugDrawTests.cpp` | `D10`–`D15` 单元测试 |
| 修改 | `Source/CMakeLists.txt` | 接入 `MJQDebug` / `MJQ::Debug`（静态 `STATIC` / 动态 `OBJECT` 聚合进 `MJQEngine.dll`，`PUBLIC` 仅依赖 `MJQCore`） |
| 修改 | `CMake/PackageConfig.cmake` | 静态导出追加 `MJQDebug`；安装 `Source/Debug/Include/` |
| 修改 | `Tests/CMakeLists.txt` | 新增 `MJQDebugTests` 与 `catch_discover_tests` |
| 修改 | `Tests/ConsumerTest/Main.cpp` | 新增 `<MJQ/Debug/Debug.h>` 最小消费验证（创建、画线、提取快照、结束帧） |
| 新增 | `Docs/Decisions/ADR-0008-DebugModule.md` | 正式架构决策记录（`Approved`） |
| 新增 | `Docs/Architecture/Modules/Debug.md` | 模块架构与 API 说明（`Draft`，待验收转 `Approved`） |
| 修改 | `Docs/Architecture/SystemArchitecture.md` | 第 64 行同步 `Debug` 职责描述（去掉“文本收集缓冲”） |
| 修改 | `AGENTS.md` | 更新“当前任务”与自动生成文档索引 |
| 新增 | `Work/Requests/REQ-0009-DebugModule.md`、`Work/Proposals/PROP-0009-DebugModule.md`、`Work/Tasks/DebugModule/*` | 需求卡、方案及实施/任务/测试计划 |

## 3. 与方案的偏差

无实质性偏差（未改变公共 API/ABI、接口语义、模块职责/依赖或验收标准）。

**内部非实质实现细节**：
- 内部抽取 `Source/Debug/Src/DebugInternal.h` 集中放置 `DebugContext::Impl` 与 `DebugDrawBucket` 等内部结构声明，提升可读性。
- `DebugContext.cpp` 内使用私有 `SummaryWriter` 适配器承接运行时任意 `outCapacity` 缓冲并复刻 `Core::FormatBuffer` 截断与 `"..."` 语义；经 R02/R05 整改后，`LogSummary` 直接复用 `FormatSummary(Core::FormatBuffer<1024U>&)`，消除双份栈缓冲。

## 4. 独立代码审查记录

- **审查方式**：异源模型交叉审查（编码实现：Grok；独立只读代码审查：Gemini Carbon / 第 1 轮，Gemini Neon / 第 2 轮复审；共 2 轮闭环）
- **审查基准与范围**：`REQ-0009` v2、`PROP-0009` v2、`ADR-0008`、`ImplementationPlan.md`、`TestPlan.md` 及全部 `Source/Debug/**`、`Tests/Debug/**`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp`、`Docs/Architecture/Modules/Debug.md`
- **审查结论**：**修改后通过**（第 1 轮结论：不通过；第 2 轮复审确认 R01–R05 全部闭合且复测通过，七维度未发现新阻断问题）
- **问题与整改记录**：

| 编号 | 维度 | 严重程度 | 问题摘要 | 处理结果 |
|---|---|---|---|---|
| R01 | 1.需求与功能正确性 | 必须修改 | 其余 8 类 `Draw*` 及 `TrySubmitLines` 漏检 `durationSeconds` 有限性（`+Inf` 永久泄漏线段），且展开后顶点未统一校验有限性 | **已修复并复验**：`TrySubmitLines` 入口统一校验 `IsFiniteFloat(durationSeconds)` 与 `AreFiniteVertices`；`D10` 补充 `+Inf`/`NaN` 时长、大数值 `DrawGrid`/`DrawSphere` 溢出与跨帧零泄漏测试 |
| R02 | 1.需求与功能正确性 / 7.测试质量 | 必须修改 | `FormatSummary(Core::FormatBuffer<Capacity>&)` 截断后 `written == Capacity - 1`，导致 `outBuffer.IsTruncated()` 恒为 `false` | **已修复并复验**：改为 `char temp[Capacity + 1U]{}` + `FormatSummary(temp, Capacity + 1U)`；`D16` 新增 `FormatBuffer<8U>` 断言 `View() == "fram..."` 且 `IsTruncated() == true` |
| R03 | 6.可维护性 / 1.边界鲁棒性 | 建议修改 | 帧内作用域开启期间动态切换 `SetEnabled`/`SetStatsEnabled` 会导致作用域栈失衡 | **已采纳并复验**：关闭采集时若存在活跃/忽略作用域则递增 `ignoredScopeDepth`，`EndScope` 在 `InFrame` 下始终弹栈；`D07` 补测 3 组动态切换场景 |
| R04 | 1.需求与功能正确性 / 6.可维护性 | 建议修改 | `DrawBox(center, halfExtents, rotation)` 未校验零四元数与归一化 | **已采纳并复验**：校验模长平方有限且 `>= kEpsilon * kEpsilon`，经 `Core::Math::Normalize` 后旋转；`D10` 补测零四元数忽略与 `Quat{0,0,0,2}` 一致性 |
| R05 | 6.可维护性 | 建议修改 | `Debug.md` L136 多余孤立 `\|`；`LogSummary` 双份 1 KiB 栈缓冲 | **已采纳并复验**：删除多余 `\|`；`LogSummary` 改为单份 `Core::FormatBuffer<1024U>` 直接调用 `FormatSummary(buffer)` |
| R06 | 6.可维护性 | 仅供参考 | `MJQEngine SHARED` 同时写了 `$<TARGET_OBJECTS:MJQDebug>` 与 `target_link_libraries`（仿照 `MJQRHI`，CMake 自动去重） | 保留现状，后续统一清理模块 CMake 样板时处理 |

## 5. 文档影响评估

- **结论**：需要更新以下文档
- **已更新**：
  - `Docs/Decisions/ADR-0008-DebugModule.md`（`Approved`）
  - `Docs/Architecture/SystemArchitecture.md`（第 64 行同步 `Debug` 职责描述）
  - `Docs/Architecture/Modules/Debug.md`（`Approved`，已按 R05 修正尾行）
  - `Docs/Project/FeatureCapabilities.md`（将 `Debug` 更新为“已实现”）
  - `Docs/Project/Glossary.md`（补齐 `DebugContext`、`DebugDrawSnapshot` / `DebugStatsSnapshot`）
  - `AGENTS.md`（更新当前阶段、当前任务为 `REQ-0010` 及自动索引）
- **无需更新的理由**：不涉及 `Core` / `Platform` / `RHI` 既有模块文档变更。

## 6. 遗留问题

无（无未解决缺陷，无需记入 `Docs/Project/TechDebt.md`）。

## 7. 其他交付物

- 自动测试报告：[AutomatedTestReport.md](AutomatedTestReport.md)
- 人工测试说明：不适用（纯 CPU 基础设施，无 UI / GPU 行为）
- 截图：不适用
- 性能报告：不适用（热路径零堆分配已由 `D02` 验证）

## 验收结论（负责人）

- **结论**：通过
- **日期**：2026-12-23
- **意见**：验收通过，同步更新台账并授予 L3 权限将 `REQ-0009` 与流程优化文档一并提交推送；下一需求为 `REQ-0010`（Resource 模块设计与实现）。

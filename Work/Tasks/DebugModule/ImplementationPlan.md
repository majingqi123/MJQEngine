---
Title: Debug 模块实施计划
Summary: 按 ADR-0008 与 PROP-0009 v2 分 7 个任务实施 MJQ::Debug 模块、CMake 聚合、Catch2 单测与文档交付
ReadWhen: 实施 Debug 模块时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0009, PROP-0009, ADR-0008
---

# Debug 模块实施计划

## 1. 依据

- **需求**：`REQ-0009`（版本 2，Confirmed）
- **方案**：`PROP-0009`（版本 2，Approved）
- **决策**：`ADR-0008`（Approved）
- **授权**：权限等级 L2（不含 Git 提交与推送）；允许修改的范围见第 3 节。

## 2. 实施步骤

按顺序推进（具体任务明细见 `TaskList.md`）：

1. **T01 公共头文件与错误码定义**：编写 `Source/Debug/Include/MJQ/Debug/` 下 7 个 100% 纯 ASCII、自包含、全 Doxygen 注释的公共头文件。
2. **T02 `DebugError`、`DebugContext` 与 `DebugStats` 实现**：实现错误码字符串映射、`DebugContext` 生命周期（预分配失败逆序回滚）、状态机、三级开关、帧历史环形缓冲、作用域栈平衡、指标追加、时钟回退防护、`FormatSummary` 与 `LogSummary`（走 `Logger::LogMessage`）。
3. **T03 `DebugDraw` 实现**：实现双深度桶（`depthTested` / `overlay`）、单帧/定时分离存储、稳定前移压实（禁用 swap-remove）、先显示后衰减、原子整图元丢弃、9 类图元展开及冻结快照提取。
4. **T04 CMake 构建与 `PackageConfig` 接入**：沿用 `Source/CMakeLists.txt` 统一文件列表模式新增 `MJQDebug` / `MJQ::Debug`（静态 `STATIC` / 动态 `OBJECT` 聚合进 `MJQEngine.dll`，`PUBLIC` 仅依赖 `MJQCore`），更新 `CMake/PackageConfig.cmake` 导出与安装头文件。
5. **T05 Catch2 单元测试与 `ConsumerTest` 验证**：按 `TestPlan.md` 编写 `Tests/Debug/` 确定性单元测试并更新 `Tests/CMakeLists.txt`；按需在 `Tests/ConsumerTest/` 补充 `<MJQ/Debug/Debug.h>` 最小消费验证。
6. **T06 构建、测试与静态检查门禁**：执行 `windows-msvc` 与 `windows-msvc-shared` 全构型构建、`ctest`、安装与 `ConsumerTest`、`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check`。
7. **T07 架构文档与交付准备**：编写 `Docs/Architecture/Modules/Debug.md`（若实施期由 Grok 暂停于独立审查前，则在审查闭环后补齐或随验收同步更新 `FeatureCapabilities.md`、`Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/DebugModule/`）。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugError.h` | 错误码（`1024..1028`）与转换工具 |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugTypes.h` | `DebugClockFn`、`DebugConfig` |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugDrawTypes.h` | `PackColorRgba8`、`DebugDrawOptions`、`DebugLineVertex`、`DebugDrawSnapshot` |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugStatsTypes.h` | 统计/作用域/帧样本/汇总/快照 POD |
| 新增 | `Source/Debug/Include/MJQ/Debug/ScopedTimer.h` | `ScopedTimer` 与 `MJQ_DEBUG_SCOPE` 宏 |
| 新增 | `Source/Debug/Include/MJQ/Debug/DebugContext.h` | `DebugContext`（`Impl*`）完整公共 API |
| 新增 | `Source/Debug/Include/MJQ/Debug/Debug.h` | 模块全量聚合头 |
| 新增 | `Source/Debug/Src/DebugError.cpp` | 错误码字符串映射 |
| 新增 | `Source/Debug/Src/DebugContext.cpp` | 生命周期、帧状态机、开关、摘要与日志输出 |
| 新增 | `Source/Debug/Src/DebugStats.cpp` | 帧历史环形缓冲、作用域计时与指标收集 |
| 新增 | `Source/Debug/Src/DebugDraw.cpp` | 双深度桶、定时衰减、9 类图元展开与冻结快照 |
| 修改 | `Source/CMakeLists.txt` | 新增 `MJQDebug` / `MJQ::Debug`（静态+动态聚合） |
| 修改 | `CMake/PackageConfig.cmake` | 静态导出追加 `MJQDebug`，安装 `Source/Debug/Include/` |
| 修改 | `Tests/CMakeLists.txt` | 新增 `MJQDebugTests` 与 `catch_discover_tests` |
| 新增 | `Tests/Debug/DebugLifecycleAndOutputTests.cpp` | 生命周期、移动安全、分配器失败回滚、开关、状态机、摘要与日志测试 |
| 新增 | `Tests/Debug/DebugStatsTests.cpp` | 时钟注入、回退、作用域嵌套与溢出平衡、指标与环形历史测试 |
| 新增 | `Tests/Debug/DebugDrawTests.cpp` | 9 类图元、三模式 `Frustum`、小端颜色、定时衰减、原子丢弃与冻结快照测试 |
| 修改（按需） | `Tests/ConsumerTest/CMakeLists.txt`、`Tests/ConsumerTest/main.cpp` | 最小 `<MJQ/Debug/Debug.h>` 消费验证 |
| 修改 | `Work/Tasks/DebugModule/TaskList.md` | 实时更新任务状态 |
| 新增（T07/交付） | `Docs/Architecture/Modules/Debug.md`、`Work/Deliveries/DebugModule/*` | 模块架构说明与交付报告 |

严禁修改 `Source/Core/`、`Source/Platform/`、`Source/RHI/` 或 `ThirdParty/`；不在此表中的文件不得擅自修改，确需修改时须先停下来说明原因。

## 4. 接口变化

新增 Layer 2 模块 `MJQ::Debug` 全部公共 API（详见 `PROP-0009` v2 第 6.2–6.5 节与 `ADR-0008`）；零修改既有模块公共 API。

## 5. 测试

100% 纯 CPU 确定性测试（无 GPU 依赖），详见 [TestPlan.md](TestPlan.md)。

## 6. 风险与回退

- **风险**：预分配乘积溢出或 `Core::Allocator` 返回 `nullptr` 造成半成品泄漏。**应对**：使用 `std::size_t` 溢出检查，在 `Create()` 内集中清理回滚，并编写失败注入单测验证分配/释放次数严格相等。
- **风险**：`clang-tidy` 对 `Debug` 命名、`enum class` 或 C 风格缓冲操作告警。**应对**：遵循 `CodingStandards.md` / `NamingConventions.md`，运行 `Scripts/CheckCode.py --all` 零告警清零。
- **回退**：所有改动均隔离在新增目录与少量 CMake 列表条目内，如需回退可按文件清单精确撤回。

## 7. 文档影响预估

- 已随关卡 2 完成：`Docs/Decisions/ADR-0008-DebugModule.md`、`Docs/Architecture/SystemArchitecture.md`（L64 措辞同步）、`AGENTS.md`（当前任务）。
- 待交付/验收阶段完成：`Docs/Architecture/Modules/Debug.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Work/Deliveries/DebugModule/` 交付报告、`AGENTS.md` 当前任务更新。

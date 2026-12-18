---
Title: Core 模块 实施计划
Summary: 按 PROP-0006 v4 与 ADR-0005 分步实施 Layer 0 Core 模块、双模式构建测试、代码与架构审查及文档交付
ReadWhen: 实施 Core 模块时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Related: REQ-0006, PROP-0006, ADR-0005
---

# Core 模块 实施计划

## 1. 依据

- **需求**：`REQ-0006`（版本 2，Confirmed）
- **方案**：`PROP-0006`（版本 4，Approved）与 `ADR-0005`（Approved）
- **授权**：2026-12-18 负责人已批准并授予权限等级 **L2 开发**；允许修改的范围严格限于第 3 节清单。

## 2. 实施步骤

按顺序列出主要步骤，具体拆分、依赖与验收标准见 `Work/Tasks/CoreModule/TaskList.md`：

1. **基础契约与占位整合（T01）**：实现 `Types.h`、`BuildInfo.h`/`.cpp`（整合替换 `EngineInfo.h`/`.cpp`）、`NativeWindowHandle.h`、`Handle.h`、`Error.h`/`.cpp`、`Result.h`，并在 `Source/CMakeLists.txt` 中从 `MJQCore` 卸下 `MJQPlatformOptions`。
2. **自研 3D 数学库（T02）**：实现 `Math/MathCommon.h`、`Math/Vector.h`、`Math/Matrix.h`、`Math/Quaternion.h`、`Math/Geometry.h`（及对应 `.cpp` 如需），严格落实 Unity 风格左手列主序系数、`TryInverse`、`LookAt` 退化保护与 `ClipDepthMode`。
3. **轻量内存分配器（T03）**：实现 `Memory.h` 与 `Memory.cpp`（`Allocator`、`SystemAllocator`、`LinearAllocator`、`PoolAllocator`），保证无异常分配与齐备的所有权/对齐/成对释放契约。
4. **断言、格式化与显式注入日志（T04）**：实现 `Assert.h`/`.cpp`、`Format.h`、`Log.h`/`.cpp`（`Logger` `Impl*` + `std::atomic_flag` 自旋锁快照 + 锁外写、`ConsoleLogSink`、`FormatBuffer`）。
5. **测试适配、双模式构建与验证（T05）**：同步更新 `Tests/SmokeTests.cpp`、`Tests/ConsumerTest/Main.cpp`、`Examples/MinimalApp/Main.cpp`，编写 `Tests/Core/**` 单元测试，完成静态与动态（`MJQ_BUILD_SHARED=ON`）Debug/Release 编译、CTest 与 `ConsumerTest` 安装端到端验证。
6. **静态分析、独立代码审查与文档交付（T06–T07）**：通过 `Scripts/CheckCode.py --all` 全部检查；交由独立审查会话按 `AI/Roles/Reviewer.md` 审查代码；交付 `Docs/Architecture/Modules/Core.md`，更新 `FeatureCapabilities.md`、`Glossary.md`、`CodingStandards.md` §6 示例、`AGENTS.md` 与 `Work/Deliveries/CoreModule/` 交付报告，提交关卡 4 验收。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Core/Include/MJQ/Core/*.h`、`Source/Core/Include/MJQ/Core/Math/*.h` | `Core` 全部正式公共头文件（纯 ASCII、自包含） |
| 新增 | `Source/Core/Src/*.cpp`、`Source/Core/Src/Math/*.cpp`（按需） | `Core` 模块实现文件 |
| 新增 | `Tests/Core/*.cpp` | `Core` 各子系统 Catch2 单元测试 |
| 新增 | `Docs/Architecture/Modules/Core.md` | `Core` 模块架构与 API 说明文档 |
| 新增 | `Work/Deliveries/CoreModule/DevelopmentReport.md`、`AutomatedTestReport.md` | 阶段 5 交付报告与测试报告 |
| 修改 | `Source/CMakeLists.txt` | 更新 `MJQCore` 文件列表并卸下 `MJQPlatformOptions` |
| 修改 | `Tests/CMakeLists.txt`、`Tests/SmokeTests.cpp`、`Tests/ConsumerTest/Main.cpp` | 接入新单测并切换为 `<MJQ/Core/BuildInfo.h>` |
| 修改 | `Examples/MinimalApp/Main.cpp` | 切换为 `<MJQ/Core/BuildInfo.h>` |
| 修改 | `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md` | 同步 `Core` 已实现能力与新增术语 |
| 修改 | `Docs/Standards/CodingStandards.md` | 仅更新 §6 Doxygen 示例中的 `GetEngineBuildInfo`（已于关卡 2 获准） |
| 修改 | `AGENTS.md`、`Work/Tasks/CoreModule/TaskList.md` | 更新任务进度与文档索引 |
| 删除 | `Source/Core/Include/MJQ/Core/EngineInfo.h`、`Source/Core/Src/EngineInfo.cpp` | 由 `BuildInfo.h`/`.cpp` 整合替换 |

不在此表中的文件不得修改；确需修改时，先停下来说明原因。

## 4. 接口变化

- 新增 `MJQ::Core` 与 `MJQ::Core::Math` 全部正式公共 API（`BuildInfo`、`Types`、`Error`/`Result`、`Assert`、`Format`/`Log`、`Memory`、`Handle`、`NativeWindowHandle`、`MathCommon`/`Vector`/`Matrix`/`Quaternion`/`Geometry`）。
- 移除阶段 1 占位文件 `EngineInfo.h`/`.cpp`，以 `BuildInfo.h`/`.cpp` 整合替换（保留 `BuildInfo` 5 个核心字段与 `GetEngineName()` 返回 `"MJQEngine"`）。

## 5. 测试

静态与动态（`MJQ_BUILD_SHARED=ON`）双模式构建、Catch2 单元测试、`ConsumerTest` 安装端到端验证及 `CheckCode.py` / `CheckDocs.py` 全量检查，详细用例见 `Work/Tasks/CoreModule/TestPlan.md`。

## 6. 风险与回退

- **风险**：`Logger` 或 `Result<T>` 在 `clang-tidy` 下触发 `bugprone-exception-escape` 或 `C4251` 告警；数学矩阵公式符号/索引误差。
- **应对与回退**：按 `ADR-0005` 采用 `std::atomic_flag`、`std::nothrow` 与显式 `concept` 约束，并用数字验收点覆盖单测；若某子系统出现阻塞性问题且 3 次自动修复失败，立即按 `AI/Workflow.md` §7.2 停止并输出 `FailureReport.md`。

## 7. 文档影响预估

- 需新增 `Docs/Architecture/Modules/Core.md`；
- 需更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Standards/CodingStandards.md`（§6 示例）、`AGENTS.md`（进度与文档索引）。

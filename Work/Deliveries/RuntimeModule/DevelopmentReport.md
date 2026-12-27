---
Title: Runtime 模块开发报告
Summary: 记录 REQ-0013 Runtime 模块实际完成内容、改动清单、与方案的一致性、两轮独立代码审查记录及文档影响评估
ReadWhen: 验收 REQ-0013 Runtime 模块或追溯其实施与审查过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0013, PROP-0013, ADR-0012, AutomatedTestReport.md, ManualTestGuide.md
---

# Runtime 模块开发报告

## 1. 完成情况概述

- **对应需求**：[REQ-0013](../../Requests/REQ-0013-RuntimeModule.md)（Version 2，Confirmed，L 级）
- **批准方案与 ADR**：[PROP-0013](../../Proposals/PROP-0013-RuntimeModule.md)（Version 3，Approved）、[ADR-0012](../../../Docs/Decisions/ADR-0012-RuntimeModule.md)（Approved）
- **完成内容**：
  1. 在 `Source/Runtime/` 实现 Layer 4 `MJQRuntime` / `MJQ::Runtime` 及全引擎聚合头 `<MJQ/Engine.h>`（纯 C++20 零新增第三方库，零修改 `Source/Core`～`Source/Renderer`）。
  2. 完成不透明 `EngineContext`（仅含 `Impl*`，零 `C4251`）、方式 A `Application`（3 个 `noexcept` 回调）、`Runtime::Run`（防重入、严格校验、8 步初始化与失败逆序回滚、5 阶段主循环、最小化 `{0, 0}` 仍走 `RenderFrame` + `FlushRetired`、严格逆序销毁）及稳态零堆分配 `SceneFrameExtractor`。
  3. 接入 `Source/CMakeLists.txt`（静态与单聚合动态库 `MJQEngine.dll`）与 `CMake/PackageConfig.cmake`（头文件导出与安装）。
  4. 新增轻量示例 `Examples/SkyboxApp`（纯色天空盒背景、调试网格与坐标轴、ESC 退出），新增 `Tests/Runtime/{RuntimeCpuTests, RuntimeLifecycleTests}.cpp`（含真实 Win32 最小化帧验证与 `Cubemap` 6 面天空盒加载链路），更新 `Tests/ConsumerTest/Main.cpp` 消费 `<MJQ/Engine.h>`。

## 2. 改动文件清单

- **新增**：
  - `Source/Runtime/Include/MJQ/Engine.h`
  - `Source/Runtime/Include/MJQ/Runtime/{Runtime.h, RuntimeError.h, RuntimeTypes.h, EngineContext.h, Application.h}`
  - `Source/Runtime/Src/{RuntimeInternal.h, RuntimeError.cpp, SceneFrameExtractor.cpp, EngineContext.cpp, Runtime.cpp}`
  - `Examples/SkyboxApp/Main.cpp`
  - `Tests/Runtime/{RuntimeCpuTests.cpp, RuntimeLifecycleTests.cpp}`
  - `Docs/Decisions/ADR-0012-RuntimeModule.md`
  - `Docs/Architecture/Modules/Runtime.md`（当前 `Draft`，待验收后置 `Approved`）
  - `Work/Tasks/RuntimeModule/{ImplementationPlan.md, TaskList.md}`
  - `Work/Deliveries/RuntimeModule/{DevelopmentReport.md, AutomatedTestReport.md, ManualTestGuide.md}`
- **修改**：
  - `Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`
  - `Examples/CMakeLists.txt`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp`
  - `AGENTS.md`（文档索引自动更新）、`Work/Requests/REQ-0013-RuntimeModule.md`、`Work/Proposals/PROP-0013-RuntimeModule.md`
- **零修改红线确认**：`Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Renderer/` 均零修改。

## 3. 与已批准方案的偏差

无实质性偏离。仅存在以下非实质工程实现细节调整：
1. `Examples/SkyboxApp/Main.cpp` 复用 `MJQ::Platform::FileSystem::Exists` 替代 `<filesystem>`，避免 `main()` 触发 `clang-tidy` 的 `bugprone-exception-escape` 告警。
2. `Tests/Runtime/RuntimeLifecycleTests.cpp` 为 Win32 `ShowWindow` 引入 `<windows.h>` 后显式 `#undef LoadImage`，防止与 `ResourceManager::LoadImage` 宏冲突。
3. 阶段 1 `ConsumeFramebufferResize` 若出现单轴零尺寸则归一为 `{0, 0}` 传入 `ResizeSwapChain`（独立审查 C01 修复）。

## 4. 独立代码审查与整改记录

- **审查方式**：独立只读代码审查会话（Gemini），按 `AI/Roles/Reviewer.md` 七维度标准执行，使用临时中转文件 `Work/Tasks/RuntimeModule/.CodeReview-RuntimeModule.md`（审查闭环后已删除）。
- **第 1 轮（2026-12-27）**：结论 **不通过**（2 项必须修改 C01–C02，2 项建议修改 C03–C04，1 项仅供参考 C05）。
  - **C01（必须修改）**：最小化/单轴零尺寸帧传入 `RenderFrame` 的目标尺寸未归零 → 已修复：`Runtime.cpp` 单轴零尺寸归一为 `{0, 0}`，且 `!impl->headless && isMinimized` 时显式设 `target.width = 0U; target.height = 0U`。
  - **C02（必须修改）**：最小化 `{0, 0}` 专项测试未真正触发最小化、未验证 `DrainEvents`+`FlushRetired` 回收且 `SKIP` 判定缺 `PlatformError` → 已修复：`MinimizedWindowApp` 通过 Win32 `ShowWindow(SW_SHOWMINNOACTIVE)` 触发真实最小化，最小化帧内 `LoadBlob`/`UnloadBlob("Shaders/Skybox.vert")` 并在下一帧断言 `GetPendingEventCount() == 0U && retiredSlotCount == 0U`，补齐 `PlatformError::BackendUnavailable`/`WindowCreationFailed` 跳过条件。
  - **C03（建议修改）**：提取器测试补齐稳态零分配与边界分支 → 已采纳：新增 `CountingAllocator` 断言连续 3 次 `Extract()` 零分配，补充正交相机、`nodeIndex = 3U` 与奇异相机兜底断言。
  - **C04（建议修改）**：死字段 `loggerInitialized` → 已采纳并删除。
  - **C05（仅供参考）**：命名/静态对象/统计指标类型 → 已采纳：`g_isRunning`、`Run()` 栈局部 `Core::SystemAllocator`、存量指标改用 `RecordGauge`。
- **第 2 轮（2026-12-27）**：结论 **修改后通过**。C01～C05 全部确认闭环，七维度复核未发现新增或残余问题。

## 5. 文档影响评估

| 文档 | 是否需要更新 | 当前状态 |
|---|---|---|
| `Docs/Decisions/ADR-0012-RuntimeModule.md` | 是（新建） | 已创建（`Approved`） |
| `Docs/Architecture/Modules/Runtime.md` | 是（新建） | 已创建并置为 `Approved` |
| `Docs/Project/FeatureCapabilities.md` | 是 | 已将 `Runtime` 更新为“已实现” |
| `Docs/Project/Glossary.md` | 按需 | 已复核，本次未新增需登记的跨模块专有术语 |
| `AGENTS.md` | 是 | 文档索引已刷新；已将“当前任务”更新为“等待负责人提出下一个需求” |

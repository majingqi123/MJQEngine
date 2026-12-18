---
Title: Core 模块 任务列表
Summary: REQ-0006 Core 模块实施的任务拆分、依赖关系、允许修改范围与当前进度
ReadWhen: 实施 Core 模块时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Related: REQ-0006, PROP-0006, ADR-0005, ImplementationPlan.md
---

# Core 模块 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 基础类型、`BuildInfo`、句柄、原生窗口句柄与 `Error`/`Result` | 无 | Done |
| T02 | 自研 3D 数学库（`MathCommon`/`Vector`/`Matrix`/`Quaternion`/`Geometry`） | T01 | Done |
| T03 | 轻量内存分配器家族（`Allocator`/`System`/`Linear`/`Pool`） | T01 | Done |
| T04 | 断言系统、`FormatBuffer` 与显式注入 `Logger`/`ConsoleLogSink` | T01, T03 | Done |
| T05 | 同步更新既有测试/示例、编写 `Tests/Core/**` 并完成双模式构建与 `ConsumerTest` | T02, T04 | Done |
| T06 | 全量 `CheckCode.py` 静态分析清零与独立代码审查 | T05 | Done |
| T07 | 编写模块文档、更新台账与 `CodingStandards.md` 示例、产出交付报告 | T06 | Done |

## 任务详情

### T01 基础类型、`BuildInfo`、句柄、原生窗口句柄与 `Error`/`Result`

- **输入**：`PROP-0006` v4、`ADR-0005`、`Source/Core/` 现有占位文件、`Source/CMakeLists.txt`
- **输出**：`Types.h`、`BuildInfo.h`/`.cpp`、`NativeWindowHandle.h`、`Handle.h`、`Error.h`/`.cpp`、`Result.h`；移除 `EngineInfo.h`/`.cpp`；`MJQCore` 卸下 `MJQPlatformOptions`
- **允许修改的文件**：`Source/Core/Include/MJQ/Core/{Types.h,BuildInfo.h,NativeWindowHandle.h,Handle.h,Error.h,Result.h}`、`Source/Core/Src/{BuildInfo.cpp,Error.cpp}`、`Source/Core/Include/MJQ/Core/EngineInfo.h`（删除）、`Source/Core/Src/EngineInfo.cpp`（删除）、`Source/CMakeLists.txt`
- **验收标准**：公共头文件纯 ASCII 且自包含；`ErrorCode` 分模块码段与 `Result<T>` `concept`/状态机符合 `ADR-0005`；`Handle` 默认 64 位布局与 `0` 为 `kInvalid`。
- **备注**：2026-12-18 完成，`windows-msvc` Debug 构建、`ctest`（4/4）及 `CheckCode.py --all` 全部通过。

### T02 自研 3D 数学库

- **输入**：`PROP-0006` v4 §6.1–§6.2、`ADR-0005`、`T01` 产出
- **输出**：`Math/MathCommon.h`、`Math/Vector.h`、`Math/Matrix.h`、`Math/Quaternion.h`、`Math/Geometry.h`（及按需 `.cpp`）
- **允许修改的文件**：`Source/Core/Include/MJQ/Core/Math/*.h`、`Source/Core/Src/Math/*.cpp`（按需）、`Source/CMakeLists.txt`
- **验收标准**：左手系（`+Y` 上/`+Z` 前）+ 列主序 `M * v` + `ClipDepthMode`（`ZeroToOne`/`ReversedZeroToOne`/`MinusOneToOne`）精确匹配 §6.2 公式；`TryInverse` 奇异返回 `false`；`LookAt` 退化保护；`FromEulerYxz` 与哈密顿 `Quat` 旋转锚点一致。
- **备注**：2026-12-18 完成，`windows-msvc` Debug 构建、`ctest`（4/4）及 `CheckCode.py --all` 全部通过（含 `MathCheck.cpp` 编译与 `clang-tidy` 审查）。

### T03 轻量内存分配器家族

- **输入**：`PROP-0006` v4 §4.4/§6.1、`ADR-0005`、`T01` 产出
- **输出**：`Memory.h`、`Memory.cpp`
- **允许修改的文件**：`Source/Core/Include/MJQ/Core/Memory.h`、`Source/Core/Src/Memory.cpp`、`Source/CMakeLists.txt`
- **验收标准**：`SystemAllocator` 使用 `std::nothrow` / `_aligned_malloc`；`LinearAllocator`/`PoolAllocator` 严格落实对齐 2 的幂、成对释放、块下限、所有权与零 STL 成员约定；显式删除拷贝。
- **备注**：2026-12-18 完成，`windows-msvc` Debug 构建、`ctest`（4/4）及 `CheckCode.py --all` 全部通过。

### T04 断言系统、`FormatBuffer` 与显式注入 `Logger`/`ConsoleLogSink`

- **输入**：`PROP-0006` v4 §4.3/§4.4/§6.1、`ADR-0005`、`T01`/`T03` 产出
- **输出**：`Assert.h`/`.cpp`、`Format.h`、`Log.h`/`.cpp`
- **允许修改的文件**：`Source/Core/Include/MJQ/Core/{Assert.h,Format.h,Log.h}`、`Source/Core/Src/{Assert.cpp,Log.cpp}`、`Source/CMakeLists.txt`
- **验收标准**：`MJQ_ASSERT` 支持 `std::is_constant_evaluated()` 且测试出口为编译期宏替换；`Logger` 仅含 `Impl*`，`.cpp` 使用 `std::atomic_flag` 自旋锁快照 + 锁外写；`FormatBuffer` 实现 `{}` 语法子集、`"..."` 截断与 ADL `FormatAppend`。
- **备注**：2026-12-18 完成，`windows-msvc` Debug 构建、`ctest`（4/4）及 `CheckCode.py --all` 全部通过。

### T05 同步更新既有测试/示例、编写 `Tests/Core/**` 并完成双模式构建与 `ConsumerTest`

- **输入**：`T01`–`T04` 产出、`Work/Tasks/CoreModule/TestPlan.md`
- **输出**：更新后的 `SmokeTests.cpp`/`ConsumerTest/Main.cpp`/`MinimalApp/Main.cpp`、新增 `Tests/Core/*.cpp`；静态与动态（`MJQ_BUILD_SHARED=ON`）Debug/Release 构建与测试全部通过
- **允许修改的文件**：`Tests/CMakeLists.txt`、`Tests/SmokeTests.cpp`、`Tests/Core/*.cpp`、`Tests/ConsumerTest/Main.cpp`、`Examples/MinimalApp/Main.cpp`
- **验收标准**：零编译警告（含零 `C4251`）；静态单测、动态单测与安装后 `ConsumerTest` 100% 通过。
- **备注**：2026-12-18 完成，静态 Debug/Release（18/18）、动态 Debug/Release（18/18，零 `C4251`）及静态/动态 `ConsumerTest`（`Shared=OFF` / `Shared=ON`）全部通过。

### T06 全量 `CheckCode.py` 静态分析清零与独立代码审查

- **输入**：`T05` 完成后的全部源码与测试
- **输出**：`Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug` 零问题通过；独立审查会话（`AI/Roles/Reviewer.md`）审查通过
- **允许修改的文件**：`Source/Core/**`、`Tests/**`、`Examples/MinimalApp/Main.cpp`（仅限修复静态分析或审查问题）
- **验收标准**：`CheckCode.py`（格式、E1 词法、`clang-tidy` 含 `bugprone-exception-escape` 与 `-Wdocumentation`）零告警；独立审查无未处理`必须修改`项。
- **备注**：2026-12-18 完成，独立只读审查者（`research` 子代理）结论“修改后通过”（R01–R05），已全部吸收 R01–R04 并在 Developer PowerShell 下复跑 `CheckCode.py --all`、`CheckDocs.py` 与静态/动态 `ctest`（18/18）全部通过。

### T07 编写模块文档、更新台账与示例、产出交付报告

- **输入**：`T06` 审查通过证据与测试输出
- **输出**：`Docs/Architecture/Modules/Core.md`、更新 `FeatureCapabilities.md`、`Glossary.md`、`CodingStandards.md` §6 示例、`AGENTS.md`（进度与索引）、`Work/Deliveries/CoreModule/{DevelopmentReport.md,AutomatedTestReport.md}`
- **允许修改的文件**：`Docs/Architecture/Modules/Core.md`、`Docs/Project/{FeatureCapabilities.md,Glossary.md}`、`Docs/Standards/CodingStandards.md`、`AGENTS.md`、`Work/Deliveries/CoreModule/**`、`Work/Tasks/CoreModule/TaskList.md`
- **验收标准**：`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 零问题通过；交付报告数据均来自真实执行结果，提交关卡 4 验收。
- **备注**：2026-12-18 完成，`Core.md`、台账更新及 `Work/Deliveries/CoreModule/` 交付报告已就绪，待关卡 4 验收。

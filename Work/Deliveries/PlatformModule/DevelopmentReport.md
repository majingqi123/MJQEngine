---
Title: Platform 模块 开发报告
Summary: REQ-0007 Platform 模块实际完成内容、改动清单、非实质工程偏差、两轮独立代码审查记录及文档影响评估
ReadWhen: 验收 REQ-0007 时；追溯 Platform 模块实施过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0007, PROP-0007, ADR-0006, ../../Tasks/PlatformModule/ImplementationPlan.md, ../../Tasks/PlatformModule/TaskList.md
---

# Platform 模块 开发报告

## 1. 完成情况

| 验收标准（`REQ-0007` v2 §4） | 结果 | 证据 |
|---|---|---|
| AC1：需求卡确认（关卡 1） | 满足 | `Work/Requests/REQ-0007-PlatformModule.md`（v2，`Status: Confirmed`） |
| AC2：方案、GLFW 评估、交叉评审与 `ADR`（关卡 2） | 满足 | `Work/Proposals/PROP-0007-PlatformModule.md`（v5，`Approved`，Grok 4.7 三轮评审 R01–R18 闭环）；`Work/Proposals/PROP-0007-ThirdParty-GLFW.md`（`Final`）；`Docs/Decisions/ADR-0006-PlatformModule.md`（`Approved`） |
| AC3：引入裁剪后的 GLFW `3.5.1` 并严格隔离 | 满足 | `ThirdParty/GLFW/`（84 文件，`1,998,826` B）+ `Upstream.md`；`CMake/Dependencies.cmake` 采用 `block(SCOPE_FOR VARIABLES)` + `CACHE ... FORCE` + `GLFW_LIBRARY_TYPE=OBJECT` + `SYSTEM`；安装树 `0` 个 `glfw` 文件；`dumpbin /EXPORTS` 确认 `MJQEngine[d].dll` 零 `glfw*` 导出符号 |
| AC4：`Source/Platform/` 实现且保持 Layer 1 严格单向 DAG | 满足 | 8 个公共头文件（纯 ASCII、零 `<GLFW/...>`/`<windows.h>`）+ 9 个实现文件；`MJQPlatform` 仅 `PUBLIC` 依赖 `MJQ::Core`；零修改 `Source/Core/` |
| AC5：Static/Shared 全构型零警告编译与 E1 契约 | 满足 | `windows-msvc` 与 `windows-msvc-shared` 的 Debug/Release/RelWithDebInfo 全部 0 警告编译（零 `C4251`、零 `LNK4098`）；`CheckCode.py --all` 词法扫描与 `clang-tidy` 全部通过 |
| AC6：`Tests/Platform/` 单测、`ConsumerTest`、双模式 `GWLP_HINSTANCE` 验证 | 满足 | 6 预设各 `27/27` CTest 通过（`162/162`）；4 组 `ConsumerTest`（Static/Shared × Debug/Release）全部通过；Static/Shared 均验证 Win32 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)` |
| AC7：独立七维度代码审查闭环 | 满足 | 独立只读子代理（`b4e62b48-4a5b-4127-8b2c-a1eb69f0bd7a`）两轮审查，R01–R06 全部闭环，第 2 轮结论：**修改后通过**（详见第 4 节） |
| AC8：交付模块文档、更新台账与阶段 5 交付报告（关卡 4） | 满足 | `Docs/Architecture/Modules/Platform.md`（`Approved`）、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 索引及本交付目录（`AutomatedTestReport.md`、`ManualTestGuide.md`） |

## 2. 改动内容

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `ThirdParty/GLFW/`（84 文件）及 `ThirdParty/GLFW/Upstream.md` | 官方 GLFW `3.5.1`（SHA-256 已实核）精简源码入库与来源说明 |
| 新增 | `Source/Platform/Include/MJQ/Platform/{PlatformError.h,Time.h,FileSystem.h,InputTypes.h,InputState.h,PlatformSystem.h,Window.h,Platform.h}` | `Platform` 8 个纯 ASCII、自包含公共头文件（含英文 Doxygen） |
| 新增 | `Source/Platform/Src/{PlatformError.cpp,Time.cpp,FileSystem.cpp,InputState.cpp,PlatformInternal.h,PlatformSystem.cpp,Window.cpp}` | `Platform` 跨平台核心实现与 GLFW 封装 |
| 新增 | `Source/Platform/Src/Platform/Win32/{TimeWin32.cpp,FileSystemWin32.cpp}` | Win32 QPC 单调时钟与长路径无异常 UTF-8 文件系统实现 |
| 新增 | `Tests/Platform/{TimeTests.cpp,FileSystemTests.cpp,InputTests.cpp,WindowTests.cpp}` | `MJQPlatformTests` Catch2 单元测试（含 `Null` 与 Win32 隐藏窗口冒烟测试） |
| 新增 | `Docs/Decisions/ADR-0006-PlatformModule.md`、`Docs/Architecture/Modules/Platform.md` | 架构决策记录（`Approved`）与模块说明文档（`Draft`，待关卡 4 转 `Approved`） |
| 新增 | `Work/Requests/REQ-0007-PlatformModule.md`、`Work/Proposals/PROP-0007-{PlatformModule,ThirdParty-GLFW}.md`、`Work/Tasks/PlatformModule/{ImplementationPlan,TaskList,TestPlan}.md` | 需求、方案、第三方评估与实施规划文档 |
| 新增 | `Work/Deliveries/PlatformModule/{DevelopmentReport,AutomatedTestReport,ManualTestGuide}.md` | 阶段 5 交付报告、自动测试报告与人工测试说明（`Draft`） |
| 修改 | `CMake/{Dependencies.cmake,PackageConfig.cmake,MJQEngineConfig.cmake.in}`、`Source/CMakeLists.txt` | 接入 GLFW `OBJECT` 归并、双模式 `MJQPlatform`/`MJQEngine` 聚合、静态导出 `MJQCore MJQPlatform` 与 `find_dependency(Threads)` |
| 修改 | `Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp` | 新增 `MJQPlatformTests` 并扩展 `ConsumerTest` 调用 `Clock`、`NormalizePath`、`PlatformSystem({Null})`、`Window::Create` |
| 修改 | `Docs/Project/Glossary.md`、`AGENTS.md` | 登记 `ADR-0006` 术语（`PlatformSystem`、`InputState`、`FrameTimer`、`ByteBuffer`/`Utf8String`），更新当前任务与文档索引 |

## 3. 与方案的偏差

无实质性偏离（公共 API/ABI、模块职责与依赖方向均严格符合 `PROP-0007` v5 / `ADR-0006`）。存在以下 3 项**内部非实质工程调整**：

1. **`Source/CMakeLists.txt` 显式调用 `find_package(Threads REQUIRED)` 并拆分 `SYSTEM PRIVATE` `target_include_directories`**：因 `Dependencies.cmake` 函数作用域内的 `find_package(Threads)` 不会传递至 `Source/CMakeLists.txt`，且 CMake 语法要求 `SYSTEM` 位于独立 `target_include_directories(MJQPlatform SYSTEM PRIVATE ...)` 调用开头，已做内部调整并验证双模式构建与导出闭环。
2. **`TimeWin32.cpp` 补充 `__SIZEOF_INT128__` 分支**：为兼容 `clang-tidy` 的 LLVM 前端解析 `_udiv128` 报错，对 `_umul128`/`_udiv128` 添加 `!defined(__clang__)` 守卫，并新增 `#elif defined(__SIZEOF_INT128__)` 精确 128 位分支。
3. **`FileSystem.cpp` 新增 `IsUncShareRoot()`**：独立代码审查第 1 轮 R06 回归测试实测发现 `GetParentPath("//server/share/")` 会截掉尾斜杠，补充 `IsUncShareRoot()` 并在 `GetParentPath` 与 `GetFilename` 中复用，保证 UNC 共享根边界语义正确。

## 4. 独立代码审查记录

- **审查方式**：独立只读子代理（`research`，会话 ID：`b4e62b48-4a5b-4127-8b2c-a1eb69f0bd7a`，角色：`Platform Code Reviewer`）
- **审查基准与范围**：对照 `REQ-0007`（v2）、`PROP-0007`（v5）、`PROP-0007-ThirdParty-GLFW`、`ADR-0006`、`SystemArchitecture.md`、`CodingStandards.md`、`NamingConventions.md`；完整逐行核查全部 28 个目标文件（CMake/元数据 5 + 公共头 8 + 实现 9 + 测试 6），零跳过文件。
- **审查轮次**：2 轮
- **最终审查结论**：**修改后通过**
- **问题与整改记录**：

| 编号 | 维度 | 严重程度 | 问题摘要 | 处理结果 |
|---|---|---|---|---|
| R01 | 2. 功能与方案一致性（维度 1） | 必须修改 | `FileSystemWin32.cpp` `IsCreateDirectoryRootPrefix` 漏跳过 UNC（`\\server\share\`）与长路径 UNC（`\\?\UNC\server\share\`）根目录前缀 | 已修复并复验（重构为 `HasExtendedUncPrefix`、`SkipUncServerAndShare`、`GetCreateDirectoryStartIndex`） |
| R02 | 4. 内存/生命周期与并发（维度 6） | 建议修改 | `Window::GetInput()` 无效窗口兜底返回进程级可变静态 `fallbackInput`，缺少前置断言 | 已修复并复验（补充 `MJQ_ASSERT(m_impl != nullptr, ...)` 与 `@pre IsValid()`） |
| R03 | 4. 内存/生命周期与并发（维度 6） | 建议修改 | `PlatformSystem::operator=` 与 `Window::operator=` 显式调用 `this->~T()` 实现移动赋值 | 已修复并复验（改用局部 `previous{m_impl}` 成对析构） |
| R04 | 5. 错误处理与健壮性（维度 5） | 建议修改 | `FileSystemWin32.cpp` `ReadFileBytes` 使用 `FILE_SHARE_READ \| FILE_SHARE_WRITE`，与 `FileSystem.h` Doxygen `FILE_SHARE_READ` 契约不一致 | 已修复并复验（收紧为 `FILE_SHARE_READ`） |
| R05 | 7. 规范与可测试性（维度 6） | 建议修改 | `FileSystemWin32.cpp` 匿名命名空间存在可变静态 `g_internalAllocator` | 已修复并复验（改为无状态函数局部静态 `GetInternalAllocator()`） |
| R06 | 7. 规范与可测试性（维度 7） | 建议修改 | 单测遗漏 `desc.title = nullptr`、`SetTitle` 非法 UTF-8/`\0`、移动赋值、`OnFocusLost` 光标锚点零位移、长路径测试目录清理及 UNC `GetParentPath` | 已修复并复验（补齐全部用例并顺带新增 `IsUncShareRoot()`） |

## 5. 文档影响评估

- **结论**：需要更新以下文档。
- **已更新**：
  - `Docs/Decisions/ADR-0006-PlatformModule.md`（`Approved`）
  - `Docs/Architecture/Modules/Platform.md`（`Approved`）
  - `Docs/Project/FeatureCapabilities.md`（已将 `Platform` 标记为“已实现”）
  - `Docs/Project/Glossary.md`（已登记 `ADR-0006` 术语并关联 `Platform.md`）
  - `AGENTS.md`（§1 当前任务更新为 `REQ-0008` 与文档索引）
  - `Work/Tasks/PlatformModule/{ImplementationPlan,TaskList,TestPlan}.md`（`Completed`）
  - `Work/Deliveries/PlatformModule/{DevelopmentReport,AutomatedTestReport,ManualTestGuide}.md`（`Accepted` / `Final`）
- **无需更新的理由**：`SystemArchitecture.md` 与 `ADR-0004` 定义的 Layer 1 边界与实际实现一致，无需改动。

## 6. 遗留问题

无阻塞遗留问题。Linux（Wayland / X11）后端按 `ADR-0006` §6 仅保留枚举预留，待后续跨平台阶段按需立项实现。

## 7. 其他交付物

- 自动测试报告：[AutomatedTestReport.md](AutomatedTestReport.md)
- 人工测试说明：[ManualTestGuide.md](ManualTestGuide.md)

## 验收结论（负责人）

- **结论**：通过
- **日期**：2026-12-22
- **意见**：验收通过。

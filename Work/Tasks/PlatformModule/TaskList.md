---
Title: Platform 模块 任务列表
Summary: REQ-0007 Platform 模块实施的任务拆分、依赖关系、允许修改范围与当前进度
ReadWhen: 实施 Platform 模块时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-22
Related: REQ-0007, PROP-0007, ADR-0006, ImplementationPlan.md
---

# Platform 模块 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | GLFW `3.5.1` 裁剪入库、双模式 CMake 配置与导出闭环验证 | 无 | Done |
| T02 | `PlatformError` 错误码与独立单调 `Clock` / `FrameTimer` | T01 | Done |
| T03 | `ByteBuffer`、`Utf8String` 与 Win32 长路径无异常 UTF-8 `FileSystem` | T02 | Done |
| T04 | 冻结 121 项 `KeyCode` 枚举与帧级双缓冲 `InputState` 状态机 | T01 | Done |
| T05 | 显式 `PlatformSystem`、`GLFW_NO_API` `Window` 与 `Platform.h` 聚合头 | T02, T03, T04 | Done |
| T06 | `Tests/Platform/**` 单测、`ConsumerTest` 扩展、全量构建矩阵与导出表核验 | T05 | Done |
| T07 | `CheckCode.py` 清零、独立七维度代码审查与模块文档/交付报告收尾 | T06 | Done |

## 任务详情

### T01 GLFW `3.5.1` 裁剪入库、双模式 CMake 配置与导出闭环验证

- **输入**：`ADR-0006`、`PROP-0007` v5 §5.5、`PROP-0007-ThirdParty-GLFW.md`
- **输出**：`ThirdParty/GLFW/`（裁剪后 84 个文件 + `Upstream.md`）；更新 `CMake/{Dependencies,PackageConfig,MJQEngineConfig.cmake.in}` 与 `Source/CMakeLists.txt`
- **允许修改的文件**：`ThirdParty/GLFW/**`、`CMake/{Dependencies.cmake,PackageConfig.cmake,MJQEngineConfig.cmake.in}`、`Source/CMakeLists.txt`、`Work/Tasks/PlatformModule/TaskList.md`
- **验收标准**：先完成未裁剪上游试配置再裁剪复验；全部 GLFW 开关使用 `CACHE ... FORCE`；`windows-msvc` 与 `windows-msvc-shared` 均能配置并构建（`MJQEngine` 保留 `MJQCore` 与 Core/Export include）；`Upstream.md` 如实记录 Tag/Commit/SHA-256 与裁剪体积。
- **备注**：待关卡 3 授予 L2 权限后启动；如 `OBJECT` 导出受限则按 `ADR-0006` §5.1 回退 `STATIC`。

### T02 `PlatformError` 错误码与独立单调 `Clock` / `FrameTimer`

- **输入**：`ADR-0006` §5.2/§5.5、`PROP-0007` v5 §5.1/§5.4、`T01` 产出
- **输出**：`PlatformError.h`/`.cpp`、`Time.h`/`.cpp`、`Platform/Win32/TimeWin32.cpp`
- **允许修改的文件**：`Source/Platform/Include/MJQ/Platform/{PlatformError.h,Time.h}`、`Source/Platform/Src/{PlatformError.cpp,Time.cpp}`、`Source/Platform/Src/Platform/Win32/TimeWin32.cpp`、`Source/CMakeLists.txt`、`Work/Tasks/PlatformModule/TaskList.md`
- **验收标准**：公共头文件纯 ASCII、自包含；`PlatformError` 映射完整且零修改 `Source/Core/`；`Clock` 与 `FrameTimer` 类整体标注 `MJQ_ENGINE_API`，纳秒换算支持商余拆分与 `>10 GHz` 128 位防溢出。
- **备注**：—

### T03 `ByteBuffer`、`Utf8String` 与 Win32 长路径无异常 UTF-8 `FileSystem`

- **输入**：`ADR-0006` §5.5、`PROP-0007` v5 §5.4、`T02` 产出
- **输出**：`FileSystem.h`/`.cpp`、`Platform/Win32/FileSystemWin32.cpp`
- **允许修改的文件**：`Source/Platform/Include/MJQ/Platform/FileSystem.h`、`Source/Platform/Src/FileSystem.cpp`、`Source/Platform/Src/Platform/Win32/FileSystemWin32.cpp`、`Source/CMakeLists.txt`、`Work/Tasks/PlatformModule/TaskList.md`
- **验收标准**：无状态默认 `Core::SystemAllocator`；`ByteBuffer`/`Utf8String` 四成员 ABI（禁拷贝、可 `noexcept` 移动、空文件零分配）；`ReadFileText` 校验 UTF-8 并剥离可选 3 字节 BOM；`GetParentPath`/`GetFilename`/`GetExtension` 返回 `Result<Utf8String>`；`Exists`/`IsFile`/`IsDirectory` 失败返 `false`；Win32 `>= 248` 码元经 `GetFullPathNameW` 自动冠以 `\\?\` / `\\?\UNC\`；全文件零 `std::string_view`/`std::span` 成员或返回值。
- **备注**：—

### T04 冻结 121 项 `KeyCode` 枚举与帧级双缓冲 `InputState` 状态机

- **输入**：`ADR-0006` §5.4、`PROP-0007` v5 §5.3、`T01` 产出
- **输出**：`InputTypes.h`、`InputState.h`/`.cpp`
- **允许修改的文件**：`Source/Platform/Include/MJQ/Platform/{InputTypes.h,InputState.h}`、`Source/Platform/Src/InputState.cpp`、`Source/CMakeLists.txt`、`Work/Tasks/PlatformModule/TaskList.md`
- **验收标准**：121 项 `KeyCode` 与 GLFW 键值一一映射无误（避 `Delete`/`None` 宏冲突）；`InputState` 标注 `MJQ_ENGINE_API`，定长 POD 零 STL；`Unknown` 或越界注入为空操作、查询恒返 `false`；`GLFW_REPEAT` 过滤、同帧 `Press→Release→Press` 收敛、失焦清零并置释放边沿、重获焦锚点重置。
- **备注**：—

### T05 显式 `PlatformSystem`、`GLFW_NO_API` `Window` 与 `Platform.h` 聚合头

- **输入**：`ADR-0006` §5.3、`PROP-0007` v5 §5.2、`T02`–`T04` 产出
- **输出**：`PlatformSystem.h`/`.cpp`、`Window.h`/`.cpp`、`Platform.h`
- **允许修改的文件**：`Source/Platform/Include/MJQ/Platform/{PlatformSystem.h,Window.h,Platform.h}`、`Source/Platform/Src/{PlatformSystem.cpp,Window.cpp}`、`Source/CMakeLists.txt`、`Work/Tasks/PlatformModule/TaskList.md`
- **验收标准**：CAS 单实例守卫、固定初始化与失败逆序回滚、`~PlatformSystem()` 在 `glfwTerminate()` 前断言活动窗口数为 `0`；16 字节对齐头桥接 `glfwInitAllocator`；`WindowDesc::title` 为 `const char*`；强制 `GLFW_NO_API`，Win32 `NativeWindowHandle.display` 取 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)`；`Null` 后端返回无效句柄；`Locked` 模式支持时开启 `GLFW_RAW_MOUSE_MOTION`；公共头文件零 `<GLFW/...>`/`<windows.h>` 泄漏。
- **备注**：—

### T06 `Tests/Platform/**` 单测、`ConsumerTest` 扩展、全量构建矩阵与导出表核验

- **输入**：`T05` 产出、`Work/Tasks/PlatformModule/TestPlan.md`
- **输出**：`Tests/Platform/*.cpp`、更新 `Tests/CMakeLists.txt` 与 `Tests/ConsumerTest/Main.cpp`
- **允许修改的文件**：`Tests/CMakeLists.txt`、`Tests/Platform/{TimeTests.cpp,FileSystemTests.cpp,InputTests.cpp,WindowTests.cpp}`、`Tests/ConsumerTest/Main.cpp`、`Work/Tasks/PlatformModule/TaskList.md`
- **验收标准**：Static/Shared × Debug/Release/RelWithDebInfo 全部零警告构建（零 `C4251`、零 `LNK4098`）且 `ctest` 通过；`WindowTests` 双模式断言 `GWLP_HINSTANCE`；`ConsumerTest` 仅 `find_package(MJQEngine REQUIRED)` 实调 `Clock`、`NormalizePath`、`PlatformBackend::Null` 窗口通过；`dumpbin /EXPORTS` 确认 `MJQEngine[d].dll` 零 `glfw*` 导出符号。
- **备注**：—

### T07 `CheckCode.py` 清零、独立七维度代码审查与模块文档/交付报告收尾

- **输入**：`T06` 全部源码、测试与实测证据
- **输出**：`Docs/Architecture/Modules/Platform.md`、更新 `FeatureCapabilities.md`/`Glossary.md`/`AGENTS.md`、`Work/Deliveries/PlatformModule/{DevelopmentReport.md,AutomatedTestReport.md,ManualTestGuide.md}`
- **允许修改的文件**：`Source/Platform/**`、`Tests/**`、`CMake/**`（仅限修复静态分析或审查问题）、`Docs/Architecture/Modules/Platform.md`、`Docs/Project/{FeatureCapabilities.md,Glossary.md}`、`AGENTS.md`、`Work/Deliveries/PlatformModule/**`、`Work/Tasks/PlatformModule/{ImplementationPlan.md,TaskList.md,TestPlan.md}`
- **验收标准**：`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部零问题通过；独立只读审查者按 `AI/Roles/Reviewer.md` 七维度标准复核通过（无未处理“必须修改”项，最多 3 轮）；交付报告如实记录全部命令、结果与偏差，提交关卡 4 验收。
- **备注**：—

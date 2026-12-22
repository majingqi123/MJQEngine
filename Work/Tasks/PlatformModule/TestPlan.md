---
Title: Platform 模块 测试计划
Summary: REQ-0007 Platform 模块单元测试、双模式构建矩阵、ConsumerTest、DLL 导出符号与自动门禁的验证计划
ReadWhen: 编写或执行 Platform 模块测试时
Status: Completed
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-22
Related: REQ-0007, PROP-0007, ADR-0006, TaskList.md
---

# Platform 模块 测试计划

## 1. 测试范围

覆盖 `REQ-0007` v2 第 4 节全部验收标准（AC3–AC8）及 `ADR-0006` 全部核心契约：GLFW `3.5.1` 隔离接入、Static/Shared × Debug/Release/RelWithDebInfo 零警告构建（零 `C4251`、零 `LNK4098`）、时间/文件系统/输入状态机确定性单测、`Null` 与 Win32 隐藏窗口测试、安装后 `ConsumerTest`、动态库导出表零 `glfw*` 核验及全量代码/文档自动门禁。

## 2. 自动化测试（AI 独立完成）

| 用例组 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| `TimeTests` | 单元 | `Clock` 单调递增、`GetFrequency() > 0`、商余换算与大频率 128 位边界；`FrameTimer` 确定性 `ResetWithTimestampNs`/`TickWithTimestampNs`、默认 `0.25s` `dt` 钳制与 `GetUnclampedDeltaSeconds()` | AC4, AC7 |
| `FileSystemTests` | 单元 / 集成 | UTF-8 中文路径读写/覆写/删除/幂等 `CreateDirectories`；`ReadFileText` 合法 UTF-8 与 3 字节 BOM 剥离、非法 UTF-8 返回 `InvalidUtf8Path`；0 字节空文件零分配；`WriteFile*` 父目录缺失返错；路径归一化/拼接/`GetParentPath`/`GetFilename`/`GetExtension`；`Exists`/`IsFile`/`IsDirectory` 失败返 `false`、`QueryFileStat` 返回精确错误码；自定义 `Allocator` 成对释放计数零泄漏；Win32 `> MAX_PATH` 超长路径读写删 | AC4, AC7 |
| `InputTests` | 单元 | 121 项 `KeyCode` 边界值与 `Unknown`/越界键鼠安全忽略（查询恒返 `false`）；`GLFW_REPEAT` 过滤；同帧 `Press→Release` 与 `Press→Release→Press` 三比特收敛；`OnFocusLost()` 清零并置释放边沿；`OnCursorMoved` 同帧 `+=` 累加、首样与模式切换/重获焦锚点重置；`MouseButton` 三态与 `KeyModifiers` 位掩码 | AC4, AC7 |
| `WindowTests`（`Null` 后端） | 单元 / API | 所有环境必跑：`PlatformSystem::Create({Null})`、`IsBackendSupported`（Windows 下 `Wayland`/`X11` 返 `false` 且 `Create` 返 `BackendUnavailable`）、并发双实例返 `AlreadyInitialized`、自定义线程安全 `Allocator` 16 字节对齐头成对释放零泄漏、`Window::Create`（`width/height == 0` 返 `InvalidArgument`）、移动语义后 `GetInput()` 引用稳定、`SetTitle`/`SetSize`/`Show`/`Hide`/`ShouldClose`/`RequestClose`/`PollEvents`、`Null` 返回无效 `NativeWindowHandle` | AC4, AC5, AC7 |
| `WindowTests`（Win32 隐藏窗口） | 集成 / API | `visible = false`、`GLFW_NO_API` 窗口创建；**静态与 `windows-msvc-shared` 双模式均断言** `handle.IsValid()`、`handle.system == Win32`、`handle.display != nullptr` 且等于 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)`；`SetSize`/`SetTitle`/`GetFramebufferSize`/`GetContentScale`；若无桌面环境返回 `BackendUnavailable`，则断言该错误码并明确跳过桌面断言 | AC4, AC5, AC7 |
| `ConsumerTest`（静态 + 动态） | 集成 / SDK | 安装 SDK 后独立 CMake 工程**仅** `find_package(MJQEngine REQUIRED)` 链接 `MJQ::Engine`；实际调用 `Clock::GetMonotonicNanoseconds()`、`FileSystem::NormalizePath()`、`PlatformSystem::Create({Null})` 与 `Window::Create()`；验证安装树零 `GLFW/` 头文件与 `glfw3Config.cmake` 泄漏 | AC3, AC5, AC7 |
| DLL 导出符号核验 | 集成 / ABI | 对 `MJQEngine.dll` 与 `MJQEngined.dll` 执行 `dumpbin /EXPORTS`，断言导出表中**零 `glfw*` 符号** | AC3, AC5, AC7 |
| `CheckCode.py` & `CheckDocs.py` | 静态门禁 | 格式、E1 无异常/RTTI 词法、公共头文件纯 ASCII（零 `<GLFW/...>`/`<windows.h>`）、`clang-tidy`（含 `-Wdocumentation`、`bugprone-exception-escape`）、文档元数据与索引一致性 | AC3, AC6, AC7 |

## 3. 自动化辅助测试（AI 执行并分析）

无（`Platform` 不包含图形渲染管线或截图输出）。

## 4. 人工测试（负责人）

关卡 4 交付时随 `Work/Deliveries/PlatformModule/ManualTestGuide.md` 提供桌面交互人工验证步骤（可选，用于核对真实可见窗口缩放、最小化恢复、Alt+Tab 失焦按键释放及 `CursorMode::Locked` 光标锁定体感）。

## 5. 性能测试

无独立基准测试门禁；通过单元测试与审查确认 `InputState`/`Clock` 查询为 O(1)、零堆分配，且 `FileSystem` 0 字节文件与短路径（`< 248` 码元）避免不必要堆分配。

## 6. 测试环境

- Windows 10/11 + Visual Studio 2022（MSVC 14.44+）+ `Ninja Multi-Config`；
- CMake 预设：`windows-msvc`（静态）与 `windows-msvc-shared`（动态），`Debug` / `Release` / `RelWithDebInfo` 全 6 组；
- `.venv\Scripts\python.exe`（`clang-format==23.1.4`、`clang-tidy==23.1.4`）及 `dumpbin.exe`（随 VS 2022 Developer PowerShell 提供）。

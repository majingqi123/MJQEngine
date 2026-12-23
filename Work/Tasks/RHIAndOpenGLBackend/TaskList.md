---
Title: RHI 抽象层与 OpenGL 后端 任务列表
Summary: REQ-0008 RHI 模块与 OpenGL 4.3/4.5+ 后端实施的任务拆分、依赖关系、允许修改范围与当前进度
ReadWhen: 实施 REQ-0008 时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0008, PROP-0008, ADR-0007, ImplementationPlan.md
---

# RHI 抽象层与 OpenGL 后端 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | `Glad v2.0.8` 离线归档与双模式 CMake / 安装导出骨架验证 | 无 | Done |
| T02 | `RHI` 公共头文件（10 个）与 `RhiError` / `GetFormatInfo` 基础实现 | T01 | Done |
| T03 | CPU 侧延迟 `CommandList`（连续字节流编码与粘性错误状态机） | T02 | Done |
| T04 | Win32 两阶段 WGL 引导、单 `HGLRC` 上下文、`GL43` 指针隔离与 `SwapChain` | T02 | Done |
| T05 | `GL43` / `GL45` 双路径资源、绑定组、管线与 `Fence` / `WaitIdle` 实现 | T04 | Done |
| T06 | FBO 哈希缓存、`Submit` 整体预校验、sRGB/不变量控制与命令回放器 | T03, T05 | Done |
| T07 | `Tests/RHI/**` 双档位单测、`ConsumerTest`、全量构建矩阵与导出表自动化核验 | T06 | Done |
| T08 | `CheckCode.py` 清零、独立七维度代码审查与文档/交付报告收尾 | T07 | Done |

## 任务详情

### T01 `Glad v2.0.8` 离线归档与双模式 CMake / 安装导出骨架验证

- **输入**：`ADR-0007` §5.1、`PROP-0008-ThirdParty-Glad.md`
- **输出**：`ThirdParty/Glad/`（预生成 `gl:core=4.6 --mx` 3 个 C99 文件 + `LICENSE` + `CMakeLists.txt` + `Upstream.md`）；更新 `CMake/{Dependencies.cmake,PackageConfig.cmake}` 与 `Source/CMakeLists.txt`（最小 `MJQRHI` 骨架）
- **允许修改的文件**：`ThirdParty/Glad/**`、`CMake/{Dependencies.cmake,PackageConfig.cmake}`、`Source/CMakeLists.txt`、`Source/RHI/**`（仅骨架）、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`
- **验收标准**：`ThirdParty/Glad/` 规范化为 LF 且 `Upstream.md` 记录生成与入库字节/SHA-256；`windows-msvc` 与 `windows-msvc-shared` 配置/编译/安装均通过；验证安装树零 `glad/`/`KHR/` 头文件且静态导出无 `target not in export set` 错误。
- **备注**：待负责人指令启动阶段 3 后执行。

### T02 `RHI` 公共头文件（10 个）与 `RhiError` / `GetFormatInfo` 基础实现

- **输入**：`ADR-0007` §5.2、`PROP-0008` v3 §6.1–§6.4
- **输出**：`Source/RHI/Include/MJQ/RHI/{RhiError,RhiHandles,RhiTypes,Resources,Pipeline,SwapChain,RenderPass,CommandList,Device,RHI}.h` 及 `Source/RHI/Src/{RhiError,RhiTypes}.cpp`
- **允许修改的文件**：`Source/RHI/Include/MJQ/RHI/**`、`Source/RHI/Src/{RhiError.cpp,RhiTypes.cpp}`、`Source/CMakeLists.txt`、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`
- **验收标准**：公共头文件 100% 纯 ASCII、自包含、完整英文 Doxygen 注释；零 `<windows.h>`/`<GL/...>`/`<glad/...>`；零 STL 成员与零 `C4251`；`CompareOp::AlwaysPass` / `CullMode::Disabled` 合规；`Source/Core/` 零修改。
- **备注**：—

### T03 CPU 侧延迟 `CommandList`（连续字节流编码与粘性错误状态机）

- **输入**：`ADR-0007` §5.3、`PROP-0008` v3 §6.4、`T02`
- **输出**：`Source/RHI/Src/{CommandList.cpp,CommandEncoder.h}`
- **允许修改的文件**：`Source/RHI/Src/**`、`Source/CMakeLists.txt`、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`
- **验收标准**：连续字节流缓冲支持 `Begin()`/`Reset()` 复用；录制期零 OpenGL 调用；错误状态机在未 `Begin`、`End` 后、Pass 外 `Draw` 或未绑管线时正确置位粘性 `CommandListInvalidState`；支持 `GetRecordedCommandCount()` 供单测检查。
- **备注**：—

### T04 Win32 两阶段 WGL 引导、单 `HGLRC` 上下文、`GL43` 指针隔离与 `SwapChain`

- **输入**：`ADR-0007` §5.4、`PROP-0008` v3 §6.5–§6.6、`T02`
- **输出**：`Source/RHI/Src/OpenGL/{WglContextWin32.h,WglContextWin32.cpp,OpenGLDevice.h,OpenGLDevice.cpp}`
- **允许修改的文件**：`Source/RHI/Src/**`、`Source/CMakeLists.txt`、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`
- **验收标准**：自旋锁引用计数窗口类 `"MJQEngine_RHI_DummyWindow"`；两阶段 WGL 引导并加载 5 个 WGL 指针至 `Device::Impl`；`GL43` 加载 `GladGLContext` 后置空 4.4/4.5+ DSA 指针；`GL45` 不支持时返回 `UnsupportedVersion`；`CreateSwapChain` 防护重复 `HWND` 与不兼容格式（含不支持 `WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB` 时拒绝 `RGBA8Srgb`）；`ResizeSwapChain({0,0})` 与 `SetSwapChainVsync` 正确实现；线程归属校验就绪。
- **备注**：为让 `Submit` 读取已结束命令流，在 `CommandList.h` 增加 `friend struct CommandListAccess`（不改变公共方法签名）。资源创建类 API 在 T05 落地前返回明确失败。静态/动态 Debug 构建与 27 项既有测试通过；本机 RTX 3050 上 GL43/GL45 Device 创建、SwapChain 重复 HWND/不兼容格式、`Resize({0,0})`、`SetSwapChainVsync` 与 `Present` 冒烟通过。

### T05 `GL43` / `GL45` 双路径资源、绑定组、管线与 `Fence` / `WaitIdle` 实现

- **输入**：`ADR-0007` §5.2–§5.4、`PROP-0008` v3 §6.3–§6.5、`T04`
- **输出**：`Source/RHI/Src/OpenGL/{OpenGL43Ops.cpp,OpenGL45Ops.cpp,OpenGLOps.h,OpenGLResources.cpp}`
- **允许修改的文件**：`Source/RHI/Src/**`、`Source/CMakeLists.txt`、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`
- **验收标准**：`OpenGL43Ops.cpp` 仅用 4.3 Core 非 DSA 接口、`OpenGL45Ops.cpp` 用 4.5 DSA + 核心 `glClipControl`；`UpdateTexture`/`ReadbackTexture` 复用持久化暂存缓冲对 `Tex2D` 与 `TexCube` 6 面执行 top-down 行序翻转；`CreateGraphicsPipeline` 在 `!supportsZeroToOneClipDepth` 且非 `MinusOneToOne` 时返回 `UnsupportedClipDepthMode`；`WaitForFence` 带 `GL_SYNC_FLUSH_COMMANDS_BIT`。
- **备注**：—

### T06 FBO 哈希缓存、`Submit` 整体预校验、sRGB/不变量控制与命令回放器

- **输入**：`ADR-0007` §5.3–§5.4、`T03`、`T05`
- **输出**：`Source/RHI/Src/OpenGL/OpenGLSubmit.cpp`（完善 `OpenGLDevice.cpp` FBO 缓存与析构兜底回收）
- **允许修改的文件**：`Source/RHI/Src/**`、`Source/CMakeLists.txt`、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`
- **验收标准**：`Submit` 执行 O(n) 整体预校验（含 `CommandListInvalidState`、`InvalidHandle`、`IncompatiblePipeline`、布局与动态偏移对齐）；失败整条拒绝且零 GL 调用；FBO 哈希缓存按 `(附件, mip, layer)` 复用并在 `DestroyTexture` 时自动驱逐；`BeginRenderPass` 按 `isSrgb` 开关 `GL_FRAMEBUFFER_SRGB`；`LoadOp::Clear` 前复位 scissor 与写掩码；`~Device()` 兜底释放泄漏资源并记录 `Warn`。
- **备注**：静态/动态 Debug 构建与 27 项既有测试通过；本机 RTX 3050 上 GL43/GL45 离屏清屏+全屏三角像素读回、未重置 Fence / 附件签名不匹配 / 已销毁纹理的 `Submit` 预校验冒烟通过。

### T07 `Tests/RHI/**` 双档位单测、`ConsumerTest`、全量构建矩阵与导出表自动化核验

- **输入**：`TestPlan.md`、`T06`
- **输出**：`Tests/RHI/{RhiCPUUnitTests.cpp,RhiOpenGLTests.cpp}`、更新 `Tests/CMakeLists.txt` 与 `Tests/ConsumerTest/Main.cpp`
- **允许修改的文件**：`Tests/**`、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`
- **验收标准**：无头确定性单测 100% 通过；本地 RTX 3050 上 `GENERATE(GL43, GL45)` 双档位集成测试 0 跳过全通过（含 `TexCube` 6 面与像素读回一致性）；`windows-msvc` 与 `windows-msvc-shared` 全构型编译测试通过；安装树零 `glad`/`KHR` 与 `dumpbin /EXPORTS` 零 `glad*` 符号自动验证通过。
- **备注**：静态/动态 × Debug/Release/RelWithDebInfo 六组构建零警告，`ctest` 均为 36/36；六组 `MJQRHITests` 均为 9 cases / 554 assertions 全通过且无 skipped。静态与动态 `ConsumerTest` 通过（`Shared=OFF/ON`）。安装树零 `glad`/`KHR`，`MJQEngined.dll` 与 `MJQEngine.dll`（Release/RelWithDebInfo）`dumpbin /EXPORTS` 零 `glad*`。为通过 `CheckCode.py`，修正了 `Source/RHI/**` 与 `Tests/RHI/**` 中的 tidy/format 问题。`CheckCode.py --all --jobs 1` 与 `--jobs 2` 清零；本机默认并行 tidy 会出现进程创建失败。按负责人指令在 T07 完成后停顿，等待独立审查进入 T08。首轮独立审查结论为不通过后，已完成 R01–R11 整改：六组 `ctest` 均为 39/39，六组 `MJQRHITests` 均为 12 cases / 770 assertions 且无 skipped；`CheckCode.py --all --jobs 2`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过；静态/动态 `ConsumerTest` 复验通过。第二轮独立审查结论为修改后通过后，已采纳 R15–R19：槽位世代计数将回绕时退役该槽、稳定 `RHI.FenceStatusAndReset` 在飞断言、修正 `Submit` 注释、补 `DrawIndexed` 缺 BindGroup 用例、合并 `FindSlot`。R14 因与 `PROP-0008` N06「窗口类引用计数为唯一进程级可变状态」冲突，未擅自加入存活 Device 登记表。六组 `ctest` 均为 39/39，六组 `MJQRHITests` 均为 12 cases / 774 assertions 且无 skipped；`CheckCode.py --all --jobs 2`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过；静态/动态 `ConsumerTest` 复验通过。当前停顿，等待独立复审，尚未进入 T08 文档收尾。

### T08 `CheckCode.py` 清零、独立七维度代码审查与文档/交付报告收尾

- **输入**：`AI/Roles/Reviewer.md`、`T07` 全部测试证据
- **输出**：`Docs/Environment/EnvironmentRequirements.md`（E09 修订）、`Scripts/CheckEnvironment.py`、`Docs/Architecture/Modules/RHI.md`、`Docs/Project/{FeatureCapabilities.md,Glossary.md}`、`AGENTS.md`、`Work/Deliveries/RHIAndOpenGLBackend/{DevelopmentReport.md,AutomatedTestReport.md}`
- **允许修改的文件**：`Docs/Environment/EnvironmentRequirements.md`、`Scripts/CheckEnvironment.py`、`Docs/Architecture/Modules/RHI.md`、`Docs/Project/{FeatureCapabilities.md,Glossary.md}`、`AGENTS.md`、`Work/Deliveries/RHIAndOpenGLBackend/**`、`Work/Tasks/RHIAndOpenGLBackend/TaskList.md`（以及审查整改涉及的 `Source/RHI/**`/`Tests/RHI/**`）
- **验收标准**：`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check`、`Scripts/CheckEnvironment.py` 全通过；独立上下文七维度代码审查结论为“通过/修改后通过”；交付报告与文档同步完整，提交关卡 4 验收。
- **备注**：独立七维度审查结论为**通过**（零必须修改项）；已完成 `EnvironmentRequirements.md` E09、`CheckEnvironment.py`、`Docs/Architecture/Modules/RHI.md`、`FeatureCapabilities.md`、`Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/RHIAndOpenGLBackend/` 交付报告收尾，提交关卡 4 验收。

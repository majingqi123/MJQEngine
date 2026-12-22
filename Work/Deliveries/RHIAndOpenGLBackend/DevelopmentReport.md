---
Title: RHI 抽象层与 OpenGL 后端 开发报告
Summary: REQ-0008 RHI 模块与 OpenGL 4.3/4.5+ 后端实际完成内容、改动清单、非实质工程调整、独立代码审查记录及文档影响评估
ReadWhen: 验收 REQ-0008 时；追溯 RHI 模块实施过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0008, PROP-0008, ADR-0007, ../../Tasks/RHIAndOpenGLBackend/ImplementationPlan.md, ../../Tasks/RHIAndOpenGLBackend/TaskList.md
---

# RHI 抽象层与 OpenGL 后端 开发报告

## 1. 完成情况

| 验收标准（`REQ-0008` v2 §4） | 结果 | 证据 |
|---|---|---|
| AC1：需求卡确认（关卡 1） | 满足 | `Work/Requests/REQ-0008-RHIAndOpenGLBackend.md`（v2，`Status: Confirmed`） |
| AC2：方案、Glad 评估、成熟引擎对标、两轮交叉评审与 `ADR-0007`（关卡 2） | 满足 | `Work/Proposals/PROP-0008-RHIAndOpenGLBackend.md`（v3，`Approved`）；`Work/Proposals/PROP-0008-ThirdParty-Glad.md`（`Final`）；`Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`（`Approved`） |
| AC3：`ThirdParty/Glad/` 隔离与零导出符号泄漏 | 满足 | `ThirdParty/Glad/`（离线预生成 `gl:core=4.6 --mx` 3 文件 `271,799` B + `LICENSE` + `CMakeLists.txt` + `Upstream.md`）；`CMake/Dependencies.cmake` `block(SCOPE_FOR VARIABLES)` + `SYSTEM`；安装树 `0` 个 `glad`/`KHR` 头文件；`dumpbin /EXPORTS` 确认 `MJQEngined.dll` 零 `glad*` 导出符号 |
| AC4：`Source/RHI/` 实现、Layer 1 单向 DAG 与录制期零 GL 调用 | 满足 | 10 个公共头文件（100% 纯 ASCII、零 `<windows.h>`/`<GL/...>`/`<glad/...>`）+ 14 个内部实现文件；`MJQRHI` 仅 `PUBLIC` 依赖 `MJQ::Core`（零依赖 `MJQ::Platform`、零修改 `Source/Core/**`）；`CommandList` 纯 CPU 连续字节流录制 |
| AC5：Static/Shared 全构型零警告编译与 E1 契约 | 满足 | `windows-msvc` 与 `windows-msvc-shared` 的 Debug/Release/RelWithDebInfo 全部零警告编译（零 `C4251`、全 `noexcept`）；`CheckCode.py --all --jobs 2` 77 文件全部通过 |
| AC6：公共头文件纯 ASCII、自包含与英文 Doxygen 注释 | 满足 | 10 个头文件 0 个非 ASCII 字节，`-Wdocumentation` 零告警 |
| AC7：`Tests/RHI/**` 双档位单测（0 跳过）、`ConsumerTest` 与自动门禁 | 满足 | `MJQRHITests` 12 cases / 774 assertions 全通过且本地 RTX 3050 **0 跳过**；6 预设 `ctest` 均 `39/39` 通过；Static/Shared `ConsumerTest`、`CheckDocs.py`、`GenerateDocIndex.py --check`、`CheckEnvironment.py --ci` 全通过（详见 `AutomatedTestReport.md`） |
| AC8：文档同步与交付报告收尾（关卡 4） | 满足 | `Docs/Environment/EnvironmentRequirements.md`（E09）、`Scripts/CheckEnvironment.py`、`Docs/Architecture/Modules/RHI.md`、`FeatureCapabilities.md`、`Glossary.md`、`AGENTS.md` 及本交付目录 |

## 2. 改动内容

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `ThirdParty/Glad/{include/glad/gl.h,include/KHR/khrplatform.h,src/gl.c,LICENSE,CMakeLists.txt,Upstream.md}` | `glad2 v2.0.8` 离线预生成纯 C99 `gl --mx` 源码与来源/SHA-256 说明 |
| 新增 | `Source/RHI/Include/MJQ/RHI/{RhiError,RhiHandles,RhiTypes,Resources,Pipeline,SwapChain,RenderPass,CommandList,Device,RHI}.h` | `RHI` 10 个纯 ASCII、自包含公共头文件（含英文 Doxygen） |
| 新增 | `Source/RHI/Src/{CommandEncoder.h,CommandListInternal.h,CommandList.cpp,RhiError.cpp,RhiTypes.cpp}` | CPU 连续字节流延迟 `CommandList`、错误码与像素格式元数据实现 |
| 新增 | `Source/RHI/Src/OpenGL/{WglContextWin32.{h,cpp},OpenGLDevice.{h,cpp},OpenGLOps.h,OpenGL43Ops.cpp,OpenGL45Ops.cpp,OpenGLResources.cpp,OpenGLSubmit.cpp}` | 两阶段 Win32 WGL 引导、`GL43`/`GL45` 双路径机械隔离、资源/FBO 缓存、`Submit` 整体预校验与回放器 |
| 新增 | `Tests/RHI/{RhiCPUUnitTests.cpp,RhiOpenGLTests.cpp}` | 无头确定性单测 + `GL43`/`GL45` 双档位硬件 GPU 集成与像素读回测试 |
| 新增 | `Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`、`Docs/Architecture/Modules/RHI.md` | 架构决策记录（`Approved`）与模块架构说明 |
| 新增 | `Work/Requests/REQ-0008-RHIAndOpenGLBackend.md`、`Work/Proposals/PROP-0008-{RHIAndOpenGLBackend,ThirdParty-Glad}.md`、`Work/Tasks/RHIAndOpenGLBackend/{ImplementationPlan,TaskList,TestPlan}.md`、`Work/Deliveries/RHIAndOpenGLBackend/{DevelopmentReport,AutomatedTestReport}.md` | 需求、方案、第三方评估、任务规划与交付报告 |
| 修改 | `CMake/{Dependencies.cmake,PackageConfig.cmake}`、`Source/CMakeLists.txt` | 接入 `ThirdParty/Glad`、`MJQRHI` / `MJQ::RHI`、合入 `MJQEngine` 与静态导出集 |
| 修改 | `Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp` | 注册 `MJQRHITests` 并扩展 `ConsumerTest` 验证 `Device::IsBackendSupported` 与 `CommandList` |
| 修改 | `Docs/Environment/EnvironmentRequirements.md`、`Scripts/CheckEnvironment.py` | 同步 E09 为最低 OpenGL 4.3 Core（默认 4.3、可选 4.5+ DSA），注明 E10 保持不变 |
| 修改 | `Docs/Project/{FeatureCapabilities.md,Glossary.md}`、`AGENTS.md` | 更新 `RHI` 实现状态、术语表、文档索引与当前任务 |

## 3. 与方案的偏差

无实质性偏离（公共 API/ABI、模块职责与依赖方向均严格符合 `PROP-0008` v3 / `ADR-0007`）。存在以下 2 项**内部非实质工程调整**：

1. **新增私有访问桥接 `CommandListInternal.h`（`friend struct CommandListAccess`）**：为在不改变 `CommandList` 公共方法签名的前提下让 `OpenGLSubmit.cpp` 读取已结束的字节流，在 `CommandList.h` 声明私有友元 `CommandListAccess`。
2. **Win32 `Device` 跨设备句柄标签**：按 `ADR-0007` N06“窗口类引用计数为唯一进程级可变状态”约束，未新增进程级存活 `Device` 登记表，而采用 `MakeDeviceTag(impl)`（16 位指针哈希混入世代高位）实现跨设备隔离；极端先毁再同地址复用场景视为跨设备非法调用。

## 4. 独立代码审查记录

- **实施自查与交叉**：实现者（Grok）完成 `T01`～`T07` 后进行了两轮内部整改（R01–R19 闭环）；随后由独立只读会话（Gemini Hydrogen）严格按 `AI/Roles/Reviewer.md` 七维度标准对全部目标文件与实测证据进行独立复核。
- **独立审查结果**：**通过**（0 项必须修改、0 项阻断性建议修改；2 条仅供参考记录：`R20` `MakeDeviceTag` 地址复用边界说明与 `R21` 待收尾 `T08` 文档）。

## 5. 文档影响评估

- **结论**：需要更新以下文档，且已全部更新就绪。
- **已更新**：`Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`、`Docs/Architecture/Modules/RHI.md`、`Docs/Environment/EnvironmentRequirements.md`、`Scripts/CheckEnvironment.py`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md`、`Work/Tasks/RHIAndOpenGLBackend/{ImplementationPlan,TaskList,TestPlan}.md` 及本交付目录。
- **无需更新的理由**：`SystemArchitecture.md` 与 `ADR-0004` 定义的 Layer 1 边界与实际实现一致，无需改动。

## 6. 遗留问题

无阻塞遗留问题。CI Mesa `llvmpipe` 软件渲染回归（E10）与未来 Vulkan / DirectX 12 后端均按 `REQ-0008` 关卡 1 决策保留为独立后续任务。

## 7. 其他交付物

- 自动测试报告：[AutomatedTestReport.md](AutomatedTestReport.md)

## 验收结论（负责人）

- **结论**：Accepted（2026-12-22 通过关卡 4 验收）
- **日期**：2026-12-22
- **意见**：RHI 抽象层与 OpenGL 4.3/4.5+ 双路径后端实现、双模式测试及文档交付验收通过；下一任务确定为 `REQ-0009`（`Debug` 模块设计与实现）。

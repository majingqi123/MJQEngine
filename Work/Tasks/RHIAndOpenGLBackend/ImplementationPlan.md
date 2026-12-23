---
Title: RHI 抽象层与 OpenGL 后端 实施计划
Summary: 按 ADR-0007 与 PROP-0008 v3 分 8 个任务实施 Glad v2.0.8 离线隔离接入、MJQ::RHI 公共头文件、CPU 延迟 CommandList、Win32 WGL + OpenGL 4.3/4.5+ 双路径后端、双模式测试及文档交付
ReadWhen: 实施 REQ-0008 时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0008, PROP-0008, ADR-0007
---

# RHI 抽象层与 OpenGL 后端 实施计划

## 1. 依据

- **需求**：`REQ-0008`（版本 2，`Status: Confirmed`）
- **方案**：`PROP-0008`（版本 3，`Status: Approved`，含附件 `PROP-0008-ThirdParty-Glad.md`）
- **决策**：`ADR-0007`（`Status: Approved`）
- **授权**：关卡 2 已批准、权限等级 **L2**（允许修改范围见第 3 节；当前按负责人指令仅完成计划与任务列表，待指令后启动实施）。

## 2. 实施步骤

按严密依赖顺序分为 8 个任务（详见 `TaskList.md`）：

1. **T01（`Glad v2.0.8` 离线预生成归档与 CMake 双模式骨架）**：离线两步前验证并生成 `gl:core=4.6 --mx` 纯 C99 源码至 `ThirdParty/Glad/`（双提交留痕 + `Upstream.md`），配置 `CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`Source/CMakeLists.txt`（含最小 `MJQRHI` 占位编译）并验证静态/动态构建与 `cmake --install` 导出闭环。
2. **T02（`RHI` 公共头文件与错误码/句柄/枚举/描述体 ABI）**：实现 `RhiError.h/.cpp`、`RhiHandles.h`、`RhiTypes.h/.cpp`（含 `GetFormatInfo`）、`Resources.h`、`Pipeline.h`、`SwapChain.h`、`RenderPass.h`、`RHI.h`，确保纯 ASCII、自包含、完整英文 Doxygen 注释与零 `C4251`。
3. **T03（CPU 侧延迟 `CommandList` 与无 GPU 确定性编码）**：实现 `CommandList.h/.cpp`（连续字节流缓冲、粘性错误状态机、录制期零 GL 调用）。
4. **T04（Win32 两阶段 WGL 引导、单 `HGLRC` 上下文与 `GladGLContext` 机械隔离）**：实现 `Device` 骨架、引用计数窗口类、两阶段 WGL 引导与 5 个 WGL 扩展指针加载、`GL43` 置空未授权 4.4/4.5+ 入口、`GL_KHR_debug` 与 `SwapChain` 管理（固定 `m_pixelFormatIndex`、重复 `HWND` 防护、最小化 `{0, 0}` 与 `SetSwapChainVsync`）。
5. **T05（OpenGL `GL43` / `GL45` 双路径资源、管线与同步实现）**：拆分 `OpenGL43Ops.cpp` 与 `OpenGL45Ops.cpp`，实现 `Buffer`、`Texture`（`Tex2D` + `TexCube` + 持久化暂存缓冲 top-down 行序翻转 + `GenerateMipmaps` + `ReadbackTexture`）、`Sampler`、`Shader`、`BindGroupLayout`/`BindGroup`、`GraphicsPipeline`（含 `ClipDepthMode` 裁剪控制与 `UnsupportedClipDepthMode`）与 `Fence`/`WaitIdle`。
6. **T06（FBO 哈希缓存、`Submit` 整体预校验与命令回放器）**：实现 `Submit` O(n) 预校验（全句柄/状态/Pass 配对/布局与对齐/附件签名）、动态 `RenderPass` FBO 哈希缓存与 `DestroyTexture` 驱逐、后端不变量（无缝 Cubemap、`Clear` 掩码复位、`GL_FRAMEBUFFER_SRGB` 切换）与完整命令回放。
7. **T07（`Tests/RHI/**` 单元测试、`ConsumerTest`、全量预设矩阵与导出表自动化核验）**：落地无头确定性单测与 `GENERATE(GL43, GL45)` 双档位 GPU 集成测试（含 `TexCube` 6 面与像素读回一致性），更新 `ConsumerTest`，跑通 6 组构建/测试矩阵、安装树零 `glad`/`KHR` 检查与 `dumpbin /EXPORTS` 零 `glad*` 符号核验。
8. **T08（`CheckCode.py` 清零、独立七维度代码审查与文档/交付收尾）**：完成 `CheckCode.py --all`、独立上下文七维度审查与整改闭环，同步更新 `EnvironmentRequirements.md` E09、`Scripts/CheckEnvironment.py`、`Docs/Architecture/Modules/RHI.md`、`FeatureCapabilities.md`、`Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/RHIAndOpenGLBackend/` 交付报告。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `ThirdParty/Glad/**` | `glad2 v2.0.8` `--reproducible` `gl:core=4.6 --mx` 纯 C99 源码、`LICENSE`、`CMakeLists.txt`、`Upstream.md` |
| 新增 | `Source/RHI/**` | `MJQ::RHI` 公共头文件（`Include/MJQ/RHI/*.h`）与内部实现（`Src/*.cpp`、`Src/OpenGL/*.{h,cpp}`） |
| 新增 | `Tests/RHI/**` | Catch2 单元测试（无头确定性测试 + 双档位 OpenGL 4.3/4.5+ 集成与像素读回测试） |
| 新增 | `Docs/Architecture/Modules/RHI.md` | Layer 1 `RHI` 模块正式架构与 API 文档（关卡 4 验收生效） |
| 新增 | `Work/Deliveries/RHIAndOpenGLBackend/**` | `DevelopmentReport.md`、`AutomatedTestReport.md` |
| 修改 | `CMake/{Dependencies.cmake,PackageConfig.cmake}` | 接入 `ThirdParty/Glad` 与 `MJQRHI` 安装/导出闭环 |
| 修改 | `Source/CMakeLists.txt` | 新增 `MJQRHI` / `MJQ::RHI` 并合入 `MJQEngine` |
| 修改 | `Tests/{CMakeLists.txt,ConsumerTest/Main.cpp}` | 注册 `MJQRHITests` 与更新消费端 `RHI` 烟雾验证 |
| 修改 | `Scripts/CheckEnvironment.py` | 同步 E09 提示文案（OpenGL 4.3 默认 / 4.5+ 可配） |
| 修改 | `Docs/Environment/EnvironmentRequirements.md` | 修订 E09 OpenGL 基线并注明 E10 保持不变 |
| 修改 | `Docs/Project/{FeatureCapabilities.md,Glossary.md}`、`AGENTS.md` | 验收后更新能力台账、术语表、文档索引与当前任务 |
| 修改 | `Work/Tasks/RHIAndOpenGLBackend/**` | 持续更新 `TaskList.md` 进度与测试计划状态 |

不在此表中的文件（如 `Source/Core/**`、`Source/Platform/**`）不得修改；确需修改时，先停下来说明原因。

## 4. 接口变化

- 新增 `MJQ::RHI` 公共头文件集（`<MJQ/RHI/RHI.h>` 等 10 个头文件，详见 `ADR-0007` 与 `PROP-0008` v3 §6）。
- `MJQ::Core` 与 `MJQ::Platform` 现有公共 API **零修改**。

## 5. 测试

详见 `TestPlan.md`。核心分为无头确定性单测（CI 100% 必跑）、本地 RTX 3050 `GL43`/`GL45` 双档位实机集成测试（要求 0 跳过）、静态/动态 `ConsumerTest`、安装树与 `dumpbin /EXPORTS` 自动化检查，以及 `CheckCode.py` / `CheckDocs.py` / `GenerateDocIndex.py`。

## 6. 风险与回退

- **风险 1**：静态模式下 `$<TARGET_OBJECTS:glad>` 随 `MJQRHI` 导出触发 CMake `target requires target not in export set`。**回退**：经核查可复现 `ThirdParty/GLFW` 模式；如受阻则在 `ThirdParty/Glad` 调整为直接把 `gl.c` 源码路径传给 `MJQRHI` 或静态内部库 + `$<LINK_ONLY:...>`，不改变任何 C++ API/ABI。
- **风险 2**：`GL43` 路径在 4.6 驱动上误用 4.5 DSA 入口。**应对**：独立 `OpenGL43Ops.cpp` / `OpenGL45Ops.cpp` 翻译单元 + `GL43` 下主动置空 `GladGLContext` 4.4/4.5+ DSA 指针。

## 7. 文档影响预估

- 阶段 2 已转写 `Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`；
- 阶段 4～5 需更新：`Docs/Environment/EnvironmentRequirements.md`（E09）、`Docs/Architecture/Modules/RHI.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md`（含索引与当前任务），以及交付报告。

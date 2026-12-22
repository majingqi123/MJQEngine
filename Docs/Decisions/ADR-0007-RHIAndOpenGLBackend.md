---
ID: ADR-0007
Title: RHI 抽象层与 OpenGL 4.3/4.5+ 后端设计
Summary: 确定 MJQEngine Layer 1 RHI 现代显式抽象（单 Device 64 位世代句柄、4x8 BindGroup 分组、动态 RenderPass + FBO 缓存、连续字节流延迟 CommandList）与 OpenGL 4.3（默认非 DSA）/ 4.5+（可选 DSA + glClipControl）双路径 WGL 后端及 Glad v2.0.8 离线隔离接入方案
ReadWhen: 设计或实现 RHI 模块、对接 Glad、升级 OpenGL 后端，以及上层 Renderer/Runtime 对接 GPU 资源、管线、渲染通道或交换链时
Status: Approved
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: PROP-0008, REQ-0008, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ../../Work/Proposals/PROP-0008-ThirdParty-Glad.md
Supersedes:
SupersededBy:
---

# ADR-0007 RHI 抽象层与 OpenGL 4.3/4.5+ 后端设计

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成阶段 2 前两个运行时模块 `Core`（Layer 0，`ADR-0005`）与 `Platform`（Layer 1，`ADR-0006`），现进入 Layer 1 `RHI`（Rendering Hardware Interface）模块的设计与实现，为后续 `Renderer`（前向渲染、天空盒、基础光照、`Debug` 线框）与 `Runtime`（交换链尺寸同步、`Present`、`WaitIdle`）提供与图形 API 解耦的显式 GPU 抽象。

在关卡 1 需求确认（`REQ-0008` v2）中，项目负责人已明确：
- 任务级别为 **L 级**（完整四道关卡 + `Glad` 评估 + 外部异源交叉评审 + 本 ADR）；
- 偏好采用现有成熟 OpenGL 加载器（`glad`）；
- **OpenGL 后端同时支持 OpenGL 4.3 Core 及 OpenGL 4.5+ Core，默认以 OpenGL 4.3 Core 运行，用户显式配置后可切换为 OpenGL 4.5+ Core**（随本方案同步修订 `EnvironmentRequirements.md` E09）；
- 1.0 聚焦完整图形管线闭环（不含 Compute/MSAA/光追），内置无窗口离屏上下文（Headless）与 CPU 像素读回能力；
- GitHub 托管 Windows CI 上的 Mesa `llvmpipe` 软件渲染（E10）维持独立后续任务。

## 2. 要解决的问题

1. 确立按现代显式图形 API（Vulkan 1.3 / DirectX 12）概念设计的 `MJQ::RHI` 公共抽象层，消除 OpenGL 状态机泄漏与隐式全局可变单例，并严格遵守 `ADR-0002` E1（无异常/RTTI、`noexcept`）与 `ADR-0004`（零 `C4251`、零依赖 `Platform`、CPU 延迟命令录制）。
2. 确立 OpenGL 4.3 Core（默认非 DSA 路径）与 OpenGL 4.5+ Core（可选 DSA + 核心 `glClipControl` 路径）的机械化分流与能力上报契约。
3. 确立 Win32 两阶段 WGL 上下文引导、单 `HGLRC` 多 `HDC` 切换、`SwapChain` 固定像素格式及资源/栅栏同步语义。
4. 确立 `glad v2.0.8` 的离线隔离接入形态，确保零构建期 `jinja2` 依赖、零全局 OpenGL/WGL 函数指针表及零 `MJQEngine.dll` 符号导出泄漏。

## 3. 候选方案

详细设计与一手实核证据见 [PROP-0008](../../Work/Proposals/PROP-0008-RHIAndOpenGLBackend.md)（Version 3）及附件 [PROP-0008-ThirdParty-Glad.md](../../Work/Proposals/PROP-0008-ThirdParty-Glad.md)：

- **决策点 A（GPU 资源句柄与归属）**：A1 单导出 `Device` 宿主 + 64 位强类型世代句柄 `Core::Handle<Tag>`（混入 `deviceTag`）；A2 独立纯虚资源接口指针；A3 独立 `Impl*` RAII 资源类。
- **决策点 B（资源绑定模型）**：B1 显式 `BindGroupLayout` + `BindGroup` 分频分组（4 组 × 8 槽，`slot = group * 8 + binding`）；B2 按字符串反射设 Uniform；B3 全局扁平槽位。
- **决策点 C（渲染通道与帧缓冲）**：C1 动态 `BeginRenderPass` + 管线附件格式签名 + OpenGL 内部 FBO 哈希缓存；C2 预烘焙 `RenderPass` + `Framebuffer` 双对象；C3 散装 `SetRenderTarget`。
- **决策点 D（`CommandList`、OpenGL 双路径、WGL 与 `Glad`）**：D1 连续字节流延迟 `CommandList` + 两阶段 WGL 引导与单 `HGLRC` 切换 + 机械分流 `GL43`/`GL45` 双路径 + 离线预生成 `glad v2.0.8` `gl --mx`（`Device::Impl` 内置加载 5 个 WGL 指针，无 `wgl.c`）；D2 堆分配多态命令队列 + 构建期 Python `glad` 生成；D3 即时直调 OpenGL + 全局加载器。

## 4. 方案对比

| 决策点 | 对比结论 |
|---|---|
| 决策点 A（A1 vs A2/A3） | A1 零 `C4251`、O(1) 悬空/跨设备检测、零虚函数开销，且天然适配 `Renderer` 句柄映射；A2/A3 增加虚表或大量跨类所有权样板。 |
| 决策点 B（B1 vs B2/B3） | B1 直接对齐 Vulkan `DescriptorSet`/WebGPU `BindGroup`，且 32 槽完全落在 GL 4.3 规范最低保证的 36 个 UBO 绑定点与 80 个采样单元内；B2 破坏 Vulkan/DX12 可演进性，B3 缺少分频分组。 |
| 决策点 C（C1 vs C2/C3） | C1 对齐 Vulkan 1.3 Dynamic Rendering 与 DX12 RenderPass，显著减少 1.0 `Renderer` 样板；C2 样板翻倍，C3 违背显式 API 原则。 |
| 决策点 D（D1 vs D2/D3） | D1 满足 CPU 延迟录制预留、彻底消除全局 GL/WGL 函数指针表、在 4.6 机器上机械保证 `GL43` 纯度且构建零 `jinja2` 依赖（`0.26 MB`）；D2 增加碎堆与构建依赖，D3 违反 `ADR-0004`。 |

## 5. 决策

- **采用**：**A1 + B1 + C1 + D1** 组合，核心冻结契约如下（完整公共结构体字段、签名与错误码表见 `PROP-0008` v3 §6.1–§6.7）：
  1. **`Glad v2.0.8` 离线隔离与双模式 CMake 导出**：
     - 上游 `Dav1dde/glad` Tag `v2.0.8`（Commit `73db193f853e2ee079bf3ca8a64aa2eaf6459043`，生成代码 `SPDX-License-Identifier: (WTFPL OR CC0-1.0) AND Apache-2.0`，`khrplatform.h` 为 `MIT`）。离线 `--reproducible` 仅生成 `gl:core=4.6 --mx` 的 3 个纯 C99 文件（`include/glad/gl.h`、`include/KHR/khrplatform.h`、`src/gl.c`，共 `275,896` B），不引入 `wgl.c`/`wgl.h`。
     - `ThirdParty/Glad/CMakeLists.txt` 构建 `OBJECT` 库 `glad`，经 `CMake/Dependencies.cmake` 的 `if(NOT TARGET glad)` + `block(SCOPE_FOR VARIABLES)`（`CMAKE_COMPILE_WARNING_AS_ERROR=OFF`）+ `add_subdirectory(... SYSTEM)` 隔离接入；`ThirdParty/Glad/Upstream.md` 同时记录生成与 LF 规范化字节/哈希。
     - `MJQRHI`（`ALIAS MJQ::RHI`）仅 `PUBLIC` 依赖 `MJQCore`（零依赖 `MJQPlatform`），`PRIVATE` 链接 `opengl32;gdi32;user32`。动态模式合入单一 `MJQEngine.dll`，静态模式随 `MJQCore`/`MJQPlatform`/`MJQRHI` 导出，安装树严禁出现 `glad/`/`KHR/` 头文件，`MJQEngine[d].dll` 导出表须自动化验证零 `glad*` 符号。
  2. **公共 ABI、错误码与句柄（`RhiError.h`、`RhiHandles.h`、`RhiTypes.h`、`Resources.h`、`Pipeline.h`、`SwapChain.h`、`RenderPass.h`）**：
     - `RhiError : std::uint32_t`（`512..525`：含 `UnsupportedClipDepthMode = 524`、`IncompatiblePipeline = 525`）复用 `Core::ErrorCode::RhiBase = 512`，零修改 `Source/Core/`；9 类 64 位世代句柄混入 `deviceTag` 防跨设备误用；`CompareOp::AlwaysPass`、`CullMode::Disabled` 避开宏冲突；全模块无 `I` 前缀、零 STL 成员、零 `std::span`/`std::string_view` 结构体成员或返回值。
     - 左上角视口/裁剪原点、默认 `FrontFace::Clockwise`、`BindGroup`（`4 × 8` 上限，`slot = group * 8 + binding`）、`ShaderFormat::GlslSource`（预留 `Spirv`/`Dxil`）、`Tex2D` 与 `TexCube`（面序 `0:+X..5:-Z`）、`SwapChainDesc`、动态 `RenderPassBeginDesc`（支持 `SwapChain` 或最多 4 个离屏附件；1.0 暂不含通用 `CopyBuffer`/`CopyTexture` 与模板测试）。
  3. **延迟 `CommandList`、`Device` 与行序/`Submit`/`Fence` 契约（`CommandList.h`、`Device.h`）**：
     - `CommandList`（`Impl*`）纯 CPU 连续字节流录制（任意线程可录，单实例非线程安全，误用置粘性 `CommandListInvalidState`）。
     - `Device`（`Impl*`）严格绑定创建线程（Debug `MJQ_ASSERT`，Release `~Device()` 保留轻量线程校验日志）；`Submit` 先执行 O(n) 整体预校验（状态、存活未触发 `Fence`、全句柄有效、Pass 配对、绑定布局与对齐、附件签名一致），失败整条拒绝且零 GL 调用；`WaitForFence` 携带 `GL_SYNC_FLUSH_COMMANDS_BIT`。
     - `UpdateTexture` 与 `ReadbackTexture` 的 CPU 数据恒为 **top-down（row 0 = 顶部）**（同适用于 `Tex2D` 与 `TexCube` 6 面），OpenGL 后端复用 `Device::Impl` 暂存缓冲执行内部行翻转并上报 `DeviceCapabilities::uvOriginBottomLeft = true`。
  4. **OpenGL 4.3/4.5+ 双路径机械隔离与 Win32 两阶段 WGL 契约**：
     - `OpenGLVersion::GL43`（默认）请求 4.3 Core，加载 `GladGLContext` 后将未授权 4.4/4.5+ DSA 入口指针置空 `nullptr`，且拆分为 `OpenGL43Ops.cpp` 与 `OpenGL45Ops.cpp` 两个翻译单元；`OpenGLVersion::GL45`（可选）请求 4.5 Core 并启用 DSA 与核心 `glClipControl`（不支持返回 `UnsupportedVersion`，不静默降级）。`CreateGraphicsPipeline` 在 `!supportsZeroToOneClipDepth` 时遇到非 `MinusOneToOne` 返回 `UnsupportedClipDepthMode`。
     - Win32 通过 `GetModuleHandleExW` 获取真实 `HINSTANCE`，使用自旋锁保护的引用计数注册/注销 `"MJQEngine_RHI_DummyWindow"`（RHI 唯一进程级状态）；两阶段 WGL 引导（Bootstrap 窗口加载 5 个 WGL 扩展指针至 `Device::Impl` 后销毁 → 正式 Dummy 窗口选定含 `WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB` 与 `D24S8` 的统一 `m_pixelFormatIndex` 并创建单 `HGLRC`）。
     - `CreateSwapChain` 禁止对同一 `HWND` 重复创建，校验格式兼容并复用 `m_pixelFormatIndex`；最小化 `{0, 0}` 时 `BeginRenderPass`/`Present` 为安全空操作；`BeginRenderPass` 按 `FormatInfo::isSrgb` 显式开关 `GL_FRAMEBUFFER_SRGB`；`Device` 初始化启用 `GL_TEXTURE_CUBE_MAP_SEAMLESS`，`LoadOp::Clear` 前复位 scissor 与写掩码；`~Device()` 兜底释放泄漏资源并输出 `Warn` 日志。
- **理由**：在严守 `ADR-0001`/`ADR-0002`/`ADR-0004`/`ADR-0005`/`ADR-0006` 全部约束下，提供真正现代显式、零全局 GL/WGL 指针、机械隔离 4.3/4.5 双路径且可平滑演进至 Vulkan/DX12 的 Layer 1 图形基础设施。

## 6. 后果

- **带来的约束**：后续 `Source/RHI/` 实现、同步修订的 `EnvironmentRequirements.md` E09（最低 4.3 Core，默认 4.3、可配 4.5+，注明 E10 CI Mesa 保持 4.5 不变），以及下游 `Renderer`（按 `supportsZeroToOneClipDepth` 选择投影、按 `uvOriginBottomLeft` 与 `layout(binding = G*8+B)` 编写着色器）与 `Runtime` 均须严格遵守本 ADR。
- **风险**：
  1. `Glad` `OBJECT` 库随静态 `MJQRHI` 导出与 `MJQEngine.dll` 零导出符号闭环须在阶段 3 任务 1 通过 `cmake --install`、`ConsumerTest` 与 `dumpbin /EXPORTS` 实测确认；
  2. 多线程命令录制调度与 `GL43` 缺 `GL_ARB_clip_control` 时的渲染器回退策略须在对应后续模块设计时重点复核。
- **以后可能需要重新评估的条件**：
  1. 若未来 1.0 之后引入 Compute Pipeline、MSAA、Vulkan/DX12 后端或 GLSL→SPIR-V 统一着色器管线，通过新需求与新 ADR 扩展；
  2. 若未来 CI 接入 Mesa `llvmpipe`（E10），按独立任务评估预编译包与渲染回归对比。

## 7. 交叉评审意见摘要

- **外部独立只读审查（两轮）**：
  - **第一轮（`PROP-0008` v1，结论：不通过，R01–R19）**：指出 WGL 两阶段引导与像素格式兼容（R01/R02）、线程归属（R03）、`Submit` 预校验语义（R04）、top-down 行序契约（R05）、`GL43` 能力缺口错误码（R06）、`GL43`/`GL45` 机械隔离（R07）、`wgl.c` 全局指针（R08）及结构体字段/宏冲突/不变量/对标可核性/CMake 与测试策略（R09–R19），已于 `PROP-0008` v2 与附件修订版全部采纳关闭。
  - **第二轮复审（`PROP-0008` v2，结论：修改后通过，N01–N08）**：确认 R01–R08 全部修复且无新增必须修改项；随后于 `PROP-0008` v3 全部吸收 N01–N08（恢复 `Device::IsBackendSupported`/`Create` 与全量方法签名、明确 `GL_FRAMEBUFFER_SRGB` 切换、`CommandList` 粘性错误与 `Submit` 布局对齐预校验、`TexCube` 行序与暂存缓冲复用、`WaitForFence` 刷新位与窗口类唯一进程级状态登记）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-22
- **取代的 ADR**：无

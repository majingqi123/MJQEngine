---
ID: PROP-0008
Version: 3
Title: RHI 抽象层与 OpenGL 后端设计方案
Summary: 确定 MJQEngine Layer 1 RHI 现代显式抽象（64 位世代句柄 Device、BindGroup 分组绑定、动态 RenderPass + FBO 缓存、连续字节流延迟 CommandList）与 OpenGL 4.3（默认非 DSA）/ 4.5+（可选 DSA + glClipControl）双路径 WGL 后端及 Glad v2.0.8 离线隔离接入方案（A1/B1/C1/D1）
ReadWhen: 审批本方案时；实施 REQ-0008 编码与转写 ADR-0007 时
Status: Approved
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Level: L
Related: REQ-0008, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, PROP-0008-ThirdParty-Glad.md, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/Platform.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md, ../../Docs/Standards/ThirdPartyPolicy.md, ../../Docs/Testing/TestingStrategy.md
---

# PROP-0008 RHI 抽象层与 OpenGL 后端设计方案

## 1. 问题

- **对应需求**：`REQ-0008`（版本 2，`Status: Confirmed`）
- **要解决的问题**：为 MJQEngine Layer 1 `RHI` 模块确立严格面向现代显式图形 API（Vulkan / DirectX 12）设计的公共抽象层与 1.0 OpenGL 4.3 / 4.5+ Core 后端，满足 `ADR-0002` E1（无异常/RTTI、全 `noexcept`）、`ADR-0004`（零 `C4251`、`MJQ::RHI` 零依赖 `Platform`、CPU 延迟命令录制）与 `ADR-0005`/`ADR-0006`（左手列主序 + `ClipDepthMode`、`GWLP_HINSTANCE` 单次 `SetPixelFormat` 与 `{0, 0}` 最小化跳过）全部硬性约束，同时**支持 OpenGL 4.3 Core 默认路径与用户显式配置 OpenGL 4.5+ Core 路径**。
- **决策点**：本方案需要负责人最终拍板以下 4 个正交技术决策点：
  1. **决策点 A（GPU 资源句柄与对象归属模型）**：采用单导出 `Device` 宿主 + 64 位强类型世代句柄 `Core::Handle<Tag>`（A1，推荐），还是独立纯虚资源接口指针（A2）或独立 `Impl*` RAII 资源类（A3）？
  2. **决策点 B（着色器资源绑定模型与 OpenGL 槽位映射）**：采用显式 `BindGroupLayout` + `BindGroup` 分频分组与固定步幅确定性映射 OpenGL 槽位（B1，推荐），还是字符串反射设 Uniform（B2）或 D3D11 风格全局扁平槽位（B3）？
  3. **决策点 C（渲染通道与帧缓冲模型）**：采用面向 Vulkan 1.3 / DX12 的显式动态 `BeginRenderPass(RenderPassBeginDesc)` + 管道附件格式签名 + OpenGL 内部 FBO 哈希缓存（C1，推荐），还是 Vulkan 1.0 风格预烘焙 `RenderPassHandle` + `FramebufferHandle` 双对象（C2）或 OpenGL 散装 `SetRenderTarget`（C3）？
  4. **决策点 D（`CommandList` 编码、OpenGL 4.3/4.5+ 双档位、WGL 上下文与 `Glad` 接入）**：采用连续字节流 CPU 延迟 `CommandList` + 两阶段 WGL 引导与单 `HGLRC` 表面切换 + 严格分流 `GL43`（默认非 DSA）/ `GL45`（可选 DSA + 核心 `glClipControl`）双层后端 + 离线预生成 `glad v2.0.8` `gl --mx` `OBJECT` 归并（D1，推荐），还是多态堆分配命令队列 + 构建期 Python `glad` 生成（D2）或即时直调 OpenGL 模式（D3）？

## 2. 现状分析

- **已实查事实（Fact）**：
  1. **CMake 与导出面**：`Source/CMakeLists.txt` 当前包含 `MJQCore` 与 `MJQPlatform`（动态模式下为 `OBJECT` 库合入单一 `MJQEngine.dll`，静态模式下为 `STATIC` 库）；`CMake/PackageConfig.cmake` 当前导出 `MJQEngine`（静态另导 `MJQCore MJQPlatform`）并安装 `Core/Include` 与 `Platform/Include`；`CMake/CompilerOptions.cmake` 已提供 `MJQBuildOptions` 与 `MJQPlatformOptions`（`NOMINMAX`、`WIN32_LEAN_AND_MEAN`、`UNICODE`、`_UNICODE`）。根 `CMakeLists.txt` 已启用 `LANGUAGES C CXX`。
  2. **可复用 Layer 0 / Layer 1 设施**：
     - `Core`（`ADR-0005`）已提供 `ErrorCode::RhiBase = 512`（`512..767`）、`Result<T>`、`Handle<Tag, std::uint64_t>`（低 32 位索引 + 高 32 位世代，`0` 保留无效）、`Allocator` / `SystemAllocator` / `LinearAllocator`、`Logger`、`NativeWindowHandle`、`ClipDepthMode`（`ZeroToOne`、`ReversedZeroToOne`、`MinusOneToOne`）与 `MJQ_ENABLE_BITMASK_OPERATORS`，**零需修改 `Source/Core/`**。
     - `Platform`（`ADR-0006`）已实现 `GLFW_NO_API` 纯 OS 窗口，Win32 `NativeWindowHandle.display` 取 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)`，最小化时 `GetFramebufferSize()` 返回 `{0, 0}`。
  3. **硬件与 CI 环境现状**：
     - 本机实查 GPU：`NVIDIA GeForce RTX 3050`（驱动 `32.0.15.6094`）与 `Intel(R) Graphics`（驱动 `32.0.101.9177`），均支持 OpenGL 4.3/4.5+ Core 实机测试；
     - `.github/workflows/CI.yml` 在托管 `windows-2022` 运行器上执行，无硬件 OpenGL 4.3+ GPU（且关卡 1 已确认 CI Mesa `llvmpipe` 维持独立后续任务）；
     - `Tests/ConsumerTest/Main.cpp` 在 CI 中也会运行，因此 `ConsumerTest` 对 `RHI` 的验证应聚焦无 GPU 依赖的 ABI/CPU 录制/参数校验路径。
  4. **第三方加载器实查**：仓库当前无 OpenGL 加载器，`.venv` 不含 `jinja2`；`Dav1dde/glad` `v2.0.8` 预生成纯 C99 `gl --mx` 产物仅 `275,896` B（详见附件 [PROP-0008-ThirdParty-Glad.md](PROP-0008-ThirdParty-Glad.md)）。
  5. **文档影响事实**：`Docs/Environment/EnvironmentRequirements.md` E09 当前标注“最低 OpenGL 4.5（支持 DSA）……最终在 RHI 的 ADR 中确定”；按 `REQ-0008` 关卡 1 结论（默认 4.3、用户可配 4.5+），方案获批后需同步更新 E09 与 `Scripts/CheckEnvironment.py` 的对应提示文案。
- **工程推断（Inference）**：在 CMake 3.27+ `Ninja Multi-Config` 下以 `OBJECT` 库接入 `ThirdParty/Glad` 并入静态 `MJQRHI` 与动态 `MJQEngine.dll`，结合 `MJQ_ENGINE_API` 零导出 `glad*` 符号，可保持单聚合 DLL 与纯静态 SDK 导出闭环（阶段 3 任务 1 通过 `cmake --install`、`ConsumerTest` 与 `dumpbin /EXPORTS` 实测验证）。
- **设计建议（Recommendation）**：采用 **A1 + B1 + C1 + D1**。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| **OpenGL 4.3 Core 与 4.5 Core 能力边界**：4.3 Core 原生支持 `glTexStorage2D`（4.2）、`layout(binding = N)`（4.2）、`GL_ARB_vertex_attrib_binding` 顶点格式与缓冲分离（4.3）、`glGenSamplers`（3.3）、`glInvalidateFramebuffer` 与 `GL_KHR_debug`（4.3），保证最少 `36` 个 `GL_MAX_UNIFORM_BUFFER_BINDINGS`（4.3 Core 规范限值）与 `80` 个组合纹理采样单元。**`glCreate*`/`glNamed*`（DSA）与核心 `glClipControl` 属于 OpenGL 4.5 Core**（`glBufferStorage` 属于 4.4 Core）。此外，非 SPIR-V 的 GLSL `#version 430 core` 不支持拆分独立 `texture2D` 与 `sampler` 变量，必须使用组合 `sampler2D`/`samplerCube` 采样单元绑定 | Khronos OpenGL 4.3 Core Profile Specification（`glspec43.core.pdf`）；Khronos OpenGL 4.5 Core Profile Specification（`glspec45.core.pdf`） | A |
| **WGL 两阶段引导与单 `HGLRC` 切换**：OpenGL Core 规范第 5 章规定 VAO 与 FBO 属于**不可跨上下文共享的容器对象**；Microsoft Learn 规定每个 Win32 `HWND` 仅允许调用一次 `SetPixelFormat`，且获取 `wglCreateContextAttribsARB`/`wglChoosePixelFormatARB` 必须先在临时 Bootstrap 窗口创建旧式 `HGLRC` 并 `wglMakeCurrent`，加载扩展后销毁 Bootstrap 窗口与上下文，再在正式 Dummy 窗口创建现代 Core `HGLRC`。同一 `HGLRC` 可在**相同像素格式**的多个 `HDC` 间 `wglMakeCurrent` 切换 | Khronos OpenGL 4.5 Core Spec Chapter 5（Shared Objects）；Microsoft Learn `SetPixelFormat` / `wglMakeCurrent` / `RegisterClassExW` | A |
| **Vulkan 1.3 / DX12 / OpenGL 差异对齐**：Vulkan 1.3（Ch. 26、`VK_KHR_dynamic_rendering`）与 DX12（Root Signature、PSO、RenderPasses）均原生采用 `[0, 1]` NDC 深度（支持 Reversed-Z）、显式不可变 PSO、左上角视口/裁剪原点、**行序 top-down（row 0 = 顶部）纹理内存**与显式栅栏；OpenGL 默认左下角视口原点（须转换 `glY = targetHeight - (y + height)`）、`[-1, 1]` NDC 深度（4.5+ 可用 `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` 对齐 `[0, 1]`）及**纹理/FBO 行序 bottom-up（row 0 = 底部）** | Khronos Vulkan 1.3 Specification（Ch. 26 & `VK_KHR_dynamic_rendering`）；Microsoft Learn Direct3D 12 Programming Guide | A |
| **`glad2 v2.0.8` `--mx` 多上下文机制**：`gladLoadGLContext(&ctx, loader)` 将 OpenGL 核心函数指针与扩展位封装于 `GladGLContext` 结构体实例，避免全局可变函数表；默认不定义 `GLAD_API_CALL_EXPORT` 时符号不带 `dllexport` | `Dav1dde/glad` `v2.0.8`（Commit `73db193f853e2ee079bf3ca8a64aa2eaf6459043`）实核源码与模板 | A |

**三类图形 API 关键差异与统一抽象策略**：

| 差异维度 | OpenGL 4.3 Core（默认） | OpenGL 4.5+ Core（可选） | Vulkan 1.3 / DirectX 12（未来） | `MJQ::RHI` 统一抽象约定 |
|---|---|---|---|---|
| **NDC 深度范围** | 默认 `[-1, 1]`（仅当暴露 `GL_ARB_clip_control` 时支持 `[0, 1]`） | 核心 `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` 支持 `[0, 1]` 与 Reversed-Z | 原生 `[0, 1]`（支持 Reversed-Z） | 管线显式携带 `Core::Math::ClipDepthMode`；`DeviceCapabilities::supportsZeroToOneClipDepth` 如实上报 |
| **视口与裁剪原点** | 左下角 `(0, 0)` | 左下角 `(0, 0)` | 左上角 `(0, 0)` | 公共 API 统一采用**左上角原点**，OpenGL 回放转换 `glY = targetHeight - (y + height)` |
| **纹理与读回行序** | 内存 row 0 在底部 | 内存 row 0 在底部 | 内存 row 0 在顶部 | 公共 CPU 数据（`UpdateTexture`/`ReadbackTexture`）恒为 **top-down（row 0 = 顶部）**，OpenGL 后端在上传与读回内部执行行翻转（详见 §6.4） |
| **正面绕序** | 默认 `CCW` | 默认 `CCW` | 按管线配置（配合左手系推荐 `CW`） | `RasterizerState::frontFace` 默认 `FrontFace::Clockwise`，映射 `glFrontFace(GL_CW)` |
| **资源绑定模型** | `layout(binding = slot)` 扁平绑定点 | 同左 | Vulkan `DescriptorSet(set, binding)` / DX12 `RootSignature(space, register)` | `BindGroupLayout` + `BindGroup`（最多 4 组 × 8 槽），OpenGL 映射 `slot = group * 8 + binding` |
| **同步原语** | `glFenceSync` (`GLsync`) | 同左 | `VkFence` / `ID3D12Fence` | 显式 `FenceHandle` + `Device::WaitIdle()` |

### 3.2 成熟引擎对标分析

| 引擎（含版本） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Godot Engine `4.4-stable`**（Commit `4c311cbee68c0b66ff8ebb8b0defdd9979dd2a41`） | 现代路径经 `servers/rendering/rendering_device.h` 与纯虚 `rendering_device_driver.h` 使用强类型 `RID` 句柄、Uniform Set 分组与不可变管线；OpenGL（`drivers/gles3/` `RasterizerGLES3`）绕开 `RenderingDevice` 另走状态机兼容轨 | 优点：Vulkan/D3D12/Metal 边界清晰且兼容移动/Web GLES3；缺点：双轨导致渲染器维护成本高，自动依赖图偏重 | **借鉴**：强类型句柄 ID、Uniform Set（`BindGroup`）分组与不可变 PSO。<br>**不照搬**：MJQEngine 面向桌面 OpenGL 4.3/4.5+，不分裂出独立兼容轨道，统一收归单一显式 `MJQ::RHI`；不提前引入自动 DAG 依赖追踪 | Godot 官方源码 `servers/rendering/rendering_device.h`、`rendering_device_driver.h`、`drivers/gles3/`（`4.4-stable`），A/B |
| **Google Filament `v1.59.5`**（Commit `99fbb635280bcdf412c281a38def77d5c41ec493`） | 经 `filament/backend/include/private/backend/DriverApi.h` 将命令写入纯 CPU `CommandStream` 缓冲，由 `filament/backend/src/opengl/OpenGLDriver.cpp` 在渲染线程回放；FBO 通过 `GLRenderTarget` 对象管理（`createRenderTargetR`）并维护绑定状态缓存 | 优点：录制/执行解耦与状态去重出色，无全局 GL 状态机泄漏；缺点：宏生成异步分发器与独立驱动线程对 1.0 过重 | **借鉴**：纯 CPU 连续字节流 `CommandStream` 延迟录制、后端绑定状态缓存与 `glClipControl` 深度对齐。<br>**适应性演进（非照搬）**：参考 Filament 显式 `RenderPass` 思路但不照搬其 `GLRenderTarget` 预创建对象，而是结合 Vulkan 1.3 Dynamic Rendering 在 OpenGL 后端维护按 `(附件, mip, layer)` 键值的 FBO 哈希缓存；1.0 不引入独立驱动后台线程（遵守 `Scope.md` §2） | Google Filament 官方源码 `DriverApi.h`、`CommandStream`、`OpenGLDriver.cpp`（`v1.59.5`），A/B |
| **Diligent Engine `DiligentCore v2.5.6`**（Commit `b036337d68be2353c9950a85929acf796b9a6d50`） | 在 `GraphicsEngineOpenGL/src/`（`RenderDeviceGLImpl.cpp`、`DeviceContextGLImpl.cpp`、`BufferGLImpl.cpp`）以同一套显式 `IRenderDevice`/`IPipelineState`/`IShaderResourceBinding` 映射 OpenGL 4.x（通过 `glBindBuffer` 等标准绑定与内部状态追踪兼容桌面 GL/GLES/WebGL） | 优点：证明显式现代 RHI（PSO + SRB）可无损映射到 OpenGL；缺点：COM 引用计数虚接口重，且自带 HLSL→GLSL 源码转译链体量大 | **借鉴**：以显式 PSO + 分组资源绑定统一覆盖 OpenGL 与未来 Vulkan/DX12，并在后端内部隔离状态追踪。<br>**适应性演进（非照搬）**：MJQEngine 不照搬 Diligent 的单一非 DSA 路径与 COM 指针，而是在单一桌面 OpenGL 后端内显式隔离 **4.3 非 DSA（默认）** 与 **4.5 DSA（可配）** 双路径，并用 64 位世代句柄保障零 `C4251`；1.0 不引入 HLSL→GLSL 转译器 | DiligentCore 官方源码 `GraphicsEngineOpenGL/src/`（`v2.5.6`），B |

> **工业级边界补充对照**：Unity SRP `CommandBuffer` 与 Unreal Engine 5 `FRHICommandList` 均验证了“显式命令录制 + 不可变 PSO + 句柄/智能引用”的可演进性；本项目 1.0 纯运行时明确**不照搬**其编辑器着色器变体烘焙管线、Bindless Descriptor Heap 与多队列 RenderGraph 调度复杂度。

## 4. 候选方案

### 4.1 决策点 A：GPU 资源句柄与对象归属模型
- **方案 A1（推荐）：单导出 `Device` 宿主 + 64 位强类型世代句柄 `Core::Handle<Tag>`**
  - 所有 GPU 对象（9 类句柄）由 `Device` 私有槽位池拥有，对外仅暴露 64 位 POD 句柄（低 32 位索引 + 高 32 位世代，初始世代混入 `deviceInstanceId` 防跨设备误命中）。
  - *优点*：零 `C4251`、O(1) 悬空/跨设备检测、零虚函数开销。*缺点*：调用方须成对调用 `Destroy*`（`~Device()` 兜底回收泄漏并记录 `Warn` 日志）。
- **方案 A2：每类资源独立纯虚接口指针（`Buffer*`/`Texture*`）** — *缺点*：虚表开销与悬空指针无 O(1) 校验。
- **方案 A3：每类资源独立 `Impl*` RAII 导出类** — *缺点*：跨 9 类资源须维护大量移动语义与销毁依赖顺序样板。

### 4.2 决策点 B：着色器资源绑定模型与 OpenGL 槽位映射
- **方案 B1（推荐）：显式 `BindGroupLayout` + `BindGroup` 分频分组（4 组 × 8 槽固定步幅）**
  - 按频率分组（Group 0 帧级、Group 1 材质级、Group 2 物体级、Group 3 预留），OpenGL 映射 `slot = groupIndex * 8 + binding`（4 组 × 8 槽 = 32 槽，低于 GL 4.3 规范最低保证的 36 个 UBO 绑定点与 80 个采样单元）。
  - *优点*：对齐 Vulkan `DescriptorSet(set, binding)` 与 WebGPU `BindGroup`，零字符串反射开销。*缺点*：1.0 固定 `4 × 8` 上限；GLSL `#version 430 core` 须按 `layout(binding = slot)` 编写（未来 SPIR-V 路线可通过宏统一映射 `set`/`binding`）。
- **方案 B2：按字符串名称反射设置 Uniform** — *缺点*：纯 GL 风格，破坏 Vulkan/DX12 可演进性。
- **方案 B3：D3D11 风格全局扁平槽位** — *缺点*：缺少分频分组概念。

### 4.3 决策点 C：渲染通道与帧缓冲模型
- **方案 C1（推荐）：动态 `BeginRenderPass(RenderPassBeginDesc)` + 管线附件格式签名 + OpenGL 内部 FBO 哈希缓存**
  - 消除独立的 `RenderPassHandle` / `FramebufferHandle` 样板对象；`BeginRenderPass` 直接接收目标（`SwapChainHandle` 或最多 4 个离屏 `TextureHandle` 附件）及 `LoadOp`/`StoreOp`/清屏值；OpenGL 后端维护 `(附件 GL ID, mip, layer)` 哈希 FBO 缓存，并在 `DestroyTexture` 时自动驱逐关联 FBO。
  - *优点*：对齐 Vulkan 1.3 `VK_KHR_dynamic_rendering` 与 DX12 RenderPass，显著减少 1.0 `Renderer` 样板。*缺点*：后端须妥善处理 FBO 缓存驱逐与 `LoadOp::DontCare`（`glInvalidateFramebuffer`）。
- **方案 C2：Vulkan 1.0 预烘焙 `RenderPass` + `Framebuffer` 双对象** — *缺点*：1.0 样板翻倍。
- **方案 C3：OpenGL 散装 `SetRenderTarget` + `Clear`** — *缺点*：违背现代显式 API 原则。

### 4.4 决策点 D：`CommandList` 编码、OpenGL 4.3/4.5+ 双档位、WGL 与 `Glad` 接入
- **方案 D1（推荐）：连续字节流延迟 `CommandList` + 两阶段 WGL 引导与单 `HGLRC` 切换 + 严格分流 `GL43`/`GL45` 双层后端 + 离线预生成 `glad v2.0.8` `gl --mx`**
  - `CommandList` 用 `Core::Allocator` 维护连续字节流缓冲（每帧 `Begin()` 重置游标复用），录制期**绝对零 OpenGL 调用**；Win32 通过两阶段引导创建单 `HGLRC`（同像素格式切换）并在 `Device::Impl` 内置加载 5 个 WGL 扩展指针（无全局 `wgl.c` 状态）；严格分流 `GL43`（默认非 DSA，加载后将未授权的 4.4/4.5+ DSA 指针置空进行机械隔离）与 `GL45`（可选 DSA + 核心 `glClipControl`）。
  - *优点*：满足 `Scope.md` §2 并行录制预留；零 `wgl` 全局指针；4.6 机器也能机械防误用验证 4.3 路径；零 `jinja2` 构建依赖。*缺点*：后端内部需维护紧凑的 `GL43` vs `GL45` 分发分支。
- **方案 D2：多态堆分配命令队列 + 构建期运行 Python `glad` 生成** — *缺点*：碎堆分配且强制引入 `jinja2` 与离线 XML。
- **方案 D3：录制期直调 OpenGL 即时模式 + 全局加载器** — *缺点*：违反 `ADR-0004` 延迟录制与零全局状态约束。

## 5. 方案对比

| 维度 | 推荐组合（A1 + B1 + C1 + D1） | 传统/重型对照（A2/A3 + B2/B3 + C2/C3 + D2/D3） |
|---|---|---|
| **性能** | O(1) 世代句柄解析；连续字节流零碎堆分配；4.5 走 DSA、4.3 走缓存去重 | 虚调用/碎堆分配/字符串查找/冗余绑定开销高 |
| **开发成本** | 适中可控（动态 RenderPass 与固定 `BindGroup` 显著削减样板） | 预烘焙 `RenderPass` 样板过重，即时模式后期重构成本极高 |
| **维护成本** | 机械隔离 `GL43`/`GL45` 双路径，零 `jinja2`、零 WGL 全局指针 | 全局加载器/双轨兼容路径维护成本高 |
| **与现有架构兼容性** | 100% 符合 `ADR-0001`～`ADR-0006`（零 `C4251`、E1 `noexcept`、零依赖 `Platform`） | 分别触犯零 `C4251`、显式 API 或延迟录制红线 |
| **后续扩展（Vulkan/DX12/延迟渲染/多线程）** | 无缝映射 Vulkan 1.3 / DX12；`CommandList` 天然支持未来多线程并行录制 | 即时模式或按名反射接入 Vulkan/DX12 几乎必须重写 |

## 6. 推荐方案与精确公共契约（可直转 `ADR-0007`）

所有公共头文件位于 `Source/RHI/Include/MJQ/RHI/`（100% 纯 ASCII、自包含、零 `<glad/...>`/`<GL/...>`/`<windows.h>`），命名空间 `MJQ::RHI`（聚合头 `RHI.h`）。**全模块含 `MJQ_ENGINE_API` 的类型零 STL 成员；全部公共结构体成员与导出返回值零 `std::span`/`std::string_view`**（仅作同步调用期只读参数）。

### 6.1 错误码与强类型句柄（`RhiError.h`、`RhiHandles.h`）

- `enum class RhiError : std::uint32_t` 严格复用 `Core::ErrorCode::RhiBase = 512`（零修改 `Source/Core/`）：
  `BackendUnavailable = 512`、`ContextCreationFailed = 513`、`UnsupportedVersion = 514`、`UnsupportedFormat = 515`、`InvalidHandle = 516`、`ShaderCompileFailed = 517`、`PipelineCreationFailed = 518`、`SwapChainCreationFailed = 519`、`SwapChainResizeFailed = 520`、`CommandListInvalidState = 521`、`ResourceLimitExceeded = 522`、`DeviceLost = 523`、`UnsupportedClipDepthMode = 524`、`IncompatiblePipeline = 525`。
- 9 类强类型 64 位世代句柄（基于 `Core::Handle<Tag, std::uint64_t>`）：
  `SwapChainHandle`、`BufferHandle`、`TextureHandle`、`SamplerHandle`、`ShaderHandle`、`BindGroupLayoutHandle`、`BindGroupHandle`、`GraphicsPipelineHandle`、`FenceHandle`。
  - **跨设备防护**：每个 `Device` 实例分配唯一非零 `deviceTag` 混入槽位池初始世代（并保证所有池 `Lookup` 严格校验槽位界限与世代一致），且 `ADR-0007` 明确规定跨 `Device` 混用句柄为非法操作（返回 `InvalidHandle`）。

### 6.2 基础枚举、结构体与能力（`RhiTypes.h`）

```cpp
enum class BackendType : std::uint8_t { OpenGL = 0, Vulkan = 1, DirectX12 = 2 };
enum class OpenGLVersion : std::uint8_t { GL43 = 0, GL45 = 1 }; // 默认 GL43，用户配置后可切换至 GL45+

enum class Format : std::uint16_t
{
    Undefined = 0,
    R8Unorm, RG8Unorm, RGBA8Unorm, RGBA8Srgb, BGRA8Unorm,
    R16Float, RG16Float, RGBA16Float,
    R32Float, RG32Float, RGBA32Float,
    Depth16Unorm, Depth24Plus, Depth24PlusStencil8, Depth32Float
};
enum class CompareOp : std::uint8_t { Never, Less, Equal, LessEqual, Greater, NotEqual, GreaterEqual, AlwaysPass }; // 避开 X11 Always 宏
enum class PrimitiveTopology : std::uint8_t { TriangleList, TriangleStrip, LineList, LineStrip };
enum class CullMode : std::uint8_t { Disabled, Front, Back }; // 避开 None 宏
enum class FrontFace : std::uint8_t { Clockwise = 0, CounterClockwise = 1 }; // 对齐 Core 左手系，默认 CW
enum class PolygonMode : std::uint8_t { Fill = 0, Line = 1 };
enum class IndexType : std::uint8_t { Uint16 = 0, Uint32 = 1 };
enum class LoadOp : std::uint8_t { Load, Clear, DontCare };
enum class StoreOp : std::uint8_t { Store, DontCare };
enum class FenceStatus : std::uint8_t { Unsignaled, Signaled, Invalid };

struct Viewport { float x = 0.0F; float y = 0.0F; float width = 0.0F; float height = 0.0F; float minDepth = 0.0F; float maxDepth = 1.0F; }; // 左上角原点
struct ScissorRect { std::int32_t x = 0; std::int32_t y = 0; std::uint32_t width = 0U; std::uint32_t height = 0U; }; // 左上角原点
struct FormatInfo { std::uint32_t bytesPerPixel = 0U; bool isDepth = false; bool isStencil = false; bool isSrgb = false; };
[[nodiscard]] MJQ_ENGINE_API FormatInfo GetFormatInfo(Format format) noexcept;

struct DeviceInfo { BackendType backend = BackendType::OpenGL; std::uint32_t apiMajor = 0U; std::uint32_t apiMinor = 0U; char deviceName[128] = {}; char driverVersion[128] = {}; };
struct DeviceCapabilities
{
    OpenGLVersion activeOpenGLVersion = OpenGLVersion::GL43;
    bool usesDirectStateAccess = false;
    bool supportsZeroToOneClipDepth = false;
    bool supportsAnisotropy = false;
    bool supportsDebugLabels = false;
    bool uvOriginBottomLeft = true; // OpenGL 后端为 true，未来 Vulkan/DX12 为 false
    std::uint32_t maxTextureDimension2D = 0U;
    std::uint32_t maxTextureDimensionCube = 0U;
    std::uint32_t maxUniformBufferRange = 0U;
    std::uint32_t uniformBufferOffsetAlignment = 0U;
    std::uint32_t maxBindGroups = 4U;
    std::uint32_t maxBindingsPerGroup = 8U;
    float maxAnisotropy = 1.0F;
};
```

### 6.3 资源、绑定组、管线、交换链与渲染通道（`Resources.h`、`Pipeline.h`、`SwapChain.h`、`RenderPass.h`）

全部公共结构体仅含 POD、枚举或强类型句柄（零 STL 成员、零 `std::span`/`std::string_view` 成员）：

- **`Resources.h`**：
  - `BufferUsage : std::uint32_t`（`Vertex = 1`, `Index = 2`, `Uniform = 4`, `CopySrc = 8`, `CopyDst = 16`，`MJQ_ENABLE_BITMASK_OPERATORS`）；`BufferDesc{ std::uint64_t sizeBytes = 0U; BufferUsage usage = BufferUsage::Vertex; const void* initialData = nullptr; }`。
  - `TextureDimension : std::uint8_t`（`Tex2D`, `TexCube`，面序锁定 `0:+X, 1:-X, 2:+Y, 3:-Y, 4:+Z, 5:-Z`）；`TextureUsage : std::uint32_t`（`Sampled = 1`, `RenderAttachment = 2`, `CopySrc = 4`, `CopyDst = 8`）；`TextureDesc{ std::uint32_t width = 1U; std::uint32_t height = 1U; std::uint32_t mipLevels = 1U; TextureDimension dimension = TextureDimension::Tex2D; Format format = Format::RGBA8Unorm; TextureUsage usage = TextureUsage::Sampled; }`；`TextureDataRegion{ const void* data = nullptr; std::size_t sizeBytes = 0U; std::uint32_t mipLevel = 0U; std::uint32_t arrayLayer = 0U; std::uint32_t width = 0U; std::uint32_t height = 0U; std::uint32_t rowPitchBytes = 0U; }`。
  - `FilterMode : std::uint8_t { Nearest, Linear }`；`AddressMode : std::uint8_t { Repeat, MirroredRepeat, ClampToEdge }`；`SamplerDesc{ FilterMode minFilter = Linear; FilterMode magFilter = Linear; FilterMode mipFilter = Linear; AddressMode addressU = Repeat; AddressMode addressV = Repeat; AddressMode addressW = Repeat; CompareOp compareOp = CompareOp::LessEqual; bool compareEnabled = false; float maxAnisotropy = 1.0F; float minLod = 0.0F; float maxLod = 1000.0F; }`。
- **`Pipeline.h`**：
  - `ShaderStage : std::uint8_t { Vertex = 1, Fragment = 2 }`（启用位掩码）；`ShaderFormat : std::uint8_t { GlslSource = 0, Spirv = 1, Dxil = 2 }`；`ShaderDesc{ ShaderStage stage = ShaderStage::Vertex; ShaderFormat format = ShaderFormat::GlslSource; const std::byte* code = nullptr; std::size_t codeSize = 0U; const char* entryPoint = "main"; }`（1.0 仅接受 `GlslSource`，其余返回 `RhiError::UnsupportedFormat`）。
  - `BindingType : std::uint8_t { UniformBuffer = 0, DynamicUniformBuffer = 1, TextureSampler = 2 }`；`BindGroupLayoutEntry{ std::uint32_t binding = 0U; BindingType type = BindingType::UniformBuffer; ShaderStage visibility = ShaderStage::Vertex; }`；`BindGroupLayoutDesc{ BindGroupLayoutEntry entries[8] = {}; std::uint32_t entryCount = 0U; }`；`BindGroupEntry{ std::uint32_t binding = 0U; BufferHandle buffer{}; std::uint64_t bufferOffset = 0U; std::uint64_t bufferSize = 0U; TextureHandle texture{}; SamplerHandle sampler{}; }`；`BindGroupDesc{ BindGroupLayoutHandle layout{}; BindGroupEntry entries[8] = {}; std::uint32_t entryCount = 0U; }`（`kMaxBindGroups = 4U`、`kMaxBindingsPerGroup = 8U`）。
  - `VertexFormat : std::uint8_t { Float1, Float2, Float3, Float4, Int4, Uint4, UByte4Norm }`；`VertexStepMode : std::uint8_t { Vertex = 0, Instance = 1 }`；`VertexAttribute{ std::uint32_t location = 0U; std::uint32_t bufferSlot = 0U; VertexFormat format = VertexFormat::Float3; std::uint32_t offset = 0U; }`；`VertexBufferLayout{ std::uint32_t stride = 0U; VertexStepMode stepMode = VertexStepMode::Vertex; }`；`RasterizerState{ CullMode cullMode = CullMode::Back; FrontFace frontFace = FrontFace::Clockwise; PolygonMode polygonMode = PolygonMode::Fill; bool depthClampEnable = false; }`；`DepthStencilState{ bool depthTestEnable = true; bool depthWriteEnable = true; CompareOp depthCompareOp = CompareOp::LessEqual; }`；`BlendFactor : std::uint8_t { Zero, One, SrcAlpha, OneMinusSrcAlpha, DstAlpha, OneMinusDstAlpha }`；`BlendOp : std::uint8_t { Add, Subtract, ReverseSubtract }`；`BlendState{ bool blendEnable = false; BlendFactor srcColor = One; BlendFactor dstColor = Zero; BlendOp colorOp = Add; BlendFactor srcAlpha = One; BlendFactor dstAlpha = Zero; BlendOp alphaOp = Add; }`；`GraphicsPipelineDesc{ ShaderHandle vertexShader{}; ShaderHandle fragmentShader{}; BindGroupLayoutHandle bindGroupLayouts[4] = {}; std::uint32_t bindGroupLayoutCount = 0U; VertexBufferLayout vertexBuffers[4] = {}; std::uint32_t vertexBufferCount = 0U; VertexAttribute vertexAttributes[16] = {}; std::uint32_t vertexAttributeCount = 0U; PrimitiveTopology topology = PrimitiveTopology::TriangleList; RasterizerState rasterizer{}; DepthStencilState depthStencil{}; BlendState blend{}; Core::Math::ClipDepthMode clipDepthMode = Core::Math::ClipDepthMode::MinusOneToOne; Format colorFormats[4] = {}; std::uint32_t colorFormatCount = 0U; Format depthStencilFormat = Format::Undefined; }`。
- **`SwapChain.h` & `RenderPass.h`**：
  - `SwapChainDesc{ Core::NativeWindowHandle window{}; std::uint32_t width = 1280U; std::uint32_t height = 720U; Format colorFormat = Format::RGBA8Unorm; Format depthStencilFormat = Format::Depth24PlusStencil8; bool vsync = true; }`。
  - `ClearColor{ float r = 0.0F; float g = 0.0F; float b = 0.0F; float a = 1.0F; }`；`ClearDepthStencil{ float depth = 1.0F; std::uint32_t stencil = 0U; }`；`ColorAttachmentDesc{ TextureHandle texture{}; std::uint32_t mipLevel = 0U; std::uint32_t arrayLayer = 0U; LoadOp loadOp = LoadOp::Clear; StoreOp storeOp = StoreOp::Store; ClearColor clearValue{}; }`；`DepthStencilAttachmentDesc{ TextureHandle texture{}; std::uint32_t mipLevel = 0U; std::uint32_t arrayLayer = 0U; LoadOp depthLoadOp = LoadOp::Clear; StoreOp depthStoreOp = StoreOp::Store; ClearDepthStencil clearValue{}; }`（注：1.0 离屏渲染支持通过 `arrayLayer` 将 `TexCube` 单面作为颜色附件或深度模板附件，OpenGL 后端以 `glFramebufferTextureLayer` 绑定）；`RenderPassBeginDesc{ SwapChainHandle swapChain{}; LoadOp swapChainColorLoadOp = LoadOp::Clear; ClearColor swapChainClearColor{}; LoadOp swapChainDepthLoadOp = LoadOp::Clear; ClearDepthStencil swapChainClearDepth{}; ColorAttachmentDesc colorAttachments[4] = {}; std::uint32_t colorAttachmentCount = 0U; DepthStencilAttachmentDesc depthStencilAttachment{}; bool hasDepthStencil = false; }`。
  - **1.0 非目标显式声明（N03）**：1.0 RHI 不含通用 `CopyBuffer`/`CopyTexture` 录制命令（资源上传与读回通过 `Device::UpdateBuffer`、`Device::UpdateTexture`、`Device::GenerateMipmaps`、`Device::ReadbackTexture` 完成）；1.0 `DepthStencilState` 暂不包含模板测试（Stencil Test）配置，`ClearDepthStencil::stencil` 仅在绑定 `Depth24PlusStencil8` 且 `depthLoadOp == Clear` 时随深度一并清零，因此暂不单设 `stencilLoadOp`/`stencilStoreOp`。

### 6.4 `CommandList`、`Device`、行序与 `Submit` 语义（`CommandList.h`、`Device.h`）

- **`class MJQ_ENGINE_API CommandList`**（仅含 `Impl* m_impl`；禁拷贝、可 `noexcept` 移动；**录制期零 OpenGL 调用**）：
  - `static Core::Result<CommandList> Create(Core::Allocator* allocator = nullptr) noexcept;`
  - `Core::Result<void> Begin() noexcept;`、`Core::Result<void> End() noexcept;`、`void Reset() noexcept;`
  - `void BeginRenderPass(const RenderPassBeginDesc& desc) noexcept;`、`void EndRenderPass() noexcept;`
  - `void SetViewport(const Viewport& viewport) noexcept;`、`void SetScissor(const ScissorRect& rect) noexcept;`、`void SetGraphicsPipeline(GraphicsPipelineHandle pipeline) noexcept;`
  - `void SetBindGroup(std::uint32_t groupIndex, BindGroupHandle group, std::span<const std::uint32_t> dynamicOffsets = {}) noexcept;`
  - `void SetVertexBuffer(std::uint32_t slot, BufferHandle buffer, std::uint64_t offset = 0U) noexcept;`、`void SetIndexBuffer(BufferHandle buffer, IndexType type, std::uint64_t offset = 0U) noexcept;`
  - `void Draw(std::uint32_t vertexCount, std::uint32_t instanceCount = 1U, std::uint32_t firstVertex = 0U, std::uint32_t firstInstance = 0U) noexcept;`、`void DrawIndexed(std::uint32_t indexCount, std::uint32_t instanceCount = 1U, std::uint32_t firstIndex = 0U, std::int32_t vertexOffset = 0, std::uint32_t firstInstance = 0U) noexcept;`
  - `void BeginDebugGroup(std::string_view label) noexcept;`、`void EndDebugGroup() noexcept;`、`std::uint32_t GetRecordedCommandCount() const noexcept;`。
  - **粘性错误录制契约（N03）**：录制方法（`BeginRenderPass`、`Draw` 等）均为 `void noexcept`，若在未 `Begin()`、`End()` 之后、`BeginRenderPass` 外 `Draw` 或未绑定 `GraphicsPipeline` 时调用，内部置位粘性 `CommandListInvalidState` 标记，使 `End()` 与 `Submit()` 确定性返回 `RhiError::CommandListInvalidState`。
- **`class MJQ_ENGINE_API Device`**（仅含 `Impl* m_impl`；禁拷贝、可 `noexcept` 移动）：
  - **静态入口与构型（N01）**：
    - `static bool IsBackendSupported(BackendType backend) noexcept;`
    - `static Core::Result<Device> Create(const DeviceDesc& desc = {}) noexcept;`
    - `DeviceDesc{ BackendType backend = BackendType::OpenGL; OpenGLVersion openGLVersion = OpenGLVersion::GL43; bool headless = false; bool enableValidation = false; Core::Logger* logger = nullptr; Core::Allocator* allocator = nullptr; }`（测试与 Debug 应用可显式开启 `enableValidation = true`）。
  - **完整公共方法签名（N01）**：
    - 资源创建/销毁：`Core::Result<SwapChainHandle> CreateSwapChain(const SwapChainDesc&) noexcept;` / `void DestroySwapChain(SwapChainHandle) noexcept;`；`CreateBuffer(const BufferDesc&)` / `DestroyBuffer(BufferHandle)`；`CreateTexture(const TextureDesc&)` / `DestroyTexture(TextureHandle)`；`CreateSampler(const SamplerDesc&)` / `DestroySampler(SamplerHandle)`；`CreateShader(const ShaderDesc&)` / `DestroyShader(ShaderHandle)`；`CreateBindGroupLayout(const BindGroupLayoutDesc&)` / `DestroyBindGroupLayout(BindGroupLayoutHandle)`；`CreateBindGroup(const BindGroupDesc&)` / `DestroyBindGroup(BindGroupHandle)`；`CreateGraphicsPipeline(const GraphicsPipelineDesc&)` / `DestroyGraphicsPipeline(GraphicsPipelineHandle)`；`Core::Result<FenceHandle> CreateFence(bool signaled = false) noexcept;` / `void DestroyFence(FenceHandle) noexcept;`（所有 `Create*` 均返回 `Core::Result<Handle>`，所有 `Destroy*` 均为 `void noexcept`）。
    - 交换链控制：`Core::Result<void> ResizeSwapChain(SwapChainHandle, std::uint32_t width, std::uint32_t height) noexcept;`、`Core::Result<void> SetSwapChainVsync(SwapChainHandle, bool vsync) noexcept;`、`Core::Result<void> Present(SwapChainHandle) noexcept;`。
    - 数据更新与回读：`Core::Result<void> UpdateBuffer(BufferHandle, std::uint64_t offset, std::span<const std::byte> data) noexcept;`、`Core::Result<void> UpdateTexture(TextureHandle, const TextureDataRegion& region) noexcept;`、`Core::Result<void> GenerateMipmaps(TextureHandle) noexcept;`、`Core::Result<void> ReadbackTexture(TextureHandle, std::uint32_t mipLevel, std::uint32_t arrayLayer, std::span<std::byte> outBytes) noexcept;`。
    - 执行与同步：`Core::Result<void> Submit(const CommandList& commandList, FenceHandle signalFence = FenceHandle::Invalid()) noexcept;`、`FenceStatus GetFenceStatus(FenceHandle) const noexcept;`、`Core::Result<bool> WaitForFence(FenceHandle, std::uint64_t timeoutNanoseconds = UINT64_MAX) noexcept;`、`Core::Result<void> ResetFence(FenceHandle) noexcept;`、`void WaitIdle() noexcept;`。
    - 查询与诊断：`const DeviceInfo& GetInfo() const noexcept;`、`const DeviceCapabilities& GetCapabilities() const noexcept;`、`const char* GetLastDiagnosticMessage() const noexcept;`。
    - 最小化 `{0, 0}` 语义：`ResizeSwapChain(sc, 0, 0)` 标记该交换链为 `isMinimized = true` 并返回成功；在此期间 `BeginRenderPass(sc)` 与 `Present(sc)` 为安全空操作（返回成功，不触碰 WGL 交换）。
  - **数据更新与行序契约**：`UpdateBuffer`、`UpdateTexture`、`GenerateMipmaps`、`ReadbackTexture`。
    - **Top-down 行序与暂存缓冲复用（R05 / N04）**：`UpdateTexture` 与 `ReadbackTexture` 的 CPU 字节流**恒为 top-down（row 0 = 顶部）**，该规则**同时适用于 `Tex2D` 与 `TexCube` 的全部 6 个面（`arrayLayer 0..5`）**；OpenGL 后端在 `UpdateTexture` 上传前与 `ReadbackTexture` 读回后内部按行翻转（复用 `Device::Impl` 持有的持久化暂存缓冲避免逐帧碎分配），使上传纹理与 FBO 离屏 RenderTarget 在 GL 内部均统一为“底部 = `v=0`、顶部 = `v=1`”（`DeviceCapabilities::uvOriginBottomLeft = true`）。
  - **`Submit` 整体预校验与执行语义（R04 / N03）**：`Core::Result<void> Submit(const CommandList& commandList, FenceHandle signalFence = FenceHandle::Invalid()) noexcept;`。
    - 执行 OpenGL 回放前，先做 O(n) 预校验：① `commandList` 处于 `Ended` 状态且无粘性录制错误（否则 `CommandListInvalidState`）；② `signalFence` 为无效或本 `Device` 存活且未触发的 `Fence`（否则 `InvalidHandle` / `CommandListInvalidState`）；③ 校验全部录制命令中引用的句柄均为本 `Device` 存活句柄（否则 `InvalidHandle`）；④ 校验 `BeginRenderPass`/`EndRenderPass` 成对闭合、`DrawIndexed` 前已绑定索引缓冲、顶点缓冲槽位覆盖管线 `vertexBufferCount`、`SetBindGroup` 布局与管线 `bindGroupLayouts` 匹配且 `dynamicOffsets` 数量及 `uniformBufferOffsetAlignment` 对齐合法（否则 `CommandListInvalidState` / `IncompatiblePipeline`）；⑤ 校验 `GraphicsPipelineDesc` 颜色/深度附件格式签名与当前 Pass 目标一致（否则 `IncompatiblePipeline`）。预校验任一项失败即**整条拒绝、零 GL 调用**；全部通过后才依次回放并可选触发 `glFenceSync`。`Submit` 后 `commandList` 保持有效，可重复提交或 `Reset()`/`Begin()` 复用。
  - **`Fence` 同步语义（N05）**：`WaitForFence` 使用 `glClientWaitSync(sync, GL_SYNC_FLUSH_COMMANDS_BIT, timeoutNanoseconds)`（`timeoutNanoseconds == 0` 仅非阻塞轮询状态，`UINT64_MAX` 阻塞直至完成；返回 `true` 表示已触发、`false` 表示超时）；`ResetFence` 对未触发 `Fence` 为安全空操作，已触发 `Fence` 须先 `ResetFence` 方可再次传入 `Submit`；`WaitIdle()` 调用 `glFinish()` 排空当前队列。
  - **查询与诊断**：`GetInfo()`、`GetCapabilities()`、`GetLastDiagnosticMessage()`。

### 6.5 OpenGL 4.3/4.5+ 双路径隔离、两阶段 WGL 引导与后端不变量

1. **双档位与机械化隔离（R06 / R07）**：
   - `OpenGLVersion::GL43`（默认）：WGL 请求 **`4.3 Core Profile`**；`usesDirectStateAccess = false`；**加载 `GladGLContext` 后，强制将全部 OpenGL 4.4 / 4.5+ DSA 入口（`glCreate*`/`glNamed*`/`glTexture*`/`glBindTextureUnit` 等）及未授权扩展指针置空 `nullptr`**，并拆分 `OpenGL43Ops.cpp` 与 `OpenGL45Ops.cpp` 两个翻译单元，从机械层面杜绝 `GL43` 模式误调 4.5 接口！
   - `OpenGLVersion::GL45`（用户配置）：WGL 请求 **`4.5 Core Profile`**；驱动不支持时返回 `RhiError::UnsupportedVersion`（不静默降级）；成功时 `usesDirectStateAccess = true`，启用 DSA 与核心 `glClipControl`。
   - `supportsZeroToOneClipDepth`：`GL45` 恒 `true`；`GL43` 仅在驱动暴露 `GL_ARB_clip_control` 时为 `true`（未暴露时强制置空 `glClipControl`）。`CreateGraphicsPipeline` 遇到 `clipDepthMode != MinusOneToOne` 且 `!supportsZeroToOneClipDepth` 时返回 **`RhiError::UnsupportedClipDepthMode`**。
2. **Win32 两阶段 WGL 引导、单 `HGLRC` 切换与生命周期（R01 / R02 / R13）**：
   - **模块句柄与窗口类**：通过 `GetModuleHandleExW(FROM_ADDRESS | UNCHANGED_REFCOUNT, ...)` 获取实际所属 DLL/EXE `HINSTANCE`；使用自旋锁保护的引用计数注册/注销 `"MJQEngine_RHI_DummyWindow"` 窗口类。
   - **两阶段引导**：Phase 1 创建临时 Bootstrap 隐藏窗口 → `GetDC` → 基础 `SetPixelFormat` → 旧式 `wglCreateContext` → `wglMakeCurrent` → 用 `wglGetProcAddress` 加载 5 个 WGL 扩展指针至 `Device::Impl` 成员 → 清理 Bootstrap 上下文/DC/窗口；Phase 2 创建正式隐藏 Dummy 窗口 → `GetDC` → `wglChoosePixelFormatARB`（固定选定含 `WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB` 与 `D24S8` 的统一像素格式 `m_pixelFormatIndex`）+ `SetPixelFormat` → `wglCreateContextAttribsARB` → `wglMakeCurrent(dummyHdc, m_hglrc)` → `gladLoadGLContext(&m_gl, ...)`。任一步失败按严格逆序清理回滚并返回 `ContextCreationFailed` / `UnsupportedVersion`。
   - **交换链契约**：`Device` 固定 `m_pixelFormatIndex`；`CreateSwapChain` 校验 `window.IsValid()`、`window.system == Win32`、未对同一 `HWND` 重复创建（否则 `SwapChainCreationFailed`）、格式兼容（`RGBA8Unorm`/`RGBA8Srgb`/`BGRA8Unorm` 与 `Undefined`/`Depth24PlusStencil8`，否则 `UnsupportedFormat`），调用 `GetDC` + 单次 `SetPixelFormat(hwndDc, m_pixelFormatIndex, ...)`。`SetSwapChainVsync` 先 `wglMakeCurrent(targetHdc, m_hglrc)` 再调用 `wglSwapIntervalEXT`。`DestroySwapChain` 若 `m_hglrc` 当前绑在待毁 `HDC` 则先切回 Dummy `HDC` 再 `ReleaseDC`（Debug 检查 `IsWindow`）。`~Device()` 执行 `WaitIdle()` → 若存在未释放资源则记录 `Warn` 并销毁全部资源（含 `glDeleteSync` 清理未释放 `Fence`）→ `wglMakeCurrent(nullptr, nullptr)` → `wglDeleteContext` → 释放 Dummy 窗口并按引用计数 `UnregisterClassW`。
3. **OpenGL 后端不变量与 sRGB 控制（R11 / N02）**：
   - `Device` 初始化时启用 `glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS)`；
   - `LoadOp::Clear` 回放前显式 `glDisable(GL_SCISSOR_TEST)` 并恢复 `glColorMask(GL_TRUE, ...)` / `glDepthMask(GL_TRUE)` / `glStencilMask(0xFF)`；
   - `BeginRenderPass` 默认将视口与裁剪矩形初始化为当前目标全尺寸（随后可由 `SetViewport`/`SetScissor` 覆盖），并依据当前 Pass 目标格式的 `FormatInfo::isSrgb`（交换链或离屏 FBO）显式调用 `glEnable(GL_FRAMEBUFFER_SRGB)` 或 `glDisable(GL_FRAMEBUFFER_SRGB)`；若驱动不支持 `WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB`，`CreateSwapChain` 请求 `RGBA8Srgb` 时返回 `RhiError::UnsupportedFormat`（`RGBA8Unorm` 仍正常成功）。

### 6.6 线程归属与同步契约（R03）

- **`Device` 线程归属（N06 / N07）**：`Device` 严格绑定其创建线程（渲染线程）。所有 `Device` 方法（含 `Create*`、`Destroy*`、`Update*`、`Submit`、`Present`、`WaitIdle`、`ReadbackTexture`、`GetFenceStatus`、`GetLastDiagnosticMessage` 与 `~Device()`）**必须在创建线程调用**（Debug 构建通过 `MJQ_ASSERT` 校验；Release 构建在 `~Device()` 保留轻量线程 ID 校验并记录 `Error` 日志）。去 `wgl.c` 后，自旋锁保护的 Win32 窗口类引用计数为 `RHI` 唯一的进程级可变状态（符合 `SystemArchitecture.md` §7 独占封装边界）。
- **`CommandList` 线程归属**：`CommandList` 录制期纯 CPU 操作，可在任意线程创建与录制（预留未来多线程并行录制），但单个 `CommandList` 实例同一时刻只能由一个线程访问。

### 6.7 CMake 静态 / 动态双模式导出契约（R16）

- `ThirdParty/Glad/CMakeLists.txt` 提供 `OBJECT` 库 `glad`；`CMake/Dependencies.cmake` 在 `if(NOT TARGET glad)` + `block(SCOPE_FOR VARIABLES)` 内隔离 `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` 后 `add_subdirectory(... SYSTEM)`。
- `MJQRHI`（`ALIAS MJQ::RHI`）仅 `PUBLIC` 依赖 `MJQCore`（**零依赖 `MJQPlatform`**），`PRIVATE` 链接 `MJQBuildOptions`、`MJQPlatformOptions`、`$<$<BOOL:${WIN32}>:opengl32;gdi32;user32>`。
- 动态模式：`MJQRHI` 为 `OBJECT` 库，`MJQEngine` 合并 `$<TARGET_OBJECTS:MJQRHI>` 与 `$<TARGET_OBJECTS:glad>`，暴露 `PUBLIC RHI/Include`；静态模式：`MJQRHI` 为 `STATIC` 库并归并 `$<TARGET_OBJECTS:glad>`，`MJQEngine` 链 `MJQCore MJQPlatform MJQRHI`，`PackageConfig.cmake` 安装 `Source/RHI/Include/` 并在静态模式导出 `MJQRHI`（阶段 3 任务 1 立即实测 `cmake --install` 与 `MJQEngineConfig.cmake.in` `LINK_ONLY` 传递，并通过自动化测试/脚本验证安装树零 `glad`/`KHR` 头文件及 `dumpbin /EXPORTS` 零 `glad*` 导出符号）。

## 7. 实施概要与文档影响评估

- **涉及文件与目录**：`ThirdParty/Glad/`、`CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`Source/CMakeLists.txt`、`Source/RHI/`、`Tests/RHI/`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp`、`Scripts/CheckEnvironment.py`。
- **需同步更新的 `Docs/` 文档（待关卡 2/4 批准后）**：
  - 新增 `Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`（关卡 2 转写）；
  - 新增 `Docs/Architecture/Modules/RHI.md`（关卡 4 验收生效，注明 `Renderer` 按 `supportsZeroToOneClipDepth` 选择投影及 GLSL `layout(binding = G*8+B)` 约定）；
  - 修订 `Docs/Environment/EnvironmentRequirements.md` E09（OpenGL 基线更新为 `最低 4.3 Core（默认 4.3，可配置 4.5+ 启用 DSA 与核心 glClipControl）`，并注明 E10 CI Mesa 保持 `4.5` 不变），同步更新 `Scripts/CheckEnvironment.py` 对应提示；
  - 更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md` 与 `AGENTS.md`（如发现阶段 2/3 需在 `TechDebt.md` 补充 `GL43` 能力缺口复核项，验收时一并登记）。
- **测试策略（R17）**：
  1. **无头确定性单测（CI 与本地 100% 必跑）**：句柄打包/世代与跨设备防护、`GetFormatInfo`、`CommandList` 状态机与 `Reset` 复用、`BackendType::Vulkan`/`DirectX12` 返回 `BackendUnavailable`、非 `GlslSource` 返回 `UnsupportedFormat`。
  2. **本地硬件 GPU 双档位集成单测（`GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45)`）**：
     - 严格跳过白名单：仅当 `Device::Create` 返回 `ContextCreationFailed` 或 `UnsupportedVersion` 时允许 `SKIP(...)`，其余错误必须判失败；本地 RTX 3050 验收要求 **0 跳过**并在交付报告记录驱动版本；
     - 覆盖无窗口离屏 `Device`、重复创建/销毁 `Device`（验证窗口类注销）、多隐藏窗口 `SwapChain` 创建/`Resize({0, 0})` 跳过/`SetSwapChainVsync`/`Present`、全量资源创建销毁、`Submit` 预校验失效句柄整条拒绝、`GL43` 与 `GL45` 输出像素一致性比对、`ClipDepthMode::MinusOneToOne`（及按 `supportsZeroToOneClipDepth` 条件分支验证 `ReversedZeroToOne` 或 `UnsupportedClipDepthMode`）、离屏绘制 + `ReadbackTexture` top-down RGBA 像素断言、`TextureCube` 6 面上传与采样方向像素断言、`GL_KHR_debug` 零错误级报错。
  3. **静态/动态 `ConsumerTest` + 导出/安装自动检查**：安装后自动检查安装树零 `glad`/`KHR` 头文件、动态库 `dumpbin /EXPORTS` 零 `glad*` 符号，并调用无 GPU 依赖的 `CommandList` + `Device::IsBackendSupported` 路径。

## 8. 交叉评审意见（L 级）

- **第一轮外部独立交叉评审（2026-12-22）**：外部只读审查会话对 `PROP-0008` v1 及附件给出结论“**不通过**”（`R01`～`R08` 共 8 项必须修改、`R09`～`R17` 共 9 项建议修改、`R18`～`R19` 共 2 项仅供参考），已于 `PROP-0008` v2 与附件修订版全部采纳关闭。
- **第二轮外部独立交叉复审（2026-12-22）**：外部只读审查会话复审 `PROP-0008` v2 及附件，确认第一轮 8 项必须修改全部修复、零新增必须修改项，给出结论“**修改后通过**”，并补充 `N01`～`N05`（5 项建议修改）与 `N06`～`N08`（3 项仅供参考）。
- **第二轮意见吸收（已于 `PROP-0008` v3 全部闭环）**：恢复 `Device::IsBackendSupported` / `Device::Create` 及全部方法完整签名与 `DrawIndexed` 参数（`N01`）；明确 `BeginRenderPass` 按 `FormatInfo::isSrgb` 切换 `GL_FRAMEBUFFER_SRGB` 与不支持 `WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB` 时的错误码（`N02`）；明确 1.0 不含模板测试、`CommandList` 粘性错误标记与 `Submit` 布局/对齐预校验清单（`N03`）；明确 `TexCube` 同享 top-down 翻转规则、持久化暂存缓冲复用与 6 面采样像素测试（`N04`）；明确 `WaitForFence` 携带 `GL_SYNC_FLUSH_COMMANDS_BIT` 及超时/重置语义（`N05`）；补充窗口类引用计数作为唯一进程级状态登记及 Release 析构线程校验（`N06`/`N07`）；转写 `ADR-0007` 时同步留存（`N08`）。

## 9. 审批结论（负责人）

- **结论**：批准（通过关卡 2，2026-12-22）
- **意见**：批准方案 `A1 + B1 + C1 + D1` 及 `Glad v2.0.8` 评估；已转写为 `ADR-0007` 并生成实施计划与任务列表（暂不实施，待指令后启动阶段 3）。
- **授权**：L2 开发权限（允许修改范围见 `Work/Tasks/RHIAndOpenGLBackend/ImplementationPlan.md` 第 3 节，不含 `git commit`/`git push`）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-22 | 初版 | 基于 `REQ-0008` v2 与成熟引擎横向对标，完成 RHI 抽象层与 OpenGL 4.3/4.5+ 双档位后端设计方案及 `Glad v2.0.8` 专项评估 |
| 2 | 2026-12-22 | 全面吸收外部交叉评审 `R01`～`R19` 全部意见并修订主方案与 `Glad` 评估附件 | 补全两阶段 WGL 引导与像素格式兼容、线程契约、`Submit` 预校验、top-down 行序、`GL43`/`GL45` 机械隔离、去 `wgl.c` 全局指针及全部公共结构体字段 |
| 3 | 2026-12-22 | 吸收第二轮交叉复审（结论：修改后通过）`N01`～`N08` 全部意见 | 恢复 `Device::IsBackendSupported`/`Create` 及全量签名、明确 `GL_FRAMEBUFFER_SRGB` 切换、`CommandList` 粘性错误、`TexCube` 翻转/暂存缓冲与 `Fence` 刷新语义 |

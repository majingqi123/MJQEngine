---
ID: REQ-0008
Version: 2
Title: RHI 抽象层与 OpenGL 后端设计与实现
Summary: 设计并实现 MJQEngine Layer 1 RHI 现代显式图形抽象层与 1.0 OpenGL 4.3/4.5+ 后端（默认 4.3、可配置 4.5+，含 Glad 加载器隔离、WGL 交换链/离屏上下文、显式资源与图形管线、CPU 延迟命令录制、同步与像素读回）
ReadWhen: 处理 REQ-0008 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Level: L
Related: ADR-0001, ADR-0002, ADR-0003, ADR-0004, ADR-0005, ADR-0006, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/Platform.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/ThirdPartyPolicy.md, ../../Docs/Testing/TestingStrategy.md
---

# REQ-0008 RHI 抽象层与 OpenGL 后端设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 承接 `AGENTS.md` 当前任务登记（“REQ-0008（RHI 抽象层与 OpenGL 后端），级别 L（暂定，待启动阶段 1 需求卡）”）及负责人指令“继续下一个任务”，并在关卡 1 补充明确：采用现有成熟加载器（如 `glad`）、支持 **OpenGL 4.3 及 4.5+（默认为 4.3，用户设置后可改为 4.5）**、内置无窗口离屏设备与像素读回能力、Windows CI Mesa `llvmpipe` 维持独立后续任务。

## 2. 需求理解（AI 复述）

- **要解决的问题**：目前项目已完成 Layer 0 `Core`（`ADR-0005`）与 Layer 1 `Platform`（`ADR-0006`，提供 `GLFW_NO_API` 纯 OS 窗口与 `Core::NativeWindowHandle`），但尚无图形硬件抽象与 GPU 执行后端。上层 `Renderer`（前向渲染管线、相机、网格、材质、纹理、着色器、天空盒、基础光照与 `Debug` 几何绘制）与 `Runtime`（交换链尺寸同步、帧提交、`Present` 与退出前 `WaitIdle`）均依赖 Layer 1 `RHI` 提供与具体图形 API 解耦的显式 GPU 资源、管线与命令录制/提交接口。
- **背景**：
  - `ProjectOverview.md` 第 6 节明确渲染分层为 `Renderer → RHI → 图形 API 后端`，后端按 `OpenGL → Vulkan → DirectX 12` 顺序实现；并确立核心原则：**RHI 必须按现代显式图形 API（Vulkan/DX12）的概念设计，OpenGL 后端在内部模拟这些概念，严禁按 OpenGL 全局状态机风格设计 RHI**，且须先识别三类图形 API 的能力差异再划定抽象边界。
  - `Scope.md` 第 2 节规定 1.0 `RHI` 包含“图形 API 抽象层 + OpenGL 后端”，并强制要求为未来多线程渲染预留：**命令录制与提交分离**（通过 `CommandList` 录制渲染命令再统一提交）、**明确线程归属**、**零可变全局状态与零隐式单例**。
  - `SystemArchitecture.md` / `ADR-0004` 确立 `RHI` 为 Layer 1 模块（CMake 目标 `MJQRHI` / `MJQ::RHI`，仅 `PUBLIC` 依赖 `MJQ::Core`，**零依赖 `Platform`**），1.0 `RHI::CommandList` 采用 **CPU 侧延迟命令录制**（录制期不在调用线程触碰 OpenGL 上下文，仅在 `Submit` 时于渲染线程统一回放执行），OpenGL 后端仅接收 `Core::NativeWindowHandle` 管理 Win32 WGL 上下文与交换链 `Present`/`Resize`。
  - `ADR-0005`（`Core`）已提供 `Core::ErrorCode::RhiBase = 512`（`512..767`）码段、`Core::Result<T>`、显式注入 `Core::Logger`/`Core::Allocator`、强类型世代句柄 `Core::Handle<Tag>`，并约定左手列主序矩阵（默认 CW 正面绕序）及三态 `Core::Math::ClipDepthMode`（`ZeroToOne`、`ReversedZeroToOne`、`MinusOneToOne`）。
  - `ADR-0006`（`Platform`）已冻结与 `RHI` 的窗口对接约定：Win32 `NativeWindowHandle.display` 为 `GWLP_HINSTANCE`；`RHI` 独占负责对窗口 `HWND` 执行单次 `SetPixelFormat` 与创建交换链表面；帧缓冲尺寸为 `{0, 0}`（如最小化）时跳过交换链重建与渲染提交；`RHI` 表面/上下文须先于对应 `Window` 销毁。
  - **OpenGL 双档位基线（关卡 1 负责人确认）**：`EnvironmentRequirements.md` E09 原先标注“最低 OpenGL 4.5（最终在 RHI 的 ADR 中确定）”；经负责人在关卡 1 明确，本引擎 OpenGL 后端须**同时支持 OpenGL 4.3 Core 及 OpenGL 4.5+ Core，默认以 OpenGL 4.3 Core 运行，用户通过设备配置显式指定后可切换为 OpenGL 4.5+ Core（启用 Core 4.5 DSA 与核心 `glClipControl`）**。方案获批后同步修订 `EnvironmentRequirements.md` E09。
- **目标**：明确并冻结跨 OpenGL 4.3/4.5+ / Vulkan / DirectX 12 可演进的现代显式 `MJQ::RHI` 公共 API 与零 `C4251` 动态库 ABI，隔离接入成熟 OpenGL/WGL 加载器（`glad`），完成支持 4.3 默认路径与 4.5+ DSA 路径的 OpenGL 后端、离屏设备与像素读回、静态/动态双模式单元测试与 `ConsumerTest` 验证，交付 `Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`、`Docs/Architecture/Modules/RHI.md` 及配套文档更新。

## 3. 范围

- **包含**：
  1. **三类图形 API 差异识别、成熟引擎对标与现代显式 RHI 抽象设计**：系统梳理 OpenGL 4.3 / 4.5（DSA）、Vulkan 1.3 与 DirectX 12 在坐标系/NDC 深度（对齐 `Core::Math::ClipDepthMode` 与 4.3/4.5 `glClipControl` 能力查询）、视口与纹理坐标、显式资源绑定模型、不可变管线状态（PSO）、动态渲染通道（RenderPass）、缓冲上传与同步原语上的差异，结合成熟引擎对标设计无 OpenGL 状态机泄漏的显式 `MJQ::RHI` 接口。
  2. **第三方加载器 `Glad` 评估与隔离接入**：按 `ThirdPartyPolicy.md` 评估并在 `ThirdParty/Glad/` 离线归档 `glad` 加载器源码（含 `Upstream.md`、`block(SCOPE_FOR VARIABLES)` 隔离、多上下文/零全局可变状态与零导出符号泄漏），严禁任何 `<glad/...>`、`<GL/...>` 或 `<windows.h>` 泄漏进 `Source/RHI/Include/`。
  3. **设备（支持 4.3 默认 / 4.5+ 可配及无窗口离屏模式）、能力查询与交换链**：
     - 显式 `Device` 工厂与配置（`BackendType` 含 `OpenGL` 与预留 `Vulkan`/`DirectX12`；`OpenGLVersion` 默认 `GL43`、可设 `GL45`；支持 `headless` 无交换链离屏上下文模式；零隐式全局单例，禁用 `dynamic_cast`/`typeid`）；
     - GPU 设备信息、实际激活版本与能力/限制只读查询（含 `usesDirectStateAccess`、`supportsZeroToOneClipDepth` 等）及 `GL_KHR_debug`（4.3 Core 原生支持）桥接至 `Core::Logger`；
     - 基于 `Core::NativeWindowHandle` 的 `SwapChain` 创建、尺寸重建（`Resize`，妥善处理 `{0, 0}` 最小化空尺寸）、VSync 控制与 `Present`。
  4. **显式 GPU 资源、绑定组与不可变图形管线（世代句柄 / 零 `C4251` ABI）**：
     - `Buffer`（顶点、索引、Uniform/Constant）、`Texture`（覆盖 `Texture2D` 与天空盒 `TextureCube`、1.0 所需颜色/sRGB/深度模板像素格式与 Mipmap 层级）、`Sampler`；
     - `Shader`（“阶段 + 字节块 + 格式枚举”，1.0 原生支持 GLSL 源码编译链接并预留 `Spirv`/`Dxil` 枚举）与显式 `BindGroupLayout` / `BindGroup`（支撑 Uniform Buffer、动态偏移与纹理+采样器按频率分组绑定）；
     - 不可变 `GraphicsPipeline`（封装着色器阶段、绑定组布局、顶点输入布局、图元拓扑含三角形与 `Debug` 线段、光栅化与 CW/CCW 绕序、深度模板测试、`ClipDepthMode` 裁剪控制、颜色混合与目标附件格式）以及基础纹理/帧缓冲 CPU 像素读回接口（`ReadbackTexture`）。
  5. **CPU 侧延迟 `CommandList`、提交、同步（`Fence` / `WaitIdle`）与 OpenGL 4.3 / 4.5 双路径后端**：
     - CPU 侧连续内存延迟录制的 `CommandList`（录制 `BeginRenderPass`/`EndRenderPass`、清屏与 `LoadOp`/`StoreOp`、管线与 `BindGroup` 绑定、视口/裁剪矩形、顶点/索引缓冲绑定、`Draw`/`DrawIndexed`、调试标记等，录制期零 OpenGL 调用）；
     - Win32 WGL 自举、单次 `SetPixelFormat` 与上下文管理；OpenGL 后端同时实现并按配置严格分流 **4.3 Core 非 DSA 绑定路径（默认）** 与 **4.5 Core DSA + `glClipControl` 路径（用户配置）**；提供 `Fence`（`GLsync`）与 `Device::WaitIdle()`。
  6. **CMake 目标、自动化测试与文档交付**：
     - 在 `Source/CMakeLists.txt`、`CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake` 接入 `ThirdParty/Glad` 与 `MJQRHI` / `MJQ::RHI`（`PUBLIC` 仅依赖 `MJQCore`），保证静态库与单聚合 `MJQEngine.dll` 安装导出闭环；
     - 编写 `Tests/RHI/**` Catch2 单测（无头 CI 100% 运行的确定性录制/句柄/校验单测 + 本地硬件 GPU 同时覆盖 `GL43` 默认路径与 `GL45` 配置路径的离屏渲染像素读回、深度/`ClipDepthMode`、Cubemap 与隐藏窗口交换链测试，无 GL 驱动的托管 CI 优雅跳过真 GPU 用例）并更新 `ConsumerTest`；
     - 交付 `Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`、`Docs/Architecture/Modules/RHI.md`，同步修订 `Docs/Environment/EnvironmentRequirements.md` E09（及 `CheckEnvironment.py` 提示文本）、更新 `FeatureCapabilities.md`、`Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/RHIAndOpenGLBackend/` 交付报告。
- **不包含**：
  1. Vulkan 后端与 DirectX 12 后端的具体实现（1.0 仅在抽象设计上对齐并预留枚举/能力边界）。
  2. Compute Pipeline、Geometry/Tessellation/Mesh Shader、多队列异步提交、MSAA 多重采样、光线追踪与 Render Graph（关卡 1 已确认 1.0 不包含）。
  3. `glslang`/`shaderc`/`SPIRV-Cross` 等离线或运行时着色器交叉编译工具链，以及磁盘文件 I/O、模型/图片解码、材质/相机/前向渲染管线编排（分别归属 `Resource` 与 `Renderer`）。
  4. GitHub 托管 Windows CI 上的 Mesa `llvmpipe` 软件渲染集成（E10，关卡 1 已确认维持独立后续任务）。
- **是否在 `Scope.md` 范围内**：是。严格落在 `Scope.md` 第 2 节定义的 1.0 `RHI` 及多线程渲染预留约束内；关于 OpenGL 最低版本由 4.5 放宽为“支持 4.3 及 4.5+（默认 4.3、可配 4.5+）”，符合 `EnvironmentRequirements.md` E09“最终在 RHI 的 ADR 中确定”的约定，将在关卡 2 随方案与 ADR 一并审批同步。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0008-RHIAndOpenGLBackend.md` 与 `Work/Proposals/PROP-0008-ThirdParty-Glad.md`，完成三类图形 API 差异对齐、2～3 个成熟引擎横向对标（含借鉴点与不照搬边界）与候选方案公平对比，经异源独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md`。
3. `ThirdParty/Glad/` 严格遵守 `ThirdPartyPolicy.md`（记录 `Upstream.md`、`block(SCOPE_FOR VARIABLES)` 隔离、`.gitattributes` 覆盖），`Source/RHI/Include/` 零 `<windows.h>`、`<GL/...>` 或 `<glad/...>` 泄漏；安装树零 `glad`/`KHR` 头文件或多余产物泄漏，`MJQEngine[d].dll` 导出表零 `glad*` 符号泄漏。
4. 在 `Source/RHI/` 实现全部已批准的 `RHI` 抽象及 OpenGL 4.3（默认）/ 4.5+（可配）双路径后端，严守单向 DAG（`MJQRHI` 仅 `PUBLIC` 依赖 `MJQCore`，零依赖 `MJQPlatform`），零隐式全局可变单例，`CommandList` 录制期零 OpenGL 调用。
5. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release/RelWithDebInfo 构型下零警告编译通过（零 MSVC `C4251`，遵守 E1 无异常/RTTI 契约，全部公共 API 与回调 `noexcept`）。
6. 公共头文件（`Source/RHI/Include/MJQ/RHI/**`）100% 纯 ASCII、自包含，所有公共 API 具备符合 `CodingStandards.md` 第 6 节的英文 Doxygen 注释。
7. 静态与动态 Catch2 单元测试及安装后 `ConsumerTest` 全部通过：
   - 无 GPU 依赖的确定性单测（句柄世代校验、描述体与能力校验、CPU 延迟 `CommandList` 编码/重置校验、错误码路径）在任意无头 CI 环境 100% 通过；
   - 本地硬件 GPU 集成单测**同时参数化覆盖 `OpenGLVersion::GL43`（默认非 DSA 路径）与 `OpenGLVersion::GL45`（DSA + 核心 `glClipControl` 路径）**：验证无窗口离屏 `Device`、隐藏窗口 WGL `SwapChain` 创建/`Resize`（含 `{0, 0}` 防护）/`Present`、`Buffer`/`Texture2D`/`TextureCube`/`Sampler`/`Shader`/`BindGroup`/`GraphicsPipeline` 创建销毁、深度与 `ClipDepthMode`（含 `MinusOneToOne` 与 `ReversedZeroToOne`）行为、离屏绘制与 `ReadbackTexture` RGBA 像素断言，且 `GL_KHR_debug` 零错误级 API 报错；无 OpenGL 4.3+ 驱动的托管 CI 环境优雅探测跳过真 GPU 用例；
   - `Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过。
8. 交付 `Docs/Architecture/Modules/RHI.md`，按获批方案同步更新 `Docs/Environment/EnvironmentRequirements.md` E09（及 `Scripts/CheckEnvironment.py` 对应提示）、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/RHIAndOpenGLBackend/` 交付报告（记录显卡与驱动版本），并通过关卡 4 验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`、`ADR-0002`、`ADR-0004`、`ADR-0005`、`ADR-0006` 全部硬性约束（`ThirdParty/` 离线隔离、单聚合 DLL、`MJQ::Engine` 唯一安装入口、E1 禁异常/RTTI、全 `noexcept`、零 `C4251`、无 `I` 前缀、复用 `Core::ErrorCode::RhiBase = 512` 且零修改 `Source/Core/`、复用 `Core::Handle<Tag>`、兼容 `GWLP_HINSTANCE` 单次 `SetPixelFormat` 与 `{0, 0}` 跳过重建）。
  - **OpenGL 4.3 / 4.5 双档位约束**：默认请求并执行 OpenGL 4.3 Core 非 DSA 路径（不隐式越权调用 4.5 DSA 入口，确保在 4.6 开发机上也能 100% 真实覆盖 4.3 代码路径）；用户显式配置 4.5 时请求 OpenGL 4.5 Core 并启用 DSA 与核心 `glClipControl`；通过 `DeviceCapabilities` 显式暴露 `usesDirectStateAccess` 与 `supportsZeroToOneClipDepth`。
- **受影响的模块**：`ThirdParty/Glad/`、`CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`Source/RHI/`、`Source/CMakeLists.txt`、`Tests/`、`Scripts/CheckEnvironment.py`（E09 描述同步）、`Docs/Environment/EnvironmentRequirements.md`（E09 同步）、`Docs/Architecture/Modules/RHI.md`、`Docs/Decisions/`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/`。
- **性能要求**：`CommandList` 录制期采用紧凑连续内存编码（每帧 `Begin()` O(1) 零释放复用）；句柄解析 O(1)；回放器维护关键状态去重，4.5 模式下利用 DSA 避免冗余目标绑定，4.3 模式下结合状态缓存减少重复 `glBind*`。
- **任务级别**：**L 级（已确认）**。理由：新增 Layer 1 核心模块 `MJQ::RHI`、引入第三方加载器 `Glad`、冻结跨多后端演进的公共图形 API/ABI 并同步调整 E09 OpenGL 基线策略，须完整执行四道关卡、异源模型交叉评审并转写 `ADR-0007`。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认维持 L 级**（完整四道关卡 + `PROP-0008-ThirdParty-Glad.md` + 异源独立模型交叉评审 + 转写 `ADR-0007`）。
2. **OpenGL 函数加载方案偏好**：**已确认采用现有成熟加载器（如 `glad`）**，在阶段 2 完成专项评估与离线隔离设计。
3. **OpenGL 版本与着色器输入边界**：**已确认同时支持 OpenGL 4.3 Core 及 OpenGL 4.5+ Core，默认为 4.3，用户配置后可改为 4.5+**；着色器采用“阶段 + 字节块 + 格式枚举（1.0 实现 `GlslSource`，预留 `Spirv`/`Dxil`）”，不引入大型着色器交叉编译链。
4. **1.0 管线与特性裁剪边界**：**已确认聚焦 1.0 完整图形管线闭环**，暂不包含 Compute Pipeline、Geometry/Tessellation/Mesh Shader、多队列异步提交与 MSAA。
5. **无交换链离屏设备（Headless）与像素读回（Readback）**：**已确认纳入 `REQ-0008` 范围**。
6. **Windows CI Mesa `llvmpipe`（E10）的任务划分**：**已确认选择（a）维持独立后续任务**（`REQ-0008` 完成无头 CI 确定性单测 + 本地硬件 GPU 双版本实机与像素读回闭环，托管 CI 无 GL 驱动时优雅跳过真 GPU 用例）。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-22
- **意见**：1. L 级；2. 偏好使用现有的（如 `glad`）；3. 支持 OpenGL 4.3 及 4.5+，默认为 4.3，用户设置后可改为 4.5；4. 同意图形管线裁剪范围；5. 离屏设备与像素读回纳入范围；6. 选择 a（CI Mesa `llvmpipe` 保持独立任务）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-22 | 初版 | 启动阶段 2 REQ-0008，起草需求卡并提交关卡 1 确认 |
| 2 | 2026-12-22 | 记录关卡 1 确认结论，将 OpenGL 支持明确为“支持 4.3 及 4.5+（默认 4.3、用户可配 4.5+）”、选定 `glad` 评估方向、纳入 Headless 离屏与读回，状态设为 Confirmed | 负责人确认 6 项澄清问题，通过需求关卡 |

---
Title: RHI 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 1 RHI 现代显式抽象（Device、64 位世代句柄、4x8 BindGroup、动态 RenderPass + FBO 缓存、CPU 延迟 CommandList）与 OpenGL 4.3（默认非 DSA）/ 4.5+（可选 DSA + glClipControl）双路径 WGL 后端及 Glad v2.0.8 隔离契约
ReadWhen: 使用 RHI 模块或设计依赖 GPU 资源、管线、渲染通道或交换链的上层运行时模块（Renderer/Runtime）时
Status: Approved
Owner: MJQ
Created: 2026-12-22
Updated: 2027-01-01
Related: ADR-0014, ADR-0007, ADR-0006, ADR-0005, ADR-0004, ADR-0002, ADR-0001, ../SystemArchitecture.md, Core.md, Platform.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md
---

# RHI 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0007`（`REQ-0008` v2 / `PROP-0008` v3）编写，随 `REQ-0008` 关卡 4 验收生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 1，`MJQRHI` / `MJQ::RHI`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：仅 `PUBLIC` 依赖 Layer 0 `MJQ::Core`；**零依赖 `MJQ::Platform`**（通过 `Core::NativeWindowHandle` 解耦）。
- **第三方隔离（`glad2 v2.0.8`）**：离线 `--reproducible` 预生成纯 C99 `gl:core=4.6 --mx` 3 文件（`include/glad/gl.h`、`include/KHR/khrplatform.h`、`src/gl.c`，LF 后 `271,799` B，详见 `ThirdParty/Glad/Upstream.md`），通过 `CMake/Dependencies.cmake` 的 `block(SCOPE_FOR VARIABLES)` + `SYSTEM` 隔离编译；`MJQRHI` 仅 `SYSTEM PRIVATE` 引用其头路径。WGL 扩展由 `Device::Impl` 自行加载 5 个函数指针，不引入 `wgl.c`/`wgl.h`。
  - 公共头文件（`Source/RHI/Include/MJQ/RHI/**`）100% 纯 ASCII、自包含，不包含 `<glad/...>`、`<GL/...>` 或 `<windows.h>`。
  - 安装树（`out/i/`）零 `glad`/`KHR` 头文件；`MJQEngine[d].dll` 导出表零 `glad*` 符号。
- **ABI 与异常契约**：严守 `ADR-0002` E1（禁异常/RTTI，全 `noexcept`）与 `ADR-0004` 零 `C4251` 边界（`Device` 与 `CommandList` 仅含 `Impl* m_impl`；所有描述体均为纯 POD/枚举/句柄，零 STL 成员）。

## 2. 公共头文件布局

聚合入口为 `<MJQ/RHI/RHI.h>`，包含以下 11 个公共头文件（命名空间 `MJQ::RHI`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `Barrier.h` | `kAllMipLevels`、`kAllArrayLayers`、`kWholeBufferSize`、`ResourceState`、`TextureSubresourceRange`、`TextureBarrier`、`BufferBarrier` | 纯 POD 显式资源状态与屏障描述体（`sizeof == 16/32`，零隐式状态机，`ADR-0014`） |
| `RhiError.h` | `enum class RhiError : std::uint32_t`（`512..526`，含 `InvalidBarrier = 526`）、`ToErrorCode`、`RhiErrorToString`、`MakeRhiError` | 复用 `Core::ErrorCode::RhiBase`（512 起），零修改 `Source/Core/` |
| `RhiHandles.h` | 9 类 64 位世代句柄（`SwapChainHandle`、`BufferHandle`、`TextureHandle`、`SamplerHandle`、`ShaderHandle`、`BindGroupLayoutHandle`、`BindGroupHandle`、`GraphicsPipelineHandle`、`FenceHandle`） | 混入 16 位 `deviceTag` 防跨设备误用，世代耗尽即退役该槽位 |
| `RhiTypes.h` | `BackendType`、`OpenGLVersion`（默认 `GL43`，可选 `GL45`）、`Format`、`FormatInfo`、`GetFormatInfo`、`CompareOp`（`AlwaysPass`）、`CullMode`（`Disabled`）、`FrontFace`（默认 `Clockwise`）、`Viewport`/`ScissorRect`（左上角原点）、`DeviceInfo`、`DeviceCapabilities` | 统一跨后端枚举与能力位（`usesDirectStateAccess`、`supportsZeroToOneClipDepth`、`uvOriginBottomLeft`） |
| `Resources.h` | `BufferUsage`、`BufferDesc`、`TextureDimension`（`Tex2D`/`TexCube`）、`TextureUsage`、`TextureDesc`、`TextureDataRegion`、`SamplerDesc` | `TexCube` 6 面顺序锁定 `0:+X, 1:-X, 2:+Y, 3:-Y, 4:+Z, 5:-Z` |
| `Pipeline.h` | `ShaderStage`、`ShaderFormat`（`GlslSource`、预留 `Spirv`/`Dxil`）、`ShaderDesc`、`BindGroupLayoutDesc`、`BindGroupDesc`、`GraphicsPipelineDesc` | 固定 `4 × 8` 分组槽位，显式携带 `ClipDepthMode` 与附件格式签名 |
| `SwapChain.h` | `SwapChainDesc` | 封装 `Core::NativeWindowHandle`、像素格式与 `vsync` |
| `RenderPass.h` | `ClearColor`、`ClearDepthStencil`、`ColorAttachmentDesc`、`DepthStencilAttachmentDesc`、`RenderPassBeginDesc` | 动态渲染通道（支持 `SwapChain` 或最多 4 个离屏附件） |
| `CommandList.h` | `CommandList`（`Impl*`） | 纯 CPU 连续字节流延迟录制器，支持 `Reset()` 复用、批量 `ResourceBarrier(...)` 与粘性 `CommandListInvalidState` |
| `Device.h` | `DeviceDesc`、`Device`（`Impl*`） | 显式 GPU 设备、资源生命周期、数据更新/读回、`Submit` 预校验与 `Fence`/`WaitIdle` |
| `RHI.h` | — | `RHI` 模块全量聚合头 |

## 3. OpenGL 4.3 / 4.5+ 双路径与 WGL 生命周期契约

- **双路径机械隔离**：
  - `OpenGLVersion::GL43`（默认）：请求 4.3 Core 上下文，加载 `GladGLContext` 后调用 `IsolateOpenGL43Pointers` 显式置空 4.4/4.5+ DSA 入口（仅当存在 `GL_ARB_clip_control` 时保留 `ClipControl`），所有资源操作路由至 `OpenGL43Ops.cpp`。
  - `OpenGLVersion::GL45`（可选）：请求 4.5 Core 上下文，不支持时返回 `RhiError::UnsupportedVersion`（不静默降级）；启用 `OpenGL45Ops.cpp` DSA 路径与核心 `glClipControl`。
  - 下游 `Renderer` 须根据 `DeviceCapabilities::supportsZeroToOneClipDepth` 选择 `ClipDepthMode`（为 `false` 时回退 `MinusOneToOne`），若传入不支持的模式，`CreateGraphicsPipeline` 返回 `RhiError::UnsupportedClipDepthMode`。
- **Win32 两阶段 WGL 与单 `HGLRC`**：
  - 通过 `GetModuleHandleExW(FROM_ADDRESS, ...)` 解析真实 `HINSTANCE`，以自旋锁保护的引用计数管理 `"MJQEngine_RHI_DummyWindow"` 窗口类（RHI 唯一进程级可变状态）。
  - Phase 1 临时 Bootstrap 窗口加载 5 个 WGL 扩展指针至 `Device::Impl` 后销毁；Phase 2 正式 Dummy 窗口选定含 `WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB` 与 `D24S8` 的固定 `m_pixelFormatIndex` 并创建唯一 `HGLRC`。
  - `CreateSwapChain` 复用 `m_pixelFormatIndex`（禁止同 `HWND` 重复创建），最小化 `{0, 0}` 时 `BeginRenderPass`/`Present` 为安全空操作；`~Device()` 兜底清理泄漏资源并记录告警后逆序销毁。

## 4. 线程归属、行序、`Submit` 与着色器约定

- **线程归属**：`Device` 严格绑定创建线程（Debug 断言、Release `~Device()` 记录错误日志）；`CommandList` 可在任意线程录制，但单实例非线程安全。
- **行序与着色器约定**：
  - `UpdateTexture` 与 `ReadbackTexture` CPU 字节流恒为 **top-down（row 0 = 顶部）**（同适用于 `Tex2D` 与 `TexCube` 6 面），OpenGL 后端复用持久化暂存缓冲在内部翻转，并上报 `uvOriginBottomLeft = true`。
  - `Submit` 执行前执行 O(n) 整体预校验（状态、未触发 `Fence`、全句柄有效、Pass 配对、布局/动态偏移对齐、附件签名一致），失败整条拒绝且零 GL 调用；`WaitForFence` 携带 `GL_SYNC_FLUSH_COMMANDS_BIT`。
  - GLSL `#version 430 core` 着色器按 `layout(binding = group * 8 + binding)` 与 `BindGroup` 槽位对齐（未来 SPIR-V 路线可通过宏统一映射 `set`/`binding`）。
- **后端不变量**：初始化启用 `GL_TEXTURE_CUBE_MAP_SEAMLESS`；`LoadOp::Clear` 前复位 scissor 与颜色/深度/模板写掩码；`BeginRenderPass` 按目标 `FormatInfo::isSrgb` 显式开关 `GL_FRAMEBUFFER_SRGB`。
- **显式 Resource Barrier 与保守 `glMemoryBarrier` 契约（`ADR-0014`）**：
  - `CommandList::ResourceBarrier(textureBarriers, bufferBarriers = {})` 仅允许在 `Recording` 且 Render Pass 外调用（状态检查先于空 span 判断，误用一律置粘性 `CommandListInvalidState`）；内部 `CommandHeader` 为 8 字节（`reserved == 0` + `uint32_t payloadBytes`），解码 Barrier 数组须逐元素 `std::memcpy`。
  - `Submit` 预校验对纹理与缓冲各自执行显式 `switch` 白名单校验（含格式、Usage、子资源/字节范围防溢出；本期 `TextureBarrier` 拒绝 `Present`、`BufferBarrier` 拒绝 `ShaderRead`），失败返回 `InvalidHandle` / `InvalidBarrier` 且整条零 GL 调用。
  - OpenGL 驱动对常规 FBO 写后采样已隐式一致；1.1 OpenGL 后端仅在写态→不同态时按目标访问位发射保守的 GL 4.2 Core `gl.MemoryBarrier`（不在 GL 4.5+ 额外调用 `glTextureBarrier`），零隐式状态机，过渡期为可选原语且 100% 向后兼容 1.0。

## 5. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-22 | 初版批准（随 REQ-0008 / PROP-0008 v3 / ADR-0007 验收通过生效）。 |
| 2027-01-01 | 随 `REQ-0015` / `PROP-0015` v2 / `ADR-0014` 验收通过同步更新：补充 `Barrier.h`、`RhiError::InvalidBarrier = 526`、`CommandList::ResourceBarrier` 与保守 `glMemoryBarrier` 契约。 |

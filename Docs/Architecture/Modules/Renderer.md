---
Title: Renderer 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 3 Renderer 模块的显式 RenderSystem（Impl*）、扁平只读帧快照 RenderSceneView、管线无关 GpuResourceCache、分频 BindGroup 前向 PBR 管线、确定性哨兵偏导切线（闭环 TD-0002）与三类目标色彩空间契约（纯 C++20 + GLSL 430 core 零第三方库）
ReadWhen: 使用 Renderer 模块、编写内置 GLSL 着色器，或设计依赖 RenderSceneView、程序化网格、标准材质与渲染目标的上层 Runtime/应用层时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2027-01-01
Related: ADR-0015, ADR-0014, ADR-0011, ADR-0010, ADR-0009, ADR-0008, ADR-0007, ADR-0005, ADR-0004, ADR-0002, ADR-0001, ../SystemArchitecture.md, Core.md, RHI.md, Debug.md, Resource.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md
---

# Renderer 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0011`（`REQ-0012` v2 / `PROP-0012` v3）编写，已于 2026-12-27 随 `REQ-0012` 关卡 4 验收通过正式生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 3，`MJQRenderer` / `MJQ::Renderer`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::RHI`、`MJQ::Resource` 与 `MJQ::Debug`；纯 C++20 + GLSL `#version 430 core` 零新增第三方库；**严禁依赖 `Scene`、`Platform` 或 `Runtime`**。
- **公共头文件纯洁性**：`Source/Renderer/Include/MJQ/Renderer/**` 保持 100% 纯 ASCII、自包含，不包含 `<windows.h>`、OpenGL 头、第三方头或内部实现头。
- **ABI 与异常契约**：严格遵守 `ADR-0002` E1（禁用异常与 RTTI，公共 API 与析构/移动全 `noexcept`）与 `ADR-0004` 零 `C4251` 边界（`RenderSystem` 仅含 `Impl* m_impl`；全部公共结构体为纯 POD / 句柄 / 借用原始指针，零 STL 成员）。
- **1.0 线程契约**：`RenderSystem` 非线程安全，仅由创建并持有 `RHI::Device` 的渲染线程串行调用。`RenderFrame(const RenderSceneView&)` 只录制命令并调用 `Device::Submit`，不调用 `Present`；`ResourceManager::DrainEvents` 在帧初由 `Renderer` 唯一消费。
- **可扩展管线边界**：启动期通过 `PipelineType` 选择管线（1.0 仅实现 `Forward`；`Deferred` 返回 `UnsupportedPipeline`），不引入 RTTI。自 `v1.1`（`ADR-0015`）起，模块内部采用轻量声明式 DAG `Render Graph` 与瞬态纹理池编排帧渲染，公共头文件与 `RenderSystem` API 保持 100% 向后兼容。

## 2. 公共头文件布局

聚合入口为 `<MJQ/Renderer/Renderer.h>`，包含以下 7 个公共头文件（命名空间 `MJQ::Renderer`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `RendererError.h` | `enum class RendererError : std::uint32_t`（`1536..1548`）、`ToErrorCode`、`RendererErrorToString`、`MakeRendererError` | 占用 `Core::ErrorCode::RendererBase`（`1536..1791`），零修改 `Source/Core/` |
| `RendererHandles.h` | `MeshTag` / `MeshHandle`、`MaterialTag` / `MaterialHandle` | 64 位世代句柄，标识 `RenderSystem` 拥有的程序化网格与自定义材质 |
| `RendererTypes.h` | `kAllModelNodes`（`0xFFFFFFFF`）、`kMaxDirectionalLights`（`4`）、`kMaxPunctualLights`（`32`）、`PipelineType`、`ClipDepthPolicy`、`ToneMapMode`、`ShadingModel`、`RendererConfig`、`RendererStats` | 常量、配置上限与只读统计快照（`skippedDrawItemCount` 含软跳过、展开截断与 PSO 溢出跳过） |
| `Material.h` | `MaterialDesc`、`ProceduralMeshDesc` | 内置标准材质参数（`StandardPbr`/`Unlit`、5 类可选纹理、`AlphaMode`、`doubleSided`）与程序化网格描述 |
| `RenderSceneView.h` | `RenderCameraProjection`、`RenderLightType`、`RenderSkyboxMode`、`MakeViewMatrixFromWorld`、`RenderTargetDesc`、`RenderCameraView`、`RenderDrawItem`、`RenderDirectionalLight`、`RenderPunctualLight`、`RenderEnvironmentView`、`RenderSceneView` | 管线无关的扁平只读借用帧快照，零依赖 `Scene` |
| `RenderSystem.h` | `class RenderSystem`（仅含 `Impl* m_impl`） | 显式渲染宿主（禁拷贝、可 `noexcept` 移动，主类命名避免与命名空间同名歧义） |
| `Renderer.h` | — | `Renderer` 模块全量聚合头 |

## 3. `RenderSceneView` 与目标白名单/校验语义

- **目标严格二选一**：`RenderTargetDesc::swapChain` 与 `colorTexture` 互斥；二者同空或同有效均返回 `InvalidRenderTarget`。
- **1.0 格式白名单**：
  - `colorFormat`：`RGBA8Srgb`、`RGBA8Unorm`、`BGRA8Unorm`、`RGBA16Float`、`RGBA32Float` 5 种；
  - `depthStencilFormat`：`Undefined`（仅限无深度纹理的离屏目标）、`Depth16Unorm`、`Depth24Plus`、`Depth24PlusStencil8`、`Depth32Float`。
  - 离屏目标下 `depthStencilTexture.IsValid()` 必须与 `depthStencilFormat != Undefined` 一致；零尺寸或越界格式返回 `InvalidRenderTarget`。
  - `swapChain` 下 `{0, 0}` 尺寸在消费 `DrainEvents` 后安全空操作返回 `Ok`。
- **借用语义与校验分级**：
  - `RenderSceneView` 中的原始指针仅在同步 `RenderFrame` 调用期内只读借用；
  - `MakeViewMatrixFromWorld` 与 `RenderFrame` 校验矩阵有限性及 `|det3| > kEpsilon`（失败整帧返回 `InvalidArgument`）；
  - 无效或奇异矩阵的单个绘制项、无效的单个光源采用软跳过（分别累加 `skippedDrawItemCount`、`skippedLightCount` 并单帧告警一次）；
  - 展开子图元超 `maxExpandedDrawsPerFrame` 确定性截断并计入 `skippedDrawItemCount`；光源超 `4`/`32` 截断计入 `clippedLightCount`；Debug 顶点按偶顶点截断计入 `clippedDebugVertexCount`。
- **材质选择**：`RenderDrawItem::materialOverride` 有效时覆盖模型材质；否则模型图元 `materialIndex < 0` 或越界时绑定默认白 PBR 材质（`defaultMaterialSlot`）。

## 4. `GpuResourceCache`、`assetRoot` 内置着色器与 `DrainEvents` 同步

- **严格磁盘着色器加载**：`Create()` 先校验 `shaderPathPrefix`（相对路径前缀，`<= 128B`，禁空串、前导 `/`、`\`、`:`、`.`/`..` 段，违规返回 `InvalidArgument`），再经 `ResourceManager::LoadShader` 读取 `<shaderPathPrefix>/{ForwardPbr,Skybox,DebugLine}.{vert,frag}` 共 6 个文件。缺失返回 `ShaderLoadFailed`，编译失败返回 `ShaderCompileFailed`，失败路径逆序完整回滚（零泄漏）。安装树路径为 `<install>/share/MJQEngine/Shaders`。
- **缓存与世代池**：
  - 程序化网格与自定义材质采用预分配世代槽位池，达 `kMaxGeneration` 永久退役；外部传入的 `Resource` 句柄统一不额外 `AddRef`。
  - 2D 纹理按 `[srgb=0, 1]` 双子槽缓存，缺少纹理时绑定 1×1 占位纹理（`whiteSrgb`/`whiteLinear`/`flatNormal`）。
  - 天空盒 Cubemap 采用 8 槽 LRU 缓存（固定 `RGBA8Srgb`，`uvOriginBottomLeft == true` 时在 CPU 暂存区预翻转后上传），拒绝空像素、非 RGBA 或行距不足的面纹理。
  - PSO 按渲染状态与附件格式签名懒缓存；缓存满（`>= maxCachedPipelines`）时跳过对应绘制项、累加 `skippedDrawItemCount` 并单帧告警一次，不使整帧失败。
- **`DrainEvents` 失效闭环**：
  - 收到 `Image` `Unloaded`/`Reloaded` 事件时，按槽位同步销毁 2D `[srgb=0, 1]` 纹理、含该槽位的 Cubemap 缓存槽及其 `Group 1`，并置脏关联材质 `BindGroup`。**回退契约**：2D 材质纹理失效后回退绑定 1×1 占位纹理；Skybox 的 Cubemap 仅在 6 面全部有效时绘制，图片失效后下一帧跳过天空盒绘制并保留清屏色（不创建 1×1 占位 Cubemap）。
  - 收到 `Model` 事件时销毁 VB/IB 与模型材质 `BindGroup`。
  - 收到内置 `Shader` `Reloaded` 事件时重新编译并清空 PSO 缓存；若新源码编译失败，保留旧着色器与管线并记录严重错误日志。

## 5. `ForwardPipeline` 4 阶段状态、绑定布局与 T/B/N 真值表

- **深度模式协商**：`ClipDepthPolicy::Auto` 在 `DeviceCapabilities::supportsZeroToOneClipDepth` 为真时选择 `ReversedZeroToOne`（清屏深度 `0.0`，比较 `GreaterEqual`），否则回退 `MinusOneToOne`（清屏深度 `1.0`，比较 `LessEqual`）。
- **`BindGroup` 分频布局（`layout(binding = group * 8 + binding)`）**：
  - `Group 0`（全局唯一持久，三套管线共享）：`slot 0` `PerFrameStd140`（`2464B`）；
  - `ForwardPbr`：`Group 1`（`slot 8` `PerMaterialStd140` `64B` + `slot 9..13` 5 张 PBR 纹理）+ `Group 2`（`slot 16` 对齐步长 `DynamicUniformBuffer` `PerDrawStd140` `160B`，单帧合并 1 次 `UpdateBuffer`）；
  - `Skybox`：`Group 1`（`slot 8` `samplerCube u_SkyboxCube`）；
  - `DebugLine`：仅使用 `Group 0`。
- **法线/切线变换与确定性 `TD-0002` 哨兵契约**：
  - 顶点法线乘逆转置 `(mat3(world))^{-T}`，顶点切线乘协变原矩阵 `mat3(world)`。
  - 上传期凡子图元**全部**顶点 `tangent` 逐分量精确等于 `(1, 0, 0, 1)`，确定性置 `useDerivativeTangents = true`。
  - 记 `geomNeg = item.worldNegativeScale ^ nodeAccumulatedNegativeScale`，`camNeg = (det3(viewMatrix) < 0)`，`effectiveNeg = camNeg ^ geomNeg`：
    - 光栅 `FrontFace` 取 `effectiveNeg ? CounterClockwise : Clockwise`；
    - 顶点切线路径（`!useDerivativeTangents && |T_ortho| > 1e-3`）：`B = cross(N_g, T) * (w * (geomNeg ? -1 : +1))`；
    - 偏导切线路径：基于世界坐标与 `(v_Uv0.x, 1.0 - v_Uv0.y)` 求 `dFdx`/`dFdy` 余切线框架并正交化（`|det| <= 1e-8` 时回退基准正交基）；
    - 双面背面（`doubleSided && !gl_FrontFacing`）：两路径统一将 `(T, B, N_g)` 取反。
- **单 `RenderPass` 4 阶段录制**：
  1. `Opaque` + `Mask`（共用 PSO，64 位键 `(psoVariant, materialKey, meshKey)` 排序，`depthWrite = true, blend = false`；`Mask` 片元按 `alphaCutoff` 丢弃）；
  2. `Skybox`（空 VAO `Draw(3)` 输出远平面深度 `0.0`/`1.0`，`cullMode = Disabled, depthWrite = false`）；
  3. `Blend`（包围盒中心从远到近稳定排序，`depthWrite = false, blend = true`）；
  4. `Debug` 双桶线框（写入单缓冲前后不重叠区间并单次 `UpdateBuffer`，先 `depthTested` 后 `overlay`）。

## 6. 三类目标色彩空间与曝光/色调映射契约

| 数据 / 阶段 | 输入颜色空间 | 曝光与色调映射 | `HardwareSrgb (0)`（`RGBA8Srgb`） | `ManualSrgb (1)`（`RGBA8Unorm` / `BGRA8Unorm`） | `LinearHdr (2)`（`RGBA16Float` / `RGBA32Float`） |
|---|---|---|---|---|---|
| `ClearColor` / `solidBackgroundColor` | 显示参考线性 RGBA | 不乘曝光、不色调映射 | CPU 传线性值，硬件编码 | CPU 手动 IEC 61966-2-1 `LinearToSrgb` | CPU 传线性值 |
| `StandardPbr` | 线性 RGB（sRGB 贴图硬件解码） | 乘 `exposure` + `toneMapMode` | 片元输出线性值，硬件编码 | 片元手动 `LinearToSrgb` | 片元输出线性值 |
| `Skybox`（`Cubemap`） | `RGBA8Srgb` 解码为线性 RGB | 乘 `skyboxExposure * exposure` + `toneMapMode` | 片元输出线性值，硬件编码 | 片元手动 `LinearToSrgb` | 片元输出线性值 |
| `Unlit` | 显示参考线性 RGBA | 不乘曝光、不色调映射 | 片元输出线性值，硬件编码 | 片元手动 `LinearToSrgb` | 片元输出线性值 |
| `DebugLine`（`colorRgba8`） | 8 位 sRGB 显示空间色 | 不乘曝光、不色调映射 | 片元先 `SrgbToLinear`，硬件重编码 | 直通输出原归一化 sRGB 值 | 片元先 `SrgbToLinear` |

## 7. 最小使用示例

```cpp
#include <MJQ/Renderer/Renderer.h>

MJQ::Core::Result<void> RenderOnce(MJQ::RHI::Device& device,
                                   MJQ::Resource::ResourceManager& resources,
                                   const MJQ::Renderer::RenderSceneView& view) noexcept
{
    MJQ::Renderer::RendererConfig config{};
    config.device = &device;
    config.resourceManager = &resources;
    auto created = MJQ::Renderer::RenderSystem::Create(config);
    if (created.HasError())
    {
        return created.GetError();
    }
    MJQ::Renderer::RenderSystem renderer = std::move(created.Value());
    return renderer.RenderFrame(view);
}
```

## 8. 1.0 已知限制

1. `ManualSrgb` 目标（如 `RGBA8Unorm`/`BGRA8Unorm`）下 `AlphaMode::Blend` 及半透明调试线在编码后的 sRGB 数值空间混合，与 `RGBA8Srgb` 线性混合存在预期物理差异。
2. 1.0 采用单线程单缓冲每帧 `UpdateBuffer`（`PerFrame`/`PerDraw`/`Debug`），引入独立渲染线程或 Vulkan/DX12 多帧并发时需扩展为 N 帧环缓冲。
3. 1.0 不包含延迟渲染、阴影、IBL、独立 HDR 后处理链与任意用户自定义 Shader 动态反射。

## 9. 内部轻量 `Render Graph`（`v1.1`，`ADR-0015`）

- **定位与位置**：`Source/Renderer/Src/RenderGraph.{h,cpp}` 与 `RenderGraphTransientPool.{h,cpp}` 为 Layer 3 `Renderer` 内部基础设施（零公共头文件改动、零虚函数、零 `std::function`、零异常/RTTI、零新增第三方库，通过 `Core::Allocator*` 预分配实现稳态零堆分配）。
- **核心契约**：
  - 帧图不跨帧缓存，每帧固定执行 `Reset() → Setup → Compile() → Realize() → Execute()`。
  - **依赖与剔除**：上限 `kMaxRenderGraphPasses <= 64U`，声明顺序隐式版本化，双 `uint64_t[64]` 位矩阵（`orderAdj` 记录 RAW/WAR/WAW，`dataDepAdj` 记录 RAW 与 `readsPrevious` 读改写 WAW）；写任意 `External` / `SwapChain` 为存活根，`hasSideEffect` 仅用于无外部资源输出 Pass；确定性 Kahn 拓扑排序（`std::countr_zero` 声明序号最小优先 tie-break）；成环输出涉及 Pass `debugName`（须静态存储期）。
  - **自动 `ResourceBarrier` 推导**：`Compile()` 阶段提前复用 `ADR-0014` Usage/Format 白名单校验；`RenderGraph` 在 Pass 回调前于 Pass 外批量发射 `CommandList::ResourceBarrier(...)`（回调内禁调）；保留写→写（WAW）同态 Barrier，过滤 `SwapChain`，支持外部显式 `hasFinalState` 与全剔除 epilogue。
  - **瞬态纹理池**：通过 `RgPoolBackend` 解耦 `RHI::Device`；跨帧按精确规格池化复用，帧内同规格不重叠（且后继首访必为写）复用同一逻辑槽位；默认 `maxIdleFrames = 4`、`maxPooledTextures = 32`（优先淘汰不同规格最久空闲槽，全占用返回 `CapacityExceeded`）。
  - **失败零泄漏与状态安全**：`Realize()` 借出失败立即整体回滚（零半录制命令）；`Execute()` 回调失败或随后的 `End()` / `Submit()` 失败均调用 `ResetTouchedSlotsToUndefined()`（并清除 `touchedThisFrame`），且调用方须 `commandList.Reset()`。
- **`ForwardPipeline` 迁移与图外上传约定**：`RenderForwardFrame` 通过 `"ForwardMainPass"` 执行（`LoadOp::Clear`、`initialState = Undefined`、因 1.0 `RenderTargetDesc` 不含 `TextureUsage` 故离屏目标 `hasFinalState = false`）；帧初 `UpdateBuffer`（`PerFrame`/`PerDraw`/`Debug`）视为恒处于只读就绪态，暂不入图。
- **1.1 已知限制**：仅支持整资源粒度（接入 CSM 多层阴影或 IBL 逐面/逐 mip 前须扩展 `(mip, layer)` 跟踪，见 `TD-0005`）；暂不提供瞬态 Buffer 池（保留 `ImportBuffer` 状态跟踪）与物理内存堆 aliasing。

## 10. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-27 | 初版批准（随 `REQ-0012` / `PROP-0012` v3 / `ADR-0011` 验收通过生效）。 |
| 2027-01-01 | 增补 §9 内部轻量 `Render Graph` 与瞬态纹理池说明（随 `REQ-0016` / `ADR-0015` 验收通过生效）。 |

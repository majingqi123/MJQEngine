---
ID: PROP-0012
Version: 3
Title: Renderer 模块设计方案
Summary: 采用扁平快照输入 RenderSceneView、集中式世代槽位 GPU 资源缓存与分频 BindGroup 前向管线设计 Layer 3 Renderer 模块（纯 C++20 + GLSL 430 core 零第三方库）
ReadWhen: 审批 PROP-0012 时；实施或审查 REQ-0012 Renderer 模块时
Status: Approved
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-25
Level: L
Related: REQ-0012, ADR-0011, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0007, ADR-0008, ADR-0009, ADR-0010, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/RHI.md, ../../Docs/Architecture/Modules/Resource.md, ../../Docs/Architecture/Modules/Debug.md, ../../Docs/Architecture/Modules/Scene.md, ../../Docs/Project/Scope.md, ../../Docs/Project/TechDebt.md
---

# PROP-0012 Renderer 模块设计方案

> **状态说明**：本方案 v3 已于 2026-12-25 通过异源模型第 2 轮独立复核（结论：修改后通过）及负责人关卡 2 审批，已转写为 [ADR-0011](../../Docs/Decisions/ADR-0011-RendererModule.md)。

## 1. 问题

- **对应需求**：[REQ-0012](../Requests/REQ-0012-RendererModule.md)（版本 2，`Confirmed`）
- **要解决的问题**：设计 Layer 3 `MJQ::Renderer` 模块的公共 API/ABI、管线无关帧快照 `RenderSceneView`、`Resource → RHI` GPU 缓存与 `DrainEvents` 同步闭环、程序化网格与内置标准材质池、可切换 `RenderPipeline` 扩展边界、1.0 `ForwardPipeline`（直接光照 PBR、导数切线 `TD-0002`、天空盒、透明排序、`Debug` 双深度桶线框、三类目标色彩空间编码）及 `Shaders/` 内置 GLSL 430 core 着色器契约。
- **决策点**：本方案需要负责人决定的具体架构问题如下（均已给出推荐结论）：
  1. **核心架构与主类命名**：采纳**方案 A（扁平只读 `RenderSceneView` + 管线无关 `GpuResourceCache` + 无 RTTI 策略管线 `ForwardPipeline` + 分频 `BindGroup` 与对齐 `DynamicUniformBuffer`）**；主宿主类定名为 **`MJQ::Renderer::RenderSystem`**（对齐 `PlatformSystem`、`ResourceManager`、`DebugContext`、`SceneWorld`，避免与命名空间同名歧义）。
  2. **`RenderTargetDesc` 显式携带尺寸与格式签名**：鉴于 `RHI::Device` 无附件尺寸/格式反查接口且 `Submit` 强校验 PSO 与 `RenderPass` 附件格式一致，由 `RenderTargetDesc` 显式携带 `{width, height, colorFormat, depthStencilFormat}` 并限定 1.0 支持格式白名单，内部 PSO 缓存按附件格式签名懒构建有界变体。
  3. **跨后端 UV 与 Cubemap 行序对齐机制**：在 `RHI` OpenGL `uvOriginBottomLeft == true` 且 `UpdateTexture` 统一执行 `FlipRows` 的现状下，2D 贴图在着色器按 `u_UvFlipY` 执行 `v' = 1.0 - v`；6 面天空盒 `TexCube`（固定 `RGBA8Srgb`）在上传暂存缓冲按 `uvOriginBottomLeft` 预翻转行序，由 6 朝向读回单测固化验证。
  4. **`TD-0002` 确定性占位切线判定与色彩空间闭环**：上传期采用**确定性哨兵规则**——凡子图元所有顶点 `tangent` 逐分量精确等于 `(1.0F, 0.0F, 0.0F, 1.0F)` 即置 `useDerivativeTangents = true`；片元端在置位或正交化切线退化时统一走 `uvUp = (u, 1 - v)` 的 `dFdx`/`dFdy` 余切线框架；同时建立 `HardwareSrgb` / `ManualSrgb` / `LinearHdr` 三类目标色彩空间契约。

## 2. 现状分析

以下按 `AI/Roles/Researcher.md` 区分**事实（Fact）**、**推断（Inference）**与**建议（Recommendation）**：

- **事实（Fact）— 模块位置与构建约束**：
  - `SystemArchitecture.md` §1–3（`ADR-0004`）：`MJQRenderer` / `MJQ::Renderer` 位于 Layer 3，**`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::RHI`、`MJQ::Resource`、`MJQ::Debug`**，严禁依赖 `Scene`、`Platform` 或 `Runtime`。
  - `Source/CMakeLists.txt`、`CMake/PackageConfig.cmake:74-77`、`Source/Core/Include/MJQ/Core/Error.h`：已具备静态 `STATIC` / 动态 `OBJECT` 合入 `MJQEngine.dll` 模式，`Shaders/` 已配置安装至 `${CMAKE_INSTALL_DATADIR}/MJQEngine/Shaders`，`Core::ErrorCode::RendererBase = 1536`（`1536..1791`）已预留。
- **事实（Fact）— 下游 `RHI`、`Resource`、`Debug`、`Scene` 源码契约**：
  1. `OpenGLSubmit.cpp:135-151`、`Device.h`：`Submit` 强校验 PSO 与 `RenderPass` 附件格式一致；`Device` 无 `SwapChain`/`Texture` 描述查询，且 `BindGroup` 不可变。
  2. `Pipeline.h`、`OpenGLSubmit.cpp:680-761, 817-850`：`BindGroup` 上限 `4 × 8`（`slot = group * 8 + binding`）；`DynamicUniformBuffer` 强校验 `dynamicOffset % uniformBufferOffsetAlignment == 0`；绘制要求 `0..bindGroupLayoutCount - 1` 连续非空。
  3. `CommandList.cpp`、`OpenGLResources.cpp:179, 1022`、`OpenGLSubmit.cpp:1061-1067`：`UpdateBuffer` 立即写 GPU 而 `CommandList` 延迟至 `Submit` 回放（同批次禁覆写偏移区间）；`UpdateTexture` 对 `Tex2D`/`TexCube` 均翻行；`BeginPass` 仅对 `RGBA8Srgb` 开 `GL_FRAMEBUFFER_SRGB`；支持 `vertexBufferCount == 0` 空 VAO `Draw(3)` 与 `DrawIndexed` `firstVertex` 基址。
  4. `Resource.md` §3–4、`CgltfModelDecoder.cpp:717-751`、`DebugDrawTypes.h`、`SceneViews.h`：虚拟路径相对单一 `assetRoot` 且禁 `..`；glTF `uv0` 未翻转，有 `TANGENT` 时已转换为 `(tx, ty, -tz, -tw)`，**无 `TANGENT` 时恒填精确哨兵 `(1, 0, 0, 1)`**；`DebugLineVertex` 为 16B 显示空间打包色；`Scene` 相机含 `worldNegativeScale`，环境含 `skyboxExposure`。
- **推断（Inference）**：真实烘焙切线在多面体/曲面上不可能全图元精确等于 `(1, 0, 0, 1)`，平面图元两路切线基完全等价，全顶点等于哨兵即可作为无漏判确定性条件。
- **建议（Recommendation）**：以全顶点等于 `(1, 0, 0, 1)` 确定性触发偏导切线；将 `Group 0` 定为纯静态 `PerFrame` UBO（零帧重建），天空盒 `TexCube` 独立放入 `Skybox` `Group 1` 随 8 槽 LRU 缓存持有。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| **glTF 2.0 Metallic-Roughness 直接光 BRDF 与双面 TBN**：电介质 $F_0 = 0.04$，$c_{\text{diff}} = \text{mix}(\text{baseColor} \cdot 0.96, 0, m)$，$F_0 = \text{mix}(0.04, \text{baseColor}, m)$，$\alpha = r^2$；采用 GGX $D$、Smith GGX $G$、Schlick $F$；`metallicRoughness` 固定 **G=Roughness、B=Metallic**，`occlusion` 取 **R**；`doubleSided` 背面（`!gl_FrontFacing`）同步将 `(T, B, N_g)` 取反 | Khronos glTF 2.0 Spec §3.9.2–3.9.5 & Appendix B；`glTF-Sample-Renderer` `material_info.glsl` | A |
| **点光/聚光灯衰减**：采用 $\max(\min(1 - (d/r)^4, 1), 0) / \max(d^2, 10^{-4})$ 平滑截断；聚光灯用预计算 `angleScale`/`angleOffset` 余弦重映射平方衰减 | Khronos glTF 2.0 `KHR_lights_punctual` Spec | A |
| **片元屏幕空间偏导余切线框架**：对 $P_w$ 与 $(u_0, 1 - v_0)$ 求 `dFdx`/`dFdy` 解出世界空间 $(T, B)$ 并对 $N_g$ 正交化，天然包含物体变换且不乘镜像符号 | Christian Schüler (2013) & `glTF-Sample-Renderer` `functions.glsl` | B |
| **Reversed-Z 与天空盒远平面**：`[0, 1]` 下近 `1.0`/远 `0.0` + `GreaterEqual` 提升远距深度精度；天空盒在 Opaque 后 `depthWrite=false` 输出远平面深度以利用 Early-Z | NVIDIA *Depth Precision Visualized* & OpenGL 4.5 `ARB_clip_control` Spec | A–B |
| **OpenGL Cubemap 6 面坐标映射**：由 OpenGL 4.6 §8.13 面选择与 `(s, t)` 公式（源自 RenderMan 左手面约定）推导各面顶行对应 `t = 0`；由 6 朝向离屏读回单测做最终实证 | OpenGL 4.6 Core Profile Spec §8.13（辅以读回测试实证） | A |

### 3.2 成熟引擎对标分析

| 引擎（经 `git ls-remote` 实核 Tag） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Google Filament**（`v1.54.5` `0e4d35b9`，`filament/src/Renderer.cpp`、`details/FView.h`、`RenderPass.h`） | 隐藏实现指针；按频率划分 PerView/PerRenderable/PerMaterialInstance 绑定；64 位排序键合批录制；内置 Lit/Unlit 材质模型 | 优点：纯 C++ 运行时、状态切换少、跨 API 统一。缺点：离线 `matc` 与 FrameGraph 对 1.0 过重 | **借鉴**：`Impl*` ABI 隔离、三级分频绑定、64 位排序键、Lit+Unlit 双模型。**不照搬**：不引入离线 `matc` 与 FrameGraph | `github.com/google/filament`（`v1.54.5`） / A–B |
| **Godot 4**（`4.3-stable` `77dcf97d`，`servers/rendering/renderer_scene_cull.h`、`renderer_rd/forward_mobile/render_forward_mobile.h`） | 场景提取与具体管线解耦；Mobile 前向采用单 Pass 有界 UBO 光源列表直接 PBR 着色 | 优点：管线可按启动配置替换，单 Pass UBO 极简兼容 GL 4.3+。缺点：全局服务器单例与宏变体膨胀 | **借鉴**：提取与 `RenderPipeline` 分离、单 Pass 有界 UBO 光照、Opaque→Skybox→Transparent→Debug 次序。**不照搬**：不采用全局单例与海量宏变体 | `github.com/godotengine/godot`（`4.3-stable`） / A–B |
| **Diligent Engine / DiligentFX**（`v2.5.6` `cb380ac5`，`PBR/interface/GLTF_PBR_Renderer.hpp`） | 集中缓存 glTF GPU 网格/纹理与 1×1 默认占位纹理，动态 Uniform 偏移传递矩阵，按附件格式签名缓存 PSO | 优点：占位纹理收敛 Shader 数量，PSO 签名缓存适配显式 RHI。缺点：耦合 HLSL 转译与 IBL | **借鉴**：1×1 占位纹理、动态 UBO 偏移、按附件签名懒缓存 PSO。**不照搬**：1.0 不引入着色器转译器与 IBL | `github.com/DiligentGraphics/DiligentFX`（`v2.5.6`） / B |

## 4. 候选方案

- **方案 A（推荐）：扁平快照 `RenderSceneView` + 集中式 `GpuResourceCache` + 无 RTTI 策略管线 `ForwardPipeline`**
  - 做法：暴露 `RenderSystem`（`Impl*`）与只读借用型纯 POD 快照 `RenderSceneView`；`Impl` 持有管线无关的 `GpuResourceCache` 与有界帧工作区（排序队列、单帧合并上传的对齐 `DynamicUniformBuffer`、有界分段 `Debug` 缓冲）；内部无 RTTI 策略接口按 `PipelineType` 分发至 `ForwardPipeline`。
  - 优点：严守 `ADR-0004` 快照流与 `Scope.md` 约束；`Group 0` 纯 UBO 零帧重建；逐绘制仅移动偏移零覆写；6 个内置 GLSL 文件覆盖全特性。
  - 缺点：调用方每帧组装扁平数组视图；单帧展开绘制数、光源与调试顶点数受配置上限约束（超限确定性截断计数）。
- **方案 B：保留式渲染对象镜像（Retained `RenderWorld` / `RenderProxy`）**
  - 做法：暴露持久 `CreateRenderProxy` / `UpdateRenderProxyTransform` API，内部维护平行可变渲染对象池。
  - 优点：纯静态场景省去每帧组装扁平数组的轻量拷贝。
  - 缺点：迫使 `Runtime` 维护双向句柄同步表易致悬空镜像；偏离 `ADR-0004` 快照流；多线程化需复杂同步。
- **方案 C：轻量声明式 Render Graph（FrameGraph）驱动管线**
  - 做法：先行实现通用 Pass DAG 编译器与虚拟瞬态资源池驱动各阶段。
  - 优点：阶段 4 多 Pass G-Buffer/阴影/后处理与 Vulkan/DX12 Barrier 扩展上限高。
  - 缺点：**直接违反 `Scope.md` §3**（`Render Graph` 属 1.0 之后候选方向，1.0 不得提前实现）；1.0 单目标附件无 Barrier，纯属空转复杂度。

## 5. 方案对比

| 维度 | 方案 A：扁平快照 + 集中 GPU 缓存 + 策略管线 | 方案 B：保留式渲染代理镜像 | 方案 C：声明式 Render Graph 管线 |
|---|---|---|---|
| 性能 | **优**：连续排序、单次合并 UBO + 动态偏移、零 `BindGroup` 帧抖动 | 优（静态省拷贝），代理同步有散列开销 | 中：每帧额外承担 Pass 图构建与编译开销 |
| 开发与维护成本 | **低**：3 套内置 Shader、无跨模块双向状态表、零 RTTI | 中～高：双世界镜像同步易产生生命周期缺陷 | 高：无中间 Pass 收益下先建图编译器与虚拟资源池 |
| 与现有架构兼容性 | **极高**：严守 `ADR-0004` 快照流与 `RHI`/`Resource`/`Debug` 契约 | 低：偏离 `ADR-0004` 帧提取快照设计 | 低：触碰 `Scope.md` §3 不提前实现 `Render Graph` 红线 |
| 后续扩展影响 | **好**：`GpuResourceCache` 与 `RenderSceneView` 直接复用于 `DeferredPipeline` 及渲染线程双缓冲 | 中：多线程化需重写代理同步机制 | 好（多 Pass），但在 1.0 属过度超前投资 |

## 6. 推荐方案

- **推荐**：**方案 A**。理由：零越界 `Scope.md`，完整闭合 `ADR-0004`～`ADR-0010` 契约，并为 `DeferredPipeline`、多线程双缓冲快照及多帧 N 缓冲环预留零 API 破坏演进路径。
- **风险及应对**：
  1. **延迟 `CommandList` 缓冲覆写与容量溢出**：`PerDraw` 动态 UBO（上限 `maxExpandedDrawsPerFrame`）与 `Debug` 顶点缓冲（上限 `maxDebugLineVerticesPerFrame`）均在 `Submit` 前单次写入不重叠区间；超限确定性截断、累加统计并单帧告警一次。
  2. **2D 纹理与 Cubemap 行序相反**：2D 贴图按 `uvFlipY` 着色器翻 V；Cubemap 6 面在 `uvOriginBottomLeft == true` 时 CPU 预翻转上传，以 6 朝向读回单测锁定。
  3. **多目标格式切换与 PSO 上限**：PSO 按 `(program, cull, frontFace, blendDepthMode, clipDepthMode, colorFormat, depthStencilFormat)` 懒缓存（每格式签名最多 11 个 PSO，`maxCachedPipelines >= 16`，默认 `128`）；溢出跳过该绘制项并记 `skippedDrawItemCount` + `Warning`。

### 6.1 公共头文件布局与错误码定义

位于 `Source/Renderer/Include/MJQ/Renderer/`，**100% 纯 ASCII、自包含、零 STL 成员跨 ABI（零 `C4251`）、全 `noexcept`**，命名空间 `MJQ::Renderer`，共 7 个头文件：`RendererError.h`、`RendererHandles.h`（`MeshHandle`、`MaterialHandle`）、`RendererTypes.h`、`Material.h`、`RenderSceneView.h`、`RenderSystem.h`、`Renderer.h`。

**错误码（`RendererError : std::uint32_t`，`1536..1548`）**：`InvalidArgument = 1536`、`NotInitialized = 1537`、`UnsupportedPipeline = 1538`、`ShaderLoadFailed = 1539`、`ShaderCompileFailed = 1540`、`PipelineCreationFailed = 1541`、`GpuResourceCreationFailed = 1542`、`InvalidHandle = 1543`、`CapacityExceeded = 1544`、`InvalidRenderTarget = 1545`、`SubmitFailed = 1546`、`OutOfMemory = 1547`、`InternalFailure = 1548`。

### 6.2 完整公共 POD 数据结构与 `RenderSystem` 接口契约

```cpp
// RendererTypes.h
inline constexpr std::uint32_t kAllModelNodes = 0xFFFFFFFFU;
inline constexpr std::uint32_t kMaxDirectionalLights = 4U;
inline constexpr std::uint32_t kMaxPunctualLights = 32U;

enum class PipelineType : std::uint8_t { Forward = 0, Deferred = 1 };
enum class ClipDepthPolicy : std::uint8_t { Auto = 0, MinusOneToOne = 1, ZeroToOne = 2, ReversedZeroToOne = 3 };
enum class ToneMapMode : std::uint8_t { Disabled = 0, Reinhard = 1, AcesApprox = 2 };
enum class ShadingModel : std::uint8_t { StandardPbr = 0, Unlit = 1 };

struct RendererConfig
{
    RHI::Device* device = nullptr;                        // 必填，生命周期长于 RenderSystem
    Resource::ResourceManager* resourceManager = nullptr;  // 必填，生命周期长于 RenderSystem
    Debug::DebugContext* debugContext = nullptr;           // 可选
    Core::Logger* logger = nullptr;                        // 可选
    Core::Allocator* allocator = nullptr;                  // 可选（空时回退静态 SystemAllocator）
    PipelineType pipeline = PipelineType::Forward;
    ClipDepthPolicy clipDepthPolicy = ClipDepthPolicy::Auto;
    const char* shaderPathPrefix = "Shaders";              // 非空相对前缀（<=128B，禁 '\'、前导 '/'、':'、'.'/'..' 段）
    std::uint32_t maxProceduralMeshes = 1024U;             // >= 1
    std::uint32_t maxCustomMaterials = 2048U;              // >= 1
    std::uint32_t maxExpandedDrawsPerFrame = 16384U;       // >= 1，按节点展开后的子图元绘制数计
    std::uint32_t maxDebugLineVerticesPerFrame = 262144U;  // >= 2 且为偶数
    std::uint32_t maxCachedPipelines = 128U;               // >= 16
    float maxAnisotropy = 4.0F;                            // 有限且 >= 1.0F
};

struct RendererStats
{
    std::uint32_t drawCallCount = 0U;
    std::uint32_t triangleCount = 0U;
    std::uint32_t debugLineCount = 0U;
    std::uint32_t skippedDrawItemCount = 0U;
    std::uint32_t skippedLightCount = 0U;
    std::uint32_t clippedLightCount = 0U;
    std::uint32_t clippedDebugVertexCount = 0U;
    std::uint32_t drainedResourceEventCount = 0U;
    std::uint32_t pipelineSwitchCount = 0U;
    std::uint32_t materialBindCount = 0U;
    std::uint32_t cachedModelCount = 0U;
    std::uint32_t cachedTexture2DCount = 0U;
    std::uint32_t cachedCubemapCount = 0U;
    std::uint32_t proceduralMeshCount = 0U;
    std::uint32_t customMaterialCount = 0U;
    std::uint32_t cachedPipelineCount = 0U;
    std::uint64_t estimatedGpuBufferBytes = 0U;
    std::uint64_t estimatedGpuTextureBytes = 0U;
};

// Material.h
struct MaterialDesc
{
    ShadingModel shadingModel = ShadingModel::StandardPbr;
    Core::Math::Vec4 baseColorFactor{1.0F, 1.0F, 1.0F, 1.0F};
    float metallicFactor = 1.0F;
    float roughnessFactor = 1.0F;
    Core::Math::Vec3 emissiveFactor{0.0F, 0.0F, 0.0F};
    float normalScale = 1.0F;
    float occlusionStrength = 1.0F;
    float alphaCutoff = 0.5F;
    Resource::AlphaMode alphaMode = Resource::AlphaMode::Opaque;
    bool doubleSided = false;
    Resource::ImageHandle baseColorTexture{};
    Resource::ImageHandle metallicRoughnessTexture{};
    Resource::ImageHandle normalTexture{};
    Resource::ImageHandle occlusionTexture{};
    Resource::ImageHandle emissiveTexture{};
};

struct ProceduralMeshDesc
{
    const Resource::ModelVertex* vertices = nullptr;
    std::uint32_t vertexCount = 0U;
    const std::uint32_t* indices = nullptr;
    std::uint32_t indexCount = 0U; // 须 > 0 且为 3 的倍数，且所有 index < vertexCount
    Core::Math::Aabb localBounds{};
};

// RenderSceneView.h（所有原始指针仅在 RenderFrame 同步调用期只读借用；未来多线程由 Runtime 持双缓冲快照）
enum class RenderCameraProjection : std::uint8_t { Perspective = 0, Orthographic = 1 };
enum class RenderLightType : std::uint32_t { Point = 0U, Spot = 1U };
enum class RenderSkyboxMode : std::uint8_t { None = 0, SolidColor = 1, Cubemap = 2 };

[[nodiscard]] MJQ_ENGINE_API Core::Result<Core::Math::Mat4>
MakeViewMatrixFromWorld(const Core::Math::Mat4& cameraWorldMatrix) noexcept;

struct RenderTargetDesc
{
    RHI::SwapChainHandle swapChain{};          // 与 colorTexture 严格二选一
    RHI::TextureHandle colorTexture{};         // 离屏颜色纹理（@pre width/height/format 与纹理创建描述一致）
    RHI::TextureHandle depthStencilTexture{};  // 离屏可选深度纹理（有效性与 depthStencilFormat != Undefined 一致）
    std::uint32_t width = 0U;                  // swapChain 下 0 宽高视为最小化安全空操作；离屏 0 宽高返回 InvalidRenderTarget
    std::uint32_t height = 0U;
    RHI::Format colorFormat = RHI::Format::RGBA8Unorm;
    RHI::Format depthStencilFormat = RHI::Format::Depth24PlusStencil8;
};

struct RenderCameraView
{
    Core::Math::Mat4 viewMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 position{0.0F, 0.0F, 0.0F};
    RenderCameraProjection projection = RenderCameraProjection::Perspective;
    float verticalFovRadians = Core::Math::Radians(60.0F);
    float orthoHalfHeight = 5.0F;
    float aspectRatio = 0.0F;                  // <= 0 时自动取 target.width / target.height
    float nearPlane = 0.1F;
    float farPlane = 1000.0F;
    Core::Math::Vec4 clearColor{0.1F, 0.1F, 0.1F, 1.0F};
};

struct RenderDrawItem
{
    Resource::ModelHandle model{};             // 与 mesh 严格二选一
    MeshHandle mesh{};
    std::uint32_t nodeIndex = kAllModelNodes;  // 仅 model 有效时生效：kAllModelNodes 展开全节点，否则绘制单节点
    MaterialHandle materialOverride{};         // 有效时覆盖模型自带材质；无效时用图元材质或默认白 PBR 材质
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec4 tintColor{1.0F, 1.0F, 1.0F, 1.0F};
    bool worldNegativeScale = false;
};

struct RenderDirectionalLight
{
    Core::Math::Vec3 direction{0.0F, -1.0F, 0.0F}; // 光线照射方向（着色取 L = -normalize(direction)）
    float intensity = 1.0F;
    Core::Math::Vec3 color{1.0F, 1.0F, 1.0F};
    float reserved = 0.0F;
};

struct RenderPunctualLight
{
    RenderLightType type = RenderLightType::Point;
    Core::Math::Vec3 position{0.0F, 0.0F, 0.0F};
    Core::Math::Vec3 direction{0.0F, 0.0F, 1.0F};
    float range = 10.0F;
    Core::Math::Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    float innerConeAngleRadians = Core::Math::Radians(15.0F);
    float outerConeAngleRadians = Core::Math::Radians(30.0F);
};

struct RenderEnvironmentView
{
    RenderSkyboxMode skyboxMode = RenderSkyboxMode::SolidColor;
    Core::Math::Vec4 solidBackgroundColor{0.1F, 0.1F, 0.1F, 1.0F};
    Resource::ImageHandle skyboxFaces[6]{};    // +X, -X, +Y, -Y, +Z, -Z
    Core::Math::Vec3 ambientColor{1.0F, 1.0F, 1.0F};
    float ambientIntensity = 0.1F;
    float skyboxExposure = 1.0F; // 1:1 对应 Scene::SceneEnvironment::skyboxExposure
    float exposure = 1.0F;       // 全局场景曝光倍率（Runtime 默认 1.0F）
    ToneMapMode toneMapMode = ToneMapMode::AcesApprox;
};

struct RenderSceneView
{
    RenderTargetDesc target{};
    RenderCameraView camera{};
    const RenderDrawItem* drawItems = nullptr;
    std::size_t drawItemCount = 0U;
    const RenderDirectionalLight* directionalLights = nullptr;
    std::size_t directionalLightCount = 0U;
    const RenderPunctualLight* punctualLights = nullptr;
    std::size_t punctualLightCount = 0U;
    RenderEnvironmentView environment{};
    Debug::DebugDrawSnapshot debugDraw{};
};
```

**`RenderSystem` 公共方法（全 `noexcept`，仅含 `Impl* m_impl`）**：`Create(const RendererConfig&)`、默认构造/析构/移动（禁拷贝）、`Shutdown()`、`IsInitialized()`、`GetPipelineType()`、`GetActiveClipDepthMode()`、`CreateMesh`/`DestroyMesh`/`IsMeshValid`、`CreateMaterial`/`UpdateMaterial`/`GetMaterial`/`DestroyMaterial`/`IsMaterialValid`、`ProcessResourceEvents()`、`RenderFrame(const RenderSceneView&)`（帧初自动消费 `DrainEvents`，录制并 `Device::Submit`，不调 `Present`）、`GetStats()`。

**校验与语义细则**：
- **1.0 目标格式白名单（N02）**：`colorFormat` 仅支持 **`RGBA8Srgb`、`RGBA8Unorm`、`BGRA8Unorm`、`RGBA16Float`、`RGBA32Float`** 5 种全通道可渲染颜色格式；`depthStencilFormat` 仅支持 `Undefined`（仅限无深度纹理的离屏目标）、`Depth16Unorm`、`Depth24Plus`、`Depth24PlusStencil8`、`Depth32Float`。其余格式、二选一冲突、离屏零尺寸或深度句柄与格式不一致一律返回 `InvalidRenderTarget`。
- **相机与辅助函数**：`MakeViewMatrixFromWorld` 调用 `TryInverse` 并校验全元素有限且 `|det3(out)| > kEpsilon`（失败返回 `InvalidArgument`）；`RenderFrame` 校验相机参数合法且 `|det3(viewMatrix)| > kEpsilon`（失败返回 `InvalidArgument`），记 `cameraMirrored = (det3(viewMatrix) < 0.0F)`。
- **`tintColor` 与容错跳过**：`effectiveBaseColor = material.baseColorFactor * item.tintColor * baseColorTex`（RGBA 逐分量相乘，不乘 `emissive`）。无效/奇异矩阵绘制项软跳过计 `skippedDrawItemCount`；无效光源软跳过计 `skippedLightCount`（单帧一次 `Warning`），超 `4`/`32` 上限截断计 `clippedLightCount`。

### 6.3 `GpuResourceCache`、`assetRoot` 着色器契约与 `DrainEvents` 闭环

1. **`assetRoot` 与内置着色器加载**：`ResourceManager` 绑定单一 `assetRoot`（开发/单测为仓库根或含 `Shaders/` 的夹具目录，SDK/`ConsumerTest` 为 `<install>/share/MJQEngine`）。`Create()` 先校验 `shaderPathPrefix`（非法返回 `InvalidArgument`），再加载 6 个着色器（缺失返回 `ShaderLoadFailed`，编译失败返回 `ShaderCompileFailed`，失败逆序完整回滚）。
2. **不可变 `BindGroup` 拆组与三向失效清理**：
   - `Group 0`：全局唯一持久 `PerFrameStd140` UBO 绑定组，`Create()` 创建后永不重建，三套管线共享；
   - 天空盒 Cubemap 缓存（8 槽 LRU，固定 `RGBA8Srgb`）：每槽持有 `TexCube` 与 `Skybox` 专属 `Group 1` `BindGroup`；
   - `ProcessResourceEvents()`：收到 `Image` `Unloaded`/`Reloaded` 按槽位同步销毁 2D `[srgb=0,1]` 纹理、含该槽的 Cubemap 缓存槽（及其 `Group 1`）以及关联材质 `BindGroup`（置脏懒重建，缺省回退 1×1 `whiteSrgb`/`whiteLinear`/`flatNormal`）；`Model` 事件销毁 VB/IB 与模型材质 `BindGroup`；内置 `Shader` `Reloaded` 重编译并清空 PSO 缓存（失败保留旧管线并报错日志）。

### 6.4 `ForwardPipeline` 绑定布局、T/B/N 真值表与 4 阶段状态

- **`BindGroup` 布局**：`ForwardPbr` 用 `Group 0`（`slot 0` `PerFrameStd140` `2464B`）+ `Group 1`（`slot 8` `PerMaterialStd140` `64B`，含 `alphaMode`/`alphaCutoff`/`shadingModel`；`slot 9..13` 5 张 PBR 纹理）+ `Group 2`（`slot 16` `DynamicUniformBuffer` `PerDrawStd140` `160B`，对齐步长单次合并 `UpdateBuffer`）；`Skybox` 用 `Group 0` + `Group 1`（`slot 8` `u_SkyboxCube`）；`DebugLine` 仅用 `Group 0`。
- **法线/切线变换与符号真值表**：顶点法线 $N_w = \text{normalize}(\text{mat3}(M_{\text{normal}}) N_{\text{local}})$（逆转置），顶点切线 $T_w = \text{normalize}(\text{mat3}(M_{\text{world}}) T_{\text{local}})$（协变原矩阵）。上传期子图元**全部**顶点 `tangent == (1,0,0,1)` 确定性置 `useDerivativeTangents = true`。记 `geomNeg = item.worldNegativeScale ^ nodeAccumulatedNegativeScale`，`camNeg = cameraMirrored`，`effectiveNeg = camNeg ^ geomNeg`：
  - 光栅 `FrontFace` 恒取 `effectiveNeg ? CounterClockwise : Clockwise`（使 `gl_FrontFacing` 恒对应真实几何正面）；
  - 顶点切线路径（`!useDerivativeTangents` 且 `|T_ortho| > 1e-3`）：$B = \text{cross}(N_g, T) \cdot (w \cdot (\text{geomNeg} ? -1 : +1))$；
  - 偏导回退路径：对 $P_w$ 与 $(u_0, 1 - v_0)$ 求 `dFdx`/`dFdy` 正交化得世界 $(T, B)$（不乘镜像符号，$|d| \le 10^{-8}$ 回退 $N_g$）；
  - 背面修正（`doubleSided && !gl_FrontFacing`）：两路径统一执行 `T = -T; B = -B; N_g = -N_g;`。
- **单 `RenderPass` 4 阶段管线状态（N01、N03）**：
  1. **`BeginRenderPass`**：清除色在 `skyboxMode == SolidColor` 取 `solidBackgroundColor`，其余取 `camera.clearColor`；深度在 `ReversedZeroToOne` 清除为 `0.0F`（比较 `GreaterEqual`），在 `ZeroToOne`/`MinusOneToOne` 清除为 `1.0F`（比较 `LessEqual`）。
  2. **阶段 A（`Opaque` + `Mask` 共用同一 PSO）**：64 位键 `(psoIndex, materialKey, meshKey)` 排序；`cullMode = doubleSided ? Disabled : Back`，`frontFace = effectiveNeg ? CCW : CW`，`depthTest = true, depthWrite = true, blend = false`（`Mask` 在片元内按 `PerMaterialStd140` 丢弃 `alpha < alphaCutoff`）。
  3. **阶段 B（`Skybox`，`Cubemap` 6 面有效）**：空 VAO `Draw(3)`，`cullMode = Disabled, depthTest = hasDepth, depthWrite = false`，输出远平面深度（`0.0` 或 `1.0`）。
  4. **阶段 C（`AlphaMode::Blend`）**：包围盒中心沿相机前向轴从远到近稳定排序；`cullMode = doubleSided ? Disabled : Back, frontFace = effectiveNeg ? CCW : CW, depthTest = true, depthWrite = false, blend = true`（RGB `SrcAlpha/OneMinusSrcAlpha`，A `One/OneMinusSrcAlpha`）。
  5. **阶段 D（`Debug` 双桶线框）**：偶顶点截断至 `maxDebugLineVerticesPerFrame`，两桶写入单缓冲前后不重叠区间并单次 `UpdateBuffer`；先 `depthTest = hasDepth, depthWrite = false, LineList, blend = true` 绘制 `depthTested`，再 `depthTest = false` 绘制 `overlay`。

### 6.5 色彩空间、曝光与色调映射契约

| 数据 / 阶段 | 输入颜色空间 | 曝光与色调映射 | `HardwareSrgb (0)`（`RGBA8Srgb`） | `ManualSrgb (1)`（`RGBA8Unorm` / `BGRA8Unorm`） | `LinearHdr (2)`（`RGBA16Float` / `RGBA32Float`） |
|---|---|---|---|---|---|
| `ClearColor` / `solidBackgroundColor` | 显示参考线性 RGBA | 不乘曝光、不色调映射 | CPU 传线性值，硬件编码 sRGB | **CPU 先做 IEC 61966-2-1 `LinearToSrgb`** | CPU 传线性值，不编码 |
| `StandardPbr` | 线性 RGB（贴图硬件解码 sRGB→线性） | 乘 `exposure` + `toneMapMode` | 片元输出线性值，硬件编码 sRGB | 片元手动 `LinearToSrgb` 输出 | 片元输出线性值 |
| `Skybox`（`Cubemap`） | `RGBA8Srgb` 解码为线性 RGB | 乘 `(skyboxExposure * exposure)` + `toneMapMode` | 片元输出线性值，硬件编码 sRGB | 片元手动 `LinearToSrgb` 输出 | 片元输出线性值 |
| `Unlit` | 显示参考线性 RGBA | 不乘曝光、不色调映射 | 片元输出线性值，硬件编码 sRGB | 片元手动 `LinearToSrgb` 输出 | 片元输出线性值 |
| `DebugLine`（`colorRgba8`） | **8 位 sRGB 显示空间色** | 不乘曝光、不色调映射 | 着色器先 `SrgbToLinear`，硬件重编码还原 | **直通输出**原归一化 sRGB 值 | 着色器先 `SrgbToLinear` |

> **一致性与已知边界（N02）**：对**无混合阶段**（清屏、`Opaque`、`Mask`、`Skybox`、不透明 `DebugLine`），`RGBA8Srgb` 与 `RGBA8Unorm`/`BGRA8Unorm` 读回 8 位像素值一致（容差 ±1 LSB）；对**半透明混合阶段**（`AlphaMode::Blend` 及 `alpha < 255` 的调试线），`HardwareSrgb` 在线性空间混合而 `ManualSrgb` 在编码后 sRGB 数值空间混合，二者存在预期物理差异（属已知硬件特性，不纳入跨格式 ±1 LSB 一致性断言；推荐物理精确混合使用 `RGBA8Srgb`）。

### 6.6 内置着色器清单（`Shaders/`）

共 6 个纯 ASCII GLSL `#version 430 core` 文件：`Shaders/ForwardPbr.vert`、`Shaders/ForwardPbr.frag`、`Shaders/Skybox.vert`、`Shaders/Skybox.frag`、`Shaders/DebugLine.vert`、`Shaders/DebugLine.frag`。

## 7. 实施概要

- **涉及文件**：新增 `Source/Renderer/Include/MJQ/Renderer/*.h`（7 个）、`Source/Renderer/Src/*.{h,cpp}`（5 个）、`Shaders/*.{vert,frag}`（6 个）、`Tests/Renderer/{RendererCpuTests.cpp,RendererGpuTests.cpp}`；更新 `Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/`；获批后转写 `Docs/Decisions/ADR-0011-RendererModule.md`，验收后交付 `Docs/Architecture/Modules/Renderer.md` 并更新 `FeatureCapabilities.md`、`Glossary.md`、`TechDebt.md`（`TD-0002`）、`AGENTS.md`。
- **公共 API 与第三方库**：仅新增 `MJQ::Renderer` 公共头文件，零修改已验收模块 API/ABI；**零新增第三方库**。
- **测试思路**：
  1. **纯 CPU 单测**：错误码、`shaderPathPrefix` 非法段、`Deferred` 拒绝、`Shaders/` 缺失、`MakeViewMatrixFromWorld`、5 种 `colorFormat` 白名单与 `InvalidRenderTarget` 全分支、坏光源跳过/截断、透明稳定排序、`(1,0,0,1)` 哨兵切线识别；
  2. **离屏 GPU 像素读回单测（`GL43` + `GL45`）**：① 无混合全要素在 `RGBA8Srgb` vs `RGBA8Unorm` 下 ±1 LSB 一致性及 `RGBA16Float` 线性值断言；② 2D 贴图四象限 UV 与 6 面双色 Cubemap 6 朝向正立读回；③ **带真实 `TANGENT` 网格（顶点路径）与绕 Y 旋转 45° 无 `TANGENT` 多面体（导数路径）在正/负几何缩放、负缩放相机、`doubleSided` 正背面下的法线贴图受光读回**；④ 方向/点/聚光灯、`Opaque`/`Mask` 共用 PSO 镂空、`Blend` 混合、正/反向深度遮挡、同一 `ImageHandle` 跨 2D 材质与 Skybox 双侧 `Reload`/`Unload` 热同步、`Debug` 双桶遮挡/穿透与超限截断；
  3. **`ConsumerTest`**：以安装树 `<install>/share/MJQEngine` 为 `assetRoot` 验证内置 `Shaders/` 加载与纯 ASCII 头文件导出。

## 8. 交叉评审意见（L 级）

- **评审模型**：Claude Sonnet 5.5（独立会话只读交叉评审，共 2 轮，2026-12-25，第 2 轮结论：**修改后通过**）
- **第 1 轮意见（R01～R10）处理**：**全部 10 项已于 v2 采纳并在第 2 轮确认闭合**——R01（必须修改：`TD-0002` 改为全顶点 `(1,0,0,1)` 确定性哨兵规则 + 45° 旋转无切线多面体读回测试）、R02（必须修改：新增 §6.5 三类目标色彩空间契约、CPU 清屏手动 sRGB 编码、`DebugLine` 解码与跨格式一致性测试）、R03（相机负缩放并入绕序）、R04（`maxExpandedDrawsPerFrame`/`maxDebugLineVerticesPerFrame`/PSO 溢出跳过）、R05（`Group 0` 纯静态 UBO + Skybox 独立 `Group 1` 与三向失效）、R06（`shaderPathPrefix` 校验与 `assetRoot` 安装树契约）、R07（补齐辅助函数签名与校验）、R08（协变切线矩阵与 T/B/N 真值表）、R09/R10（`git ls-remote` 实核对标引擎 Tag 与 `RenderSceneView` 同步借用期声明）。
- **第 2 轮复核意见（N01～N03）处理**：第 2 轮确认无“必须修改”项，结论为`修改后通过`；提出的 3 项非架构补全建议已于 v3 **全部采纳**：
  - **N01（建议修改）**：在 §6.2 完整恢复全部公共 POD 结构体代码块，并在 §6.4 补全清屏色/深度清除比较值与 4 阶段完整光栅/混合状态，消除跨节省略引用；
  - **N02（建议修改）**：明确 1.0 支持的 5 种 `colorFormat` 与深度格式白名单（其余返回 `InvalidRenderTarget`），并在 §6.5 注明 `AlphaMode::Blend` 在 `ManualSrgb` 与 `HardwareSrgb` 下的混合空间已知物理差异；
  - **N03（仅供参考）**：在 §6.4 写明 `Opaque` 与 `Mask` 共用 PSO（经 `PerMaterialStd140` 传 `alphaMode`），并在 §7 补齐真实 `TANGENT` 顶点路径与 `doubleSided` 正背面读回细项。

## 9. 审批结论（负责人）

- **结论**：批准（2026-12-25，通过关卡 2）
- **意见**：批准方案 v3；先转写 `ADR-0011` 并生成实施计划、任务列表与测试计划文档，暂不进入阶段 3 代码实施。
- **授权**：授权转写 `Docs/Decisions/ADR-0011-RendererModule.md`、同步 `AGENTS.md` 索引并生成 `Work/Tasks/RendererModule/*` 计划文档；阶段 3 L2 开发实施待关卡 3 另行确认后启动。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-25 | 初版 | 基于已确认的 REQ-0012 v2 完成现状实查、成熟引擎对标与方案设计 |
| 2 | 2026-12-25 | 全部采纳第 1 轮交叉评审 R01～R10 | 响应第 1 轮独立评审意见并提交复核 |
| 3 | 2026-12-25 | 第 2 轮复核结论为“修改后通过”；吸收 N01～N03 恢复全量自包含 POD 定义、明确 5 种目标颜色格式白名单与半透明混合色彩空间说明，并用 `git ls-remote` 实核对标引擎 Tag | 完成交叉评审闭环并提交负责人关卡 2 审批 |

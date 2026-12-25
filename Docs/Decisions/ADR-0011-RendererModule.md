---
ID: ADR-0011
Title: Renderer 模块设计与前向渲染管线决策
Summary: 确定 MJQEngine Layer 3 Renderer 模块的显式 RenderSystem（Impl*）、扁平只读帧快照 RenderSceneView、管线无关 GpuResourceCache、分频 BindGroup 前向 PBR 管线、确定性哨兵偏导切线（闭环 TD-0002）与三类目标色彩空间契约（纯 C++20 + GLSL 430 core 零第三方库）
ReadWhen: 设计或实现 Renderer 模块、编写内置 GLSL 着色器，以及上层 Runtime/应用层对接 RenderSceneView、程序化网格、标准材质或渲染目标时
Status: Approved
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-25
Related: PROP-0012, REQ-0012, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0007, ADR-0008, ADR-0009, ADR-0010
Supersedes:
SupersededBy:
---

# ADR-0011 Renderer 模块设计与前向渲染管线决策

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）与 `Resource`（`ADR-0009`）、Layer 3 `Scene`（`ADR-0010`）。按 `ADR-0004` 与 `SystemArchitecture.md` 的单向 DAG，Layer 3 `Renderer`（`MJQRenderer` / `MJQ::Renderer`）`PUBLIC` 仅依赖 `Core`、`RHI`、`Resource`、`Debug`，严禁依赖 `Scene`、`Platform` 或 `Runtime`。

`REQ-0012`（版本 2）锁定 1.0 范围：L 级；直接光照 Metallic-Roughness PBR（Cook-Torrance，不含 IBL）+ 常量环境光与片元偏导切线闭环 `TD-0002`；有界 UBO 光源上限（4 盏方向光 + 32 盏点/聚光灯）；内置标准材质（`StandardPbr` + `Unlit`）与参数/纹理覆盖（不开放任意用户自定义 Shader 动态反射）；内置着色器经 `ResourceManager` 按可配置相对前缀（默认 `"Shaders"`）严格加载（缺失直接报错）；支持轻量程序化网格 API 与窗口 `SwapChain` / 离屏 `Texture` 双渲染目标；纯 C++20 + GLSL 430 core 零新增第三方库；主 Pass 线性光照 + 轻量色调映射直写目标帧缓冲。

## 2. 要解决的问题

1. 在严守单向 DAG、零 `C4251` 与零 STL 成员跨 ABI、E1 无异常/RTTI 及全 `noexcept` 约束下，冻结 `MJQ::Renderer` 公共 API、管线无关帧快照 `RenderSceneView` 及可切换管线扩展边界。
2. 对齐下游 `RHI` 真实约束：PSO 与 `RenderPass` 附件格式强校验、不可变 `BindGroup`、`UpdateBuffer` 立即写入与延迟 `CommandList` 回放时序、`UpdateTexture` 对 `Tex2D`/`TexCube` 统一翻行及 `RGBA8Srgb` 专属 `GL_FRAMEBUFFER_SRGB` 开关。
3. 无漏判闭环 `TD-0002`（无 `TANGENT` 的 glTF 网格恒填 `(1,0,0,1)` 哨兵），并统一正/负缩放（含相机负缩放）与双面材质的法线/切线/绕序及三类目标色彩空间编码。

## 3. 候选方案

详细对比与成熟引擎对标（Google Filament `v1.54.5`、Godot `4.3-stable`、DiligentFX `v2.5.6`）见 [PROP-0012](../../Work/Proposals/PROP-0012-RendererModule.md)：

- **方案 A（采用）**：扁平只读借用快照 `RenderSceneView` + 管线无关 `GpuResourceCache` + 无 RTTI 策略管线 `ForwardPipeline` + 分频 `BindGroup` 与单次合并上传的对齐 `DynamicUniformBuffer`。
- **方案 B**：保留式渲染对象镜像（Retained `RenderWorld` / `RenderProxy`）。
- **方案 C**：轻量声明式 Render Graph（FrameGraph）驱动管线。

## 4. 方案对比

| 维度 | 方案 A（采用） | 方案 B（保留式代理镜像） | 方案 C（声明式 Render Graph） |
|---|---|---|---|
| 性能 | 优（连续排序、单次合并 UBO + 动态偏移、零 `BindGroup` 帧抖动） | 优（静态省拷贝），代理同步有散列开销 | 中（每帧额外承担 Pass 图构建与编译开销） |
| 开发与维护成本 | 低（6 个内置 GLSL 文件、无双向状态同步表、零 RTTI） | 中～高（双世界镜像易致生命周期缺陷） | 高（无中间 Pass 收益下先建图编译器与虚拟资源池） |
| 架构与范围合规性 | 极高（严守 `ADR-0004` 快照流与 `Scope.md` 边界） | 低（偏离 `ADR-0004` 帧快照设计） | 低（违反 `Scope.md` §3 不提前实现 `Render Graph` 约束） |
| 后续扩展性 | 好（`GpuResourceCache` 与 `RenderSceneView` 直接复用于 `DeferredPipeline` 及双缓冲渲染线程） | 中（多线程化需重写同步机制） | 好（多 Pass），但在 1.0 属过度超前投资 |

## 5. 决策

- **采用**：**方案 A**（显式 `MJQ::Renderer::RenderSystem` + 扁平快照 `RenderSceneView` + 集中式 `GpuResourceCache` + 无 RTTI `ForwardPipeline`）。
- **核心架构与契约**：
  1. **公共头文件布局（7 个纯 ASCII、自包含、零 STL 成员头）**：`RendererError.h`（`1536..1548`，映射 `Core::ErrorCode::RendererBase`，零修改 `Source/Core/`）、`RendererHandles.h`（64 位世代句柄 `MeshHandle`、`MaterialHandle`）、`RendererTypes.h`（`PipelineType`、`ClipDepthPolicy`、`ToneMapMode`、`ShadingModel`、`kAllModelNodes=0xFFFFFFFF`、`kMaxDirectionalLights=4`、`kMaxPunctualLights=32`、`RendererConfig`、`RendererStats`）、`Material.h`（`MaterialDesc`、`ProceduralMeshDesc`）、`RenderSceneView.h`（`RenderTargetDesc`、`RenderCameraProjection`、`RenderCameraView`、`RenderDrawItem`、`RenderLightType`、`RenderDirectionalLight`、`RenderPunctualLight`、`RenderSkyboxMode`、`RenderEnvironmentView`、`RenderSceneView`、`MakeViewMatrixFromWorld`）、`RenderSystem.h`（主类 `RenderSystem`，仅含 `Impl* m_impl`，避免与 `MJQ::Renderer` 同名歧义）、`Renderer.h`（聚合头）。
  2. **目标白名单与帧输入校验**：
     - `RenderTargetDesc` 严格二选一（`swapChain` 或离屏 `colorTexture`）；1.0 `colorFormat` 白名单锁定 **`RGBA8Srgb`、`RGBA8Unorm`、`BGRA8Unorm`、`RGBA16Float`、`RGBA32Float`** 5 种，`depthStencilFormat` 白名单锁定 `Undefined`（仅无深度离屏目标）、`Depth16Unorm`、`Depth24Plus`、`Depth24PlusStencil8`、`Depth32Float`；`swapChain` 下 `{0, 0}` 尺寸消费事件后安全空操作返回 `Ok`，离屏零尺寸或格式越界返回 `InvalidRenderTarget`。
     - `RenderSceneView` 内部原始指针仅在 `RenderFrame` 同步调用期只读借用；`RenderFrame` 仅录制并 `Device::Submit`，不调用 `Present`。
     - 相机参数或 `|det3(viewMatrix)| <= kEpsilon` 非法整帧返回 `InvalidArgument`；单个坏绘制项（含奇异零缩放矩阵）与单个坏光源采用软跳过（分别累加 `skippedDrawItemCount`、`skippedLightCount` 并单帧告警一次）；展开子图元超 `maxExpandedDrawsPerFrame`、光源超 `4`/`32`、调试顶点超 `maxDebugLineVerticesPerFrame` 均确定性截断并计数。
  3. **`assetRoot` 着色器加载、不可变 `BindGroup` 拆组与 `DrainEvents` 同步**：
     - `Create()` 严格校验 `shaderPathPrefix`（相对前缀，`<=128B`，禁 `\`、前导 `/`、`:`、`.`/`..` 段，违规返回 `InvalidArgument`），经 `ResourceManager::LoadShader` 加载 `Shaders/{ForwardPbr,Skybox,DebugLine}.{vert,frag}` 共 6 个文件（缺失返回 `ShaderLoadFailed`，编译失败返回 `ShaderCompileFailed`，失败逆序完整回滚）。
     - `Group 0` 为全局唯一持久 `PerFrameStd140`（`2464B`）UBO `BindGroup`（`Create()` 创建后永不重建，三套管线共用）；`ForwardPbr` 另用 `Group 1`（`PerMaterialStd140` `64B` + 5 张 PBR 纹理，缺省绑定 1×1 `whiteSrgb`/`whiteLinear`/`flatNormal`）与 `Group 2`（对齐步长 `DynamicUniformBuffer` `PerDrawStd140` `160B`，单帧合并 1 次 `UpdateBuffer`）；`Skybox` 另用 `Group 1`（随 8 槽 LRU `RGBA8Srgb` Cubemap 缓存槽绑定与销毁）。
     - `ProcessResourceEvents()` 循环消费 `DrainEvents`：`Image` 事件按槽位同步销毁 2D `[srgb=0,1]` 纹理、含该槽的 Cubemap 缓存槽及其 `Group 1`、置脏关联材质 `BindGroup`；`Model` 事件销毁 VB/IB 与模型材质 `BindGroup`；内置 `Shader` `Reloaded` 重编译并清空按附件签名懒缓存的 PSO 池（新源码编译失败保留旧管线并记错误日志）。外部传入资产句柄不额外 `AddRef`。
  4. **UV/Cubemap 行序、确定性 `TD-0002` 切线与绕序/TBN 真值契约**：
     - 2D 纹理在着色器按 `uvFlipY = caps.uvOriginBottomLeft ? 1 : 0` 采样 `v' = 1 - v`；Cubemap 6 面在 `uvOriginBottomLeft == true` 时于 CPU 暂存区预翻转后上传。
     - 顶点法线乘逆转置 `(mat3(world))^{-T}`，顶点切线乘协变原矩阵 `mat3(world)`；上传期凡子图元**全部**顶点 `tangent` 逐分量精确等于 `(1, 0, 0, 1)` 确定性置 `useDerivativeTangents = true`。
     - 记 `geomNeg = item.worldNegativeScale ^ nodeAccumulatedNegativeScale`，`camNeg = (det3(viewMatrix) < 0)`，光栅 `FrontFace` 恒取 `(camNeg ^ geomNeg) ? CounterClockwise : Clockwise`；顶点路径副切线乘 `w * (geomNeg ? -1 : +1)`，偏导路径基于 `(u_0, 1 - v_0)` 直接求世界偏导且不乘镜像符号；双面背面（`!gl_FrontFacing`）两路径统一将 `(T, B, N_g)` 取反。
  5. **4 阶段录制与三类目标色彩空间契约**：
     - 单 `RenderPass` 依次录制：① `Opaque` + `Mask`（共用 PSO，64 位键合批排序）→ ② `Skybox`（空 VAO `Draw(3)` 输出远平面深度 `0.0`/`1.0`，`depthWrite=false`）→ ③ `Blend`（包围盒中心从远到近稳定排序，`depthWrite=false`）→ ④ `Debug` 双桶线框（写入单缓冲前后不重叠区间单次 `UpdateBuffer`，先 `depthTested` 后 `overlay`）。
     - 目标分为 `HardwareSrgb`（`RGBA8Srgb`）、`ManualSrgb`（`RGBA8Unorm`/`BGRA8Unorm`，CPU 清屏色与片元输出均执行 IEC 61966-2-1 `LinearToSrgb`，`DebugLine` 直通 sRGB 字节）与 `LinearHdr`（`RGBA16Float`/`RGBA32Float`，直出线性值）；`ClearColor`、`Unlit`、`DebugLine` 不乘曝光不经色调映射，`StandardPbr` 乘 `exposure`，`Skybox` 乘 `skyboxExposure * exposure`。

## 6. 后果

- **带来的约束**：
  - 严禁在 `Source/Renderer/Include/**` 引入任何 STL 数据成员、平台头、OpenGL 头或 `Scene`/`Platform` 依赖；零修改已验收下层/同层模块公共 API。
  - 同一 `Device::Submit` 前严禁覆写 `DynamicUniformBuffer` 或 `Debug` 顶点缓冲中已录制引用的偏移区间。
  - 应用与测试必须保证 `ResourceManager` 的 `assetRoot` 下可达 `<shaderPathPrefix>/` 内置着色器（安装树位于 `share/MJQEngine/Shaders`）。
- **风险**：
  - `ManualSrgb`（如 `RGBA8Unorm` 交换链）下 `AlphaMode::Blend` 在编码后 sRGB 空间混合，与 `RGBA8Srgb` 硬件线性混合存在已知物理差异（已在契约中明确标注，推荐高精度混合使用 `RGBA8Srgb`）；
  - 1.0 单线程单缓冲每帧 `UpdateBuffer` 在部分驱动下可能触发隐式同步。
- **以后可能需要重新评估的条件**：
  - 引入延迟渲染管线、阴影贴图、IBL 或后处理链时扩展 `RenderPipeline` 实现与多 Pass 中间目标管理；
  - 引入独立渲染线程或 Vulkan/DX12 多帧并发时，在 `Runtime` 层启用双缓冲 `RenderSceneView` 快照并在 `RenderSystem::Impl` 内将每帧动态缓冲扩为 N 帧环。

## 7. 交叉评审意见摘要

`PROP-0012` 经异源独立模型 **Claude Sonnet 5.5** 执行 **2 轮**只读交叉评审：

- **第 1 轮（v1 → v2）**：核实确认 `RenderTargetDesc` 签名设计、2D/Cubemap 翻转推导、`4×8` 槽位与动态偏移契约正确；提出 2 项必须修改（R01 `TD-0002` 首三角形启发式在 45° 旋转多面体上漏判 → 改为全顶点 `(1,0,0,1)` 确定性哨兵规则；R02 补全三类目标色彩空间、CPU 清屏手动 sRGB 编码、`DebugLine` 解码与曝光边界）及 R03～R10（负缩放相机绕序、展开图元/Debug 容量上限、`Group 0` 纯静态 UBO 拆组、`assetRoot`/`shaderPathPrefix` 契约、协变切线真值表等），10 项全部采纳。
- **第 2 轮（v2 → v3）**：确认 R01～R10 全部闭合，0 项必须修改，结论为 **`修改后通过`**；附带 N01～N03（恢复全量自包含 POD 定义与 4 阶段状态、明确 5 种 `colorFormat` 白名单与 `Blend` 混合空间差异、`Opaque`/`Mask` 共用 PSO 说明）已全部合入 v3 及本 ADR。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-25
- **取代的 ADR**：无

---
Title: Renderer 模块 测试计划
Summary: REQ-0012 Renderer 模块的纯 CPU 契约测试、GL43/GL45 离屏像素读回测试、ConsumerTest 与自动门禁通过标准
ReadWhen: 编写或执行 Renderer 模块的测试时
Status: Draft
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-25
Related: REQ-0012, PROP-0012, ADR-0011
---

# Renderer 模块 测试计划

## 1. 测试范围

对应 `REQ-0012` v2 验收标准 3～7 与 `ADR-0011` §5 全部契约，覆盖无 GPU 依赖的 CPU 参数/状态/排序/切线识别逻辑、`RHI::DeviceDesc{.headless = true}` 下 `OpenGLVersion::GL43` 与 `GL45` 双路径离屏像素读回断言、安装端 `ConsumerTest` 与全量工程门禁。

## 2. 自动化测试（AI 独立完成）

| 用例组 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| `RendererErrorAndConfig` | CPU 单元 | `RendererError` 码值（`1536..1548`）与字符串映射；空依赖指针、零容量、奇数 `maxDebugLineVerticesPerFrame`、`maxCachedPipelines < 16`、`shaderPathPrefix` 非法段（空串、`..`、盘符、反斜杠、超长）返回 `InvalidArgument`；`PipelineType::Deferred` 返回 `UnsupportedPipeline` | AC3, AC4, AC6 |
| `BuiltinShaderStrictLoad` | 集成 | 空目录/缺失任一 `.vert`/`.frag` 返回 `ShaderLoadFailed` 且零资源泄漏（自定义计数分配器验证）；损坏 GLSL 文件返回 `ShaderCompileFailed` | AC3, AC6 |
| `ViewValidationAndSorting` | CPU/GPU | `MakeViewMatrixFromWorld` 正常与奇异矩阵拒绝；`RenderTargetDesc` 5 种 `colorFormat` 白名单、二选一冲突、离屏零尺寸与深度格式失配返回 `InvalidRenderTarget`；`SwapChain` `{0,0}` 最小化消费事件后空操作返回 `Ok`；坏绘制项/坏光源软跳过计数；透明图元从远到近确定性稳定排序；全顶点 `(1,0,0,1)` 哨兵切线确定性识别 | AC6 |
| `ColorSpaceEquivalence` | GPU 读回（`GL43`+`GL45`） | 同一无混合场景（清屏、PBR、Unlit、Skybox、不透明 DebugLine）分别渲染至 `RGBA8Srgb`（`HardwareSrgb`）与 `RGBA8Unorm`/`BGRA8Unorm`（`ManualSrgb`），`ReadbackTexture` 逐像素断言相差 `<= 1` LSB；`RGBA16Float` + `ToneMapMode::Disabled` 验证未压缩 HDR 线性辐射度 | AC6 |
| `TextureUvAndSkyboxCube` | GPU 读回（`GL43`+`GL45`） | 四象限不同色 2D 纹理贴图方位正确（零上下颠倒）；6 面不同色及上下双色 `TexCube` 天空盒沿 `±X/±Y/±Z` 6 个相机朝向渲染读回，断言方位与上下正立关系全部正确，且 `skyboxExposure` 生效、前景几何不被天空盒遮挡 | AC6 |
| `DepthModesAndAlpha` | GPU 读回（`GL43`+`GL45`） | `GL43`（`MinusOneToOne`）与 `GL45`（`ReversedZeroToOne`）下前后网格遮挡一致；`Opaque` 与 `AlphaMode::Mask` 共用 PSO 镂空丢弃正确；`AlphaMode::Blend` 前后双层半透明按距离自动排序混合正确 | AC6 |
| `PbrLightsAndTbnMatrix` | GPU 读回（`GL43`+`GL45`） | 方向光、点光距离衰减、聚光灯内外锥角、金属度/粗糙度/AO/自发光/`tintColor` 响应；**有真实 `TANGENT` 网格（顶点路径）与绕 Y 轴旋转 45° 的无 `TANGENT` 多面体（`TD-0002` 偏导路径）** 在正/负几何缩放、负缩放相机、`doubleSided` 正背面下的法线贴图受光偏移全部正确 | AC6 |
| `ResourceEventsAndHandles` | GPU 读回 | 程序化 `CreateMesh`/`CreateMaterial`/`UpdateMaterial`/`Destroy*` 与悬空句柄跳过；**同一 `ImageHandle` 同时绑定 2D 材质与 Skybox 面时 `ReloadImage` / `UnloadImage` 触发 `DrainEvents` 双侧同步更新与 1×1 占位回退**；`Model` 与内置 `Shader` `Reload` 热同步 | AC6 |
| `DebugLinesDualBucket` | GPU 读回 | 对接 `DebugContext::ExtractDrawSnapshot()`：`depthTested` 线段被前景网格正确遮挡，而 `overlay` 线段穿透前景显示；超 `maxDebugLineVerticesPerFrame` 偶顶点确定性截断计数且零缓冲覆写 | AC6 |
| `ConsumerTestAndGates` | 端到端与门禁 | 安装后 `Tests/ConsumerTest` 以 `<install>/share/MJQEngine` 为 `assetRoot` 初始化 `ResourceManager` + `RenderSystem` 加载全部 6 个已安装着色器；静动态 6 构型 `ctest`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全通过 | AC4, AC5, AC6 |

## 3. 自动化辅助测试（AI 执行并分析）

在具备 OpenGL 4.3+ 的本地环境下，可将离屏读回的综合验收场景（天空盒 + glTF/程序化 PBR 几何 + 多光源 + Debug 坐标轴/包围盒）导出 PNG 截图存入 `Work/Deliveries/RendererModule/Screenshots/` 供人工复查，同时检查 `Core::Logger` 零未预期错误日志。无 OpenGL 4.3+ 上下文环境时 GPU 用例必须显式识别并如实报告，严禁伪造通过。

## 4. 人工测试（负责人）

交付时附 `Work/Deliveries/RendererModule/ManualTestGuide.md`，供负责人核查真实显卡驱动下的天空盒、PBR 高光/法线凹凸、半透明及 Debug 线框渲染视觉表现。

## 5. 性能测试

在单测中验证稳定帧重复 `RenderFrame` 无单调内存增长（自定义计数 `Core::Allocator` 断言稳定帧零新增堆分配），并通过 `RendererStats` 断言 64 位排序键合批有效收敛 `pipelineSwitchCount` 与 `materialBindCount`。

## 6. 测试环境

Windows 11、Visual Studio 2022（MSVC 14.44）、Ninja Multi-Config、支持 OpenGL 4.3/4.5+ 的本机 GPU 驱动、Catch2 v3.16.1、`.venv` Python 及 `clang-format`/`clang-tidy` 23.1.4。

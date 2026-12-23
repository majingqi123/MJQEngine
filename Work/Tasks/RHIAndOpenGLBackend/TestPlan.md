---
Title: RHI 抽象层与 OpenGL 后端 测试计划
Summary: 定义 REQ-0008 的无头确定性单测、GL43/GL45 双档位硬件 GPU 集成测试、ConsumerTest 及自动门禁通过标准
ReadWhen: 编写或执行 REQ-0008 测试时
Status: Completed
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0008, PROP-0008, ADR-0007, ImplementationPlan.md
---

# RHI 抽象层与 OpenGL 后端 测试计划

## 1. 测试范围

覆盖 `REQ-0008` v2 第 4 节全部 8 条验收标准，按运行环境划分为：
1. **无头确定性单元测试（CI 与本地 100% 必跑，零 GPU 依赖）**；
2. **OpenGL 4.3（默认）与 OpenGL 4.5+（可选）双档位 GPU 集成测试（本地 RTX 3050 要求 0 跳过；托管无 GPU CI 按严格错误码白名单跳过）**；
3. **静态/动态 SDK 安装与 `ConsumerTest` + 导出表/头文件纯净度自动检查**；
4. **工程代码与文档自动门禁**（`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check`、`CheckEnvironment.py`）。

## 2. 自动化测试（AI 独立完成）

| 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| `RHI.HandlesAndTypes` | 单元（无头） | 9 类 64 位句柄 Pack/Index/Generation、`GetFormatInfo`、枚举与结构体 POD/无 STL 静态断言 | 验收 5, 7 |
| `RHI.CommandListEncoding` | 单元（无头） | `Begin`/`End`/`Reset` 复用、录制命令计数、粘性错误状态机（未 `Begin`/Pass 外 `Draw`/缺管线均返回 `CommandListInvalidState`） | 验收 4, 7 |
| `RHI.BackendValidation` | 单元（无头） | `IsBackendSupported`、`BackendType::Vulkan`/`DirectX12` 返回 `BackendUnavailable` | 验收 7 |
| `RHI.DeviceLifecycleAndWGL` | 集成（GPU） | `GENERATE(GL43, GL45)`：离屏与隐藏窗口创建、重复 `Device` 创建销毁（窗口类注销）、`GL43` `usesDirectStateAccess == false`、`GL45` `true` | 验收 4, 7 |
| `RHI.SwapChainAndVsync` | 集成（GPU） | 非 headless `Device` 上 `Platform::Window` 隐藏窗口 `CreateSwapChain`、headless `Device` 拒绝 `CreateSwapChain`、同 `HWND` 重复创建报错、不兼容格式报错、`Resize({0,0})` 跳过后安全 `BeginRenderPass`/`Present`、`SetSwapChainVsync` | 验收 4, 7 |
| `RHI.ResourcesAndShaders` | 集成（GPU） | `Buffer`、`Texture2D`、`TextureCube`（6 面上传与 `ReadbackTexture` top-down 验证）、`Sampler`、`Shader`（`GlslSource` 编译成功、错误源码返回 `ShaderCompileFailed`、非 `GlslSource` 返回 `UnsupportedFormat`） | 验收 7 |
| `RHI.SubmitPreValidation` | 集成（GPU） | `Submit` 整体预校验：两 `Device` 同时存活时跨设备句柄返回 `InvalidHandle` 且源资源仍可用、附件签名不匹配返回 `IncompatiblePipeline`、未重置 `Fence` 拒绝；校验失败后零 GL 副作用 | 验收 4, 7 |
| `RHI.RenderPassAndReadback` | 集成（GPU） | `GENERATE(GL43, GL45)`：离屏渲染三角形（`CW` 绕序）与 `LineList`/`PolygonMode::Line`、`ReadbackTexture` RGBA 像素断言、`GL43` 与 `GL45` 输出像素一致、`TextureCube` 采样方向断言、`GL_KHR_debug` 零错误 | 验收 7 |
| `RHI.ClipDepthModes` | 集成（GPU） | `MinusOneToOne` 深度遮挡；按 `supportsZeroToOneClipDepth` 条件分支验证 `ReversedZeroToOne` 深度遮挡或 `UnsupportedClipDepthMode` | 验收 7 |
| `RHI.FenceStatusAndReset` | 集成（GPU） | `GetFenceStatus` 观察到完成后回写已触发；未 `ResetFence` 不得再次 `Submit`；`ResetFence` 对未触发/在飞 `Fence` 为空操作（`Submit` 后立即 `ResetFence`，再以 `WaitForFence` 确认同步对象仍可完成） | 验收 4, 7 |
| `RHI.DrawIndexedMrtAndBindings` | 集成（GPU） | `DrawIndexed` 像素读回、MRT 分附件 `Load`/`Clear`、缺 BindGroup 的 `Draw`/`DrawIndexed` 预校验拒绝 | 验收 7 |
| `RHI.MipmapsDynamicOffsetsAndSrgb` | 集成（GPU） | `GenerateMipmaps` 后 mip1 读回、`DynamicUniformBuffer` 动态偏移、离屏 `RGBA8Srgb` 目标像素 | 验收 7 |
| `ConsumerTest` + 安装核验 | 端到端 / 脚本 | 静态与动态 `find_package(MJQEngine)` 编译运行（`CommandList` + `IsBackendSupported`）；脚本核验安装树零 `glad`/`KHR` 头文件且 `dumpbin /EXPORTS` 零 `glad*` 符号 | 验收 3, 5, 7 |
| 代码与文档门禁 | 自动检查 | `CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check`、`CheckEnvironment.py` | 验收 5, 6, 7, 8 |

> **GPU 用例跳过白名单**：仅当 `Device::Create` 返回 `RhiError::ContextCreationFailed` 或 `RhiError::UnsupportedVersion` 时允许 `SKIP(...)`；其余任何错误均直接判为测试失败。

## 3. 自动化辅助测试（AI 执行并分析）

- 通过 `ReadbackTexture` 将离屏绘制帧缓冲读回至 CPU 内存，直接执行精确 RGBA 像素值断言（`GL43` vs `GL45` 一致性、`Reversed-Z` 近/远遮挡、Cubemap 6 面采样方向）。

## 4. 人工测试（负责人）

- 1.0 阶段 `RHI` 本身无交互场景；待关卡 4 验收时，负责人可结合真实显示器窗口（可选运行本地测试/示例）抽检不同显卡驱动兼容性，并在交付时按需附注。

## 5. 性能测试

- 1.0 不设硬性 FPS 指标；单测附带验证 `CommandList::Reset()` 复用与 `UpdateTexture`/`ReadbackTexture` 持久化暂存缓冲不产生异常循环开销。

## 6. 测试环境

- **本地验收硬件**：Windows 11 x64、`NVIDIA GeForce RTX 3050`（驱动 `32.0.15.6094`），要求双档位（`GL43` + `GL45`）GPU 测试 **0 跳过**；
- **构建预设**：`windows-msvc`（Static）与 `windows-msvc-shared`（Shared）× `Debug` / `Release` / `RelWithDebInfo`；
- **工具链**：VS 2022 17.14 (`MSVC 14.44`)、CMake ≥ 3.27、`Ninja Multi-Config`、`clang-format==23.1.4`、`clang-tidy==23.1.4`。

---
Title: MJQEngine SDK API 总览与契约导航
Summary: 说明 <MJQ/Engine.h> 聚合入口、方式 A 生命周期、错误处理约定，并导航至 8 个模块权威文档
ReadWhen: 使用 MJQEngine 公共 API 开发应用或检索模块职责与契约时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-31
Related: QuickStart.md, KnownLimitations.md, ../Project/FeatureCapabilities.md, ../Architecture/Modules/Runtime.md
---

# MJQEngine SDK API 总览与契约导航（v1.0.0）

> 1.0 SDK 不引入 Doxygen CLI 生成 HTML，公共头文件内保留完整英文 Doxygen 注释作为唯一 API 签名源。本文档汇总核心接入契约，并导航至 8 份已批准模块文档。

## 1. 唯一聚合头与链接目标

- **CMake 链接目标**：`MJQ::Engine`（唯一官方消费入口，禁止直接链接 `MJQ::Core`～`MJQ::Runtime`）。
- **C++ 聚合头文件**：`#include <MJQ/Engine.h>`（自动引入全部 8 个模块的顶层头文件）。
- **公共 ABI 原则**：
  - 禁用 C++ 异常与 RTTI；公共 API 与回调一律 `noexcept`。
  - 可失败操作统一返回 `MJQ::Core::Result<T>`，调用方必须检查 `HasError()` 后再访问 `Value()`。
  - 跨 DLL 安全类型（如 `Utf8String`、`ByteBuffer`、`Result<T>`）严禁暴露 STL 成员。
  - 仅在 `MJQ::Runtime::Run()` 期间有效的借用指针（如 `EngineConfig::resource.assetRoot`），调用方须保证所指向字符串驻留至 `Run()` 返回之后。

## 2. 方式 A 托管生命周期

应用程序继承 `MJQ::Runtime::Application` 并调用 `MJQ::Runtime::Run(config, app)`：

1. `OnInitialize(EngineContext&)`：创建场景环境、相机、实体与资源；返回 `Result<void>`。
2. `OnUpdate(EngineContext&, float deltaSeconds)`：读取输入（`context.GetInput()`）、更新场景或提交调试绘制（`context.GetDebugContext()`）；调用 `context.RequestExit(code)` 请求退出。
3. `OnShutdown(EngineContext&)`：清理应用自身状态。

最小可运行示例见 SDK 内的 `templates/SkyboxTemplate/UserApp.cpp`（固定引导入口见 `Main.cpp`，仓库对应 `Templates/SkyboxTemplate/`）。

## 3. 模块文档导航

| 层级 | 模块 | 文档 | 主要职责 |
|---|---|---|---|
| Layer 0 | `Core` | [Core.md](../Architecture/Modules/Core.md) | 数学库（左手列主序）、`Result`/`Error`、日志、内存分配器、世代句柄、`BuildInfo` |
| Layer 1 | `Platform` | [Platform.md](../Architecture/Modules/Platform.md) | GLFW 窗口、121 项 `KeyCode` 输入、单调时钟、无异常 UTF-8 文件系统（含 `GetExecutableDirectory()`） |
| Layer 1 | `RHI` | [RHI.md](../Architecture/Modules/RHI.md) | 现代显式图形抽象（`Device`、`CommandList`、`RenderPass`、`SwapChain`）与 OpenGL 4.3/4.5+ 后端 |
| Layer 2 | `Debug` | [Debug.md](../Architecture/Modules/Debug.md) | `DebugContext`、调试线框快照（网格/坐标轴）、性能统计与摘要输出 |
| Layer 2 | `Resource` | [Resource.md](../Architecture/Modules/Resource.md) | 资源加载与句柄缓存（`stb_image` 图片解码、`cgltf` glTF 2.0 模型解码）、失效事件队列 |
| Layer 3 | `Scene` | [Scene.md](../Architecture/Modules/Scene.md) | `SceneWorld`、实体与稀疏集组件、变换层级、相机/光照/天空盒环境配置 |
| Layer 3 | `Renderer` | [Renderer.md](../Architecture/Modules/Renderer.md) | 前向 PBR 管线、天空盒绘制、调试线框消费、`RenderSceneView` 帧快照 |
| Layer 4 | `Runtime` | [Runtime.md](../Architecture/Modules/Runtime.md) | `EngineConfig`、`EngineContext`、`Application`、托管主循环 `Run()` 与 headless 离屏模式 |

当前实际已实现能力与范围边界见 [FeatureCapabilities.md](../Project/FeatureCapabilities.md)。

---
Title: MJQEngine SDK 已知限制与常见问题排查
Summary: 记录 MJQEngine 0.1.0 SDK 的已知限制、范围边界、常见报错排查方法及版本兼容性说明
ReadWhen: 使用 SDK 遇到编译、链接、运行时错误或需要确认当前限制时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: QuickStart.md, ApiOverview.md, ../Project/FeatureCapabilities.md, ../Project/TechDebt.md
---

# MJQEngine SDK 已知限制与常见问题排查（v0.1.0）

## 1. 范围与已知限制

- **无编辑器与 UI 框架**：MJQEngine 为纯运行时引擎，不包含场景编辑器、材质编辑器或调试界面（ImGui）。
- **图形后端**：当前仅支持 **OpenGL 4.3+ Core Profile**（可选 4.5+ DSA 路径），暂未提供 Vulkan 或 DirectX 12 后端。
- **渲染管线与线程**：当前仅实现单线程前向 PBR 管线（`ForwardPipeline`）与天空盒/基础光照；延迟渲染与多线程渲染留待后续阶段。
- **不分发调试符号（`.pdb`）**：本 SDK 归档不包含 `.pdb` 文件。如需步入引擎源码调试，请使用引擎仓库的 `MJQ_EXTERNAL_APP_DIR` 挂载机制。
- **多构型共存限制**：同一 SDK 归档支持 `Debug` 与 `Release` 共存（`Debug` 库带 `d` 后缀）；`Release` 与 `RelWithDebInfo` 均无后缀，**不能**打包进同一归档。
- **已知技术债务**：
  - `TD-0003`：`ResourceManager::DrainEvents` 当前使用自旋锁，未来引入后台异步加载线程时再评估升级。
  - `TD-0004`：既有 `RHI.RenderPassAndReadback` 测试在 8×8 离屏目标中心采样 1px `LineList` 存在失败，将在后续独立 RHI 维护任务中处理。
- **许可证说明**：SDK 根目录 `ThirdPartyNotices.txt` 完整收录了运行时第三方库（`GLFW`、`Glad`、`stb_image`、`cgltf`）许可证；仓库根目录 `LICENSE` 暂未提供，正式对外发布前须由项目负责人补齐。

## 2. 常见问题排查

| 现象 | 原因 | 解决方法 |
|---|---|---|
| 配置时找不到 `MJQEngineConfig.cmake` | 未传入正确的 `-DCMAKE_PREFIX_PATH` | 将 `CMAKE_PREFIX_PATH` 指向解压后的 SDK 根目录（含 `include/`、`lib/`、`share/`） |
| 链接报错运行库不匹配（`LNK2038`） | 消费者使用了 `/MT` 或 `/MTd` | 切换为 `/MD`（Release）或 `/MDd`（Debug），与 SDK 保持一致 |
| 共享模式运行报 `STATUS_DLL_NOT_FOUND`（`-1073741515`） | `MJQEngine[d].dll` 未出现在 `.exe` 同目录或 `PATH` | 复用模板 `CMakeLists.txt` 中的 `POST_BUILD` `$<TARGET_RUNTIME_DLLS:...>` 自动拷贝命令 |
| 运行报 `ShaderLoadFailed` | 工作目录及可执行文件旁均无 `Shaders/` | 确认已执行 `POST_BUILD` 拷贝 `${MJQEngine_SHADERS_DIR}` 至 `.exe` 同目录，且 `assetRoot` 指向包含 `Shaders/` 的目录 |
| 运行报 `ContextCreationFailed` / `UnsupportedVersion` | 当前环境无可用 OpenGL 4.3+ GPU 驱动或远程桌面无硬件上下文 | 在支持 OpenGL 4.3+ 的物理桌面会话或显卡驱动下运行 |

## 3. 版本兼容性

- **当前 SDK 版本**：`0.1.0`（`CMakePackageConfigHelpers` 采用 `SameMajorVersion` 兼容性规则）。
- **平台与工具链**：Windows x64、Visual Studio 2022 17.14（MSVC `14.44`）、CMake ≥ 3.27、C++20（`CXX_EXTENSIONS OFF`）。
- **已验证能力清单**：以 [FeatureCapabilities.md](../Project/FeatureCapabilities.md) 为准。

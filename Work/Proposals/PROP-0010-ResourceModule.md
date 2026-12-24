---
ID: PROP-0010
Version: 2
Title: Resource 模块设计与实现方案
Summary: 设计 MJQEngine Layer 2 Resource 模块：显式 ResourceManager、64 位世代句柄与引用计数缓存、纯 POD 零 STL 不可变视图、槽位合并失效队列、延迟回收、内部可插拔解码器分发层（1.0 接入 stb_image 与 cgltf）
ReadWhen: 审批 PROP-0010 时；实施 REQ-0010 Resource 模块或后续扩展资源格式时
Status: Approved
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Level: L
Related: REQ-0010, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Architecture/Modules/Platform.md, ../../Docs/Architecture/Modules/RHI.md, ../../Docs/Standards/ThirdPartyPolicy.md
---

# PROP-0010 Resource 模块设计与实现方案

## 1. 问题

- **对应需求**：`REQ-0010`（版本 2，`Confirmed`）
- **要解决的问题**：引擎已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）。上层 Layer 3 `Scene`、`Renderer` 与 Layer 4 `Runtime` 均依赖 Layer 2 `Resource` 提供统一的 CPU 侧资产加载、规范化路径去重缓存、世代句柄生命周期与失效事件队列。本方案需要在严守单向 DAG（零 `RHI` 依赖）、零 `C4251` 与零 STL 数据成员 ABI、E1 无异常/RTTI 契约的前提下，定义清晰的 1.0 公共 API 与内部架构，同时为后续扩展更多常用模型/图片格式（如 OBJ、FBX、HDR、KTX2）预留低成本演进路径。
- **决策点**：本方案需要负责人最终拍板以下 5 项具体问题：
  1. **公共 API 与生命周期模型**：是否采用显式 `ResourceManager`（`Impl*`）、64 位强类型世代句柄 + 显式引用计数缓存、纯 POD 指针+计数不可变 `*View`（零 `std::span`/STL 成员）与 `retireList` 延迟回收？
  2. **解码器架构与 1.0 第三方库**：是否采用“内部可插拔私有解码器分发层 + `stb_image v2.34`（图片）+ `cgltf v1.15`（glTF 2.0）”方案（替代 `Assimp` 多格式聚合库）？
  3. **坐标系与像素格式转换契约**：
     - glTF 2.0（右手系、CCW 正面、UV 左上原点）是否在加载阶段统一转换为左手系（位置/法线 Z 取反、切线 `(tx, ty, -tz, -tw)`、节点矩阵 $M' = S \cdot M \cdot S$）+ 交换三角形索引 `(i0, i2, i1)` 保证正面 CW、UV 不翻转，并对负缩放镜像节点标注 `hasNegativeScale` 由 `Renderer` 翻转绕序？
     - 图片解码默认输出 **top-down（row 0 = 顶部）** 且默认 `forceRgba = true`（将 RGB/灰度规整为 4 通道 `RGBA8`，直接对齐 `RHI::Format::RGBA8Unorm` / `RGBA8Srgb`）？
  4. **`Reload` 与事件队列语义**：显式手动 `Reload*` 是否保持原句柄与 `generation` 不变、递增 `contentVersion`、采用交换式依赖提交（失败保留旧数据），并通过按槽位合并（Slot-Coalescing）事件队列绝不丢失 `Unloaded`/`Reloaded` 事件？
  5. **两份第三方库评估附件**：是否批准引入 `stb_image v2.34` 与 `cgltf v1.15`（合计约 `0.48 MB`）？

## 2. 现状分析

以下均为核查仓库实际文件得到的**事实（Fact）**：

- **模块依赖与层级约束**（`Docs/Architecture/SystemArchitecture.md` / `ADR-0004`）：
  - `MJQResource` / `MJQ::Resource` 位于 Layer 2，**`PUBLIC` 仅依赖 `MJQ::Core`**，**`PRIVATE` 依赖 `MJQ::Platform`**；**严禁依赖 `RHI`**、不创建 GPU 对象、不做场景管理。
  - 动态构建（`MJQ_BUILD_SHARED=ON`）下为 `OBJECT` 库，合入单一 `MJQEngine.dll`；`MJQ::Engine` 为唯一对外安装入口。
  - 凡含任一 `MJQ_ENGINE_API` 函数的类不得包含任何 STL 数据成员（零 `C4251`）；`std::span` 与 `std::string_view` **仅作同步调用函数参数使用**（`SystemArchitecture.md` §4.3）；全库禁用异常与 RTTI（`ADR-0002` E1），公共 API 一律 `noexcept`；`Include/` 公共头文件 100% 纯 ASCII、自包含，零平台原生头或第三方头泄漏。
- **可直接复用的下层设施**：
  - `Source/Core/Include/MJQ/Core/Error.h`：已预留 `Core::ErrorCode::ResourceBase = 768`（`768..1023`）错误码段，无需修改 `Source/Core/`。
  - `Source/Core/Include/MJQ/Core/Handle.h`：提供默认 64 位世代句柄 `Core::Handle<Tag, std::uint64_t>`（低 32 位 `index` + 高 32 位 `generation`，`0` 保留）。
  - `Source/Core/Include/MJQ/Core/Log.h`、`Memory.h`、`Result.h`、`Types.h`：提供显式注入线程安全 `Logger`、`Allocator`、零异常 `Result<T>` 与 FNV-1a 哈希/对齐工具。
  - `Source/Platform/Include/MJQ/Platform/FileSystem.h`：提供自持 `Core::Allocator*` 的 `ByteBuffer`/`Utf8String`、无异常 `Stat`/`ReadFileBytes`/`ReadFileText` 与纯词法路径规范化 `NormalizePath`/`JoinPath`/`GetParentPath`/`GetFilename`/`GetExtension`。
- **下游消费对齐契约（不构成编译期依赖）**：
  - `Source/RHI/Include/MJQ/RHI/RhiTypes.h`：像素格式含 `R8Unorm`/`RG8Unorm`/`RGBA8Unorm`/`RGBA8Srgb`/`BGRA8Unorm` 等，**无 3 通道 `RGB8`**；`UpdateTexture` 要求 CPU 字节流为 **top-down（row 0 = 顶部）**；正面绕序默认 `FrontFace::Clockwise`。
  - `Source/RHI/Include/MJQ/RHI/Pipeline.h`：`ShaderFormat` 枚举为 `GlslSource = 0`、`Spirv = 1`、`Dxil = 2`。
  - `Docs/Architecture/Modules/Core.md`：引擎数学约定为 Unity 风格**左手坐标系**（`+X` 右、`+Y` 上、`+Z` 前）。
- **第三方库现状与隔离机制**：
  - `ThirdParty/` 当前体积：`Catch2`（2.21 MB）、`GLFW`（1.91 MB）、`Glad`（0.27 MB），合计 **4.39 MB**（距 `ADR-0001` 第 6 节单库 > 15 MB / 总量 > 80 MB 重评门槛空间充裕）。
  - `CMake/Dependencies.cmake`：已确立 `block(SCOPE_FOR VARIABLES)` + `BUILD_SHARED_LIBS=OFF` + `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` + `add_subdirectory(... SYSTEM)` 隔离模式。
- **受影响的模块**：`Source/Resource/`（新增）、`ThirdParty/StbImage/`（新增）、`ThirdParty/Cgltf/`（新增）、`CMake/Dependencies.cmake`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/Resource/`（新增）、`Tests/ConsumerTest/`。不修改 `Core`/`Platform`/`RHI`/`Debug` 任何公共头文件或实现。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| glTF 2.0 规范定义右手坐标系（`+Y` 上、视点朝 `-Z`/物体正面朝 `+Z`）、三角形正面为逆时针（CCW）、纹理 UV 原点位于图像左上角 `(0, 0)`；`metallicRoughnessTexture` 采用 G 通道 roughness、B 通道 metallic；负缩放节点须翻转三角形绕序。 | Khronos glTF 2.0 Specification (§3.4, §3.9) | A |
| OpenGL/Vulkan/DX12 现代 GPU 普遍不支持或弱支持 3 通道 `RGB8` 硬件采样与紧密对齐；在 CPU 解码阶段规整为 4 通道 `RGBA8` 可避免后端额外重排与兼容性问题。 | Khronos Vulkan/OpenGL 规范；`ADR-0007`（`RhiTypes.h` 无 `RGB8`） | A |
| `stb_image`（`v2.34`，Commit `21866938dc8288aec83f31bb02e655a0d3847cd7`）为单头文件纯 C 库（`278,442` B），MIT / Public Domain 双许可，内置 PNG/JPEG/BMP/TGA/PSD/GIF/HDR/PIC/PNM 解码，支持内存缓冲解码与 `STB_IMAGE_STATIC` 内部链接。详见 [PROP-0010-ThirdParty-StbImage.md](PROP-0010-ThirdParty-StbImage.md)。 | `github.com/nothings/stb` 官方仓库与 `stb_image.h` 实核 | A |
| `cgltf`（Tag `v1.15`，Peeled Commit `360db1a95480fe102ae9c69b27c5d101167ff5ba`）为单头文件纯 C99 库（`202,865` B），MIT 许可，零外部依赖，支持 `.gltf`/`.glb` 全规范解析，原生提供 `memory` 分配器回调与 `file` 读取回调（可直接桥接 `Core::Allocator` 与 `Platform::FileSystem`）。详见 [PROP-0010-ThirdParty-Cgltf.md](PROP-0010-ThirdParty-Cgltf.md)。 | `github.com/jkuhlmann/cgltf` 官方仓库与归档实核 | A |
| `Assimp`（v6.x）为 BSD-3-Clause 许可多格式 3D 导入库，支持 40+ 格式；但其内部广泛依赖 C++ 异常（`throw`）与标准 RTTI，且源码体量与捆绑依赖远超轻量单格式库，与本项目 E1 禁异常/RTTI 契约冲突。 | `github.com/assimp/assimp` 官方仓库与许可说明 | B |

### 3.2 成熟引擎对标分析

| 引擎（含版本） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Godot 4**（4.x） | `ResourceLoader` 维护路径缓存与 `ResourceFormatLoader` 可插拔注册表，按扩展名/类型分发解析；返回的 `Resource` 要求为无状态共享数据对象。支持同步与后台线程请求（`load_threaded_request`）。 | **优**：格式扩展解耦清晰，缓存去重有效。<br>**缺**：依赖全局单例 `Object` 反射系统与 `RefCounted` 侵入式继承，编辑器 `.import` 管线复杂度高。 | **借鉴**：规范化路径缓存去重、可插拔格式分发层、CPU 资产只读无状态设计。<br>**不照搬**：全局单例 `ResourceLoader`、反射/引用计数基类继承、编辑器 `.import` 离线管线。 | Godot 4 官方文档（`ResourceLoader`、`ResourceFormatLoader`），A 级 |
| **Google Filament**（`gltfio`） | 无全局单例，显式创建 `AssetLoader` / `ResourceLoader`；底层直接采用 **`cgltf`** 解析 `.gltf`/`.glb`，配合 `stb_image` 与可扩展的 `TextureProvider` 解码纹理，区分数据解析与上传阶段。 | **优**：轻量高效、零重型依赖，显式生命周期易测试。<br>**缺**：`AssetLoader` 直接绑定 `filament::Engine` 与 ECS `EntityManager`，不具备独立纯 CPU 资产层。 | **借鉴**：显式管理器实例、底层复用 `cgltf` + `stb_image`、可扩展的解码器提供者模式。<br>**不照搬**：`gltfio` 与 `Engine`/GPU 资源创建和 ECS 的强耦合（本项目 `Resource` 严禁依赖 `RHI` 与 `Scene`）。 | `google/filament` 官方仓库（`libs/gltfio/include/gltfio/AssetLoader.h`、`ResourceLoader.h`），A 级 |
| **Wicked Engine** | `wi::resourcemanager` 以规范化路径为键维护全局缓存，底层直接使用 `stb_image` 等单头轻量库，按需加载与释放。 | **优**：接入成本极低、编译快、运行时轻量。<br>**缺**：全局命名空间可变状态不利于多实例单测隔离；缓存条目直接持有 GPU `Texture`/`GPUBuffer`。 | **借鉴**：规范化路径哈希缓存、单头轻量解码库选型。<br>**不照搬**：全局静态缓存单例、`Resource` 直接持有 GPU 对象。 | Wicked Engine 官方源码架构（`wiResourceManager`），B 级 |

## 4. 候选方案

### 方案 A：显式 `ResourceManager`（`Impl*`）+ 64 位世代句柄与引用计数缓存 + 纯 POD 指针/计数 `*View` + 槽位合并失效队列 + 内部可插拔解码器（`stb_image` + `cgltf`）

- **做法**：
  - `ResourceManager` 仅含 `Impl* m_impl`（零 `C4251`），禁拷贝、可 `noexcept` 移动，通过 `Create(const ResourceConfig&)` 显式构造并注入 `Core::Logger*`、`Core::Allocator*` 与资源根目录。
  - 对外暴露 4 类强类型 64 位世代句柄（`BlobHandle`、`ShaderHandle`、`ImageHandle`、`ModelHandle`），内部按规范化缓存键维护哈希缓存与显式引用计数（`refCount`）。
  - 数据读取返回**纯 POD 不可变 `*View` 结构体（指针 + 计数对，零 `std::span` 或任何 STL 成员）**。
  - 内部在 `Source/Resource/Src/Decoders/` 定义私有可插拔解码器接口（`ImageDecoder`/`ModelDecoder`），1.0 仅接入 `stb_image`（PNG/JPEG/BMP/TGA）与 `cgltf`（glTF 2.0 `.gltf`/`.glb`），不为未实现格式预写空注册代码。
  - 卸载/重载采用**按槽位合并（Slot-Coalescing）**事件队列与 **`retireList` 延迟回收**，供 `Renderer` 在渲染线程帧初通过 `DrainEvents()` 消费。
- **优点**：
  - 严守单向 DAG（零 `RHI` 依赖）、零 `C4251`、零 STL 成员（严格遵守 `SystemArchitecture.md` §4.2–4.3）、100% 兼容 E1 无异常/RTTI。
  - 第三方总增量约 `0.48 MB`（远低于 15 MB 门槛），纯 C 零传递依赖，编译极快。
  - 槽位合并队列天然绝不溢出、绝不丢失 `Unloaded`/`Reloaded` 事件；延迟回收消除与消费端的释放后使用风险。
  - 后续扩展 HDR（零新库）、OBJ（`fast_obj`）、FBX（`ufbx`）、KTX2 只需在内部新增解码器实现，**公共 API 架构稳定**。
- **缺点**：
  - 1.0 仅支持 glTF 2.0 与 4 种常见 LDR 图片格式，后续每增加一种新格式需引入对应轻量库并编写内部适配器代码。
  - 调用方需遵守显式 `Load*` / `Unload*` 配对释放契约（不如 `shared_ptr` 自动管理）。
  - `cgltf` 不自带法线/切线生成或网格优化后处理，需在适配器内补写轻量缺失属性兜底逻辑。

### 方案 B：引入 `Assimp` 多格式聚合库 + `ResourceBase` 继承层次与 `std::shared_ptr`

- **做法**：
  - 以 `Assimp` 作为统一模型加载后端，支持 glTF/OBJ/FBX 等多种格式；公共 API 定义带虚函数的 `ResourceBase` 继承树并通过 `std::shared_ptr<T>` 管理生命周期。
- **优点**：
  - 开箱支持 40+ 3D 模型格式与自带三角化、法线/切线生成等后处理管线。
  - 调用方无需手动配对 `Unload*`。
- **缺点**：
  - **与 E1 契约正面冲突**：`Assimp` 广泛使用 C++ 异常与 RTTI，无法直接以 `/EHs-c- /GR-` 编译；局部开启异常会引入混合 ABI 与跨边界未捕获异常风险。
  - 源码体积（即使裁剪测试资产后）仍大概率超过 `ADR-0001` 的 15 MB 单库门槛，含大量捆绑依赖，CI 编译时间与 DLL 体积显著膨胀。
  - `std::shared_ptr` 成员直接触发 MSVC `C4251`，且隐式析构时机不可控，不利于渲染线程帧初确定性回收。
  - `aiScene` 中间数据冗余大，不同格式解析质量参差。

### 方案 C：无缓存无状态工厂加载器

- **做法**：
  - `Resource` 仅提供纯静态函数（如 `LoadImageFromFile`、`LoadModelFromFile`），每次调用直接解码并返回独占所有权缓冲对象，不维护路径缓存、世代句柄或事件队列，由上层 `Scene`/`Renderer` 自行管理去重与生命周期。
- **优点**：
  - 实现最简单，零内部状态管理，零多线程同步开销。
- **缺点**：
  - 不满足 `SystemArchitecture.md` §2/§5 与 `REQ-0010` 明确的“缓存、世代句柄生命周期管理、失效/更新事件队列”职责要求。
  - 会将资产去重、引用计数与失效通知逻辑推给 `Scene` 和 `Renderer` 重复实现，造成跨模块职责泄漏与重复加载浪费。

## 5. 方案对比

| 维度 | 方案 A（推荐） | 方案 B（Assimp + `shared_ptr`） | 方案 C（无缓存工厂） |
|---|---|---|---|
| 性能 | 高：均摊 O(1) 缓存命中，轻量单头零冗余中间层，编译极快 | 低～中：`aiScene` 内存与拷贝开销大，编译极慢 | 低：重复磁盘 I/O 与重复解码，无缓存复用 |
| 开发成本 | 中：需实现缓存表、世代池、槽位合并队列与 glTF 适配器 | 中～高：裁剪 `Assimp` 与处理异常/ABI 隔离成本高 | 低：但成本转移至 `Scene`/`Renderer` |
| 维护成本 | 低：总第三方增量约 `0.48 MB`，无异常/ABI 隐患，边界清晰 | 高：多依赖升级、安全补丁、异常隔离与 `C4251` 负担重 | 高：上层模块各写一套缓存与失效机制 |
| 与现有架构的兼容性 | **极佳**：严格对齐 `ADR-0001`/`0002`/`0004`/`0005`/`0006`/`0007`（零 `std::span` 成员） | **差**：违反 E1（异常/RTTI）与 `C4251` 约束，易超 15 MB 门槛 | **不满足**：缺失 `ADR-0004` 要求的世代句柄与失效队列 |
| 对后续扩展的影响（Vulkan/DX12、延迟渲染、多线程渲染、更多格式） | **极佳**：世代句柄+延迟回收+槽位合并队列天然适配多线程；着色器预留 SPIR-V/DXIL；内部可插拔解码器平滑扩展 OBJ/FBX/HDR/KTX2 | 一般：多格式开箱即用，但 `shared_ptr` 与异常边界阻碍多线程与确定性 GPU 回收 | 差：缺少统一资产句柄和失效同步机制，难以演进至多线程与热重载 |

## 6. 推荐方案

- **推荐**：**方案 A**
- **理由**：在完全遵守 `ADR-0001`/`0002`/`0004` 硬性约束（E1、零 `C4251`、零 STL 成员、单聚合 DLL、零 `RHI` 依赖）的前提下，以最小第三方体积（约 `0.48 MB`）完整覆盖 1.0 全部需求；通过**内部可插拔私有解码器分发层**将“后续支持更多常用格式”的变化点隔离在 `Source/Resource/Src/` 内部，实现公共 API 稳定演进。

### 6.1 公共头文件布局（`Source/Resource/Include/MJQ/Resource/`）

共 6 个公共头文件（100% 纯 ASCII、自包含、零第三方/平台头、零 STL 成员，命名空间 `MJQ::Resource`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `ResourceError.h` | `enum class ResourceError : std::uint32_t`（`768..779`）、`ToErrorCode`、`ResourceErrorToString`、`MakeResourceError` | 映射 `Core::ErrorCode::ResourceBase`（768 起），零修改 `Source/Core/` |
| `ResourceTypes.h` | `ResourceKind`、`ResourceState`、`ResourceEventType`、`ResourceEvent`、`ResourceStats`、`ResourceConfig` | 公共强类型枚举（显式底层类型）、事件载荷（POD）、统计摘要与初始化配置 |
| `ResourceHandles.h` | `BlobHandle`、`ShaderHandle`、`ImageHandle`、`ModelHandle`、`ResourceHandle` | 基于 `Core::Handle<Tag, std::uint64_t>` 的 4 类强类型世代句柄 + 通用 POD 句柄（不含 `contentVersion`） |
| `ResourceData.h` | `BlobView`、`ShaderSourceFormat`、`ShaderStageHint`、`ShaderView`、`ImagePixelFormat`、`ImageLoadOptions`、`ImageView`、`AlphaMode`、`ModelVertex`（48 B）、`MeshPrimitiveView`、`MaterialDataView`、`ModelNodeView`、`ModelView` | **全部为纯 POD / 指针+计数对，零 `std::span`、零 STL 成员，零 `C4251`** |
| `ResourceManager.h` | `ResourceManager`（仅含 `Impl* m_impl`，禁拷贝、可 `noexcept` 移动） | 显式资源管理器生命周期、加载/引用/重载/卸载、只读视图查询、事件出队、延迟回收与统计查询 |
| `Resource.h` | — | `Resource` 模块全量聚合头 |

### 6.2 错误码、句柄与核心数据结构契约

- **`ResourceError`（映射 `Core::ErrorCode::ResourceBase = 768`）**：
  - `InvalidArgument (768)`、`NotInitialized (769)`、`InvalidPath (770)`、`PathEscapeDenied (771)`、`FileNotFound (772)`、`IoFailure (773)`、`UnsupportedFormat (774)`、`DecodeFailed (775)`、`AssetTooLarge (776)`、`InvalidHandle (777)`、`OutOfMemory (778)`、`InternalFailure (779)`。（已移除无用的 `EventQueueOverflow`——槽位合并队列天然绝不溢出。）
- **状态枚举 `ResourceState : std::uint8_t`**：
  - `Empty = 0`（无效/未分配）、`Ready = 1`（已加载可用）、`Unloaded = 2`（已释放/旧世代）、预留 `Loading = 3`、`Failed = 4`（供后续异步加载阶段使用；1.0 同步加载仅产出 `Ready` 或直接返回错误）。
- **句柄定义**：
  - `BlobHandle = Core::Handle<BlobTag, std::uint64_t>`
  - `ShaderHandle = Core::Handle<ShaderTag, std::uint64_t>`
  - `ImageHandle = Core::Handle<ImageTag, std::uint64_t>`
  - `ModelHandle = Core::Handle<ModelTag, std::uint64_t>`
  - `ResourceHandle`（POD，不含可变版本）：`ResourceKind kind; std::uint64_t raw;`
- **事件载荷 `ResourceEvent`（POD）**：
  - `ResourceEventType type`（`Loaded = 0`, `Reloaded = 1`, `Unloaded = 2`）；`ResourceHandle handle;`；`std::uint32_t contentVersion;`（`Unloaded` 时为回收前最后版本）。
- **关键数据视图（纯 POD，指针+计数对，严守 `SystemArchitecture.md` §4.3 零 `std::span` 成员）**：
  - `BlobView`：`const std::byte* data; std::size_t sizeBytes; std::uint32_t contentVersion; const char* virtualPath;`
  - `ShaderView`：`ShaderSourceFormat format`（`GlslSource = 0`, `Spirv = 1`, `Dxil = 2`）、`ShaderStageHint stage`、`const std::byte* data; std::size_t sizeBytes; std::uint32_t contentVersion; const char* virtualPath;`
    - **扩展名推断表**：`.glsl`/`.vert`/`.frag`/`.comp`/`.geom`/`.tesc`/`.tese` → `GlslSource`（并推断对应 `stageHint`）；`.spv` → `Spirv`；`.dxil` → `Dxil`；其他返回 `UnsupportedFormat`。
  - `ImageView`：`ImagePixelFormat format`（`R8Unorm = 0`, `RG8Unorm = 1`, `RGBA8Unorm = 2`, `RGBA8Srgb = 3`；未来扩展 HDR 等浮点格式时在枚举末尾追加，显式底层类型 `std::uint16_t`）、`std::uint32_t width, height, channels, rowPitchBytes;`（保证紧密排列 `rowPitchBytes == width * channels`）、`bool isSrgb;`、`bool isEmbedded;`、`const std::byte* pixels; std::size_t sizeBytes;`、`std::uint32_t contentVersion; const char* virtualPath;`（像素恒为 **top-down**）。
  - `ImageLoadOptions`：`bool forceRgba = true; bool srgb = false;`
    - **通道规整规则**：`forceRgba = true` 时全部规整为 4 通道 `RGBA8`（按 `srgb` 选 `RGBA8Srgb`/`RGBA8Unorm`）；`forceRgba = false` 时 1 通道→`R8Unorm`、2 通道→`RG8Unorm`、**3 通道自动补 Alpha=255 升为 4 通道 `RGBA8`**（因 `RhiTypes.h` 无 `RGB8`）、4 通道→`RGBA8`；16 位/调色板 PNG 一律转为 8 位。
  - `enum class AlphaMode : std::uint8_t { Opaque = 0, Mask = 1, Blend = 2 };`
  - `ModelVertex`（紧凑 POD，实现侧 `static_assert(sizeof(ModelVertex) == 48U)`）：`Vec3 position; Vec3 normal; Vec4 tangent; Vec2 uv0;`
  - `MeshPrimitiveView`（**全局数组子区间索引，无冗余副本**）：`std::uint32_t firstVertex; std::uint32_t vertexCount; std::uint32_t firstIndex; std::uint32_t indexCount; std::int32_t materialIndex;`（`-1` 表示使用默认材质）、`Core::Math::Aabb localBounds;`（索引数组元素统一为相对 `firstVertex` 的 32 位局部索引）。
  - `MaterialDataView`：`Vec4 baseColorFactor;`、`float metallicFactor;`、`float roughnessFactor;`、`Vec3 emissiveFactor;`、`float alphaCutoff;`、`AlphaMode alphaMode;`、`bool doubleSided;`、纹理引用 `ImageHandle baseColorTexture, metallicRoughnessTexture, normalTexture, occlusionTexture, emissiveTexture;`（缺失为 `Invalid()`）。
  - `ModelNodeView`（**父先于子拓扑序**）：`const char* name; std::int32_t parentIndex;`（`-1` 为根）、`Core::Math::Mat4 localTransform; std::uint32_t firstPrimitive; std::uint32_t primitiveCount; bool hasNegativeScale;`（节点矩阵行列式 `< 0` 标记，由 `Renderer` 在绘制该节点实例时翻转绕序，不污染共享网格索引）。
  - `ModelView`：`const ModelVertex* vertices; std::uint32_t vertexCount; const std::uint32_t* indices; std::uint32_t indexCount; const MeshPrimitiveView* primitives; std::uint32_t primitiveCount; const MaterialDataView* materials; std::uint32_t materialCount; const ModelNodeView* nodes; std::uint32_t nodeCount; const ImageHandle* textureDependencies; std::uint32_t textureDependencyCount; Core::Math::Aabb bounds; std::uint32_t contentVersion; const char* virtualPath;`

### 6.3 `ResourceManager` 核心接口（全 `noexcept`）

- **生命周期与所有权**：禁拷贝、可 `noexcept` 移动（与 `PlatformSystem`/`DebugContext` 一致）；`Shutdown()` 后调用任何其他 API 返回 `ResourceError::NotInitialized`（析构自动调用 `Shutdown()`）。
  - `static Core::Result<ResourceManager> Create(const ResourceConfig& config) noexcept;`
  - `void Shutdown() noexcept;`（预留后台工作线程汇合点，并释放 `retireList` 与全部存活资源）
- **加载**（缓存命中时递增 `refCount` 并返回已有句柄）：
  - `LoadBlob(std::string_view virtualPath)` → `Core::Result<BlobHandle>`
  - `LoadShader(std::string_view virtualPath, ShaderStageHint stageHint = ShaderStageHint::Unknown)` → `Core::Result<ShaderHandle>`
  - `LoadImage(std::string_view virtualPath, const ImageLoadOptions& options = {})` → `Core::Result<ImageHandle>`
  - `LoadModel(std::string_view virtualPath)` → `Core::Result<ModelHandle>`
- **显式引用增加**（供外部需长期持有 `MaterialDataView` 中纹理引用时使用）：
  - `AddRef(ImageHandle handle)` → `Core::Result<void>`（类似可按需对 4 类句柄提供统一重载）
- **手动重载**（保持原句柄与 `generation` 不变、递增 `contentVersion`、写入 `Reloaded` 事件；**加载失败保留旧数据不动**；`Model` 采用**交换式提交**先加载新依赖再释放旧依赖；对内嵌图片调用 `ReloadImage` 返回 `InvalidArgument`）：
  - `ReloadBlob/Shader/Image/Model(handle)` → `Core::Result<void>`
- **显式卸载**（`refCount` 递减；重复或无效句柄返回 `InvalidHandle`，**严禁下溢**；归零后移入 `retireList` 延迟回收、递增槽位 generation 并在溢出时永久退役槽位、写入 `Unloaded` 事件；`Model` 归零时联动递减其持有的 `textureDependencies`）：
  - `UnloadBlob/Shader/Image/Model(handle)` → `Core::Result<void>`
- **查询**（O(1) 校验 generation）：
  - `GetBlob/Shader/Image/Model(handle) const` → `Core::Result<*View>`
  - `IsValid(handle) const`、`GetState(handle) const`、`GetStats() const`（含 `loadedCount`、`retiredSlotCount`、`totalCpuBytes`、`retiredCpuBytes`、`cacheHitCount`、`cacheMissCount`、`loadFailureCount`）
- **事件出队与延迟回收**：
  - `std::size_t DrainEvents(ResourceEvent* outEvents, std::size_t capacity) noexcept;`（单消费者、线程安全拷贝出队，与 `Core`/`Platform` 出参风格一致）
  - `std::size_t GetPendingEventCount() const noexcept;`
  - `void FlushRetired() noexcept;`（主线程在渲染线程完成 `DrainEvents` 同步后调用，释放 `retireList` 中旧 CPU 缓冲）

### 6.4 关键内部机制与边界

1. **缓存键与路径安全边界**：
   - **缓存键**：Blob/Shader/Model 使用规范化虚拟路径；**Image 使用 `<normPath>|rgba=<0/1>|srgb=<0/1>`**（内嵌图片使用 `<modelNormPath>#image:<index>|rgba=<0/1>|srgb=<0/1>`），彻底避免同一图片在 sRGB/线性或不同 `forceRgba` 选项下的冲突。
   - **路径安全拒绝清单**：基于 `Platform::FileSystem::NormalizePath` 统一斜杠与 Windows 大小写键；明确拒绝：绝对路径、盘符相对路径（如 `C:foo`）、UNC 路径（`//server/...`）、`..` 越出 `config.assetRoot`、Windows 保留设备名（`CON`/`PRN`/`AUX`/`NUL`/`COM1..9`/`LPT1..9`）、尾随点或空格；`cgltf` `file.read` 回调接收路径前先做 `%XX` 百分号解码，拒绝绝对 URL（如 `http://`/`file://`），再走同一归一化与越界校验（返回 `PathEscapeDenied`）。
2. **内部可插拔解码器分发层（`Source/Resource/Src/Decoders/`）**：
   - 定义私有 `ImageDecoder` 与 `ModelDecoder` 分发接口；1.0 仅注册 `StbImageDecoder`（`.png`/`.jpg`/`.jpeg`/`.bmp`/`.tga`）与 `CgltfModelDecoder`（`.gltf`/`.glb`），**不为未实现格式预写空注册代码**。
   - **严禁调用 `stb_image` 全局状态函数**（如 `stbi_set_flip_vertically_on_load` / `stbi_set_unpremultiply_on_load`），保持零隐式全局可变状态。
   - 读文件前先调用 `Platform::FileSystem::Stat` 校验大小 ≤ `maxFileSizeBytes`，避免先读满超大文件再判定。
3. **glTF 2.0 支持/忽略/拒绝矩阵与左手系转换契约**：
   - **转换公式**（镜像矩阵 $S = \operatorname{diag}(1, 1, -1, 1)$）：位置/法线 $(x, y, z) \mapsto (x, y, -z)$；切线 $(t_x, t_y, t_z, t_w) \mapsto (t_x, t_y, -t_z, -t_w)$；节点局部矩阵 $M' = S \cdot M \cdot S$（列主序翻转 `(0,2)(1,2)(2,0)(2,1)` 符号）；三角形索引 `(i0, i1, i2)` → `(i0, i2, i1)` 保证正面 CW；UV 不翻转。
   - **场景与缺省兜底**：仅解析默认 `scene`（无默认取 `scenes[0]`，无 `scenes` 取全部根节点）；多节点引用同一 mesh 共享 `firstPrimitive`/`primitiveCount`；负缩放节点（$\det(M') < 0$）置 `hasNegativeScale = true`；无索引生成顺序索引；**无 `NORMAL` 时计算面积加权平滑法线（零长度退化兜底 `(0, 1, 0)`）**；无 `TANGENT` 占位 `(1, 0, 0, 1)`（在 `Resource.md` 中提示 `Renderer` 后续接入 MikkTSpace/导数切线）；无 `TEXCOORD_0` 填 `(0, 0)`；统一在转换后顶点上重算 `localBounds` 与模型 `bounds`。
   - **glTF 特性边界表**：

| 特性 | 1.0 处理方式 | 说明 |
|---|---|---|
| `.gltf`（外部 `.bin`/纹理 + `data:` Base64 URI）与 `.glb` | **支持** | 均经安全路径校验与 `cgltf_validate` |
| `TRIANGLES` 图元、稀疏 `accessor`（`cgltf_accessor_unpack_*`） | **支持** | 统一解包为 32 位索引与紧凑 float 顶点 |
| `POSITION`/`NORMAL`/`TANGENT`/`TEXCOORD_0`、PBR metallic-roughness 材质 | **支持** | `baseColor`/`emissive` 标 `srgb=true`，其余标 `srgb=false` |
| `TEXCOORD_1+`、顶点色 `COLOR_0`、动画/蒙皮、相机/灯光、`KHR_texture_transform`、采样器参数 | **忽略** | 1.0 静态网格数据层不消费 |
| 非三角形图元（`POINTS`/`LINES`/`STRIP`/`FAN`） | **拒绝**（整个模型返回 `UnsupportedFormat`） | 避免静默丢弃几何造成半成品模型 |
| `extensionsRequired` 中任意不支持扩展（如 Draco/meshopt/quantization） | **拒绝**（返回 `UnsupportedFormat`） | 避免静默产出错误网格 |

4. **线程安全矩阵、槽位合并事件队列与安全上限**：
   - **1.0 线程安全矩阵**：

| API | 1.0 允许调用线程 | 说明 |
|---|---|---|
| `Create` / `Shutdown` / `FlushRetired` | 主线程（独占） | `Shutdown()` 预留未来后台工作线程汇合点 |
| `Load*` / `Reload*` / `Unload*` / `AddRef` / `Get*` / `IsValid` / `GetState` / `GetStats` | 主线程（串行） | 未经外部同步不可并发修改 |
| `DrainEvents` / `GetPendingEventCount` | 单消费者线程安全 | 与主线程生产者间通过轻量 `std::atomic_flag` 自旋锁 + **按槽位合并（Slot-Coalescing）**环形队列同步（每槽位仅保留最新待通知状态，上界 = `maxResourceCount`，绝不溢出丢事件） |

   - **演进说明**：1.0 同步加载下自旋锁临界区仅拷贝定长 POD；未来接入真正后台工作线程异步加载时，须评估将同步原语升级为 `std::mutex` 或无锁结构（将记入 `ADR-0009`）。
   - **句柄世代耗尽**：`Core::Handle` 高 32 位 `generation` 达上限后**该槽位永久退役不再复用**，并计入 `ResourceStats::retiredSlotCount`。
   - **`ResourceConfig` 安全上限**：`maxResourceCount`（默认 16384）、`maxFileSizeBytes`（默认 256 MiB）、`maxImageDimension`（默认 16384）、`maxImagePixels`（默认 64 MP）、`maxTotalCpuBytes`（默认 512 MiB）、`maxModelVertexCount`（默认 4,000,000）、`maxModelIndexCount`（默认 12,000,000）、`maxModelNodeCount`（默认 16384）。

### 6.5 风险及应对

| 风险 | 应对措施 |
|---|---|
| 恶意或损坏图片/glTF 触发内存爆炸或越界读 | `Stat` 预检文件大小、`stbi_info_from_memory` 预检尺寸与像素上限、`cgltf_validate` + 顶点/索引/节点/总内存预算上限多重防护。 |
| `Unload`/`Reload` 导致消费端悬空 `*View` | `retireList` 延迟回收至 `FlushRetired()`/`Shutdown()`，并明确 1.0 线程安全矩阵。 |
| `stb_image`/`cgltf` 触发编译警告或静态分析告警 | 仅在 `Source/Resource/Src/Decoders/` 两个 `.cpp` 内包含对应头，配合 `CMake/Dependencies.cmake` `SYSTEM` 与 `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` 隔离。 |
| 无 `TANGENT` 缺省占位 `(1,0,0,1)` 对法线贴图的影响 | 在 `Resource.md` 明确标注占位语义，留待 `Renderer` 接入法线贴图时使用 MikkTSpace 或片元导数切线（可记入 `TechDebt.md`）。 |

## 7. 实施概要

- **涉及的模块和文件**：
  - 新增：`Source/Resource/Include/MJQ/Resource/{ResourceError.h, ResourceTypes.h, ResourceHandles.h, ResourceData.h, ResourceManager.h, Resource.h}`；
  - 新增：`Source/Resource/Src/{ResourceError.cpp, ResourceManager.cpp, ResourceInternal.h, Decoders/ImageDecoder.h, Decoders/StbImageDecoder.cpp, Decoders/ModelDecoder.h, Decoders/CgltfModelDecoder.cpp}`；
  - 新增：`ThirdParty/StbImage/`、`ThirdParty/Cgltf/`（含各自 `Upstream.md`、`LICENSE` 与最小 `CMakeLists.txt`）；
  - 更新：`CMake/Dependencies.cmake`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`；
  - 新增：`Tests/Resource/` Catch2 单元测试及小型测试资产夹具；更新 `Tests/ConsumerTest/`；
  - 交付文档：`Docs/Decisions/ADR-0009-ResourceModule.md`、`Docs/Architecture/Modules/Resource.md`，同步更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/Deliveries/ResourceModule/`。
- **对公共 API 的影响**：新增 Layer 2 `MJQ::Resource` 公共 API，**不修改** `Core`/`Platform`/`RHI`/`Debug` 已有公共 API 或 ABI。
- **是否引入第三方库**：**是**，引入 `stb_image v2.34` 与 `cgltf v1.15`（合计约 `0.48 MB`），详见附件：
  - [PROP-0010-ThirdParty-StbImage.md](PROP-0010-ThirdParty-StbImage.md)
  - [PROP-0010-ThirdParty-Cgltf.md](PROP-0010-ThirdParty-Cgltf.md)
- **测试思路**：
  1. 路径规范化与拒绝清单测试（绝对路径、盘符相对 `C:foo`、UNC、保留设备名、尾随点/空格、`..` 穿越、`%20`/URL 编码）；
  2. 图片缓存键区分测试（同图不同 `forceRgba`/`srgb` 选项不冲突）、`forceRgba=false` 3 通道自动补 Alpha 升 4 通道、PNG/JPEG/BMP/TGA top-down 解码、内嵌图片单独 `ReloadImage` 返回 `InvalidArgument`；
  3. 缓存去重、`refCount` 增减、`AddRef`、重复/过期句柄 `Unload` 返回 `InvalidHandle` 不下溢、`retireList` 延迟回收与 `FlushRetired()`；
  4. `ReloadModel` 增删纹理依赖交换式提交、失败保留旧数据与旧依赖；
  5. 槽位合并事件队列语义（`Loaded/Reloaded → Unloaded` 合并、绝不溢出、`DrainEvents` 单消费者出队顺序）；
  6. 最小 `.gltf`/`.glb`（含内嵌 `buffer_view` 纹理、多节点层级变换、负缩放 `hasNegativeScale`、缺省平滑法线/切线/UV/索引兜底、`extensionsRequired` 拒绝、非三角形图元拒绝、截断/损坏/超限文件防护）；
  7. GLSL 着色器扩展名推断与原始字节块加载；
  8. 动静态全构型构建（含 `ResourceManager` ABI 冒烟）、`Tests/ConsumerTest`、`CheckCode.py --all`、安装树零第三方头与 `MJQEngine.dll` 导出表零 `stbi_*`/`cgltf_*` 符号核验。
- **预计工作量**：批准后拆分至 `Work/Tasks/ResourceModule/`。

## 8. 交叉评审意见（L 级）

- **评审模型**：`Claude Sonnet 5.5`（独立异源模型只读评审，2026-12-23）
- **评审结论**：**修改后通过**
- **评审意见摘要与处理**：

| 编号 | 级别 | 意见摘要 | 处理结论 |
|---|---|---|---|
| R01 | 必须修改 | `*View` 含 `std::span` 成员违反 `SystemArchitecture.md` §4.3 | **采纳**：全部改为指针+计数对（零 `std::span`、零 STL 成员），`DrainEvents` 同步改为 `(outEvents, capacity)`。 |
| R02 | 必须修改 | 事件队列溢出丢弃事件会导致 GPU 资源泄漏或陈旧数据 | **采纳**：改为按槽位合并（Slot-Coalescing）队列，容量上界 = `maxResourceCount`，绝不溢出丢事件，删除 `EventQueueOverflow`。 |
| R03 | 必须修改 | 图片缓存键未包含 `srgb`/`forceRgba` 选项，且内嵌图片 `ReloadImage` 未定义 | **采纳**：缓存键纳入 `rgba`/`srgb` 标志；内嵌图片单独 `ReloadImage` 返回 `InvalidArgument`。 |
| R04 | 必须修改 | `forceRgba=false` 3 通道未定义、16 位/紧密行对齐与 `stb` 全局状态未规定 | **采纳**：3 通道自动补 Alpha 升 `RGBA8`，16 位降 8 位，`rowPitchBytes == width * channels`，禁调 `stb` 全局状态函数。 |
| R05 | 必须修改 | `ModelView` 与 `MeshPrimitiveView` 布局不自洽，缺 `AlphaMode`、`static_assert` 与拓扑序 | **采纳**：统一为全局数组 + 子区间偏移索引，补全 `AlphaMode`、`sizeof(ModelVertex)==48` 校验与默认 scene/父先于子拓扑序。 |
| R06 | 必须修改 | `Reload`/`Unload` 原地释放旧缓冲导致裸指针 `*View` 悬空风险，缺线程安全矩阵 | **采纳**：引入 `retireList` 延迟回收（`FlushRetired()`/`Shutdown()` 释放）并新增 1.0 线程安全矩阵。 |
| R07 | 必须修改 | `ReloadModel` 增删依赖抖动与依赖句柄所有权/防下溢未说明 | **采纳**：交换式提交（先加载新依赖再释放旧依赖）、新增 `AddRef`、重复/无效 `Unload` 返回 `InvalidHandle`。 |
| R08–R11 | 建议修改 | 去除 `ResourceHandle.contentVersion`、世代耗尽退役槽位、补全路径拒绝清单与安全上限（含 `Stat` 预检、像素/总内存/顶点数上限） | **全部采纳**，已写入 §6.2、§6.4。 |
| R12–R13 | 建议修改 | 澄清 `stb_image` 默认分配（避免全局 `Allocator*`）与 `cgltf` 符号隔离表述 | **全部采纳**，已同步修订两份第三方库评估附件。 |
| R14–R17 | 建议修改 | 补全 glTF 支持/忽略/拒绝矩阵、面积加权平滑法线兜底、`ResourceManager` 移动语义与扩展名推断表、扩展测试用例 | **全部采纳**，已写入 §6.2–§6.4 与 §7。 |
| R18–R22 | 疑问与风险 | 数学公式确认自洽（补 `hasNegativeScale`）；自旋锁演进备注；`ResourceState` 定义；清理 §7 清单；1.0 不为未实现格式预写空注册代码 | **全部采纳**。 |

## 9. 审批结论（负责人）

- **结论**：批准（2026-12-23，通过关卡 2）
- **意见**：批准方案并生成 `ADR-0009` 与实施计划，暂不开始编码。
- **授权**：待关卡 3 确认实施计划与任务范围后授予 L2 权限。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-23 | 初版 | 完成 REQ-0010 现状实查、3 个成熟引擎对标与候选方案对比，提交完整设计方案并回填 `stb_image`/`cgltf` 一手实核数据与附件链接 |
| 2 | 2026-12-23 | 完整吸收 `Claude Sonnet 5.5` 交叉评审 `R01`–`R22` 全部意见（零 `std::span` 成员、槽位合并队列、图片缓存键与通道规则、`ModelView` 子区间与 `hasNegativeScale`、延迟回收与线程安全矩阵、`ReloadModel` 交换式提交、glTF 特性矩阵与路径拒绝清单） | 完成 L 级方案交叉评审闭环，提交关卡 2 审批 |

---
ID: ADR-0009
Title: Resource 模块设计与第三方解码库选型
Summary: 确定 MJQEngine Layer 2 Resource 模块的显式 ResourceManager（Impl*）、64 位世代句柄与引用计数缓存、纯 POD 零 STL 不可变视图、槽位合并失效队列、延迟回收及内部可插拔解码器分发层（1.0 接入 stb_image v2.34 与 cgltf v1.15）方案
ReadWhen: 设计或实现 Resource 模块、扩展新图片/模型资产格式，以及上层 Scene/Renderer/Runtime 对接资源句柄与失效事件队列时
Status: Approved
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: PROP-0010, REQ-0010, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007
Supersedes:
SupersededBy:
---

# ADR-0009 Resource 模块设计与第三方解码库选型

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）。按 `ADR-0004` 与 `SystemArchitecture.md` 的单向 DAG，Layer 3 `Scene`、`Renderer` 与 Layer 4 `Runtime` 均依赖 Layer 2 `Resource`（`MJQResource` / `MJQ::Resource`）提供统一的 CPU 侧资产加载、规范化路径去重缓存、带世代强类型句柄生命周期及失效/更新事件队列。

`REQ-0010`（版本 2）锁定 1.0 范围：glTF 2.0（`.gltf`/`.glb`）、常见 LDR 图片（PNG/JPEG/BMP/TGA，不含 HDR）、着色器与原始字节块（字节块 + 格式标签）；加载模式以同步为核心并预留异步与 `Shutdown()` 汇合点；仅提供显式卸载与手动 `Reload`（不含 OS 文件监听自动热重载）；并要求架构与第三方库选型兼顾后续扩展更多常用格式。

## 2. 要解决的问题

1. 在严守单向 DAG（`PUBLIC`: `Core`，`PRIVATE`: `Platform` + 私有第三方库，**严禁依赖 `RHI`**）、零 `C4251` 与零 `std::span`/STL 成员 ABI、E1 无异常/RTTI 契约下，冻结 `MJQ::Resource` 公共 API 与数据模型。
2. 选定兼容 E1、体量轻量、零泄漏隔离且支持后续平滑扩展新格式（OBJ/FBX/HDR/KTX2）的第三方解码/解析库方案。
3. 明确 glTF 2.0（右手系 + CCW）至引擎左手系 + 正面 CW 的转换契约、图片像素格式与缓存键语义，以及句柄生命周期、交换式 `Reload`、事件队列与延迟回收机制。

## 3. 候选方案

详细对比见 [PROP-0010](../../Work/Proposals/PROP-0010-ResourceModule.md)：

- **方案 A（采用）**：显式 `ResourceManager`（`Impl*`）+ 64 位强类型世代句柄与显式引用计数缓存 + 纯 POD 指针/计数不可变 `*View`（零 `std::span` 成员）+ 按槽位合并失效事件队列与 `retireList` 延迟回收 + 内部可插拔私有解码器分发层（1.0 接入 `stb_image v2.34` 与 `cgltf v1.15`）。
- **方案 B**：引入 `Assimp v6.x` 多格式聚合库 + `ResourceBase` 继承层次与 `std::shared_ptr`。
- **方案 C**：无缓存无状态工厂加载器（由 `Scene`/`Renderer` 自行管理去重与生命周期）。

## 4. 方案对比

| 维度 | 方案 A（采用） | 方案 B（Assimp + `shared_ptr`） | 方案 C（无缓存工厂） |
|---|---|---|---|
| 性能 | 高（均摊 O(1) 缓存命中，轻量单头编译极快） | 低～中（`aiScene` 冗余大，编译极慢） | 低（重复磁盘 I/O 与重复解码） |
| 维护成本 | 低（第三方总增量约 `0.48 MB`，无异常/ABI 隐患） | 高（多依赖、异常隔离与 `C4251` 负担重） | 高（上层重复实现缓存与失效机制） |
| 架构兼容性 | 极佳（严守 `ADR-0001`/`0002`/`0004`） | 差（违反 E1 异常/RTTI 与 `C4251`，易超 15 MB 门槛） | 不满足（缺失世代句柄与失效队列） |
| 扩展性 | 极佳（内部可插拔解码器平滑扩展新格式） | 一般（多格式开箱用，但阻碍多线程与确定性回收） | 差（缺少统一句柄与失效同步） |

## 5. 决策

- **采用**：**方案 A**（显式 `ResourceManager` + 内部可插拔解码器 + `stb_image v2.34` + `cgltf v1.15`）。
- **核心架构与公共 API 契约**：
  1. **公共头文件布局（6 个纯 ASCII、自包含、零 STL 成员头）**：`ResourceError.h`（`768..779` 映射 `Core::ErrorCode::ResourceBase`）、`ResourceTypes.h`（`ResourceKind`/`ResourceState`/`ResourceEventType`/`ResourceEvent`/`ResourceStats`/`ResourceConfig`）、`ResourceHandles.h`（4 类 64 位强类型句柄 `BlobHandle`/`ShaderHandle`/`ImageHandle`/`ModelHandle` 及无版本字段的通用 POD `ResourceHandle`）、`ResourceData.h`（纯 POD 指针+计数对 `*View`、`AlphaMode`、`sizeof(ModelVertex) == 48`）、`ResourceManager.h`（仅 `Impl* m_impl`，禁拷贝、可 `noexcept` 移动）、`Resource.h`。
  2. **零 `std::span` 成员与出参契约**：严守 `SystemArchitecture.md` §4.2–4.3，`*View` 全部使用 `const T*` + 计数字段；`DrainEvents(ResourceEvent* outEvents, std::size_t capacity)` 使用指针+容量出参。
  3. **第三方库精确锁版与隔离**：
     - **`stb_image v2.34`**（Commit `21866938dc8288aec83f31bb02e655a0d3847cd7`，`278,442` B，MIT / Public Domain）：仅在 `StbImageDecoder.cpp` 内以 `STB_IMAGE_IMPLEMENTATION` + `STB_IMAGE_STATIC` + `STBI_NO_STDIO` + `STBI_ONLY_{PNG,JPEG,BMP,TGA}` 编译；使用默认无状态 `malloc/free`（禁调 `stbi_set_flip_vertically_on_load` 等全局状态函数），解码后拷贝至 `Core::Allocator` 管理的紧致缓冲并立即 `stbi_image_free`。
     - **`cgltf v1.15`**（Tag `v1.15`，Peeled Commit `360db1a95480fe102ae9c69b27c5d101167ff5ba`，`202,865` B，MIT）：仅在 `CgltfModelDecoder.cpp` 内编译，通过 `cgltf_options.memory` 桥接 `Core::Allocator`、`cgltf_options.file` 桥接 `Platform::FileSystem` 与路径安全校验，解析后强制 `cgltf_validate`。动态库 `MJQEngine[d].dll` 导出表严禁出现任何 `stbi_*`/`cgltf_*` 符号。
  4. **图片缓存键与像素契约**：缓存键为 `<normPath>|rgba=<0/1>|srgb=<0/1>`（内嵌图片 `<modelNormPath>#image:<index>|rgba=<0/1>|srgb=<0/1>` 且禁止单独 `ReloadImage`）；输出恒为 **top-down** 紧密排列（`rowPitchBytes == width * channels`）；`forceRgba=false` 时 3 通道自动补 Alpha=255 升为 `RGBA8`；16 位/调色板 PNG 统一降为 8 位。
  5. **glTF 2.0 左手系转换与数据布局**：`ModelView` 持有全局连续数组，`MeshPrimitiveView` 通过子区间偏移与相对 `firstVertex` 的 32 位索引引用；位置/法线 Z 取反、切线 `(tx, ty, -tz, -tw)`、节点矩阵 $M' = S \cdot M \cdot S$、索引 `(i0, i1, i2)` → `(i0, i2, i1)` 保证正面 CW、UV 不翻转；节点按父先于子拓扑序，负缩放节点置 `hasNegativeScale = true`；无 `NORMAL` 时计算面积加权平滑法线（退化兜底 `(0, 1, 0)`）；拒绝 `extensionsRequired` 中不支持的扩展与非 `TRIANGLES` 图元。
  6. **生命周期、槽位合并事件队列与延迟回收**：显式引用计数与 `AddRef`，无效/重复 `Unload` 返回 `InvalidHandle` 不下溢；`ReloadModel` 采用交换式依赖提交（失败保留旧数据）；`Reload*`/`Unload*` 归零后旧缓冲移入 `retireList` 至 `FlushRetired()`/`Shutdown()` 释放；事件队列按槽位合并（上界 = `maxResourceCount`，绝不溢出丢事件）；句柄 generation 耗尽后槽位永久退役。
  7. **1.0 线程安全矩阵**：`Create`/`Shutdown`/`FlushRetired` 主线程独占；`Load*`/`Reload*`/`Unload*`/`AddRef`/`Get*`/`IsValid`/`GetState`/`GetStats` 主线程串行；`DrainEvents`/`GetPendingEventCount` 单消费者线程安全（1.0 用 `std::atomic_flag` 自旋锁）。
- **理由**：在完全遵守 `ADR-0001`/`0002`/`0004` 硬性约束下以最小第三方增量（约 `0.48 MB`）实现 1.0 全部目标，并通过内部私有解码器分发层隔离格式扩展变化点。

## 6. 后果

- **带来的约束**：
  - `Source/Resource/Include/MJQ/Resource/**` 严禁包含 `<stb_image.h>`、`<cgltf.h>`、`<windows.h>` 或任何 `RHI` 头；安装树（`out/i/`）零第三方头；`MJQEngine[d].dll` 导出表零 `stbi_*`/`cgltf_*` 符号。
  - 下游 `Renderer` 在渲染线程帧初须先调用 `DrainEvents()` 同步 GPU 资源，主线程在确认消费完成后调用 `FlushRetired()` 释放旧 CPU 缓冲；绘制 `hasNegativeScale == true` 的节点实例时须翻转绕序。
  - 虚拟路径与 `cgltf` 外部 URI 必须经路径拒绝清单校验（拦截绝对路径、盘符相对路径、UNC、保留设备名、尾随点/空格、`..` 穿越与绝对 URL）。
- **风险**：
  - `stb_image` 默认分配不经过 `Core::Allocator` 且解码期存在 2 倍峰值内存（通过 `Stat` 预检、`stbi_info_from_memory` 与像素上限缓解）。
  - 无 `TANGENT` 的网格以 `(1, 0, 0, 1)` 占位，后续 `Renderer` 接入法线贴图时需使用 MikkTSpace 或片元导数切线。
- **以后可能需要重新评估的条件**：
  - 接入后台工作线程异步加载时，评估将 `DrainEvents` 自旋锁升级为 `std::mutex` 或无锁结构。
  - 后续需要支持 HDR（追加 `RGBA32Float` 枚举并开启 `STBI_ONLY_HDR`）、OBJ（`fast_obj`）、FBX（`ufbx`）或 KTX2/DDS 时，在内部 `Decoders/` 按需新增解码器与对应第三方评估。

## 7. 交叉评审意见摘要

2026-12-23 由独立异源模型 `Claude Sonnet 5.5` 完成只读交叉评审，结论：**修改后通过**。主方案 `PROP-0010` v2 已全部采纳 `R01`–`R22`（消除 `*View` 中 `std::span` 成员、改用槽位合并事件队列、完善图片缓存键与通道规则、统一 `ModelView` 子区间与 `hasNegativeScale`、增加 `retireList` 延迟回收与线程安全矩阵、明确 `ReloadModel` 交换式提交与 `AddRef`、补全路径拒绝清单/安全上限/glTF 特性边界表、修正两份第三方库评估的分配器与符号隔离表述）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-23
- **取代的 ADR**：无

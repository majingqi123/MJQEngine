---
Title: Resource 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 2 Resource 模块的公共头文件布局、stb_image/cgltf 隔离接入、路径安全与图片缓存键、glTF 2.0 左手系转换契约、槽位合并事件队列与延迟回收机制
ReadWhen: 使用 Resource 模块，或设计依赖 CPU 资产句柄、模型/图片/着色器加载与失效事件队列的上层 Scene/Renderer/Runtime 模块时
Status: Approved
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Related: ADR-0009, ADR-0005, ADR-0006, ADR-0007, ADR-0004, ADR-0002, ADR-0001, ../SystemArchitecture.md, Core.md, Platform.md, RHI.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md, ../../Standards/ThirdPartyPolicy.md
---

# Resource 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0009`（`REQ-0010` v2 / `PROP-0010` v2）编写，已于 2026-12-24 随 `REQ-0010` 关卡 4 验收通过正式生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 2，`MJQResource` / `MJQ::Resource`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：`PUBLIC` 仅依赖 Layer 0 `MJQ::Core`；`PRIVATE` 依赖 Layer 1 `MJQ::Platform` 及私有第三方库 `stb_image`/`cgltf`；**严禁依赖 `RHI`、`Debug`、`Scene`、`Renderer` 或 `Runtime`**。
- **第三方隔离**：
  - **`stb_image v2.34`**（Commit `21866938dc8288aec83f31bb02e655a0d3847cd7`）：位于 `ThirdParty/StbImage/`，仅在 `Source/Resource/Src/Decoders/StbImageDecoder.cpp` 内以 `STB_IMAGE_IMPLEMENTATION` + `STB_IMAGE_STATIC` + `STBI_NO_STDIO` + `STBI_ONLY_{PNG,JPEG,BMP,TGA}` 编译；禁调 `stbi_set_flip_vertically_on_load` 等全局状态函数；使用默认无状态 `malloc/free` 解码后拷贝至 `Core::Allocator` 缓冲并立即 `stbi_image_free`。
  - **`cgltf v1.15`**（Tag `v1.15`，Peeled Commit `360db1a95480fe102ae9c69b27c5d101167ff5ba`）：位于 `ThirdParty/Cgltf/`，仅在 `Source/Resource/Src/Decoders/CgltfModelDecoder.cpp` 内编译，通过 `cgltf_options.memory` 桥接 `Core::Allocator`、`cgltf_options.file` 桥接 `Platform::FileSystem` 与路径安全校验，并强制调用 `cgltf_validate`。
  - **零泄漏约束**：`Source/Resource/Include/MJQ/Resource/**` 100% 纯 ASCII、自包含，不包含 `<stb_image.h>`、`<cgltf.h>`、`<windows.h>` 或任何 `RHI` 头；安装树零第三方头；`MJQEngine[d].dll` 导出表零 `stbi_*`/`cgltf_*` 符号。
- **ABI 与异常契约**：严守 `ADR-0002` E1（禁异常/RTTI，全 `noexcept`）与 `SystemArchitecture.md` §4.2–4.3（`ResourceManager` 仅含 `Impl* m_impl`；所有 `*View` 均为纯 POD 指针+计数对，零 `std::span` 或任何 STL 成员；`DrainEvents` 使用 `(outEvents, capacity)` 出参）。

## 2. 公共头文件布局

聚合入口为 `<MJQ/Resource/Resource.h>`，包含以下 6 个公共头文件（命名空间 `MJQ::Resource`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `ResourceError.h` | `enum class ResourceError : std::uint32_t`（`768..779`）、`ToErrorCode`、`ResourceErrorToString`、`MakeResourceError` | 映射 `Core::ErrorCode::ResourceBase`（768 起），零修改 `Source/Core/` |
| `ResourceTypes.h` | `ResourceKind`、`ResourceState`、`ResourceEventType`、`ResourceHandle`（16B）、`ResourceEvent`（32B）、`ResourceStats`、`ResourceConfig` | 强类型枚举、POD 事件载荷、统计快照与安全上限配置 |
| `ResourceHandles.h` | `BlobHandle`、`ShaderHandle`、`ImageHandle`、`ModelHandle` | 基于 `Core::Handle<Tag, std::uint64_t>` 的 4 类 64 位强类型世代句柄 |
| `ResourceData.h` | `BlobView`、`ShaderSourceFormat`、`ShaderStageHint`、`ShaderView`、`ImagePixelFormat`、`ImageLoadOptions`、`ImageView`、`AlphaMode`、`ModelVertex`（48B）、`MeshPrimitiveView`、`MaterialDataView`、`ModelNodeView`、`ModelView` | 全部为纯 POD 指针+计数对，零 `std::span`/STL 成员 |
| `ResourceManager.h` | `ResourceManager`（仅含 `Impl* m_impl`，禁拷贝、可 `noexcept` 移动） | 显式资源管理器生命周期、加载/引用/重载/卸载、只读视图查询、事件出队、延迟回收与统计 |
| `Resource.h` | — | `Resource` 模块全量聚合头 |

## 3. 路径安全、图片缓存键与像素契约

- **虚拟路径拒绝清单**：基于 `Platform::FileSystem::NormalizePath` 归一化并拒绝绝对路径、盘符相对路径（如 `C:foo`）、UNC、`..` 越出 `assetRoot`、Windows 保留设备名、尾随点/空格；`cgltf` 外部 URI 在校验前执行 `%XX` 百分号解码并拒绝绝对 URL。读取文件前先通过 `QueryFileStat` 校验大小 ≤ `maxFileSizeBytes`。
- **着色器扩展名推断**：`.glsl`/`.vert`/`.frag`/`.comp`/`.geom`/`.tesc`/`.tese` → `GlslSource`（推断对应 `ShaderStageHint`）；`.spv` → `Spirv`；`.dxil` → `Dxil`。
- **图片缓存键与通道规整**：
  - 缓存键为 `<normPath>|rgba=<0/1>|srgb=<0/1>`；内嵌图片为 `<modelNormPath>#image:<index>|rgba=<0/1>|srgb=<0/1>`（禁止单独 `ReloadImage`，返回 `InvalidArgument`）。
  - 像素输出恒为 **top-down** 紧密排列（`rowPitchBytes == width * channels`）；`forceRgba=true` 统一输出 4 通道 `RGBA8`；`forceRgba=false` 时 1 通道→`R8Unorm`、2 通道→`RG8Unorm`、3 通道自动补 Alpha=255 升为 `RGBA8`、4 通道→`RGBA8`；16 位/调色板 PNG 统一降为 8 位。

## 4. glTF 2.0 左手系转换与数据布局

- **数组布局**：`ModelView` 持有全局连续数组，`MeshPrimitiveView` 通过 `firstVertex`/`vertexCount`/`firstIndex`/`indexCount` 引用子区间，索引为相对 `firstVertex` 的 32 位局部索引；`static_assert(sizeof(ModelVertex) == 48U)`。
- **左手系与正面 CW 转换**：位置/法线 Z 取反；切线 `(tx, ty, -tz, -tw)`；节点矩阵 $M' = S \cdot M \cdot S$（列主序翻转 `(0,2)(1,2)(2,0)(2,1)` 符号）；三角形索引先交换为 `(i0, i2, i1)` 保证正面 CW，缺省 `NORMAL` 在翻转后索引上计算面积加权平滑法线（退化零长度兜底 `(0, 1, 0)`）；UV 不翻转。
- **节点与材质**：仅解析默认 `scene`（无默认取 `scenes[0]`，无 `scenes` 取全部根节点），按父先于子拓扑序；行列式 `< 0` 的节点标记 `hasNegativeScale = true`（由 `Renderer` 绘制该实例时翻转绕序）。`baseColor`/`emissive` 标为 sRGB，其余标为线性。
- **特性边界**：支持 `.gltf`/`.glb`、`data:` URI、稀疏 accessor、`TRIANGLES` 图元；忽略 `TEXCOORD_1+`、`COLOR_0`、动画/蒙皮、相机/灯光、`KHR_texture_transform` 与采样器参数；拒绝 `extensionsRequired` 与非 `TRIANGLES` 图元（返回 `UnsupportedFormat`）。

## 5. 生命周期、槽位合并队列与线程安全矩阵

- **引用计数与交换式 `Reload`**：`Load*` 命中递增 `refCount`；`AddRef` 供外部长期持有 `MaterialDataView` 纹理引用；重复/无效 `Unload*` 返回 `InvalidHandle` 不下溢。`ReloadModel` 采用交换式依赖提交（失败保留旧数据与旧依赖，成功提交前预先预留全部 retire 容量）。
- **延迟回收与槽位合并事件队列**：`Unload*`/`Reload*` 旧缓冲移入 `retireList` 至 `FlushRetired()`/`Shutdown()` 释放；事件队列按槽位合并（容量上界 = `maxResourceCount`，绝不溢出丢事件）；句柄 `generation` 达上限后槽位永久退役。
- **1.0 线程安全矩阵**：

| API | 1.0 允许调用线程 | 说明 |
|---|---|---|
| `Create` / `Shutdown` / `FlushRetired` | 主线程（独占） | `Shutdown()` 预留后台工作线程汇合点 |
| `Load*` / `Reload*` / `Unload*` / `AddRef` / `Get*` / `IsValid` / `GetState` / `GetStats` | 主线程（串行） | 未经外部同步不可并发修改 |
| `DrainEvents` / `GetPendingEventCount` | 单消费者线程安全 | 1.0 使用 `std::atomic_flag` 自旋锁同步（`RecycleDrainedSlots` 仅锁内读取 `pendingQueued`） |

## 6. 最小使用示例

```cpp
#include <MJQ/Resource/Resource.h>

MJQ::Core::Result<void> LoadAndDrainExample(const char* assetRoot) noexcept
{
    using namespace MJQ::Resource;
    auto mgrResult = ResourceManager::Create({.assetRoot = assetRoot});
    if (mgrResult.HasError())
    {
        return mgrResult.GetError();
    }
    ResourceManager manager = std::move(mgrResult.Value());

    auto imageResult = manager.LoadImage("Textures/Albedo.png", {.forceRgba = true, .srgb = true});
    if (imageResult.HasValue())
    {
        auto view = manager.GetImage(imageResult.Value());
        (void)view;
        (void)manager.UnloadImage(imageResult.Value());
    }

    ResourceEvent events[16]{};
    (void)manager.DrainEvents(events, 16U);
    manager.FlushRetired();
    manager.Shutdown();
    return {};
}
```

## 7. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-24 | 初版批准（随 `REQ-0010` / `PROP-0010` v2 / `ADR-0009` 验收通过生效）。 |

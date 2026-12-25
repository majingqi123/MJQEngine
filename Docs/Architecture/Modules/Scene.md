---
Title: Scene 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 3 Scene 模块的显式 SceneWorld（Impl*）、64 位世代 Entity 句柄、纯数据组件稀疏集唯一存储、双向侵入式深度脏桶、零查表只读帧提取视图及 DecomposeTrs/InstantiateModel 契约（纯 C++20 零第三方库）
ReadWhen: 使用 Scene 模块，或设计依赖实体层级、变换、相机/模型/光照组件或只读帧提取视图的上层 Runtime/应用层时
Status: Approved
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-25
Related: ADR-0010, ADR-0009, ADR-0008, ADR-0005, ADR-0004, ADR-0002, ADR-0001, ../SystemArchitecture.md, Core.md, Debug.md, Resource.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md
---

# Scene 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0010`（`REQ-0011` v2 / `PROP-0011` v4）编写，已于 2026-12-25 随 `REQ-0011` 关卡 4 验收通过正式生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 3，`MJQScene` / `MJQ::Scene`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::Resource` 与 `MJQ::Debug`；纯 C++20 零第三方库自研；**严禁依赖 `Platform`、`RHI`、`Renderer` 或 `Runtime`**。
- **公共头文件纯洁性**：`Source/Scene/Include/MJQ/Scene/**` 保持 100% 纯 ASCII、自包含，不包含 `<windows.h>`、第三方头或内部实现头。
- **ABI 与异常契约**：严格遵守 `ADR-0002` E1（禁用异常与 RTTI，公共 API 与析构/移动全 `noexcept`）与 `ADR-0004` 零 `C4251` 边界（`SceneWorld` 仅含 `Impl* m_impl`；全部组件与 `*EntryView` 为纯 POD，零 `std::span` 或任何 STL 成员）。
- **1.0 线程契约**：`SceneWorld` 非线程安全，仅由主/逻辑线程串行调用。`Runtime` 在帧提取前统一调用 `UpdateTransforms()`，提取阶段通过 `const` 只读 `*EntryView` 拷贝至 `Renderer::RenderSceneView` 快照。
- **内存与容量估算**：内部缓冲全部经注入的 `Core::Allocator*`（空时回退模块静态 `Core::SystemAllocator`）在 `Create()` 时一次性预分配。单实体槽位约 250 字节；默认 `maxEntityCount = 16384` 时预分配约 4 MiB（多 `SceneWorld` 实例线性叠加），实时总字节数通过 `SceneStats::totalMemoryBytes` 暴露。

## 2. 公共头文件布局

聚合入口为 `<MJQ/Scene/Scene.h>`，包含以下 6 个公共头文件（命名空间 `MJQ::Scene`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `SceneError.h` | `enum class SceneError : std::uint32_t`（`1280..1291`）、`ToErrorCode`、`SceneErrorToString`、`MakeSceneError` | 占用 `Core::ErrorCode::SceneBase`（`1280..1535`），零修改 `Source/Core/` |
| `SceneTypes.h` | `Entity`（64 位世代句柄）、`kMaxEntityNameLength`（63）、`kAllModelNodes`（`0xFFFFFFFF`）、`SceneConfig`、`SceneStats`、`SceneDebugDrawOptions` | 实体句柄、配置上限、统计快照与调试绘制选项 |
| `SceneComponents.h` | `TransformData`、`WorldTransformData`、`CameraProjection`、`CameraComponent`、`ModelComponent`、`LightType`、`LightComponent`、`SkyboxMode`、`SceneEnvironment` | 1.0 全纯 POD 纯数据组件与场景环境配置 |
| `SceneViews.h` | `CameraEntry`/`CameraEntryView`、`ModelEntry`/`ModelEntryView`、`LightEntry`/`LightEntryView` | 面向帧提取的零查表只读连续视图（内嵌缓存世界变换与层级激活状态） |
| `SceneWorld.h` | `class SceneWorld`（仅含 `Impl* m_impl`） | 显式场景宿主（禁拷贝、可 `noexcept` 移动，主类命名避免与命名空间同名歧义） |
| `Scene.h` | — | `Scene` 模块全量聚合头 |

## 3. 实体、双向侵入式脏桶与变换层级

- **配置校验**：`SceneConfig` 校验 `1 <= maxEntityCount <= Entity::kMaxIndex`、`1 <= maxHierarchyDepth <= 256`、`maxCameraCount`/`maxModelCount`/`maxLightCount <= maxEntityCount`（允许为 `0`），并通过 `size_t` 溢出检查；分配失败按逆序原子回滚。
- **名称、标签与世代退役**：实体名称仅保留可见 ASCII `[0x20, 0x7E]`（其余替换为 `'?'`），超长截断至 63 字节；`GetName` 返回指向槽位缓冲的 `const char*`（有效至销毁/`Clear`/`Shutdown`）。`tag` 为轻量 `uint32_t`（默认 `0`）。销毁时先判定 `generation == Entity::kMaxGeneration`，达上限则永久退役并计入 `retiredSlotCount`，否则 `Entity::NextGeneration()` 复用槽位。
- **层级激活与脏标记不变量**：
  - `CreateEntity` 初值 `activeSelf = true`、`activeInHierarchy = (parent ? parent.activeInHierarchy : true)`；根实体干净且世界矩阵为单位阵，非根实体一律入深度脏桶。
  - 核心不变量：**存活节点脏 ⇒ 其整棵子树均脏**。所有脏节点通过 `dirtyPrevEntityIndex`/`dirtyNextEntityIndex` 挂入 `dirtyBucketHead[depth]`，重挂子树与 `DestroyEntity` 均 O(1) 摘除。
  - 所有清脏位路径（`GetWorldTransform` 惰性同步、`UpdateTransforms()`、`SetParent` 预同步）统一调用 `RecomputeWorldAndSyncEntries(slot)`，同源刷新世界矩阵与组件条目缓存。
  - `UpdateTransforms()` 按 `0..maxObservedDirtyDepth` 顺序刷新并复位 `maxObservedDirtyDepth = 0`。
- **`const` 读写分离**：`GetWorldTransform(Entity)` 为非 `const`（脏时沿祖先链惰性同步）；`GetCachedWorldTransform(Entity) const` 与 `IsTransformDirty(Entity) const` 为 O(1) 纯只读查询。
- **`SetParent` 原子流程**：先完成环检测、迭代子树高度深度校验（`newParentDepth + 1 + subtreeHeight <= maxHierarchyDepth`）以及 `keepWorldTransform` 父逆矩阵校验（不可逆返回 `SingularTransform = 1291`），全部通过后再改链并迭代更新深度/激活/脏桶；若分解结果含剪切则经 `Logger` 记录警告。

## 4. 纯数据组件、零查表视图与环境配置

- **唯一存储与零查表视图**：`Camera`、`Model`、`Light` 数据仅存于各自稀疏集的 `dense[]` 条目中（无第二份副本）。`Add*` 从实体槽位拷贝世界矩阵与激活初值，`Set*` 原位修改，删除采用 swap-and-pop 并回写 `sparse`。`*EntryView` 直接暴露 `dense[]` 指针与计数，有效至下次结构性变更、`Clear()` 或销毁。
- **相机、光照与天空盒约定**：
  - 相机、方向光与聚光灯均沿实体世界变换 **`+Z` 前向轴**；
  - `CameraComponent::aspectRatio <= 0` 表示由消费方自动采用目标视口/交换链宽高比；
  - `LightComponent` 颜色为线性 RGB（`>= 0`），`intensity >= 0`，Point/Spot 须 `range > 0`，Spot 半角须满足 `0 < inner <= outer < kHalfPi`；
  - `GetMainCamera()` 未指定或已失效/停用时自动回退至 `activeInHierarchy && enabled` 且 `priority` 最高的相机（同优先级按 `entity.Index()` 升序确定性选取）；
  - `SceneEnvironment::skyboxFaces[6]` 按 `+X/-X/+Y/-Y/+Z/-Z` 顺序对齐 `RHI` `TexCube`。

## 5. `DecomposeTrs`、`InstantiateModel` 与 `SubmitDebugDraw`

- **`DecomposeTrs`**：内部实现 Shepperd 分支 `Mat3 -> Quat` 与尺度无关负缩放判定（仅当三轴缩放均 `> kEpsilon` 时按归一化基矩阵行列式 `< 0` 翻转 X 轴缩放与基向量，避免 `0.01`/`0.001` 等小尺度镜像丢失反射；单轴近零时叉积补全第三正交基保留旋转；多轴近零回退单位四元数；剪切误差 `> 1e-3F` 置 `outHadShear` 并正交化近似）。
- **`InstantiateModel`**：先调用 `resourceManager.GetModel(modelHandle)`（无效或空节点返回 `InvalidResource`），再校验 `parent` 与 `outNodeCapacity`，随后原子预检实体、`ModelComponent` 容量与含包装根深度（失败不写入 `outNodeEntities`，不残留半成品；成功仅写入前 `nodeCount` 项）。`rootCount == 1` 直接返回该根，`rootCount > 1` 创建空包装根并返回包装根。
- **`SubmitDebugDraw`**：纯 `const` 方法（依赖已同步世界矩阵），跳过 `activeInHierarchy == false` 实体；`debugContext == nullptr` 为空操作；`resourceManager == nullptr` 时仅跳过模型包围盒；相机 `aspectRatio <= 0` 使用 `options.fallbackAspectRatio`。
- **1.0 已知限制**：
  1. 镜像矩阵分解固定取负 X 轴，1.0 静态/程序化场景下稳定可用，未来引入骨骼/关键帧插值动画时需重新评估符号连续性；
  2. `keepWorldTransform` 仅对可无损表示为 TRS 的父子变换精确，含剪切矩阵经正交近似并记录警告；
  3. 整模型挂载（`kAllModelNodes`）与单节点挂载（`InstantiateModel` 展开所得）**严格互斥**（整模型由渲染端按 `entityWorld * nodeAccumulatedLocal` 绘制）；
  4. `SceneWorld` **统一不持有** `ModelComponent::model` 与 `SceneEnvironment::skyboxFaces[6]` 的 `ResourceManager` 引用计数，句柄世代失配由消费方跳过或回退；
  5. 1.0 不含场景文件序列化/反序列化与组件生命周期回调（`OnStart`/`OnUpdate`）。

## 6. 最小使用示例

```cpp
#include <MJQ/Scene/Scene.h>

MJQ::Core::Result<void> BuildBasicScene() noexcept
{
    using namespace MJQ::Scene;
    auto worldResult = SceneWorld::Create();
    if (worldResult.HasError())
    {
        return worldResult.GetError();
    }
    SceneWorld world = std::move(worldResult.Value());

    auto camEntity = world.CreateEntity("MainCamera");
    if (camEntity.HasError())
    {
        return camEntity.GetError();
    }
    (void)world.SetLocalPosition(camEntity.Value(), MJQ::Core::Math::Vec3{0.0F, 1.0F, -5.0F});
    (void)world.AddCamera(camEntity.Value(), CameraComponent{});

    world.UpdateTransforms();
    const CameraEntryView cameras = world.GetCameras();
    (void)cameras;
    return {};
}
```

## 7. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-25 | 初版批准（随 `REQ-0011` / `PROP-0011` v4 / `ADR-0010` 验收通过生效）。 |

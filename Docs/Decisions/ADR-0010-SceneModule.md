---
ID: ADR-0010
Title: Scene 模块设计与数据模型决策
Summary: 确定 MJQEngine Layer 3 Scene 模块的显式 SceneWorld（Impl*）、64 位世代 Entity 句柄、纯数据组件稀疏集唯一存储、双向侵入式深度脏桶、零查表只读帧提取视图及 DecomposeTrs/InstantiateModel 契约（纯 C++20 零第三方库）
ReadWhen: 设计或实现 Scene 模块，以及上层 Runtime/应用层对接实体层级、变换、相机/模型/光照组件或只读帧提取视图时
Status: Approved
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Related: PROP-0011, REQ-0011, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0008, ADR-0009
Supersedes:
SupersededBy:
---

# ADR-0010 Scene 模块设计与数据模型决策

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成 Layer 0 `Core`（`ADR-0005`）、Layer 1 `Platform`（`ADR-0006`）与 `RHI`（`ADR-0007`）、Layer 2 `Debug`（`ADR-0008`）与 `Resource`（`ADR-0009`）。按 `ADR-0004` 与 `SystemArchitecture.md` 的单向 DAG，Layer 3 `Scene`（`MJQScene` / `MJQ::Scene`）为上层 `Runtime` 与应用层提供场景、实体、组件、变换层级及面向帧提取的只读遍历视图，严禁反向依赖 `RHI`、`Renderer`、`Platform` 或 `Runtime`。

`REQ-0011`（版本 2）锁定 1.0 范围：L 级、纯数据组件（无组件级 `OnStart`/`OnUpdate` 回调）、内置组件清单为 `Transform`（含父子层级）+ `Camera` + `Model/Mesh` 引用 + 基础光照（`Directional`/`Point`/`Spot`）+ 场景级天空盒与环境光配置、兼顾单实体挂载 `ModelHandle` 与 `InstantiateModel` 辅助展开 `Resource::ModelView` 节点树、不支持场景序列化/反序列化但支持多独立实例、纯 C++20 零第三方库自研。

## 2. 要解决的问题

1. 在严守单向 DAG（`PUBLIC` 仅依赖 `Core`/`Resource`/`Debug`，零修改 `Source/Core/`）、零 `C4251` 与零 STL 成员 ABI、E1 无异常/RTTI 及全 `noexcept` 约束下，冻结 `MJQ::Scene` 公共 API 与数据模型。
2. 提供高效、确定性、无状态不一致的脏标记变换层级刷新与 `activeSelf`/`activeInHierarchy` 双态激活传播机制。
3. 明确 glTF 2.0 节点矩阵的 `DecomposeTrs`（含小尺度镜像负缩放与剪切）、`InstantiateModel` 原子展开、两种挂载互斥契约，以及面向 `Runtime` 帧提取的零查表只读视图。

## 3. 候选方案

详细对比见 [PROP-0011](../../Work/Proposals/PROP-0011-SceneModule.md)：

- **方案 A（采用）**：句柄化稀疏集 / 紧凑数据池（显式 `SceneWorld` + `Impl*`、64 位世代 `Entity` 句柄、双向侵入式深度脏桶、组件稀疏集唯一存储 + 内嵌世界变换缓存的 `*EntryView`）。
- **方案 B**：传统面向对象节点指针树（精简 SceneGraph）。
- **方案 C**：类型擦除通用组件注册表（自研通用动态 ECS）。

## 4. 方案对比

| 维度 | 方案 A（采用） | 方案 B（指针树） | 方案 C（动态 ECS） |
|---|---|---|---|
| 性能 | 优（连续内存、脏桶增量更新、零分配/零查表帧提取） | 中/弱（指针跳转、缓存不友好） | 优（多一层类型擦除开销） |
| 开发成本 | 低～中（固定 1.0 组件集） | 低（但补齐世代安全与零分配视图后复杂） | 高（无 RTTI 下需自研跨 DLL 类型 ID） |
| 维护成本 | 低（零 RTTI、零模板跨 ABI 风险） | 中（节点膨胀、递归深树隐患） | 高（类型擦除缺陷隐蔽） |
| 架构兼容性 | 极高（与 `Core`/`Debug`/`Resource` ABI 风格一致） | 中（难以兼顾零 `C4251` 与扁平视图） | 低～中（易触碰 ABI 与 E1 边界） |
| 扩展性 | 好（帧提取、延迟管线、多线程快照零返工） | 弱（多线程快照后期需大改） | 好，但 1.0 过度设计 |

## 5. 决策

- **采用**：**方案 A**（显式 `SceneWorld` + 句柄化稀疏集 + 双向侵入式深度脏桶 + 零查表缓存视图）。
- **核心架构与公共 API 契约**：
  1. **公共头文件布局（6 个纯 ASCII、自包含、零 STL 成员头）**：`SceneError.h`（`1280..1291`，映射 `Core::ErrorCode::SceneBase`）、`SceneTypes.h`（`Entity`、`kMaxEntityNameLength=63`、`kAllModelNodes=0xFFFFFFFF`、`SceneConfig`、`SceneStats`、`SceneDebugDrawOptions`）、`SceneComponents.h`（纯 POD 组件与场景环境，不含 `castShadows`）、`SceneViews.h`（`CameraEntryView`/`ModelEntryView`/`LightEntryView` 纯 POD 指针+计数对）、`SceneWorld.h`（主类 `MJQ::Scene::SceneWorld`，仅含 `Impl* m_impl`，禁拷贝、可 `noexcept` 移动，避免与命名空间同名歧义）、`Scene.h`（聚合头）。
  2. **配置、统计与错误码**：`SceneError` 含 12 个错误码（`InvalidArgument = 1280` ～ `SingularTransform = 1291`）。`SceneConfig` 校验 `1 <= maxEntityCount <= Entity::kMaxIndex`、`1 <= maxHierarchyDepth <= 256` 及 `maxCameraCount`/`maxModelCount`/`maxLightCount <= maxEntityCount`（允许为 `0`），非空 `allocator`/`logger`/`debugContext` 须长于 `SceneWorld`。`SceneStats` 暴露存活/退役/活跃实体数、三类组件数、脏节点数、最近刷新数与总字节数。
  3. **组件唯一存储与零查表视图**：`Camera`/`Model`/`Light` 数据**仅存于对应稀疏集的 `dense[]` 条目中（无第二份副本）**。每个 `*Entry` 内嵌 `worldMatrix`、`worldPosition`、`activeInHierarchy`、`worldNegativeScale`；`Add*` 从实体槽位拷贝初值，`Set*` 原位修改，`RecomputeWorldAndSyncEntries(slot)` 统一刷新所有脏位清除路径。
  4. **双向侵入式深度脏桶与 `const` 读写分离**：
     - 槽位维护 `dirtyPrevEntityIndex`/`dirtyNextEntityIndex` 双向链表与 `dirtyBucketDepth`/`inDirtyBucket`，核心不变量为“存活节点脏 ⇒ 整棵子树均脏”。
     - `CreateEntity` 中 `activeSelf = true`、`activeInHierarchy = (parent ? parent.activeInHierarchy : true)`；根实体干净且世界矩阵为单位阵，非根实体一律 `MarkSubtreeDirty` 入桶。
     - 重挂脏子树与销毁脏节点均 O(1) 从旧桶摘除；`maxObservedDirtyDepth` 随入桶更新，在 `UpdateTransforms()` 结束后复位为 `0`。
     - 拆分非 `const` 的 `GetWorldTransform(Entity)`（惰性同步）与 `const` O(1) 的 `GetCachedWorldTransform(Entity) const` + `IsTransformDirty(Entity) const`；`Runtime` 在帧提取前统一调用 `UpdateTransforms()`，提取期间纯只读遍历。
  5. **`SetParent` 原子性与 `DecomposeTrs`**：
     - 先做环检测与子树高度深度上限校验；`keepWorldTransform=true` 先经 `RecomputeWorldAndSyncEntries`（幂等刷新缓存，不改可观察状态）再求父世界矩阵逆，不可逆返回 `SingularTransform`（不改动任何链），含剪切经 `Logger` 记警告。
     - 内部实现 Shepperd 分支 `Mat3 -> Quat` 与 `DecomposeTrs`：剪切容差 `1e-3F`；仅当三轴长度均 `> kEpsilon` 时以尺度无关的 `det / (sx * sy * sz) < 0.0F` 判定负缩放并翻转 X 轴；单轴近零时叉积补全第三轴保留旋转，两轴及以上近零回退单位四元数且退化分支不做符号翻转。
  6. **`InstantiateModel`、挂载互斥与引用计数条款**：
     - 先取 `ModelView`（无效或空节点返回 `InvalidResource`），再验 `parent` 与 `outNodeCapacity`；原子预检实体、`ModelComponent` 容量与含包装根的最大深度（失败不写 `outNodeEntities`，成功仅写前 `nodeCount` 项）；单根返回该根，多根创建空包装根挂于 `parent` 并返回包装根。
     - 整模型挂载（`kAllModelNodes`，渲染端按 `entityWorld * nodeAccumulatedLocal`）与单节点挂载（`nodeIndex = i`，仅用 `entityWorld`）**严格互斥**。
     - `SceneWorld` **统一不持有** `ModelComponent::model` 与 `SceneEnvironment::skyboxFaces[6]` 的 `ResourceManager` 引用计数，世代失配由消费方跳过或回退默认背景。
  7. **组件约定与 `SubmitDebugDraw`**：相机/方向光/聚光灯均沿世界 `+Z` 前向轴；`CameraComponent::aspectRatio <= 0` 由消费方取目标视口宽高比；聚光灯角度为半角且 `0 < inner <= outer < kHalfPi`；同优先级主相机按 `entity.Index()` 升序确定性回退；`SubmitDebugDraw` 为 `const`，跳过停用实体，`resourceManager == nullptr` 仅跳过模型包围盒，并使用 `options.fallbackAspectRatio` 绘制无显式宽高比的相机视锥。
  8. **世代退役与 1.0 线程契约**：销毁时先判定 `slot.generation == Entity::kMaxGeneration` 再退役（不依赖 `NextGeneration()` 回绕）。1.0 `SceneWorld` 非线程安全，仅由主/逻辑线程串行调用。

## 6. 后果

- **带来的约束**：
  - 严禁在 `Source/Scene/Include/**` 引入任何 STL 成员或第三方头；零修改 `Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/` 公共 API。
  - 所有清脏位路径必须经 `RecomputeWorldAndSyncEntries(slot)` 统一更新组件条目缓存。
  - `Runtime`/`Renderer` 必须遵守整模型与单节点挂载互斥契约，并在帧提取前调用 `UpdateTransforms()`。
- **风险**：
  - 镜像矩阵固定取负 X 轴在未来骨骼/关键帧插值动画中可能产生符号跳变；
  - `keepWorldTransform` 遇到含剪切父子关系时为有损近似（已记警告并写入契约）；
  - 默认 16384 实体每槽位约 250B（约 4 MiB），多实例并存时线性增长（可在 `SceneConfig` 显式调优）。
- **以后可能需要重新评估的条件**：
  - 引入骨骼动画/关键帧插值时重新评估负缩放符号连续性；
  - 应用层确需用户自定义动态 POD 组件时评估演进为类型擦除组件池；
  - 引入独立渲染线程时在 `Runtime` 层引入双缓冲 `RenderSceneView` 快照（无需破坏 `SceneWorld` 公共 ABI）。

## 7. 交叉评审意见摘要

`PROP-0011` 经异源独立模型 **Claude Sonnet 5.5（Medium）** 执行共 **4 轮**只读交叉评审：

- **第 1 轮（v1）**：认可方案 A 选型与 DAG/ABI 方向；提出 R01～R07（必须修改）、R08～R11（建议修改）、R12（仅供参考），全部采纳修订至 v2（含主类改名 `SceneWorld`、删除 `castShadows`、新增 `tag`、`SingularTransform`、补全 `*EntryView`/`SceneStats`/`SceneDebugDrawOptions` 等）。
- **第 2 轮（v2）**：确认 R01～R12 全部落实；新发现 N01～N03（必须修改：统一 `RecomputeWorldAndSyncEntries`、双向侵入式脏桶、`CreateEntity` 入桶与 `maxObservedDirtyDepth` 复位）及 N04～N07，全部采纳修订至 v3。
- **第 3 轮（v3）**：确认 N01～N07 全部落实；新发现 M01（必须修改：尺度无关相对行列式判定）及 M02～M03，全部采纳修订至 v4。
- **第 4 轮（v4）**：确认 M01～M03 全部落实，七维度（方案适用项）无新阻断项，最终结论：**`通过`**（P01 仅供参考，已在本文 §5.6 保持措辞一致）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-24
- **取代的 ADR**：无

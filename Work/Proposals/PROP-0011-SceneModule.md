---
ID: PROP-0011
Version: 4
Title: Scene 模块设计方案
Summary: 采用句柄化稀疏集与紧凑数据池设计 Layer 3 Scene 模块（纯 C++20 零第三方库），支持纯数据组件、深度脏桶变换层级、glTF 模型挂载/展开与零分配只读帧提取视图
ReadWhen: 审批本方案时；实施对应任务时
Status: Approved
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Level: L
Related: REQ-0011, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0008, ADR-0009
---

# PROP-0011 Scene 模块设计方案

> **状态说明**：本方案 v4 已于 2026-12-24 通过异源模型第 4 轮独立复核（结论：通过）及负责人关卡 2 审批，已转写为 [ADR-0010](../../Docs/Decisions/ADR-0010-SceneModule.md)。

## 1. 问题

- **对应需求**：[REQ-0011](../Requests/REQ-0011-SceneModule.md)（版本 2，`Confirmed`）
- **要解决的问题**：设计 Layer 3 `MJQ::Scene` 模块的核心数据架构、变换层级与激活传播机制、1.0 纯数据组件与场景环境模型、glTF 模型挂载/展开契约及只读帧提取视图，严守单向 DAG（`PUBLIC` 仅依赖 `Core`/`Resource`/`Debug`）、零 `C4251` ABI、E1（无异常/RTTI）与多线程渲染数据隔离。
- **决策点**：本方案需要负责人决定的具体问题如下（均已给出推荐结论）：
  1. **核心存储架构与主类命名**：采纳**方案 A（64 位 `Entity` 世代句柄 + 稀疏集/紧凑数据池 + `SceneWorld::Impl*`）**，并将主类定名为 **`MJQ::Scene::SceneWorld`**（避免 `MJQ::Scene::Scene` 与命名空间同名歧义，已于首轮评审后确认）。
  2. **变换与激活更新策略**：采用**预分配每深度侵入式脏桶**的显式 `UpdateTransforms()` 批量增量刷新（帧提取前调用；提取期间纯 `const` 只读）+ **Unity 风格 `activeSelf` / `activeInHierarchy` 双态传播**。
  3. **模型组件与 `InstantiateModel` 契约**：由同一 `ModelComponent` 兼顾整模型挂载（`nodeIndex = kAllModelNodes`）与单节点挂载（`nodeIndex = i`），二者互斥；`InstantiateModel` 固定单根/多根返回规则并支持可选 `outNodeEntities` 出参；在 `Scene` 内部实现 Shepperd 分支 `Mat3 -> Quat` 与 `DecomposeTrs`（不改动 `Source/Core/`）。
  4. **只读帧提取视图 ABI**：复用 `Debug`/`Resource` 已验证的纯 POD `{const T* data; std::size_t count;}` 连续视图（统一为 `*EntryView`），并在条目内直接缓存 `worldMatrix`、`worldPosition`、`activeInHierarchy` 与 `worldNegativeScale`，使 `Runtime` 帧提取零查表、零写入、零堆分配、零 `C4251`。

## 2. 现状分析

以下均为通过源码与已批准文档实查确认的**事实（Fact）**：

- **模块位置与依赖约束**（`Docs/Architecture/SystemArchitecture.md` §2、`ADR-0004`）：
  - `MJQScene` / `MJQ::Scene` 位于 Layer 3，**`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::Resource`、`MJQ::Debug`**，严禁依赖 `RHI`、`Renderer`、`Platform` 或 `Runtime`。
  - `Source/Scene/` 尚未创建；`Source/CMakeLists.txt` 已确立动态模式 `OBJECT` 归并单一 `MJQEngine.dll`、静态模式 `STATIC` 库并由 `MJQ::Engine` 统一对外导出的双分支模式。
- **可复用的 `Core` 设施**（`Source/Core/Include/MJQ/Core/`）：
  - `Error.h` 已预留 `Core::ErrorCode::SceneBase = 1280`（码段 `1280..1535`），**无需修改 `Source/Core/`**。
  - `Handle.h` 提供 `Core::Handle<Tag, std::uint64_t>`（低 32 位 `index` + 高 32 位 `generation`，`0` 保留为 `Invalid()`；注意 `NextGeneration()` 在 `kMaxGeneration` 处会回绕至 `1`，退役判定必须在 `Scene` 内显式比较 `generation == Entity::kMaxGeneration`）。
  - `Math/Matrix.h` 与 `Math/Quaternion.h` 提供左手列主序 `Mat4`、`ComposeTrs`、`Determinant`、`TryInverse`、`LookAt`、`Perspective`、`Orthographic`，但**不含 `DecomposeTrs`，也不含 `Mat3 -> Quat`（`FromRotationMatrix`）**，需在 `Scene` 内部实现。
- **可复用的 `Resource` 设施**（`Source/Resource/Include/MJQ/Resource/`）：
  - `ResourceHandles.h` 提供 `BlobHandle`、`ShaderHandle`、`ImageHandle`、`ModelHandle` 4 类 64 位强类型世代句柄。
  - `ResourceData.h` 提供 `ModelView`、`ModelNodeView`（按**父先于子拓扑序**存储、`localTransform` 为 `Mat4`、`hasNegativeScale`、`firstPrimitive`/`primitiveCount`）、`MeshPrimitiveView`（含 `localBounds`）与 `MaterialDataView`。
- **可复用的 `Debug` 设施**（`Source/Debug/Include/MJQ/Debug/`）：
  - `DebugContext.h` 提供显式 `DebugContext` 与 `DrawAxes`、`DrawAabb`、`DrawFrustum` 等 9 类线框图元。
- **关联已批准 ADR**：`ADR-0001`（构建与 `MJQ::Engine` 安装面）、`ADR-0002`（C++20 / E1 禁异常与 RTTI）、`ADR-0004`（8 模块 DAG、零 `C4251`、方式 A 生命周期与线程隔离）、`ADR-0005`（`Core` 数学/句柄/错误码/日志/分配器）、`ADR-0008`（`DebugContext` 注入）、`ADR-0009`（`Resource` 句柄与 `ModelView` 左手系契约）。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| **Sparse Set（稀疏集）适合固定或受控组件集合**：`entityIndex -> denseIndex` 稀疏数组配合紧密排列的 `dense` 数据数组，提供均摊 O(1) 查找/插入/交换删除（swap-and-pop）与线性缓存友好的连续遍历 | 业界经典数据结构与 Filament `TransformManager` / `RenderableManager` 组件池实践（`google/filament` 源码架构） | B |
| **脏标记增量变换层级传播**：节点修改局部 TRS 或父子关系时仅置位脏标记并沿子树传播；在每帧统一更新时按父先于子顺序批量重算，避免未变化子树重复矩阵乘法 | Godot 4 `Node3D` 变换脏标记源码机制与官方说明（`godotengine/godot` `scene/3d/node_3d.h`） | A |
| **`activeSelf` 与 `activeInHierarchy` 双态隔离语义**：保存节点自身局部开关与沿父链合成的有效开关，父节点停用时子节点逻辑上保持自身配置不变、但不再参与渲染/光照/相机提取 | Unity 官方文档（`GameObject.activeSelf`、`GameObject.activeInHierarchy`） | A |
| **glTF 2.0 节点矩阵 TRS 分解与负缩放处理**：`ModelNodeView::localTransform` 为 4×4 列主序矩阵且已转换至左手系；若矩阵行列式 `< 0`（镜像负缩放），标准无符号缩放分解会丢失反射，必须保留至少一轴负缩放符号并在渲染端依据世界矩阵行列式 `< 0` 翻转正面绕序 | `Docs/Architecture/Modules/Resource.md` §4（`ADR-0009`）与 Khronos glTF 2.0 规范（node transform / negative scale 约定） | A |

### 3.2 成熟引擎对标分析

| 引擎（含版本） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Google Filament**（开源 C++ 运行时，`google/filament`） | 采用轻量化 ECS 思想：`EntityManager` 仅分配整数句柄；`TransformManager` 管理紧致数组与父子层级变换；`RenderableManager`/`LightManager` 分离视觉与光照数据；`Scene` 只是扁平待渲染实体集合 | 优点：纯 C++ 运行时、无编辑器耦合、缓存局部性极佳、数据结构紧凑。缺点：多顶层 Manager 分散管理，初学者需同时操作多个 Manager | **借鉴**：轻量句柄、紧凑数组存储、纯运行时无编辑器边界、逻辑与渲染数据分离。**不照搬**：不拆成多个顶层全局/分散 Manager，1.0 统一收口至显式 `SceneWorld` 实例以支持多实例并存 | `github.com/google/filament`（`filament/include/filament/TransformManager.h`、`RenderableManager.h`、`Scene.h`、`libs/utils/include/utils/EntityManager.h`） / B |
| **Unity**（Unity 2022/6 官方手册） | 左手坐标系（`+X/+Y/+Z`），每个 `GameObject` 必含 `Transform` 父子层级；区分 `activeSelf` 与 `activeInHierarchy`；`Camera`/`Light`/`MeshRenderer` 语义清晰且受层级激活控制 | 优点：坐标与层级心智统一，易理解与调试。缺点：深度绑定 `MonoBehaviour` 生命周期回调、托管运行时与编辑器 Prefab 系统 | **借鉴**：左手系 `Transform` 语义、`activeSelf`/`activeInHierarchy` 双态激活、清晰的基础组件划分（`Transform`/`Camera`/`Light`/`Model`）。**不照搬**：不引入 `MonoBehaviour` 回调、反射与 Prefab 覆盖系统 | `docs.unity3d.com`（Scripting API：`Transform`、`GameObject.activeSelf`、`GameObject.activeInHierarchy`） / A |
| **Godot 4**（Godot 4.x 官方文档与 `Node3D` 设计） | `Node3D` 以位掩码脏标记惰性更新局部/全局变换；`Environment`/`Sky` 将天空盒与环境光抽离为独立场景环境数据；glTF 导入后可按节点树实例化为父子 `Node3D` 层级 | 优点：脏标记避免无谓矩阵计算，环境与几何解耦，glTF 节点展开直观。缺点：重型面向对象继承树与信号机制带来指针跳转与较高 ABI 耦合 | **借鉴**：位掩码脏标记按需更新、独立的场景环境（天空盒/环境光）配置、`ModelView` 节点树辅助展开为父子实体。**不照搬**：不采用 `Object -> Node -> Node3D` 虚表继承树、信号系统与编辑器导入管线 | `docs.godotengine.org`（`Node3D`、`Environment`、`Sky`、`Importing 3D scenes`） / A–B |

## 4. 候选方案

### 方案 A：句柄化稀疏集 / 紧凑数据池（Filament + 轻量化 ECS 混合模型）

- **做法**：
  - `SceneWorld` 为仅含 `Impl*` 的显式非拷贝、可 `noexcept` 移动对象，支持多实例并存。
  - `Entity` 为 `Core::Handle<EntityTag, std::uint64_t>`（64 位世代句柄）。
  - 内部以紧凑数组 + 稀疏集分别维护 `Transform` 层级数据（含预分配每深度脏桶）与 1.0 固定纯数据组件池（`Camera`、`Model`、`Light`），并在组件条目中同步缓存世界变换与层级激活状态；场景级天空盒与环境光作为 `SceneWorld` 成员数据存储。
  - 对外直接暴露纯 POD `{const T* data; std::size_t count;}` 只读连续视图。
- **优点**：
  - 内存连续、CPU 缓存命中率高，帧提取遍历可做到零查表、零写入、零堆分配。
  - 完美契合 E1（无异常/RTTI）与零 `C4251` DLL ABI，公共头文件极简、纯 ASCII、零第三方库。
  - 显式 `SceneWorld` 隔离便于多实例与后续多线程渲染双缓冲快照。
- **缺点**：
  - 跨组件联表查询（非遍历场景）需经由 `entityIndex -> denseIndex` 间接查表，相比单体胖节点多一次下标解引用。
  - 1.0 组件类型集在模块内固定，不支持外部代码在编译期注册任意泛型组件。
  - 需要在 `UpdateTransforms()` / `SetActive` / `SetParent` 时维护条目中的缓存字段一致性。

### 方案 B：传统面向对象节点指针树（精简 SceneGraph）

- **做法**：
  - 每个实体/节点为堆分配对象或节点槽位，内部直接持有子对象指针链表与各可选组件指针/值，递归遍历完成变换更新与渲染提取。
- **优点**：
  - 心智模型最直观，单个节点上直接读写父子指针与属性，初学实现代码量略少。
- **缺点**：
  - 大量指针跳转与分散堆分配导致 CPU 缓存未命中率高，帧提取遍历性能随实体数量明显退化。
  - 节点结构易随组件种类膨胀，或被迫引入虚函数/组件基类指针，违背轻量纯数据组件方向。
  - 递归更新深层级树有栈开销风险，跨 DLL ABI 封装与世代安全失效处理更繁琐。

### 方案 C：类型擦除通用组件注册表（自研通用动态 ECS）

- **做法**：
  - 在 `SceneWorld` 内部实现类似 EnTT 的通用运行时组件池注册表（按类型 ID + `sizeof/alignof`/拷贝/析构函数指针管理任意用户 POD 组件），并在此之上构建 `Transform`/`Camera`/`Model`/`Light` 系统。
- **优点**：
  - 1.0 即可支持应用层注册任意自定义 POD 组件并享受稀疏集存储。
- **缺点**：
  - 在 `ADR-0002` E1（禁用 RTTI）下必须自研跨 DLL 稳定的类型 ID 机制、对齐字节流池与类型擦除生命周期管理，显著放大设计复杂度、调试难度与 ABI 出错面。
  - 超出 `REQ-0011` v2 已确认的 1.0 需求范围（纯数据内置组件集），属于对假想未来需求的过度设计。

## 5. 方案对比

| 维度 | 方案 A：句柄化稀疏集 / 紧凑数据池 | 方案 B：传统面向对象节点指针树 | 方案 C：类型擦除通用组件注册表 |
|---|---|---|---|
| 性能 | **优**：连续内存、O(1) 查找与 swap-and-pop、脏桶增量更新、零分配帧提取遍历 | 中/弱：指针跳转、缓存不友好、递归深树开销 | 优：连续内存，但多一层类型擦除分发与对齐计算开销 |
| 开发成本 | **低～中**：固定 1.0 组件池与脏桶逻辑清晰 | 低：初版直观，但补齐世代安全与零分配视图后会变复杂 | 高：需在无 RTTI 下自研跨 DLL 类型 ID 与字节池管理 |
| 维护成本 | **低**：边界清晰、零 RTTI、零模板跨 ABI 风险 | 中：节点膨胀与指针生命周期易引入悬空/递归问题 | 高：类型擦除与跨 DLL 边界缺陷隐蔽、单测矩阵庞大 |
| 与现有架构的兼容性 | **极高**：无缝复用 `Core::Handle`/`Allocator`/`Result` 与 `Debug`/`Resource` 的 POD 视图 ABI | 中：难以同时满足零 `C4251` 与高效扁平帧提取视图 | 低～中：易在模板/类型 ID 处触碰 DLL ABI 与 E1 限制 |
| 对后续扩展的影响 | **好**：未来 `Runtime` 帧提取、`Renderer` 延迟管线与多线程快照零返工；后续需要时可平滑演进为动态组件池 | 弱：多线程渲染快照与批量剔除/更新后期需大改 | 好（泛型方面），但 1.0 提前承担了尚未证实的维护税 |

## 6. 推荐方案

- **推荐**：**方案 A（句柄化稀疏集 / 紧凑数据池）**
- **理由**：
  1. 在不引入第三方库与 RTTI 的前提下，以最低的实现与维护成本获得接近 ECS 的缓存局部性与零分配/零查表帧提取性能；
  2. 与 `REQ-0011` v2 已锁定的“纯数据组件、固定 1.0 组件清单、多 `SceneWorld` 实例、兼顾整模型挂载与 `InstantiateModel` 展开”完全契合；
  3. 与 `Core`（`Handle`/`Allocator`/`Result`）、`Debug`（`Impl*` + POD 快照视图）及 `Resource`（`Impl*` + POD 视图）保持全引擎一致的工程与 ABI 风格。
- **风险及应对**：
  1. **`Mat4` TRS 分解与 `Mat3 -> Quat` 精度/剪切/负缩放**：`Core::Math` 当前不含 `DecomposeTrs` 与 `FromRotationMatrix`。在 `Scene` 内部实现 Shepperd 分支 `Mat3 -> Quat` 与带剪切检测、单轴零缩放恢复、负缩放符号保留（固定 X 轴取负；1.0 静态/程序化场景可接受，逐帧动画插值时再评估）的 `DecomposeTrs`，遇剪切记录 `Logger` 警告并采用正交近似继续。
  2. **实体槽位世代耗尽与容量上限**：复用 `Core::Handle` 的 32 位世代计数（逾 42 亿次复用）；销毁时**先判定 `slot.generation == Entity::kMaxGeneration`** 再将槽位永久退役（不依赖 `NextGeneration()` 回绕）。`SceneStats` 显式暴露 `retiredSlotCount`；`SceneConfig` 校验各上限合法性与交叉约束。
  3. **父子挂接成环与深层级更新**：`SetParent` 前沿父链执行环检测并迭代计算子树高度以原子校验深度上限；世界矩阵更新采用预分配每深度侵入式脏桶迭代刷新，避免深树栈溢出与 O(N·D) 全量扫描。

### 6.1 公共头文件布局、命名空间与 ABI 定义

公共头文件位于 `Source/Scene/Include/MJQ/Scene/`，全部保持 **100% 纯 ASCII、自包含**，零 STL 成员跨 ABI（零 MSVC `C4251`），命名空间 `MJQ::Scene`，共 6 个头文件：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `SceneError.h` | `enum class SceneError : std::uint32_t`、`ToErrorCode`、`SceneErrorToString`、`MakeSceneError` | 占用 `Core::ErrorCode::SceneBase`（`1280..1291`），零修改 `Source/Core/` |
| `SceneTypes.h` | `Entity`、`kMaxEntityNameLength`、`kAllModelNodes`、`SceneConfig`、`SceneStats`、`SceneDebugDrawOptions` | 64 位世代实体句柄、容量配置、统计快照与调试绘制选项 |
| `SceneComponents.h` | `TransformData`、`WorldTransformData`、`CameraProjection`、`CameraComponent`、`ModelComponent`、`LightType`、`LightComponent`、`SkyboxMode`、`SceneEnvironment` | 1.0 全纯 POD 零 STL 成员数据组件与场景环境配置 |
| `SceneViews.h` | `CameraEntry`/`CameraEntryView`、`ModelEntry`/`ModelEntryView`、`LightEntry`/`LightEntryView` | 面向 `Runtime` 帧提取的纯 POD 只读连续视图（内嵌缓存世界变换与激活状态） |
| `SceneWorld.h` | `class SceneWorld`（仅含 `Impl* m_impl`） | 显式场景宿主（禁拷贝、可 `noexcept` 移动，全成员 `noexcept`） |
| `Scene.h` | — | `Scene` 模块全量聚合头 |

**错误码段（`SceneError`）**：

| 错误码 | 数值 | 语义 |
|---|---|---|
| `InvalidArgument` | `1280` | 非法配置参数、非有限浮点值、近零四元数、非法相机/光照角度或范围等 |
| `NotInitialized` | `1281` | 对未初始化或已销毁/已移动的 `SceneWorld` 执行变更操作 |
| `InvalidEntity` | `1282` | 无效或世代已失效的 `Entity` 句柄 |
| `ComponentNotFound` | `1283` | 目标实体不包含指定组件 |
| `ComponentAlreadyExists` | `1284` | 目标实体已存在同类型组件 |
| `HierarchyCycle` | `1285` | `SetParent` 会形成环（自身或其后代作为父节点） |
| `HierarchyTooDeep` | `1286` | 层级深度（含被重挂/展开子树高度）超过 `SceneConfig::maxHierarchyDepth` |
| `CapacityExceeded` | `1287` | 实体或组件数量超过配置上限 |
| `InvalidResource` | `1288` | 传入的 `ModelHandle` 在 `ResourceManager` 中无效、已卸载或无节点 |
| `OutOfMemory` | `1289` | `Core::Allocator` 分配失败或容量字节乘积溢出 |
| `InternalFailure` | `1290` | 内部不变量异常兜底 |
| `SingularTransform` | `1291` | `keepWorldTransform=true` 时目标新父世界矩阵不可逆（行列式近零） |

**核心常量、配置、统计与调试选项（`SceneTypes.h`）**：
- `using Entity = Core::Handle<EntityTag, std::uint64_t>;`（低 32 位 `index` + 高 32 位 `generation`，`0` 保留为无效）；
- `kMaxEntityNameLength = 63U`（定长 64 字节缓冲，末位恒 `\0`）；
- `kAllModelNodes = 0xFFFFFFFFU`（表示整模型挂载而非单节点）；
- `SceneConfig`（默认值为可配置经验值，非硬约束）：
  - 非拥有指针 `Core::Allocator* allocator = nullptr`、`Core::Logger* logger = nullptr`、`Debug::DebugContext* debugContext = nullptr`（非空时生命周期须长于 `SceneWorld`）；
  - `std::uint32_t maxEntityCount = 16384U`（校验 `1 <= maxEntityCount <= Entity::kMaxIndex`）；
  - `std::uint32_t maxHierarchyDepth = 64U`（校验 `1 <= maxHierarchyDepth <= 256U`）；
  - `std::uint32_t maxCameraCount = 64U`、`maxModelCount = 16384U`、`maxLightCount = 256U`（校验均 `<= maxEntityCount`，允许为 `0` 以按需禁用）。
- `SceneStats`：
  - `std::uint32_t aliveEntityCount = 0U`
  - `std::uint32_t retiredSlotCount = 0U`
  - `std::uint32_t activeEntityCount = 0U`（`activeInHierarchy == true` 的存活实体数）
  - `std::uint32_t cameraCount = 0U`、`modelCount = 0U`、`lightCount = 0U`
  - `std::uint32_t dirtyTransformCount = 0U`（当前仍带脏位的存活实体数）
  - `std::uint32_t lastUpdatedTransformCount = 0U`（最近一次 `UpdateTransforms()` 实际重算的实体数）
  - `std::uint64_t totalMemoryBytes = 0U`
- `SceneDebugDrawOptions`：
  - `bool drawAxes = true`
  - `bool drawCameraFrustums = true`
  - `bool drawLightMarkers = true`
  - `bool drawModelBounds = true`
  - `float axesLength = 0.5F`
  - `float fallbackAspectRatio = 16.0F / 9.0F`（当 `CameraComponent::aspectRatio <= 0` 时供 `SubmitDebugDraw` 绘制相机视锥使用）
  - `Core::Math::ClipDepthMode frustumDepthMode = Core::Math::ClipDepthMode::ZeroToOne`
  - `bool depthTest = true`

**核心纯 POD 组件定义与校验语义（`SceneComponents.h`）**：
- `TransformData`：`Vec3 position{0, 0, 0}`、`Quat rotation{0, 0, 0, 1}`、`Vec3 scale{1, 1, 1}`；
- `WorldTransformData`：`Mat4 worldMatrix{Identity}`、`Vec3 worldPosition{0, 0, 0}`、`bool hasNegativeScale = false`；
- `CameraProjection`：`Perspective = 0`、`Orthographic = 1`；
- `CameraComponent`：`projection`、`enabled = true`、`verticalFovRadians = Core::Math::Radians(60.0F)`、`orthoHalfHeight = 5.0F`、`aspectRatio = 0.0F`（**`<= 0` 表示由消费方自动使用目标视口/交换链宽高比**）、`nearPlane = 0.1F`、`farPlane = 1000.0F`、`std::int32_t priority = 0`、`Vec4 clearColor{0.1F, 0.1F, 0.1F, 1.0F}`；
  - 朝向约定：沿实体世界变换 **`+Z` 前向轴**（与 `Core::Math::LookAt` 左手系一致）；
  - 校验：`nearPlane > 0`、`farPlane > nearPlane`、透视 `0 < verticalFovRadians < kPi`、正交 `orthoHalfHeight > 0`、全字段有限；违反返回 `InvalidArgument`。
- `ModelComponent`：`Resource::ModelHandle model{}`、`std::uint32_t nodeIndex = kAllModelNodes`、`bool visible = true`、`Vec4 tintColor{1, 1, 1, 1}`；（按 R07 已移除 1.0 无消费方的 `castShadows`）
- `LightType`：`Directional = 0`、`Point = 1`、`Spot = 2`；
- `LightComponent`：`type`、`enabled = true`、`Vec3 color{1, 1, 1}`（**线性 RGB，`>= 0`**）、`float intensity = 1.0F`（**`>= 0`**，方向光为无量纲强度倍率，点/聚光灯按物理/经验衰减解释由 `Renderer` 定义）、`float range = 10.0F`（Point/Spot 须 `> 0`，Directional 忽略）、`float innerConeAngleRadians = Core::Math::Radians(15.0F)`、`float outerConeAngleRadians = Core::Math::Radians(30.0F)`；
  - 朝向约定：方向光与聚光灯沿实体世界变换 **`+Z` 前向轴**照射；
  - 角度约定：`innerConeAngleRadians` / `outerConeAngleRadians` 均为**半角**，Spot 须满足 `0 < innerConeAngleRadians <= outerConeAngleRadians < kHalfPi`；违反返回 `InvalidArgument`。
- `SkyboxMode`：`None = 0`、`SolidColor = 1`、`Cubemap = 2`；
- `SceneEnvironment`：`skyboxMode = SkyboxMode::SolidColor`、`Vec4 solidBackgroundColor{0.1F, 0.1F, 0.1F, 1.0F}`、`Resource::ImageHandle skyboxFaces[6]`（顺序 **`+X/-X/+Y/-Y/+Z/-Z`**，与 `RHI` `TexCube` 对齐；由于 `Resource::ImageView` row 0 为顶部，具体立方体面采样翻转由消费方/`Renderer` 按后端约定处理）、`Vec3 ambientColor{1, 1, 1}`、`float ambientIntensity = 0.1F`、`float skyboxExposure = 1.0F`。

**面向帧提取的只读连续视图（`SceneViews.h`）**：

```cpp
struct CameraEntry
{
    Entity entity = Entity::Invalid();
    CameraComponent camera{};
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 worldPosition{};
    bool activeInHierarchy = false;
    bool worldNegativeScale = false;
};

struct ModelEntry
{
    Entity entity = Entity::Invalid();
    ModelComponent model{};
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 worldPosition{};
    bool activeInHierarchy = false;
    bool worldNegativeScale = false;
};

struct LightEntry
{
    Entity entity = Entity::Invalid();
    LightComponent light{};
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 worldPosition{};
    bool activeInHierarchy = false;
    bool worldNegativeScale = false;
};

struct CameraEntryView { const CameraEntry* data = nullptr; std::size_t count = 0U; };
struct ModelEntryView  { const ModelEntry*  data = nullptr; std::size_t count = 0U; };
struct LightEntryView  { const LightEntry*  data = nullptr; std::size_t count = 0U; };
```

- 全部条目为纯 POD 零 STL 成员；`UpdateTransforms()`、`SetActive`、`SetParent`、`Add*`/`Set*` 时同步更新条目内缓存字段，使 `Runtime` 帧提取路径只需单遍线性扫描，**零槽位查表、零状态写入、零堆分配**。

### 6.2 `SceneWorld` 核心 API 分组与语义契约

| 分组 | 主要 API | 关键语义契约 |
|---|---|---|
| 生命周期 | `static Core::Result<SceneWorld> Create(const SceneConfig& config = {}) noexcept`、`Shutdown()`、`IsValid() const`、`Clear()` | 沿用 `DebugContext::Create`/`ResourceManager::Create` 静态工厂风格；失败按分配逆序原子回滚；`Clear()` 销毁全部实体并重置环境为默认值 |
| 实体管理 | `CreateEntity(std::string_view name = {}, Entity parent = Entity::Invalid())`、`DestroyEntity(Entity)`、`IsAlive(Entity) const`、`SetName(Entity, std::string_view)`、`GetName(Entity) const`、`SetTag(Entity, std::uint32_t)`、`GetTag(Entity) const`、`SetActive(Entity, bool)`、`IsActiveSelf(Entity) const`、`IsActiveInHierarchy(Entity) const` | `name` 仅保留可见 ASCII `[0x20, 0x7E]`，其余替换为 `'?'`，**超长截断至 63 字节**；`GetName` 返回指向槽位定长缓冲的 `const char*`（有效至该实体销毁/`Clear()`/`Shutdown()`，无效实体返回 `""`）；`tag` 为轻量 `uint32_t`（默认 `0`）；`activeSelf` 初值为 `true`，`activeInHierarchy` 初值为 `parent != Invalid() ? parent.activeInHierarchy : true`；根实体创建后世界矩阵为单位阵且干净，`parent != Invalid()` 时一律对新实体调用 `MarkSubtreeDirty` 入深度桶；`DestroyEntity` 迭代式级联销毁整棵子树并从脏桶 O(1) 摘除 |
| 层级关系 | `SetParent(Entity, Entity newParent, bool keepWorldTransform = false)`、`GetParent(Entity) const`、`GetChildCount(Entity) const`、`GetFirstChild(Entity) const`、`GetNextSibling(Entity) const` | 先检查（环检测 + 子树高度深度上限 + `keepWorldTransform` 父逆矩阵），全部通过后再改链并迭代更新子树 `depth`、`activeInHierarchy` 与组件条目缓存；侵入式子链支持 O(1) 遍历 |
| 变换与更新 | `SetLocalTransform`/`SetLocalPosition`/`SetLocalRotation`/`SetLocalScale`、`GetLocalTransform(Entity) const`、`GetWorldTransform(Entity)`（**非 `const`**）、`GetCachedWorldTransform(Entity) const`（**`const`**）、`IsTransformDirty(Entity) const`、`UpdateTransforms()` | 拒绝 NaN/Inf，非单位四元数自动归一化，近零四元数返回 `InvalidArgument`；`GetWorldTransform` 若脏则沿祖先链惰性同步（仅写缓存不破坏脏桶不变量）；`GetCachedWorldTransform` 为 O(1) 纯只读（脏时返回当前缓存值，调用方可通过 `IsTransformDirty` 判定）；`Runtime` 在帧提取前统一调用 `UpdateTransforms()` |
| 组件 CRUD | `AddCamera`/`SetCamera`/`RemoveCamera`/`HasCamera`/`GetCamera`、`SetMainCamera`/`GetMainCamera() const`；`AddModel`/`SetModel`/`RemoveModel`/`HasModel`/`GetModel`；`AddLight`/`SetLight`/`RemoveLight`/`HasLight`/`GetLight` | 重复添加返回 `ComponentAlreadyExists`；缺失返回 `ComponentNotFound`；`Add*` 初始化条目时直接从实体槽位拷贝当前缓存的 `worldMatrix`/`worldPosition`/`hasNegativeScale`/`activeInHierarchy`（若实体仍脏，将在下次 `UpdateTransforms()` 或惰性同步时自动刷新）；`GetMainCamera()` 未指定或已失效/停用时自动回退至 `activeInHierarchy && enabled` 且 `priority` 最高的相机，**同优先级按 `entity.Index()` 升序确定性选取** |
| 场景环境 | `SetEnvironment(const SceneEnvironment&)`、`GetEnvironment() const` | 场景级单一值存储，支持 `SolidColor` 与 6 面 `Cubemap` 天空盒 |
| 只读视图与统计 | `GetCameras() const`、`GetModels() const`、`GetLights() const`、`GetStats() const` | 直接返回紧凑 `dense[]` 的 `*EntryView`，热路径零堆分配；指针有效至下次结构性变更、`Clear()` 或销毁 |
| 调试辅助 | `SubmitDebugDraw(const SceneDebugDrawOptions& options = {}, const Resource::ResourceManager* resourceManager = nullptr) const` | 纯 `const` 方法：读取已同步世界矩阵（调用前应由调用方执行 `UpdateTransforms()`），跳过 `activeInHierarchy == false` 实体；`debugContext == nullptr` 为空操作；`resourceManager == nullptr` 时仅跳过模型包围盒；`CameraComponent::aspectRatio <= 0` 时使用 `options.fallbackAspectRatio` 绘制视锥；整模型包围盒按 `entityWorld * ModelView.bounds`、单节点按 `entityWorld * primitive.localBounds` 计算 |

### 6.3 内部存储布局、双向侵入式脏桶、`SetParent` 原子性与 `DecomposeTrs`

- **实体槽位表**：定长预分配槽位数组（单槽位约 250 字节，默认 `maxEntityCount = 16384` 预分配约 4 MiB，在 `SceneStats::totalMemoryBytes` 与 `Scene.md` 中体现），每槽位保存：
  - 生命周期：`generation`、`alive`、`retired`、`activeSelf`、`activeInHierarchy`；
  - 层级：`parent`、`firstChild`、`prevSibling`、`nextSibling`、`depth`；
  - 脏桶双向链表：`dirty`、`inDirtyBucket`、`dirtyBucketDepth`、`dirtyPrevEntityIndex`、`dirtyNextEntityIndex`；
  - 数据：`name[64]`、`tag`、`TransformData`、`WorldTransformData`。
- **组件稀疏集（唯一存储）**：`Camera`、`Model`、`Light` 各维护 `sparse[entityIndex] -> denseIndex` 与紧凑 `dense[]` 数组。**组件数据仅存于对应 `dense[]` 条目中，无第二份副本**，`SetCamera`/`SetModel`/`SetLight` 直接原位更新条目，彻底杜绝双份副本不一致。删除采用 swap-and-pop 并回写被交换实体的 `sparse` 索引；同时可在 `RecomputeWorldAndSyncEntries` / `SetActive()` 时 O(1) 同步条目中的 `worldMatrix`/`worldPosition`/`activeInHierarchy`/`worldNegativeScale`。
- **统一重算函数 `RecomputeWorldAndSyncEntries(slot)`**：所有清除 `dirty` 位的路径（`GetWorldTransform` 惰性同步、`UpdateTransforms()`、`SetParent` 预同步）**必须**统一调用同一个内部函数 `RecomputeWorldAndSyncEntries(slot)`：计算 `worldMatrix = parentWorld * ComposeTrs(local)`、`worldPosition` 与 `worldNegativeScale = (Determinant() < 0.0F)`，清除 `dirty` 位，并同步刷新该实体在各组件 `dense[]` 条目中的缓存字段，确保惰性同步后视图条目与槽位世界矩阵严格一致。
- **每深度双向侵入式脏桶**：
  - 预分配 `dirtyBucketHead[maxHierarchyDepth + 1]`（初值 `kInvalidIndex`），维护 `maxObservedDirtyDepth`（随入桶取 `max`，`UpdateTransforms()` 结束后复位为 `0`）。
  - **核心不变量**：**若存活节点 X 为 `dirty == true`，则 X 的整棵子树均为 `dirty == true`**。
  - 入桶/摘除均为 **O(1)**：使用 `dirtyPrevEntityIndex` / `dirtyNextEntityIndex` 双向链表指针维护桶链。
  - 标记脏（`MarkSubtreeDirty`）：从根起迭代遍历子树，若节点已 `dirty` 则直接剪枝（由不变量保证其后代亦已脏），否则置 `dirty = true`，若 `inDirtyBucket == false` 则插入 `dirtyBucketHead[node.depth]`、记录 `dirtyBucketDepth = node.depth`、`inDirtyBucket = true` 并更新 `maxObservedDirtyDepth`（同帧重复修改自动去重）。
  - `GetWorldTransform` 惰性同步：仅沿 X 的祖先链从顶至下对仍 `dirty` 的节点调用 `RecomputeWorldAndSyncEntries`（**不破坏不变量**：X 已干净而其后代仍保持 `dirty`，且仍留在脏桶中）。
  - `UpdateTransforms()`：按 `d = 0..maxObservedDirtyDepth` 顺序遍历并清空 `dirtyBucketHead[d]`：清除 `inDirtyBucket` 与双向指针；若节点已干净（被惰性同步提前算过），直接跳过；否则调用 `RecomputeWorldAndSyncEntries` 并累加 `lastUpdatedTransformCount`。全部完成后将 `maxObservedDirtyDepth` 复位为 `0`。
  - **重挂脏子树与销毁脏节点**：重挂子树更新 `depth` 时，对已在桶中的节点先 O(1) 从 `dirtyBucketHead[oldDepth]` 摘除，再 O(1) 插入 `dirtyBucketHead[newDepth]` 并更新 `dirtyBucketDepth` 与 `maxObservedDirtyDepth`（绝不覆写链表指针导致断链/成环）；销毁脏节点时 O(1) 从当前桶摘除。
- **`SetParent` 原子流程**：
  1. 校验 `entity` 有效；`newParent` 非空时校验有效且非自身/后代（环检测）；
  2. 迭代计算 `entity` 子树高度 `subtreeHeight`，校验 `(newParent ? parent.depth + 1 : 0) + subtreeHeight <= maxHierarchyDepth`，否则返回 `HierarchyTooDeep`；
  3. 若 `keepWorldTransform == true`：先经 `RecomputeWorldAndSyncEntries` 同步 `entity` 与 `newParent` 的世界矩阵，调用 `parentWorld.TryInverse(invParentWorld)`；失败立即返回 **`SingularTransform`**（不改动任何父子链；前置同步仅刷新缓存且幂等，可观察状态不变）；再用 `DecomposeTrs(invParentWorld * entityWorld, newLocal, &hadShear)` 计算新局部 TRS，若 `hadShear == true` 则经 `Logger` 记录警告（在 Doxygen 与 `Scene.md` 中声明“保持世界变换仅对可表示为 TRS 的结果精确”）；
  4. 全部校验通过后修改父子/兄弟侵入式链表，迭代更新子树 `depth`（同步迁移脏桶）、`activeInHierarchy` 与组件条目缓存，并对 `entity` 调用 `MarkSubtreeDirty`。
- **内部 `Mat3 -> Quat` 与 `DecomposeTrs(const Mat4&, TransformData&, bool* outHadShear)`**：
  - 平移取 `columns[3].xyz`；三轴长度 `sx, sy, sz` 取前 3 列向量范数。
  - **退化缩放处理**：若三轴至少两轴范数 `< kEpsilon`，缩放保留实测值并回退 `Quat::Identity()`；若仅一轴近零，另两轴归一化后通过左手系叉积补全第三正交基向量以保留可恢复旋转。
  - **负缩放处理（尺度无关相对判定）**：仅当三轴长度 `sx, sy, sz` 均 `> kEpsilon`（非退化分支）时，计算归一化基矩阵行列式 `normDet = det / (sx * sy * sz)`（等价于 `Dot(Cross(r0, r1), r2)`）；若 `normDet < 0.0F`，将 X 轴缩放取负并翻转第 0 列基向量以恢复正交旋转基（与整体尺度无关，避免 `0.01`/`0.001` 等小尺度镜像矩阵被误判，且与 `ModelNodeView::hasNegativeScale` 语义一致、可交叉断言）。仅当存在近零轴（退化缩放处理分支）时**不做符号翻转**。镜像矩阵固定取负 X 轴在 1.0 静态/程序化场景下稳定可用，未来引入骨骼/关键帧插值动画时再评估符号连续性。
  - **剪切检测**：计算归一化基向量两两最大点积 `maxAbsDot`，若 `> 1e-3F` 则置 `*outHadShear = true`（`InstantiateModel` 与 `SetParent` 据此记录 `Logger` 警告，并经 Gram-Schmidt 正交化近似后继续，保证不产生 NaN/Inf）。
  - **`Mat3 -> Quat`**：采用经典 Shepperd 按迹与最大对角项四分支算法并归一化输出单位四元数。
- **世代退役判定**：销毁实体时先判断 `slot.generation == Entity::kMaxGeneration`；若是则置 `retired = true`（不放回空闲链表，累加 `retiredSlotCount`），否则调用 `Entity::NextGeneration(slot.generation)` 后放回空闲链表。

### 6.4 `InstantiateModel` 原子展开与两种挂载互斥契约

- 签名：
  ```cpp
  Core::Result<Entity> InstantiateModel(
      const Resource::ResourceManager& resourceManager,
      Resource::ModelHandle modelHandle,
      Entity parent = Entity::Invalid(),
      Entity* outNodeEntities = nullptr,
      std::size_t outNodeCapacity = 0U) noexcept;
  ```
- **固定根实体与原子预检**：
  1. 读取 `resourceManager.GetModel(modelHandle)`，若无效或 `nodeCount == 0` 返回 `InvalidResource`；
  2. 若 `parent` 非空且 `!IsAlive(parent)` 返回 `InvalidEntity`；若 `outNodeEntities != nullptr && outNodeCapacity < view.nodeCount` 返回 `InvalidArgument`；
  3. 统计模型根节点数 `rootCount`（`parentIndex < 0`）：**`rootCount == 1` 时直接返回该节点实体；`rootCount > 1` 时先创建一个空包装根实体挂于 `parent`，再把全部模型根节点挂于包装根下并返回包装根**；
  4. 展开前预计算所需实体总数（`nodeCount + (rootCount > 1 ? 1 : 0)`）、所需 `ModelComponent` 数（`primitiveCount > 0` 的节点数）及模型最大相对深度，结合 `parent` 深度预检 `CapacityExceeded` 与 `HierarchyTooDeep`，**全部通过才开始创建，保证原子全成或全败**（失败时不写入 `outNodeEntities`）；
  5. 沿 `ModelNodeView` 已保证的**父先于子拓扑序**单遍建树并调用 `DecomposeTrs`（遇剪切通过 `Logger` 记警告）；若 `outNodeEntities != nullptr` 则仅写入前 `view.nodeCount` 项（多余元素不动，多根包装根实体不属于 `nodeIndex` 映射）；对 `primitiveCount > 0` 的节点挂载 `ModelComponent{.model = modelHandle, .nodeIndex = i}`。
- **两种挂载方式互斥契约**：
  - 整模型挂载（`nodeIndex = kAllModelNodes`）：渲染端消费时需按 `entityWorldMatrix * nodeAccumulatedLocal` 展开绘制全部图元；
  - 单节点挂载（`InstantiateModel` 展开所得，`nodeIndex = i`）：渲染端仅按 `entityWorldMatrix` 绘制节点 `i` 的图元；严禁对 `InstantiateModel` 展开出的实体再重复挂 `kAllModelNodes`。
- **统一引用计数与世代失配条款**：`SceneWorld` **不持有** `ModelComponent::model` 与 `SceneEnvironment::skyboxFaces[6]` 的 `ResourceManager` 引用计数；资产被 `Unload`/`Reload` 导致句柄世代失配时，由消费方（`Renderer`/`Runtime`）按 `SystemArchitecture.md` §5 契约跳过绘制或回退默认背景。

### 6.5 线程安全、内存分配与容量边界

- **1.0 线程契约**：`SceneWorld` 非线程安全，仅由主/逻辑线程串行调用。帧提取前由 `Runtime` 调用 `UpdateTransforms()`，随后只读遍历 `GetCameras`/`GetModels`/`GetLights`（均为 `const`）并拷贝至 `Renderer::RenderSceneView` 快照，满足逻辑与渲染隔离。
- **内存与溢出检查**：全部内部数组经 `Core::Allocator*`（`nullptr` 时回退模块静态 `Core::SystemAllocator`）预分配；`Create()` 校验全部容量上限、交叉约束及字节乘积 `size_t` 溢出，任一分配失败按逆序释放并回到未初始化态。

## 7. 实施概要

- **涉及的模块和文件**：
  - 新增 `Source/Scene/Include/MJQ/Scene/{SceneError.h, SceneTypes.h, SceneComponents.h, SceneViews.h, SceneWorld.h, Scene.h}`；
  - 新增 `Source/Scene/Src/**`（`SceneWorld.cpp`、`SceneHierarchy.cpp`、`SceneComponents.cpp`、`SceneDebugDraw.cpp`、`SceneMath.cpp`、`SceneInternal.h` 等）；
  - 更新 `Source/CMakeLists.txt`（新增 `MJQScene` / `MJQ::Scene` 静态与动态 `OBJECT` 目标并合入单一 `MJQEngine.dll`）；
  - 新增 `Tests/Scene/**` Catch2 单元测试并更新 `Tests/CMakeLists.txt` 与 `Tests/ConsumerTest/**`；
  - 批准后新增/更新 `Docs/Decisions/ADR-0010-SceneModule.md`、`Docs/Architecture/Modules/Scene.md`、`Docs/Project/{FeatureCapabilities.md, Glossary.md}`、`AGENTS.md`、`Work/Tasks/SceneModule/**`、`Work/Deliveries/SceneModule/**`。
- **对公共 API 的影响**：新增 `MJQ::Scene` 公共头文件与符号导出；**零修改**现有 `Core`/`Platform`/`RHI`/`Debug`/`Resource` 公共 API/ABI。
- **是否引入第三方库**：**否**（纯 C++20 零第三方库自研，已于 `REQ-0011` v2 关卡 1 确认）。
- **测试思路**：
  1. 生命周期与容量边界：配置校验与交叉约束（`<= Entity::kMaxIndex`、组件上限 `<= maxEntityCount`）、字节溢出拒绝、分配失败回滚；
  2. 实体与世代安全：创建/销毁、世代递增、悬空句柄拒绝、迭代级联销毁、模拟世代上限退役判定、`name` 截断/可见 ASCII 规整与 `tag`；
  3. 脏桶与变换层级：`SetParent` 环检测、子树高度原子深度上限、`keepWorldTransform`（含 `SingularTransform` 回滚与剪切警告）、父非单位变换下 `CreateEntity` 世界矩阵正确性、停用父节点下 `CreateEntity` 的 `activeInHierarchy == false`、同帧多次修改去重、重挂脏子树与销毁脏节点（双向链无遗漏无死循环）、先 `GetWorldTransform(child)` 惰性同步再 `UpdateTransforms()` 断言条目缓存一致、对脏实体 `AddModel` 后 `UpdateTransforms()` 缓存刷新正确、`GetCachedWorldTransform` 纯只读语义、`activeSelf`/`activeInHierarchy` 传播；
  4. 组件池与只读视图：`Camera`/`Model`/`Light`/`SceneEnvironment` 字段校验（`aspectRatio <= 0`、聚光灯半角范围、线性颜色）、swap-and-pop 后 `*EntryView` 缓存一致性、同优先级主相机确定性回退；
  5. `DecomposeTrs` 与 `InstantiateModel`：纯镜像、**均匀小尺度 `0.01`/`0.001` 镜像矩阵**（断言 `ComposeTrs(Decompose(M)) ≈ M` 且 `hasNegativeScale` 一致）、非均匀缩放+旋转、含剪切（警告+近似）、单轴/三轴零缩放；单根/多根 glTF 展开、`outNodeEntities`、容量不足原子失败、无效 `ModelHandle`/`parent` 错误码；
  6. `SubmitDebugDraw`：停用实体跳过、`resourceManager == nullptr` 仅跳过模型包围盒、对接 `DebugContext` 验证输出线段数；
  7. 工程门禁：静态/动态 6 构型零警告零 `C4251`、`ConsumerTest` 消费验证、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check`。
- **预计工作量**：约 6 个实施任务（公共头与 CMake 骨架 → 实体/深度脏桶与变换层级 → 组件稀疏集与缓存视图 → `SceneMath`/`InstantiateModel`/`SubmitDebugDraw` → Catch2 单测与 `ConsumerTest` → 文档与独立代码审查闭环）。

## 8. 交叉评审意见（L 级）

- **第 1 轮评审模型**：Claude Sonnet 5.5（Medium，只读独立评审，针对 `PROP-0011` v1）
- **首轮结论**：`修改后通过（方案修订后再复核）`——认可方案 A 选型与整体 DAG/E1/ABI 风格，提出 7 项“必须修改”（R01～R07）、4 项“建议修改”（R08～R11）及 1 项“仅供参考”（R12）。
- **对意见的处理（已全部落盘至 v2）**：

| 编号 | 级别 | 处理 | 落地位置 |
|---|---|---|---|
| R01 | 必须修改 | 采纳：补全 `*Entry` 完整缓存字段、统一 `*EntryView` 命名、补全 `SceneStats` 与 `SceneDebugDrawOptions` 字段 | §6.1 |
| R02 | 必须修改 | 采纳：明确每深度预分配侵入式脏桶、核心不变量、惰性同步与重挂脏子树一致性规则 | §6.3 |
| R03 | 必须修改 | 采纳：拆分非 `const` `GetWorldTransform` 与 `const` O(1) `GetCachedWorldTransform` + `IsTransformDirty`，约定提取前统一 `UpdateTransforms()` | §6.2、§6.5 |
| R04 | 必须修改 | 采纳：补全 `SetParent` 子树高度原子深度校验、迭代更新 `depth`/`activeInHierarchy` 与新增错误码 `SingularTransform`（`1291`） | §6.1、§6.3 |
| R05 | 必须修改 | 采纳：明确 Shepperd 分支 `Mat3 -> Quat`、剪切容差 `1e-3F` 与警告+近似策略、单轴零缩放旋转保留及测试矩阵 | §2、§6.3、§7 |
| R06 | 必须修改 | 采纳：固定单根/多根返回规则、增加 `outNodeEntities`、明确两种挂载互斥及 `Model`/`skyboxFaces` 统一不持有引用契约 | §6.4 |
| R07 | 必须修改 | 采纳：删除无消费方的 `ModelComponent::castShadows`；经负责人确认补充轻量 `std::uint32_t tag` | §6.1、§6.2 |
| R08 | 建议修改 | 采纳：补齐 `aspectRatio <= 0`、相机 `+Z` 前向、聚光灯半角校验、同优先级按 `entity.Index()` 确定性回退与天空盒面朝向约定 | §6.1、§6.2 |
| R09 | 建议修改 | 采纳：明确 `generation == Entity::kMaxGeneration` 前置退役判定、`retiredSlotCount` 与配置交叉校验 | §6、§6.1、§6.3 |
| R10 | 建议修改 | 采纳：经负责人确认主类改名为 `MJQ::Scene::SceneWorld`（`SceneWorld.h`），明确静态 `Create`、名称截断与 `const char*` 有效期 | §1、§6.1、§6.2 |
| R11 | 建议修改 | 采纳：明确 `SubmitDebugDraw` 为 `const`、跳过停用实体、`resourceManager == nullptr` 仅跳过模型包围盒及包围盒计算规则 | §6.2 |
| R12 | 仅供参考 | 采纳：补充对标引擎官方源码/文档具体路径，移除偏乐观代码量估计 | §3.2、§7 |

- **第 2 轮复核（针对 `PROP-0011` v2）**：确认首轮 R01～R12 已全部落实，新发现内部一致性缺陷 N01～N03（必须修改）、N04～N06（建议修改）及 N07（仅供参考），已全部采纳修订至 **v3**：
  - **N01（必须修改）**：§6.3 引入统一重算函数 `RecomputeWorldAndSyncEntries(slot)`，惰性同步与 `UpdateTransforms()` 同源刷新条目缓存；
  - **N02（必须修改）**：§6.3 脏桶改为双向侵入式链表（`dirtyPrev`/`dirtyNext`），重挂与销毁均 O(1) 先摘除后插入；
  - **N03（必须修改）**：§6.2 明确 `CreateEntity` 非根实体入脏桶，§6.3 明确 `maxObservedDirtyDepth` 维护与复位；
  - **N04（建议修改）**：§6.4 调整预检顺序（先取 `ModelView` 再验 `parent`/`outNodeCapacity`），明确失败不写 `outNodeEntities`、成功仅写前 `nodeCount` 项；
  - **N05（建议修改）**：§6.3 补充 `SetParent` 剪切警告与近零行列式不做符号翻转规则；
  - **N06（建议修改）**：§6.1/§6.2 补充 `SceneDebugDrawOptions::fallbackAspectRatio`，§6.3 明确组件数据仅存于 `dense[]` 条目中（唯一存储）；
  - **N07（仅供参考）**：§6.3 补充单槽位内存估算（约 250B，默认 16384 约 4 MiB）。

- **第 3 轮复核（针对 `PROP-0011` v3）**：确认第 2 轮 N01～N07 已全部落实（脏桶、缓存同步、`SetParent` 与 `InstantiateModel` 设计已无逻辑漏洞），仅余 M01（必须修改）、M02（建议修改）与 M03（仅供参考），已全部采纳修订至 **v4**：
  - **M01（必须修改）**：§6.3 `DecomposeTrs` 负缩放判定改为尺度无关的 `det / (sx * sy * sz) < 0.0F`（仅三轴均 `> kEpsilon` 时判定），并在 §7 补充 `0.01`/`0.001` 小尺度镜像测试；
  - **M02（建议修改）**：§6.2 补充 `CreateEntity` 的 `activeSelf`/`activeInHierarchy` 初值与 `Add*` 条目缓存初值来源规则，§7 补充对应测试；
  - **M03（仅供参考）**：§6.3 `SetParent` 步骤 3 补充前置缓存同步幂等且不改变可观察状态的说明。
- **第 4 轮复核（针对 `PROP-0011` v4）**：Claude Sonnet 5.5 确认 M01～M03 全部落实，七维度（方案适用项）未发现新的“必须修改”或“建议修改”问题，最终结论：**`通过`**（P01 仅供参考：转写 `ADR-0010` / `Scene.md` 时保持整模型与单节点挂载契约措辞一致）。

## 9. 审批结论（负责人）

- **结论**：批准（通过关卡 2，2026-12-24）
- **意见**：批准方案 A（`SceneWorld` + 句柄化稀疏集 + 双向侵入式深度脏桶 + 零查表缓存视图 + `DecomposeTrs`/`InstantiateModel` 契约）。
- **授权**：已转写 `ADR-0010` 并生成 `Work/Tasks/SceneModule/` 实施计划；阶段 3 实施 L2 权限待关卡 3 确认后授予。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-24 | 步骤 2.1 初稿 + 步骤 2.2 补全：完成现状实查、引擎对标、方案对比与详细设计初稿 | 启动 REQ-0011 阶段 2 设计 |
| 2 | 2026-12-24 | 逐条吸收 Claude Sonnet 5.5 首轮交叉评审意见 R01～R12：主类改名 `SceneWorld`、增加轻量 `tag`、删 `castShadows`、补全 `*EntryView`/`SceneStats`/`SceneDebugDrawOptions`、深度脏桶不变量、`const` 读写分离、`SingularTransform`、`DecomposeTrs`/`Mat3->Quat` 与 `InstantiateModel` 完整契约 | 完成交叉评审整改并准备复核/关卡 2 审批 |
| 3 | 2026-12-24 | 吸收第 2 轮独立复核意见 N01～N07：引入 `RecomputeWorldAndSyncEntries` 统一刷新、双向侵入式脏桶 O(1) 摘除、`CreateEntity` 非根入脏桶与 `maxObservedDirtyDepth` 复位、调整 `InstantiateModel` 预检顺序、补 `fallbackAspectRatio` 与唯一存储说明 | 修复 v2 新增设计中的内部一致性缺陷并准备最终复核/关卡 2 审批 |
| 4 | 2026-12-24 | 吸收第 3 轮独立复核意见 M01～M03：`DecomposeTrs` 负缩放改为尺度无关相对判定 `det / (sx * sy * sz) < 0.0F`、补 `CreateEntity` 激活初值与 `Add*` 条目缓存初值规则、补 `SetParent` 缓存同步幂等说明 | 修复小尺度镜像矩阵行列式绝对阈值误判，准备最终复核/关卡 2 审批 |
| 4 | 2026-12-24 | 记录第 4 轮独立复核最终结论“通过”及负责人关卡 2 批准，状态设为 `Approved` | 通过设计关卡，转写 `ADR-0010` 并进入实施计划阶段 |

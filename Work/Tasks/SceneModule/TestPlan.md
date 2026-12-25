---
Title: Scene 模块 测试计划
Summary: REQ-0011 Scene 模块的自动化测试范围、用例矩阵、工程门禁与通过标准
ReadWhen: 编写或执行 Scene 模块的测试时
Status: Draft
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Related: REQ-0011, PROP-0011, ADR-0010
---

# Scene 模块 测试计划

## 1. 测试范围

对应 `REQ-0011` v2 验收标准 3～7，覆盖 `MJQ::Scene` 公共 API、单向 DAG、零 `C4251` ABI、E1 合规、核心数据结构不变量与安装消费端验证。

## 2. 自动化测试（AI 独立完成）

| 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| `SceneLifecycleAndConfig` | 单元 | `Create`/`Shutdown`/`Clear`/移动语义；配置交叉校验（`maxEntityCount > kMaxIndex`、组件上限 `> maxEntityCount`、`maxHierarchyDepth == 0` 或 `> 256`）、字节溢出与分配失败回滚（自定义计数分配器断言零泄漏） | AC3, AC4, AC6 |
| `EntityGenerationAndMeta` | 单元 | 创建/销毁、迭代级联销毁、世代递增与悬空句柄拒绝、世代上限退役判定与 `retiredSlotCount`、可见 ASCII 规整与 63 字节截断、`GetName` 有效期、`tag` 读写 | AC6 |
| `HierarchyAndDirtyBuckets` | 单元 | `SetParent` 环检测、子树高度原子深度上限、`keepWorldTransform`（正常、`SingularTransform` 回滚与剪切警告）、父非单位变换下 `CreateEntity` 世界矩阵、停用父节点下 `CreateEntity` 的 `activeInHierarchy == false`、同帧多次修改去重、重挂脏子树与销毁脏节点（双向链无遗漏无死循环） | AC6 |
| `TransformSyncConsistency` | 单元 | 先 `GetWorldTransform(child)` 惰性同步再 `UpdateTransforms()` 断言 `*EntryView` 条目缓存与槽位世界矩阵严格一致；对脏实体 `AddModel` 后 `UpdateTransforms()` 缓存刷新；`GetCachedWorldTransform` 纯 `const` 只读语义；`activeSelf`/`activeInHierarchy` 传播 | AC6 |
| `ComponentsAndMainCamera` | 单元 | `Camera`/`Model`/`Light`/`SceneEnvironment` CRUD、重复/缺失错误码、字段校验（`aspectRatio <= 0`、聚光灯半角范围、线性颜色、`range > 0`）、swap-and-pop 后 `*EntryView` 一致性、同优先级主相机按 `entity.Index()` 升序确定性回退 | AC6 |
| `DecomposeTrsMatrix` | 单元 | 纯镜像、均匀小尺度 `0.01`/`0.001` 镜像矩阵（断言 `ComposeTrs(Decompose(M)) ≈ M` 且 `hasNegativeScale` 一致）、非均匀缩放 + 旋转、含剪切（`outHadShear == true` 且近似无 NaN/Inf）、单轴/三轴零缩放（单轴保留旋转、退化分支不翻转） | AC6 |
| `InstantiateModelAtomic` | 集成 | 复用 `ResourceManager` 加载真实测试 glTF（单根与多根）；验证 `outNodeEntities`、容量不足原子失败且不写 `outNodeEntities`、无效 `ModelHandle`/`parent` 错误码、剪切警告 | AC6 |
| `SubmitDebugDrawIntegration` | 集成 | 停用实体跳过、`resourceManager == nullptr` 仅跳过模型包围盒、`aspectRatio <= 0` 使用 `fallbackAspectRatio`、对接 `DebugContext` 验证输出线段计数 | AC6 |
| `ConsumerTestScene` | 端到端 | 安装后独立 `find_package(MJQEngine)` 创建 `SceneWorld`、构建简单层级、更新变换并读取 `*EntryView` | AC4, AC6 |
| `MultiConfigAndGates` | 工程门禁 | `windows-msvc` 与 `windows-msvc-shared` 6 构型零警告零 `C4251`、`ctest`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` | AC4, AC5, AC6 |

## 3. 自动化辅助测试（AI 执行并分析）

不适用（`Scene` 为纯 CPU 数据与层级模块，无图形上下文与渲染输出）。

## 4. 人工测试（负责人）

不涉及视觉/交互/平台窗口行为；由负责人依据自动化测试报告、独立代码审查记录与交付报告执行关卡 4 验收。

## 5. 性能测试

无硬性帧率指标；在单测中记录默认容量（`16384` 实体）`SceneStats::totalMemoryBytes` 与 `Scene.md` 估算对照（单槽位约 250B，默认预分配约 4 MiB），并验证脏桶仅重算变化子树（`lastUpdatedTransformCount` 断言）。

## 6. 测试环境

Windows 11、Visual Studio 2022（MSVC 14.44）、Ninja Multi-Config、Catch2 v3.16.1、`.venv` Python 与 `clang-format`/`clang-tidy` 23.1.4。

---
Title: Scene 模块 实施计划
Summary: 按 ADR-0010 分 6 个任务实现 Layer 3 MJQ::Scene 模块、Catch2 单元测试、ConsumerTest 与文档交付
ReadWhen: 实施 Scene 模块时；中断后恢复工作时
Status: Draft
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Related: REQ-0011, PROP-0011, ADR-0010
---

# Scene 模块 实施计划

## 1. 依据

- **需求**：[REQ-0011](../../Requests/REQ-0011-SceneModule.md)（版本 2，`Confirmed`）
- **方案**：[PROP-0011](../../Proposals/PROP-0011-SceneModule.md)（版本 4，`Approved`）
- **决策**：[ADR-0010](../../../Docs/Decisions/ADR-0010-SceneModule.md)（`Approved`）
- **授权**：待关卡 3（实施关卡）确认并授予 **L2 开发权限**；允许修改的范围见第 3 节。

## 2. 实施步骤

按顺序列出 6 个任务，具体依赖与验收标准见 [TaskList.md](TaskList.md)：

1. **T01 公共头文件与 CMake 骨架**：创建 6 个纯 ASCII、零 STL 成员、含英文 Doxygen 的公共头文件，在 `Source/CMakeLists.txt` 接入 `MJQScene` / `MJQ::Scene`（静态 `STATIC` / 动态 `OBJECT` 归并 `MJQEngine.dll`）。
2. **T02 实体槽位池、双向侵入式脏桶与层级管理**：实现 `SceneWorld` 生命周期、配置交叉校验、世代退役、名称规整与 `tag`、`activeSelf`/`activeInHierarchy` 传播、`RecomputeWorldAndSyncEntries`、`SetParent` 原子层级与 `UpdateTransforms()`。
3. **T03 组件稀疏集与零查表只读视图**：实现 `Camera`/`Model`/`Light` 唯一 `dense[]` 稀疏集存储与字段校验、`SceneEnvironment`、同优先级确定性主相机回退及 `*EntryView` 视图。
4. **T04 `SceneMath`、`InstantiateModel` 与 `SubmitDebugDraw`**：实现 Shepperd 分支 `Mat3 -> Quat` 与尺度无关负缩放 `DecomposeTrs`、`InstantiateModel` 原子展开（单/多根 + `outNodeEntities`）与 `const` `SubmitDebugDraw`。
5. **T05 自动化测试与全量门禁**：编写 `Tests/Scene/**` Catch2 单元测试与 `Tests/ConsumerTest` 最小消费验证，执行静动态 6 构型编译、`ctest`、`CheckCode.py --all`、`CheckDocs.py` 与 `GenerateDocIndex.py --check`。
6. **T06 独立代码审查与交付归档**：完成异源模型/新会话代码审查与整改闭环，交付 `Docs/Architecture/Modules/Scene.md`、`Work/Deliveries/SceneModule/` 及台账更新。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Scene/Include/MJQ/Scene/*.h` | 6 个公共头文件（`SceneError.h`、`SceneTypes.h`、`SceneComponents.h`、`SceneViews.h`、`SceneWorld.h`、`Scene.h`） |
| 新增 | `Source/Scene/Src/**` | `SceneWorld`、脏桶层级、稀疏集组件、`SceneMath`、`InstantiateModel` 与 `SubmitDebugDraw` 实现 |
| 新增 | `Tests/Scene/**` | Catch2 单元测试 |
| 新增 | `Docs/Architecture/Modules/Scene.md` | Scene 模块架构与 API 说明文档（验收通过后生效） |
| 新增 | `Work/Deliveries/SceneModule/**` | `DevelopmentReport.md`、`AutomatedTestReport.md` |
| 修改 | `Source/CMakeLists.txt` | 新增 `MJQScene` / `MJQ::Scene` 目标并归并 `MJQEngine` |
| 修改 | `Tests/CMakeLists.txt` | 注册 `Scene` 单元测试源与依赖闭包（`MJQ::Scene`、`MJQ::Resource`、`MJQ::Platform`、`MJQ::Debug`、`MJQ::Core`） |
| 修改 | `Tests/ConsumerTest/**` | 增加 `MJQ::Scene` 最小消费验证 |
| 修改 | `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` | 验收通过后同步模块实现状态、术语与当前任务 |

**明确零修改**：`Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/`、`ThirdParty/`。不在此表中的文件不得修改；确需修改时先停下来说明原因。

## 4. 接口变化

新增 `MJQ::Scene` 公共 API 与 `MJQ_ENGINE_API` 导出符号（详见 `ADR-0010` §5）；**零修改**任何既有模块公共 API/ABI。

## 5. 测试

详细测试用例与通过标准见 [TestPlan.md](TestPlan.md)。核心覆盖生命周期/容量交叉校验、世代退役、双向脏桶与惰性同步一致性、`SetParent` 原子性（含 `SingularTransform`）、组件池与主相机、`DecomposeTrs`（含 `0.01`/`0.001` 小尺度镜像与剪切）、`InstantiateModel`、`SubmitDebugDraw`、静动态 6 构型与 `ConsumerTest` 以及全部代码/文档检查脚本。

## 6. 风险与回退

- **风险 1**：`clang-tidy` / MSVC `/WX` 在新头文件或数学代码处产生告警 → 逐项按 `CodingStandards.md` 修复，禁止豁免压制。
- **风险 2**：脏桶双向链表与 swap-and-pop 边界缺陷 → 由 T05 构造重挂脏子树、销毁脏节点、先惰性同步再批量刷新组合用例严测。
- **回退**：所有新增代码集中于 `Source/Scene/` 与 `Tests/Scene/`，若遇架构级阻断可直接回滚本任务未提交变更，不影响任何已验收模块。

## 7. 文档影响预估

- 阶段 3/5 需新增 `Docs/Architecture/Modules/Scene.md`、`Work/Deliveries/SceneModule/{DevelopmentReport.md, AutomatedTestReport.md}`；
- 验收后需更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md` 与 `AGENTS.md`（并重跑 `GenerateDocIndex.py`）。

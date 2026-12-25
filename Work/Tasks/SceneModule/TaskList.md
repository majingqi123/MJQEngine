---
Title: Scene 模块 任务列表
Summary: REQ-0011 Scene 模块的任务拆分、依赖、允许修改范围和当前进度
ReadWhen: 实施 Scene 模块时；中断后恢复工作时
Status: Draft
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-25
Related: REQ-0011, PROP-0011, ADR-0010
---

# Scene 模块 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 公共头文件与 CMake 双模式目标骨架 | 无 | Done |
| T02 | `SceneWorld` 生命周期、实体池、双向侵入式脏桶与层级 | T01 | Done |
| T03 | 组件稀疏集唯一存储、`SceneEnvironment` 与 `*EntryView` | T02 | Done |
| T04 | `SceneMath`（`DecomposeTrs`）、`InstantiateModel` 与 `SubmitDebugDraw` | T03 | Done |
| T05 | Catch2 单元测试、`ConsumerTest` 与全量静动态门禁 | T04 | Done |
| T06 | 独立代码审查闭环、模块文档与交付报告 | T05 | Done |

## 任务详情

### T01 公共头文件与 CMake 双模式目标骨架

- **输入**：`ADR-0010` §5、`Source/CMakeLists.txt`
- **输出**：6 个纯 ASCII 公共头（`SceneError.h`、`SceneTypes.h`、`SceneComponents.h`、`SceneViews.h`、`SceneWorld.h`、`Scene.h`）及 `MJQScene` / `MJQ::Scene` 目标接入
- **允许修改的文件**：`Source/Scene/Include/MJQ/Scene/*.h`、`Source/Scene/Src/SceneError.cpp`、`Source/Scene/Src/SceneWorld.cpp`（最小占位桩）、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`
- **验收标准**：静态/动态 Debug 构型编译通过，零 `C4251`，公共头纯 ASCII、自包含且带完整英文 Doxygen 注释；`PUBLIC` 仅依赖 `MJQ::Core`、`MJQ::Resource`、`MJQ::Debug`。
- **备注**：2026-12-24 负责人批准将 `CMake/PackageConfig.cmake` 纳入本任务范围（静态导出追加 `MJQScene`，安装 `Source/Scene/Include/`），否则安装后 `ConsumerTest` 无法消费 Scene 头文件与静态库。

### T02 `SceneWorld` 生命周期、实体池、双向侵入式脏桶与层级

- **输入**：T01、`ADR-0010` §5.2/§5.4/§5.5/§5.8
- **输出**：`SceneWorld::Create`/`Shutdown`/`Clear`、配置交叉校验、世代退役、名称 ASCII 规整与 `tag`、`activeSelf`/`activeInHierarchy`、`SetParent` 原子流程、`RecomputeWorldAndSyncEntries`、双向侵入式脏桶与 `UpdateTransforms()`
- **允许修改的文件**：`Source/Scene/Src/SceneInternal.h`、`Source/Scene/Src/SceneWorld.cpp`、`Source/Scene/Src/SceneHierarchy.cpp`
- **验收标准**：无内存泄漏、分配失败原子回滚、不变量“脏节点 ⇒ 子树全脏”成立、惰性同步与批量刷新同源更新缓存、O(1) 摘除无断链/成环。
- **备注**：—

### T03 组件稀疏集唯一存储、`SceneEnvironment` 与 `*EntryView`

- **输入**：T02、`ADR-0010` §5.3/§5.7
- **输出**：`Camera`/`Model`/`Light` 稀疏集 CRUD 与字段校验、`SetEnvironment`/`GetEnvironment`、确定性主相机回退及 `GetCameras`/`GetModels`/`GetLights`/`GetStats`
- **允许修改的文件**：`Source/Scene/Src/SceneInternal.h`、`Source/Scene/Src/SceneComponents.cpp`、`Source/Scene/Src/SceneWorld.cpp`
- **验收标准**：组件数据仅存于 `dense[]` 条目中；swap-and-pop 后 `sparse` 与 `*EntryView` 一致；同优先级主相机按 `entity.Index()` 升序选取；零堆分配只读视图。
- **备注**：—

### T04 `SceneMath`（`DecomposeTrs`）、`InstantiateModel` 与 `SubmitDebugDraw`

- **输入**：T03、`ADR-0010` §5.5/§5.6/§5.7
- **输出**：Shepperd 分支 `Mat3 -> Quat`、尺度无关负缩放与剪切检测 `DecomposeTrs`、`InstantiateModel` 原子展开（单/多根 + `outNodeEntities`）及 `const` `SubmitDebugDraw`
- **允许修改的文件**：`Source/Scene/Src/SceneMath.cpp`、`Source/Scene/Src/SceneHierarchy.cpp`、`Source/Scene/Src/SceneDebugDraw.cpp`、`Source/Scene/Src/SceneWorld.cpp`
- **验收标准**：`0.01`/`0.001` 小尺度镜像矩阵不丢失反射；剪切记警告并近似继续；`InstantiateModel` 先取 `ModelView` 再校验 `parent`/`outNodeCapacity` 且失败不留半成品不写 `outNodeEntities`；`SubmitDebugDraw` 跳过停用实体。
- **备注**：—

### T05 Catch2 单元测试、`ConsumerTest` 与全量静动态门禁

- **输入**：T04、`Work/Tasks/SceneModule/TestPlan.md`
- **输出**：`Tests/Scene/**` 完整单测、`Tests/ConsumerTest` 消费验证、静动态 6 构型构建与 `ctest`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 实跑结果
- **允许修改的文件**：`Tests/Scene/**`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/**`（及发现缺陷时的 `Source/Scene/**`）
- **验收标准**：`TestPlan.md` 全部用例与自动门禁零失败、零编译警告、零静态分析告警。
- **备注**：2026-12-24 实跑通过：静态/动态 Debug、Release、RelWithDebInfo 六构型 `ctest` 均为 86/86；安装后 `ConsumerTest` 静态 `Shared=OFF`、动态 `Shared=ON`；`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。`maxEntityCount > kMaxIndex` 因 `Entity::kMaxIndex == 0xFFFFFFFF` 无法用 `uint32` 构造；世代上限退役无法在不暴露内部钩子的前提下模拟，单测覆盖正常销毁后 `retiredSlotCount == 0`。

### T06 独立代码审查闭环、模块文档与交付报告

- **输入**：T05 全部实跑证据
- **输出**：异源模型/独立新会话代码审查记录与整改闭环、`Docs/Architecture/Modules/Scene.md`、`Work/Deliveries/SceneModule/{DevelopmentReport.md, AutomatedTestReport.md}`、验收后更新 `FeatureCapabilities.md`/`Glossary.md`/`AGENTS.md`
- **允许修改的文件**：`Docs/Architecture/Modules/Scene.md`、`Work/Deliveries/SceneModule/**`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md`
- **验收标准**：发起审查前告知负责人；审查“必须修改”项全部闭环；通过关卡 4 验收。
- **备注**：2026-12-24 第 1 轮独立审查结论为 `通过`（0 项必须修改；R01–R03 建议修改，R04–R06 仅供参考）。负责人决定：采纳 R01/R02；R03 保持已批准公式，审查闭环后写入 `Scene.md` 的 1.0 限制；R04–R06 仅记录。2026-12-25 第 2 轮独立审查结论为 `通过`：确认 R01/R02 已整改，R03 公式未改写，R04–R06 仅记录；审查者复跑六构型 `ctest` 89/89、`ConsumerTest` 与文档门禁，`CheckCode.py --all --jobs 2` 通过。2026-12-25 本会话完成最终独立代码审查（通过，0 项必须修改），并已产出 `Docs/Architecture/Modules/Scene.md` 与 `Work/Deliveries/SceneModule/{DevelopmentReport.md, AutomatedTestReport.md}`，等待关卡 4 验收后更新台账与 `AGENTS.md`。

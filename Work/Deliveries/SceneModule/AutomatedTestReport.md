---
Title: Scene 模块自动测试报告
Summary: 记录 REQ-0011（MJQ::Scene）最终版代码的独立复核测试/门禁实跑结果与 T05/T06 阶段全量构型验证记录
ReadWhen: 验收 Scene 模块时；排查 Scene 相关测试失败时
Status: Final
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-25
Related: REQ-0011, PROP-0011, ADR-0010
---

# Scene 模块自动测试报告

> 只记录实际执行过的测试，并明确区分本轮独立复核实跑项与 T05/T06 前序记录项。

## 1. 执行环境

- **构建配置**：Static（`windows-msvc`）与 Shared（`windows-msvc-shared`） × `Debug` / `Release` / `RelWithDebInfo`
- **编译器与工具链**：Visual Studio 2022（MSVC 14.44）、Ninja Multi-Config、Catch2 v3.16.1、LLVM `clang-format` / `clang-tidy` `23.1.4`（`.venv`）
- **本轮独立复核实跑命令（2026-12-25）**：
  - `.\out\b\windows-msvc\bin\Debug\MJQSceneTests.exe`
  - `.\out\b\windows-msvc-shared\bin\Debug\MJQSceneTests.exe`
  - `ctest --preset test-debug -R Scene --output-on-failure` 与 `ctest --preset test-shared-debug -R Scene --output-on-failure`
  - `cmd /c "call vcvars64.bat >nul && .venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug --jobs 4"`
  - `.venv\Scripts\python.exe Scripts/CheckDocs.py` 与 `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check`

## 2. 结果汇总

| 类别 | 范围 / 次数 | 通过 | 失败 | 说明 |
|---|---|---|---|---|
| `MJQSceneTests.exe`（Static Debug，本轮实跑） | 22 用例 / 311 断言 | 22 / 311 | 0 | 本轮独立复核实跑 |
| `MJQSceneTests.exe`（Shared Debug，本轮实跑） | 22 用例 / 311 断言 | 22 / 311 | 0 | 本轮独立复核实跑 |
| `CheckCode.py --all --jobs 4`（本轮实跑） | 130 个目标文件 | 130 | 0 | `clang-format`、E1 词法扫描、`clang-tidy` 全通过 |
| `CheckDocs.py` & `GenerateDocIndex.py --check`（本轮实跑） | 2 项 | 2 | 0 | 本轮独立复核实跑 |
| 6 构型全量 `ctest` & `ConsumerTest`（T05/T06 阶段记录） | 6 组 × 89 项 + 2 组消费测试 | 全通过 | 0 | 见 `Work/Tasks/SceneModule/TaskList.md`（本轮未重跑 Release/RelWithDebInfo 与 `ConsumerTest`） |
| 自动化辅助测试 / GPU 渲染比对 | — | — | — | 不适用（纯 CPU 模块） |

## 3. 明细

| 用例 / 门禁 | 结果 | 说明 |
|---|---|---|
| `SceneLifecycleAndConfig`（5 用例） | 通过 | `Create`/`Shutdown`/`Clear`/移动、配置交叉校验、OOM 分配器回滚、多实例隔离 |
| `EntityGenerationAndMeta`（4 用例） | 通过 | 世代递增与失效、可见 ASCII 规整与 63B 截断、`tag`、迭代级联销毁与容量上限 |
| `HierarchyAndDirtyBuckets`（5 用例） | 通过 | 环检测、子树高度深度上限、`SetActive` 传播、父非单位变换创建、`keepWorldTransform` 奇异/剪切、重挂脏子树与销毁脏节点 |
| `TransformSyncConsistency`（2 用例） | 通过 | 先 `GetWorldTransform` 惰性同步再 `UpdateTransforms()` 条目缓存一致性、`lastUpdatedTransformCount` 剪枝 |
| `ComponentsAndMainCamera`（2 用例） | 通过 | `Camera`/`Model`/`Light`/`SceneEnvironment` CRUD 校验、swap-and-pop、同优先级按 `entity.Index()` 回退 |
| `DecomposeTrsMatrix` & `InstantiateModelAtomic`（2 用例） | 通过 | 镜像、`0.01`/`0.001` 小尺度镜像、剪切、单/三轴零缩放；单根/多根 glTF 展开、`outNodeEntities` 与原子失败 |
| `SubmitDebugDrawIntegration`（2 用例） | 通过 | 停用实体跳过、`resourceManager == nullptr` 跳过模型包围盒、`fallbackAspectRatio` 与 `DebugContext` 对接 |
| `CheckCode.py --all`（130 文件） | 通过 | `clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`（退出码 `0`） |
| `CheckDocs.py` & `GenerateDocIndex.py --check` | 通过 | 退出码均为 `0` |

## 4. 失败分析

最终版代码无失败项。

## 5. 原始输出摘要

- `.\out\b\windows-msvc\bin\Debug\MJQSceneTests.exe`：`All tests passed (311 assertions in 22 test cases)`
- `.\out\b\windows-msvc-shared\bin\Debug\MJQSceneTests.exe`：`All tests passed (311 assertions in 22 test cases)`
- `CheckCode.py --all --build-dir out/b/windows-msvc --config Debug --jobs 4`：`Target files (130): ... clang-format: OK / Lexical scan: OK / clang-tidy: OK`
- `CheckDocs.py`：`CheckDocs PASSED: 0 issues found.`
- `GenerateDocIndex.py --check`：`GenerateDocIndex: OK (45 entries up-to-date).`

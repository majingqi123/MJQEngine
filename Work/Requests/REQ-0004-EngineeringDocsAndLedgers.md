---
ID: REQ-0004
Version: 3
Title: 配套工程规范与项目台账
Summary: 补齐阶段 1 所需的构建运行指南（BuildAndRun.md）、工程规范（GitWorkflow/ThirdPartyPolicy/TestingStrategy）与项目基础台账（FeatureCapabilities/TechDebt/Glossary），总体架构留待后续需求
ReadWhen: 处理 REQ-0004 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-16
Updated: 2026-12-17
Level: M
Related: ADR-0001, ADR-0002, ADR-0003, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Standards/DocumentationRules.md, ../../AI/Workflow.md
---

# REQ-0004 配套工程规范与项目台账

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 2026-12-16 原需求：“下一个需求做阶段一的收尾”
> 2026-12-17 负责人调整：“这个需求改为‘配套工程规范与项目台账’，架构后续再开一个需求”

## 2. 需求理解（AI 复述）

- **要解决的问题**：阶段 1 已完成 `ADR-0001`（CMake 工程骨架与 Catch2）、`ADR-0002`（C++ 编码/命名规范与 `CheckCode.py`）和 `ADR-0003`（GitHub Actions CI 与环境/文档/索引自动化脚本），但仍缺少面向新环境搭建的 `BuildAndRun.md`、与既有决策配套的 `GitWorkflow.md` / `ThirdPartyPolicy.md` / `TestingStrategy.md` 规范文档，以及项目基础台账（`FeatureCapabilities.md`、`TechDebt.md`、`Glossary.md`）。
- **背景**：将总体架构设计（`SystemArchitecture.md`）拆出到后续独立需求后，本次聚焦于把已批准的工程基线与研发约定沉淀为可查阅、可执行、可追溯的正式项目文档与台账。
- **目标**：补齐配套工程规范与项目基础台账，使任何开发者或 AI 都能按文档完成全新环境的配置、编译、测试与日常协作，并为后续总体架构与阶段 2 开发提供清晰的台账基线。

## 3. 范围

- **包含**：
  1. **全新环境构建与运行指南（`Docs/Environment/BuildAndRun.md`）**：从零配置 VS 2022 17.14、Windows SDK、CMake、Git、Python `.venv`、IDE 格式化指向、构建（Static/Shared）、运行单元测试、`ConsumerTest` 及外部调试入口 `MJQ_EXTERNAL_APP_DIR` 的完整步骤。
  2. **工程规范补齐**：
     - `Docs/Standards/GitWorkflow.md`（分支策略、提交信息规范、L3 合并提交要求、`ci-gate` 门禁配合）；
     - `Docs/Standards/ThirdPartyPolicy.md`（从 `ADR-0001` 第 5.1 节沉淀为独立的第三方库评估、裁剪、双提交补丁与体积门槛规范）；
     - `Docs/Testing/TestingStrategy.md`（单元测试、`ConsumerTest`、多线程断言约定与后续渲染回归测试边界）。
  3. **项目基础台账初始化**：
     - `Docs/Project/FeatureCapabilities.md`（如实记录当前仅具备最小 CMake 工程骨架，尚无运行时业务功能）；
     - `Docs/Project/TechDebt.md`（初始化技术债务台账）；
     - `Docs/Project/Glossary.md`（整理现有文档已使用的核心术语：RHI、SDK、Preset、ConsumerTest、Static/Shared 等）。
  4. **文档联动更新**：更新 `AGENTS.md`（第 1 节任务状态、第 5 节由 `GenerateDocIndex.py` 自动刷新、第 6 节指向 `BuildAndRun.md`）、`DocumentationRules.md` 第 2 节目录说明（同步已落地文档，不改变规范语义），并通过 `CheckDocs.py` 与 `GenerateDocIndex.py --check`。
- **不包含**：
  1. **不包含总体系统架构设计**（`Docs/Architecture/SystemArchitecture.md` 留待后续独立需求）。
  2. 不包含 `Docs/Project/ProductRequirements.md` 与 `Docs/Project/Roadmap.md`（默认留待后续需求，可在第 6 节确认）。
  3. 不编写任何引擎运行时业务模块（`Core`、`Platform`、`RHI` 等）C++ 代码，不引入新第三方库。
- **是否在 `Scope.md` 范围内**：是。属于阶段 1 工程规范与基础台账建设。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 确认后产出 `Work/Proposals/PROP-0004-EngineeringDocsAndLedgers.md`（明确各文档边界、与既有 ADR 的衔接方式及 `BuildAndRun.md` 的关键流程），经负责人批准（关卡 2）并授予 L2 权限。
3. 交付第 3 节确认范围内的全部 `Docs/` 文档，严格符合 `DocumentationRules.md`（中文书写、元数据完整、不重复定义已有 ADR 规则而以引用为主、不写未实现的既定事实）。
4. `Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check` 与 GitHub Actions `CI.yml` 全部通过。
5. 通过关卡 4（交付关卡）验收。

## 5. 约束与影响

- **技术约束**：
  - 不与已批准的 `ADR-0001`、`ADR-0002`、`ADR-0003`、`Scope.md`、`ProjectOverview.md` 冲突；同一规则只在一处权威定义（`DocumentationRules.md` 第 8 节）。
  - `FeatureCapabilities.md` 必须严格反映“当前尚无正式引擎业务模块实现”的真实状态。
- **受影响的模块**：仅 `Docs/`、`AGENTS.md` 与 `Work/`（不修改 `Source/`、`Tests/`、`CMakeLists.txt`、`Scripts/`、`.github/`）。
- **任务级别**：M（已确认）。理由：拆出总体架构后，本需求不涉及架构变更、公共 API 修改或第三方库引入，属于在已批准决策框架内补齐配套工程文档与台账。

## 6. 待澄清的问题

以下问题已在 2026-12-17 关卡 1 确认中由负责人澄清：

1. **任务级别确认**：调整为 **M 级**（需求 → 设计 → 实施 → 交付，不强制外部交叉评审）。
2. **范围确认**：包含 **4 份工程文档**（`BuildAndRun.md`、`GitWorkflow.md`、`ThirdPartyPolicy.md`、`TestingStrategy.md`）+ **3 份项目台账**（`FeatureCapabilities.md`、`TechDebt.md`、`Glossary.md`）；**不包含** `ProductRequirements.md` 与 `Roadmap.md`。
3. **Windows SDK 版本（`EnvironmentRequirements.md` E04）**：在 `BuildAndRun.md` 中继续维持 `ADR-0001` 的“**暂不锁定**具体版本号，到接入 DX12 后端时再定”。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2026-12-17
- **意见**：M 级；包含 4+3；不包含 `ProductRequirements.md` 与 `Roadmap.md`；Windows SDK 版本暂不锁定。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-16 | 初版（原名 `REQ-0004-Phase1Closure.md`） | 根据负责人“做阶段一的收尾”起草 |
| 2 | 2026-12-17 | 拆出总体架构设计，更名为“配套工程规范与项目台账”，级别调整为 M（暂定） | 负责人指示架构后续单开需求 |
| 3 | 2026-12-17 | 记录第 6 节澄清结论，状态改为 `Confirmed`，级别确认 M 级 | 负责人完成关卡 1 需求确认 |

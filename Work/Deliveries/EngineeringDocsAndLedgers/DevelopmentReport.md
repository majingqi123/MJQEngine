---
Title: REQ-0004 开发交付报告
Summary: 记录 REQ-0004（配套工程规范与项目台账）的交付内容、改动文件清单、与方案的偏差及文档影响评估
ReadWhen: 验收 REQ-0004 或追溯其实施过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: REQ-0004, PROP-0004
---

# REQ-0004 开发交付报告

## 1. 完成内容

按已批准的 `PROP-0004` v2（方案 A：操作指南 + 单一权威引用）完成全部 4 份工程规范文档与 3 份项目台账的编写、联动更新与本地实测验证：

1. **4 份工程规范文档**（均设 `Status: Approved` 并保留审批记录表）：
   - `Docs/Environment/BuildAndRun.md`：覆盖全新环境前置工具与 Windows SDK 暂不锁定说明、`vcvars64` 初始化、6 组 `CMakePresets`、`cmake --install`、`ConsumerTest`（含 Shared `PATH` 前置）、`MJQ_EXTERNAL_APP_DIR` 及检查/排错指南。
   - `Docs/Standards/GitWorkflow.md`：对齐 `AI/Workflow.md` §6（L2/L3 权限、英文提交信息、合并提交）与 `ADR-0003` `code` glob、`ci-gate` 门禁政策。
   - `Docs/Standards/ThirdPartyPolicy.md`：从 `ADR-0001` §5.1/§5.3.1/§5.4.3 沉淀标准第三方库接入 Checklist、隔离策略、体积门槛与检查豁免。
   - `Docs/Testing/TestingStrategy.md`：明确 Catch2 单元测试、`ConsumerTest` 端到端测试、阶段 2 Mesa 渲染回归边界及人工验收边界。
2. **3 份项目基础台账**（均设 `Status: Approved`，按 `DocumentationRules.md` §4.3 不设审批记录表）：
   - `Docs/Project/FeatureCapabilities.md`：分两栏如实区分已验证工程基础能力与未实现的 1.0 目标能力（显式说明占位 `MJQ::Core` 不是 `Scope.md` Core 业务能力）。
   - `Docs/Project/TechDebt.md`：登记 `TD-0001`（阶段 3 打包时复核私有第三方导出合并与 `ThirdPartyNotices`，来源 `ADR-0001` §6）。
   - `Docs/Project/Glossary.md`：收录已在批准文档中出现的 9 个核心术语并链接权威出处。
3. **联动更新**：
   - `Docs/Standards/DocumentationRules.md`：仅第 2 节 `Testing/` 下补充 `TestingStrategy.md`。
   - `AGENTS.md`：第 6 节更新 `BuildAndRun.md` 正式引用；第 5 节通过 `Scripts/GenerateDocIndex.py` 自动更新至 32 条索引。

## 2. 改动文件清单

- **新建**：
  - `Docs/Environment/BuildAndRun.md`
  - `Docs/Standards/GitWorkflow.md`
  - `Docs/Standards/ThirdPartyPolicy.md`
  - `Docs/Testing/TestingStrategy.md`
  - `Docs/Project/FeatureCapabilities.md`
  - `Docs/Project/TechDebt.md`
  - `Docs/Project/Glossary.md`
  - `Work/Requests/REQ-0004-EngineeringDocsAndLedgers.md`
  - `Work/Proposals/PROP-0004-EngineeringDocsAndLedgers.md`
  - `Work/Tasks/EngineeringDocsAndLedgers/TaskList.md`
  - `Work/Deliveries/EngineeringDocsAndLedgers/DevelopmentReport.md`
  - `Work/Deliveries/EngineeringDocsAndLedgers/AutomatedTestReport.md`
- **修改**：
  - `Docs/Standards/DocumentationRules.md`（仅第 2 节 `Testing/` 补充 `TestingStrategy.md`）
  - `AGENTS.md`（第 1 节任务状态、第 5 节索引自动更新、第 6 节指向 `BuildAndRun.md`）
- **未改动负面边界**：`Source/`、`Tests/`、`CMakeLists.txt`、`CMakePresets.json`、`Scripts/`、`.github/` 均零修改。

## 3. 与方案的偏差

- **无偏差**。严格遵循 `PROP-0004` v2 先 `Draft` 校验、全部通过后切 `Approved` 再刷新索引的落地顺序。

## 4. 文档影响评估

**需要更新以下文档**（已全部在本批任务中同步完成）：

- 新建 `Docs/Environment/BuildAndRun.md`、`Docs/Standards/{GitWorkflow,ThirdPartyPolicy}.md`、`Docs/Testing/TestingStrategy.md`、`Docs/Project/{FeatureCapabilities,TechDebt,Glossary}.md`；
- 更新 `Docs/Standards/DocumentationRules.md` 第 2 节、`AGENTS.md` 第 1/5/6 节。

## 5. 验收结论（负责人）

- **结论**：Accepted（2026-12-17）
- **意见**：关卡 4 验收通过。

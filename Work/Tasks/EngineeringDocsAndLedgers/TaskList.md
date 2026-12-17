---
Title: REQ-0004 实施任务列表
Summary: 跟踪 REQ-0004（配套工程规范与项目台账）阶段 3～4 的任务进度与文件范围
ReadWhen: 实施或接续 REQ-0004 时
Status: Completed
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: REQ-0004, PROP-0004
---

# REQ-0004 实施任务列表

| ID | 任务 | 允许修改的文件范围 | 验收标准 | 状态 |
|---|---|---|---|---|
| T01 | 归档 `PROP-0004` 审批并建立本任务列表 | `Work/Proposals/PROP-0004-EngineeringDocsAndLedgers.md`、`Work/Tasks/EngineeringDocsAndLedgers/TaskList.md` | 状态与授权记录完整 | Done |
| T02 | 起草 4 份工程规范文档（初稿 `Draft`） | `Docs/Environment/BuildAndRun.md`、`Docs/Standards/GitWorkflow.md`、`Docs/Standards/ThirdPartyPolicy.md`、`Docs/Testing/TestingStrategy.md` | 严格对齐 ADR-0001/0002/0003，无重复定义 | Done |
| T03 | 起草 3 份项目台账（初稿 `Draft`） | `Docs/Project/FeatureCapabilities.md`、`Docs/Project/TechDebt.md`、`Docs/Project/Glossary.md` | 如实区分占位骨架与未实现业务能力，不设审批记录表 | Done |
| T04 | 联动更新 `DocumentationRules.md` 与 `AGENTS.md` | `Docs/Standards/DocumentationRules.md`（仅 §2）、`AGENTS.md`（§6 与 §1） | 不修改其他条款 | Done |
| T05 | 切换 7 份文档为 `Approved`，刷新 `AGENTS.md` 索引并全量检查 | 上述 7 份文档、`AGENTS.md` | `CheckDocs.py` 与 `GenerateDocIndex.py --check` 退出码 0 | Done |
| T06 | 本地实测环境、代码检查及 Static/Shared `install` + `ConsumerTest` | 只读验证（产物在 `out/`） | 全部命令退出码 0 | Done |
| T07 | 撰写交付报告与自动测试报告，提交关卡 4 验收 | `Work/Deliveries/EngineeringDocsAndLedgers/*`、`AGENTS.md` | 交付物齐全，等待验收 | Done |

---
Title: REQ-0003 实施任务列表
Summary: 跟踪 REQ-0003（CI 流水线与工程自动化脚本）阶段 3～4 的各项任务进度与文件范围
ReadWhen: 实施或接续 REQ-0003 时
Status: Completed
Owner: MJQ
Created: 2026-12-16
Updated: 2026-12-16
Related: REQ-0003, PROP-0003, ADR-0003
---

# REQ-0003 实施任务列表

| ID | 任务 | 允许修改的文件范围 | 验收标准 | 状态 |
|---|---|---|---|---|
| T01 | 归档 `PROP-0003` 审批、转写 `ADR-0003` 与本任务列表 | `Work/Proposals/PROP-0003-CIPipelineAndAutomation.md`、`Docs/Decisions/ADR-0003-CIPipelineAndAutomation.md`、`Work/Tasks/CIPipelineAndAutomation/TaskList.md` | 文档状态与元数据完整 | Done |
| T02 | 查询并核实 5 个 GitHub Action 完整 commit SHA 与 `sccache` 版本（≥ 0.11.0） | 只读查询 | 得到真实 40 位 SHA 与可用版本号 | Done |
| T03 | 实现 `Scripts/CheckEnvironment.py` 并运行 `--self-test` 与本机检查 | `Scripts/CheckEnvironment.py` | 退出码 0/1/2，探测 E02–E10 与 VS 内置 Ninja | Done |
| T04 | 实现 `Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py` 并运行 `--self-test` | `Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py` | 覆盖分类矩阵、跨平台链接、标记安全协议与全部负例 | Done |
| T05 | 创建 `.github/workflows/CI.yml` | `.github/workflows/CI.yml` | 锁 SHA、失败关闭 `ci-gate`、PR 2 组 / `main` 6 组、5 条构型命令 | Done |
| T06 | 运行文档检查修复存量形式瑕疵，生成 `AGENTS.md` 索引并联动更新 `Docs/` | `AGENTS.md`、`Docs/Standards/DocumentationRules.md`、`Docs/Environment/EnvironmentRequirements.md` 及检出的存量 `.md` | `CheckDocs.py` 与 `GenerateDocIndex.py --check` 退出码 0 | Done |
| T07 | 本地校验 YAML、脚本自检及构建测试（含 `CheckCode.py` 与 `ConsumerTest`） | 只读验证（产物在 `out/`） | 全部命令退出码 0，记录真实输出 | Done |
| T08 | 撰写交付报告与自动测试报告，更新 `AGENTS.md` 并提交关卡 4 验收 | `Work/Deliveries/CIPipelineAndAutomation/*`、`AGENTS.md` | 交付物齐全，等待负责人验收 | Done |

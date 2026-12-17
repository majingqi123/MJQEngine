---
Title: Git 工作流与提交规范
Summary: 规定 MJQEngine 的分支使用、英文提交信息、合并提交策略、L3 提交推送权限及与 GitHub Actions ci-gate 门禁的配合规则
ReadWhen: 准备创建分支、编写提交信息、发起 Pull Request 或配置分支保护时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: ADR-0003, ../Standards/DocumentationRules.md, ../../AI/Workflow.md
---

# Git 工作流与提交规范

> 本文档定义仓库日常 Git 协作、提交与合并规范。AI 权限边界与审批控制以 [Workflow.md](../../AI/Workflow.md) 第 6 节为唯一权威来源，CI 工作流配置以 `ADR-0003` 为唯一权威来源。

## 1. 分支模型

- **`main` 分支**：项目集成主干分支，始终保持可编译、全部检查与自动化测试通过。
- **开发分支**：功能或大型改动建议在独立主题分支开发后通过 Pull Request（PR）合并回 `main`。
- **分支保护政策**：推荐在 GitHub 仓库设置中将 `ci-gate` 设为 `main` 分支唯一的 Required Status Check（`ADR-0003` 第 6 节）。具体启用与配置由项目负责人操作，AI 不得擅自修改远端仓库设置。

## 2. 提交规范与权限控制

1. **权限控制（`AI/Workflow.md` 第 6 节）**：
   - L2 开发权限**不包含** `git commit` 与 `git push`。
   - AI 在执行任何提交、推送、创建或合并 PR 前，**必须**获得项目负责人明确同意（L3 权限）。
2. **合并提交原则**：同一批相关改动合并为一次提交，不要将同一次任务拆成多次零碎提交。
3. **提交信息语言与格式**：
   - 提交信息必须使用**英文**，首行简明说明本次改动的目的（建议祈使句，如 `Add GitHub Actions CI pipeline, automation scripts, and ADR-0003`），正文按需补充关键背景。
4. **文本属性**：换行符由 `.gitattributes` 统一控制为 LF；提交前勿留临时文件（如交叉评审临时中转文件）在工作区。

## 3. 提交前本地自检与 CI 门禁配合

在提交代码或发起 PR 前，建议先完成对应本地检查（详见 [BuildAndRun.md](../Environment/BuildAndRun.md)）：
- 仅修改文档时：运行 `Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check`。
- 涉及 C++/CMake/脚本修改时：额外运行 `Scripts/CheckCode.py --all` 与对应 CMake 预设构建测试。

推送或发起 PR 后，[CI.yml](../../.github/workflows/CI.yml) 将按 `ADR-0003` 第 5 节执行：
- **`docs-check`**：每次 `push`、`pull_request` 与 `workflow_dispatch` 均在 `ubuntu-latest` 上运行。
- **`code` 路径过滤**：仅当 `Source/**`、`Tests/**`、`Examples/**`、`CMake/**`、`CMakeLists.txt`、`CMakePresets.json`、`Scripts/**`、`.github/workflows/**`、`.clang-format`、`.clang-tidy`、`requirements.txt`、`ThirdParty/**` 均未发生变化（且非 `workflow_dispatch` / 无效 `before` 基线）时，`code-check` 与 `build-test` 才会跳过；若文档与上述路径（如 `Scripts/`）同批修改，仍会触发完整 Windows 检查与构建。
- **分层构建矩阵**：PR 运行精简 2 组（`windows-msvc/Debug` + `windows-msvc-shared/Release`）；`main` 与 `workflow_dispatch` 运行全量 6 组（Static 与 Shared × `Debug`/`Release`/`RelWithDebInfo`）。
- **`ci-gate`**：失败关闭汇总门禁，任一必需检查失败或异常跳过均阻止通过。

## 4. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-17 | 初版批准（REQ-0004）：对齐 `AI/Workflow.md` §6 提交/L3 权限与 `ADR-0003` `code` glob、`ci-gate` 门禁政策。 |

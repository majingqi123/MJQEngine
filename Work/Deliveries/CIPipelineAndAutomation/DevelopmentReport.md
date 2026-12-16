---
Title: REQ-0003 开发交付报告
Summary: 记录 REQ-0003（CI 流水线与工程自动化脚本）的交付内容、改动文件清单、与方案的偏差及文档影响评估
ReadWhen: 验收 REQ-0003 或追溯其实施过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-16
Updated: 2026-12-16
Related: REQ-0003, PROP-0003, ADR-0003
---

# REQ-0003 开发交付报告

## 1. 完成内容

按已批准的 `PROP-0003` v2 与 `ADR-0003` 完成全部实施与本地验证：

1. **GitHub Actions CI 工作流**（`.github/workflows/CI.yml`）：
   - 单工作流、失败关闭 `ci-gate`（唯一 Required Status Check）、仅改文档跳过 Windows 作业。
   - `changes`：`pull_request` 与 `push`（含 `main`）均按路径过滤，`push` 使用 `fetch-depth: 0` + `before` 缺失/全 0 fail-closed，`workflow_dispatch` 直接 `code=true`，PR API 异常 fail-closed。
   - `docs-check`：`ubuntu-latest` + Python `3.11`（不装 `requirements.txt`），执行 `CheckDocs.py` 与 `GenerateDocIndex.py --check`（含 `--self-test`）。
   - `code-check`：`windows-2022` + `msvc-dev-cmd`（`toolset: '14.44'`）+ Python `3.11` + pip cache，全程通过 `.venv\Scripts\python.exe` 执行 `CheckEnvironment.py` 与 `CheckCode.py`（tidy 基线 `windows-msvc/Debug`）。
   - `build-test`：`windows-2022` + `actions: write` + `SCCACHE_GHA_ENABLED: 'true'` + `sccache-action`（显式 `version: 'v0.11.0'`），PR 精简 2 组 / `main` 与手动全量 6 组；每腿严格执行 5 条绑定构型命令（configure 注入 launcher + `Embedded`、build preset、test preset、`cmake --install --config <Config>`、`ConsumerTest` 且 Shared 腿前置 `PATH`）。
   - 5 个外部 Action 全部锁定 40 位 commit SHA。
2. **三个纯 Python 标准库脚本**：
   - `Scripts/CheckEnvironment.py`：检测 E01–E10，支持 `--ci`、`--strict`、`--self-test`，自动探测 `PATH` 与 VS 内置 Ninja，剥离 `WindowsSDKVersion` 末尾 `\`。
   - `Scripts/CheckDocs.py`：按 `ADR-0003` 路径矩阵校验起始 front matter、`Status`、ID 唯一性、`Related` 混合语法、命名例外与跨平台大小写敏感相对链接；含完整 `--self-test`。
   - `Scripts/GenerateDocIndex.py`：复用 `CheckDocs.parse_front_matter`，仅安全替换 `AGENTS.md` 的 `<!-- DOC_INDEX:START/END -->` 区块（标记异常返回退出码 `2` 且不写文件），支持 `--check` 与 `--self-test`。

## 2. 改动文件清单

- **新建**：
  - `.github/workflows/CI.yml`
  - `Scripts/CheckEnvironment.py`
  - `Scripts/CheckDocs.py`
  - `Scripts/GenerateDocIndex.py`
  - `Docs/Decisions/ADR-0003-CIPipelineAndAutomation.md`
  - `Work/Requests/REQ-0003-CIPipelineAndAutomation.md`
  - `Work/Proposals/PROP-0003-CIPipelineAndAutomation.md`
  - `Work/Tasks/CIPipelineAndAutomation/TaskList.md`
  - `Work/Deliveries/CIPipelineAndAutomation/DevelopmentReport.md`
  - `Work/Deliveries/CIPipelineAndAutomation/AutomatedTestReport.md`
- **修改**：
  - `AGENTS.md`（更新第 1 节任务进度；第 5 节添加 `DOC_INDEX` 标记并由脚本生成 25 条文档索引；第 6 节补充 3 个新脚本命令）
  - `Docs/Standards/DocumentationRules.md`（第 12 节标注已落地，追加审批记录）
  - `Docs/Environment/EnvironmentRequirements.md`（第 4 节标注 `Scripts/CheckEnvironment.py` 已落地，追加审批记录）
  - `AI/Lessons.md`（追加 `L0005` 跨会话交叉评审临时中转文件做法）

## 3. 与方案的偏差

- **无实质偏差**。
- 实现过程修正 1 处小缺陷：`CheckEnvironment.py` 初版解析 `clang-tidy --version` 仅读取首行（`LLVM (http://llvm.org/):`）导致版本号识别为 `unknown`，已改为对完整输出提取语义版本并实测通过。
- 仓库存量 40+ 个 `.md` 文件首次运行 `CheckDocs.py` 即 `0 issues found`，无需修改历史文档。

## 4. 文档影响评估

**需要更新以下文档**（已全部同步更新）：

- `Docs/Decisions/ADR-0003-CIPipelineAndAutomation.md`（已新建，`Approved`）
- `Docs/Standards/DocumentationRules.md` 第 12 节（已更新并追加审批记录）
- `Docs/Environment/EnvironmentRequirements.md` 第 4 节（已更新并追加审批记录）
- `AGENTS.md` 第 1、5、6 节（已更新；第 5 节由 `Scripts/GenerateDocIndex.py` 自动生成）

## 5. 遗留事项（待 L3 推送后验证）

- GitHub Actions 远端实际运行（含 `dorny/paths-filter`、`sccache --show-stats`、`toolset: '14.44'` 可用性）需在负责人同意（L3 权限）提交并推送到 `main` / PR 后核验。
- GitHub 分支保护规则需由负责人在远端仓库设置中将 `ci-gate` 设为唯一 Required Status Check。

## 6. 验收结论（负责人）

- **结论**：Accepted（2026-12-16）
- **意见**：关卡 4 验收通过。

---
ID: ADR-0003
Title: CI 流水线与工程自动化脚本
Summary: 确定采用单工作流 CI.yml（失败关闭 ci-gate、PR 2 组 / main 6 组矩阵、仅文档跳过 Windows）、CI 注入 sccache GHA 后端与 /Z7（实现替换 ADR-0001 actions/cache 写法）、3 个纯标准库 Python 脚本及 5 个锁 SHA 的 GitHub Action
ReadWhen: 修改 GitHub Actions CI 工作流、构建矩阵、编译缓存、环境预检、文档检查或 AGENTS 文档索引生成逻辑时
Status: Approved
Owner: MJQ
Created: 2026-12-16
Updated: 2026-12-16
Related: PROP-0003, REQ-0003, ADR-0001, ADR-0002
Supersedes:
SupersededBy:
---

# ADR-0003 CI 流水线与工程自动化脚本

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

在 `ADR-0001`（CMake 工程骨架与 `Catch2 v3`）和 `ADR-0002`（编码/命名规范与 `Scripts/CheckCode.py`）落地后，仓库尚无 GitHub Actions CI 流水线及环境预检、文档元数据/链接检查、`AGENTS.md` 文档索引自动生成脚本，相关规范仍依赖人工与 AI 遵守。

## 2. 要解决的问题

1. 确定兼容 GitHub 分支保护 Required Status Checks 的 CI 工作流结构、路径过滤规则及 PR / 主分支构建测试矩阵。
2. 确定 `sccache` + `/Z7` 在 `windows-2022` + `Ninja Multi-Config` 上的集成方式（及与 `ADR-0001` §5.1 第 5 条的关系）。
3. 确定环境预检、文档自动检查与 `AGENTS.md` 索引生成脚本的技术实现与依赖边界。

## 3. 候选方案

详细对比与来源见 [PROP-0003](../../Work/Proposals/PROP-0003-CIPipelineAndAutomation.md)：

- **工作流与矩阵**：C1 单工作流 + 路径过滤 + 分层矩阵 + 失败关闭 `ci-gate`；C2 拆分 3 个独立工作流并顶层 `paths:` 过滤；C3 单工作流单 Windows 作业串行。
- **编译缓存与 `/Z7`**：B1 CI 注入 `mozilla-actions/sccache-action` + `SCCACHE_GHA_ENABLED: "true"` + `Embedded`（`/Z7`）；B2 根 `CMakeLists.txt` 全局设 `/Z7`；B3 不使用 `sccache` 仅缓存 `out/b/`。
- **脚本实现**：A1 纯 Python 3.11+ 标准库（零新增 PyPI 依赖）；A2 引入 `PyYAML`、`markdown-it-py` 等第三方包。

## 4. 方案对比

| 维度 | 胜出选择（C1 + B1 + A1） | 否决原因 |
|---|---|---|
| 工作流与门禁 | 文档改动秒级完成不拉起 Windows；PR 快速反馈（2 组）；`main` 全量兜底（6 组）；`ci-gate` 失败关闭避免 skipped 误放行 | C2 顶层过滤导致 Required Check 永久 Pending；C3 浪费 Windows 分钟数且串行慢 |
| 编译缓存 | 零侵入 `CMakeLists.txt`/`CMakePresets.json` 与本地 `/Zi` PDB；原生 GHA 后端免手工拼接 cache key | B2 改动已验收的 `CMakeLists.txt`；B3 对 Ninja 时间戳/路径敏感且不符 ADR 方向 |
| 脚本实现 | 零新增 PyPI 依赖，Linux/Windows 秒级启动，`docs-check` 免装 Windows wheel | A2 需额外依赖评估并增加安装开销 |

## 5. 决策

- **采用**：**C1 + B1 + A1**。
  1. **CI 工作流（`.github/workflows/CI.yml`）**：
     - 触发：`push`（`main`）、`pull_request`（`main`）、`workflow_dispatch`；并发仅 `pull_request` 开启 `cancel-in-progress: true`。
     - `changes` 作业（`ubuntu-latest`）：`push` 与 `pull_request` 均按 `code` glob 过滤（`push` 使用 `fetch-depth: 0`，`before` 全 0 或缺失时 fail-closed `code=true`）；`workflow_dispatch` 直接 `code=true`；仅改文档跳过 Windows 作业。
     - `docs-check` 作业（`ubuntu-latest`，始终运行）：锁定 Python `3.11`（不装 `requirements.txt`），运行 `CheckDocs.py` 与 `GenerateDocIndex.py --check`（及各自 `--self-test`）。
     - `code-check` 作业（`windows-2022`，`code == 'true'`）：`msvc-dev-cmd`（`toolset: '14.44'`，缺失即停）→ Python `3.11` + pip cache → `.venv\Scripts\python.exe` 全程执行 `pip install -r requirements.txt`、`CheckEnvironment.py`（`--self-test` 与 `--ci`）、`CheckCode.py`（`--self-test` 与 `--all --build-dir out/b/windows-msvc --config Debug`）。
     - `build-test` 作业（`windows-2022`，`code == 'true'`，`strategy.fail-fast: false`，`permissions: actions: write`）：PR 精简 2 组（`windows-msvc`/`Debug`、`windows-msvc-shared`/`Release`）；`main` / `workflow_dispatch` 全量 6 组（Static & Shared × `Debug`/`Release`/`RelWithDebInfo`）。每腿严格执行 5 条绑定构型命令（configure 注入 launcher 与 `Embedded` → build preset → test preset → `cmake --install --config <Config>` → `ConsumerTest` `-G Ninja -DCMAKE_BUILD_TYPE=<Config>`，Shared 腿将 `out/i/<preset>/bin` 前置到 `PATH`）。
     - `ci-gate` 作业（`if: always()`）：唯一 Required Status Check，严格失败关闭判定。
  2. **缓存实现替换（B1）**：批准将 `ADR-0001` §5.1 第 5 条中的 `actions/cache` 写法实现替换为 `mozilla-actions/sccache-action` + `SCCACHE_GHA_ENABLED: "true"`（仍走 GitHub Actions 原生缓存后端）；统计与缓存上传允许失败（`continue-on-error: true`）。
  3. **三个纯标准库脚本**：`Scripts/CheckEnvironment.py`、`Scripts/CheckDocs.py`（含共用 front matter 解析、分类矩阵、跨平台大小写敏感链接检查）、`Scripts/GenerateDocIndex.py`（`<!-- DOC_INDEX:START/END -->` 安全替换），统一退出码 `0/1/2` 且均提供 `--self-test`。
  4. **外部 Action 依赖**：不新增 Python / C++ 第三方库；批准 CI 使用 `actions/checkout`、`actions/setup-python`、`dorny/paths-filter`、`ilammy/msvc-dev-cmd`、`mozilla-actions/sccache-action`（全部锁定完整 commit SHA，且 `sccache` 版本显式 ≥ `0.11.0`）。

## 6. 后果

- **约束**：后续新增模块、测试或工作流改动须维持 `ci-gate` 失败关闭契约；文档变更须满足 `CheckDocs.py` 与 `GenerateDocIndex.py --check`；`AGENTS.md` 文档索引仅由脚本维护。
- **说明**：PR 精简组合不覆盖的 4 组（含带 `DEBUG_POSTFIX=d` 的 `MJQEngined.dll`）仅在 `main` / `workflow_dispatch` 的 Shared+Debug 验证；分支保护规则由负责人在 GitHub 仓库设置中启用。
- **重新评估条件**：`windows-2022` 托管镜像更新移除 `14.44` toolset 时；阶段 2 引入 Mesa 软件渲染回归测试（E10）或 Linux CI 时；`main` 连续推送导致 Windows 分钟数过高时。

## 7. 交叉评审意见摘要

- **评审模型**：独立外部审查会话（结论：修改后通过）。
- **关键意见及采纳结果**：共 R01–R18（8 项必须修改、5 项建议修改、5 项仅供参考），已在 `PROP-0003` v2 中全部采纳闭环（详见 `PROP-0003` 第 8 节）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-16
- **取代的 ADR**：无（对 `ADR-0001` §5.1 第 5 条的 `actions/cache` 写法作实现层替换，不推翻其 `sccache` + `/Z7` 核心结论）

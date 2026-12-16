---
ID: PROP-0003
Version: 2
Title: CI 流水线与工程自动化脚本方案
Summary: 提出 GitHub Actions CI 流水线与环境预检、文档自动检查、AGENTS 索引生成三个纯标准库 Python 脚本方案，推荐 C1（单工作流+失败关闭门禁+分层矩阵）+ B1（CI 注入 sccache GHA 后端与 /Z7，实现替换）+ A1（零新增依赖标准库脚本）
ReadWhen: 审批 REQ-0003 方案时；实施 CI 工作流与自动化脚本任务时
Status: Approved
Owner: MJQ
Created: 2026-12-16
Updated: 2026-12-16
Level: L
Related: REQ-0003, ADR-0001, ADR-0002, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Standards/DocumentationRules.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md, ../../AI/Workflow.md, ../../AI/Lessons.md
---

# PROP-0003 CI 流水线与工程自动化脚本方案

## 1. 问题

- **对应需求**：REQ-0003（版本 2，已 `Confirmed`）
- **要解决的问题**：在 `ADR-0001`（CMake 工程骨架与 `Catch2 v3`）与 `ADR-0002`（编码/命名规范与 `Scripts/CheckCode.py`）落地后，建立可复现的 GitHub Actions CI 流水线与工程自动化脚本，使环境合规、代码检查、文档规范、索引同步和 Static/Shared 构建测试（含 `ConsumerTest`）由机器自动校验。
- **决策点**：
  1. **CI 工作流结构与构建矩阵**：单工作流 + 失败关闭门禁、仅改文档跳过 Windows 作业、PR 精简 2 组与 `main` 全量 6 组定义。
  2. **编译缓存与 `/Z7` 策略**：提请负责人确认将 `ADR-0001` §5.1 第 5 条中的 `actions/cache` 写法实现替换为 `mozilla-actions/sccache-action` + `SCCACHE_GHA_ENABLED: "true"`（仍走 GitHub Actions 原生缓存后端），并在 CI 命令行注入 `Embedded`（`/Z7`）。
  3. **自动化脚本实现与依赖**：纯 Python 3.11+ 标准库实现 3 个单一职责脚本（不新增 Python / C++ 第三方库；5 个 GitHub Action 随本方案一并批准）。
  4. **文档检查与索引生成边界**：路径分类校验矩阵、跨平台大小写敏感相对链接解析、`AGENTS.md` 索引生成集合与标记异常行为。

## 2. 现状分析

- **构建与预设**：根目录 `CMakeLists.txt`（`cmake_minimum_required(VERSION 3.27)`）与 `CMakePresets.json` 已定义 `windows-msvc`（Static）与 `windows-msvc-shared`（Shared）两套 `Ninja Multi-Config` 预设，支持 `Debug`、`Release`、`RelWithDebInfo` 三构型，默认构型 `CMAKE_DEFAULT_BUILD_TYPE=Debug`；构建输出位于 `out/b/${presetName}`，安装目录位于 `out/i/${presetName}`，已开启 `CMAKE_EXPORT_COMPILE_COMMANDS=ON`。同文件已定义 6 个 build preset 与 6 个 test preset。
- **端到端消费测试**：`Tests/ConsumerTest/CMakeLists.txt` 为独立单配置 CMake 工程，通过 `find_package(MJQEngine REQUIRED)` 链接 `MJQ::Engine`；其 `Main.cpp` 不在主工程 `compile_commands.json` 中（`CheckCode.py` 会显式提示 skipped）。动态库安装到 `out/i/windows-msvc-shared/bin`（`DEBUG_POSTFIX=d` 仅改文件名，不分子目录），运行时须将该目录前置到进程 `PATH`，否则返回 `-1073741515`（`STATUS_DLL_NOT_FOUND`）。
- **现有代码检查工具**：`Scripts/CheckCode.py`（551 行，纯标准库）的 `find_tool` 仅在 `sys.executable` 所在目录和 `PATH` 查找 `clang-format` / `clang-tidy`，因此必须由 `.venv\Scripts\python.exe` 调用。`requirements.txt` 精确锁定 `clang-format==23.1.4` 与 `clang-tidy==23.1.4`（Windows wheel）。
- **CI 现状**：`.github/` 下目前仅有 `copilot-instructions.md`，尚无 `.github/workflows/`。
- **文档存量**：除 `ThirdParty/`、`out/`、`.venv/`、`.git/` 外共约 43 个 `.md` 文件；`Work/Proposals/PROP-0001-ThirdParty-Catch2.md` 为 `Status: Final` 且无 `ID`/`Version`/`Level`；`AI/Templates/` 含 `xxxx` 占位符；`AGENTS.md` 第 5 节手工维护文档索引表（其中含 `AI/Templates/`、`AI/Roles/`、`Docs/Decisions/` 三条目录汇总）。
- **相关已批准决策**：`ADR-0001` §5.1/5.2、`ADR-0002` §5。

## 3. 调研

关键结论均对照官方文档核实（可信度等级见 `Docs/Standards/DocumentationRules.md` 第 11.3 节）：

| 结论 | 来源 | 可信度 |
|---|---|---|
| GitHub Actions 若用 `on.pull_request.paths` 顶层过滤导致工作流未触发，分支保护 Required Check 会永久停留在 Pending；且 *"A job that is skipped will report its status as Success"*。正确做法是让工作流始终运行，下游 Job 用 `if:` 跳过，并由 `if: always()` 的失败关闭汇总 Job（`ci-gate`）作为唯一 Required Check | GitHub Docs (`status-checks`, `use-jobs`) | A |
| `dorny/paths-filter` 在 `pull_request` 下使用 Pull Request Files API，需授予 `permissions: pull-requests: read`；在 `push` 下使用 git 比较 `github.event.before` 与当前 SHA，若默认浅克隆（`fetch-depth: 1`）不含 `before` 会失败或退化 | `dorny/paths-filter` README | A |
| `mozilla-actions/sccache-action` 不会自动开启 `SCCACHE_GHA_ENABLED`；须在作业环境设置 `SCCACHE_GHA_ENABLED: "true"`、授予 `actions: write` 并导出 `ACTIONS_RUNTIME_TOKEN` / `ACTIONS_RESULTS_URL`，且应显式指定 ≥ `0.11.0` 的 `sccache` 版本 | `sccache` `docs/GHA.md`、`sccache-action` README | A |
| MSVC 默认 `/Zi`（PDB）无法被 `sccache` 有效缓存，须改用 `/Z7`（`Embedded`）；CMake 3.25+ 提供 `CMP0141` 与 `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded`（本仓库 `cmake_minimum_required(VERSION 3.27)` 已默认 `CMP0141 NEW`）。当前预设未定义该变量或 launcher，命令行 `-D` 可安全注入 | CMake 3.27 Docs (`CMP0141`, `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT`) | A |
| `sccache` 对 MSVC 预编译头（PCH）缓存兼容性差；当前仓库未使用 PCH | `sccache` Docs | A |
| GitHub 托管 `windows-2022` 运行器内置 VS 2022、CMake 与 Ninja；`ilammy/msvc-dev-cmd` 底层调用 `vcvarsall.bat`，支持显式 `toolset` 参数 | GitHub runner-images / `ilammy/msvc-dev-cmd` README | B |

## 4. 候选方案

### 4.1 CI 工作流结构与构建矩阵

- **方案 C1：单工作流（`.github/workflows/CI.yml`）+ `changes` 路径过滤 + 分层矩阵 + 失败关闭 `ci-gate`**
  - 触发：`push`（`main`）、`pull_request`（`main`）、`workflow_dispatch`；并发仅在 `pull_request` 开启 `cancel-in-progress: true`（连续推送 `main` 时不取消旧运行，避免中断已近完成的发布基线验证）。
  - `changes` 作业对 `pull_request` 与 `push`（含 `main`）均按路径过滤，仅文档变更不拉起 `code-check` / `build-test`；`workflow_dispatch` 不调用 `paths-filter`，直接 `code=true`。
  - **PR 精简组合（2 组）**：`windows-msvc` + `Debug`、`windows-msvc-shared` + `Release`。
    - **显式说明**：PR 不覆盖其余 4 组（`windows-msvc` + `Release`/`RelWithDebInfo`、`windows-msvc-shared` + `Debug`/`RelWithDebInfo`）；因此带 `DEBUG_POSTFIX=d` 的 `MJQEngined.dll` 仅在 `main` / `workflow_dispatch` 的 Shared+Debug 腿验证。
  - **`main` / `workflow_dispatch` 全量组合（6 组）**：`windows-msvc` 与 `windows-msvc-shared` × `Debug` / `Release` / `RelWithDebInfo`。
  - 优点：严格满足 REQ-0003 v2 第 5 条（仅改文档跳过 C++ 编译与 `clang-tidy`）；PR 快速反馈；`main` 全量兜底；失败关闭门禁不漏检、不死锁。
  - 缺点：YAML 约 200–250 行。
- **方案 C2：拆分为 3 个独立工作流并使用顶层 `paths:` 过滤** — 顶层过滤与 Required Status Checks 冲突，仅改文档会永久 Pending。
- **方案 C3：单工作流单 Windows 作业串行跑完全部检查与构建** — 文档改动耗时高、6 构型串行慢。

### 4.2 编译缓存与 `/Z7` 策略

- **方案 B1（请求批准的实现替换）：CI 侧 `mozilla-actions/sccache-action` + `SCCACHE_GHA_ENABLED: "true"` + 命令行注入 `Embedded`（`/Z7`）**
  - **与 `ADR-0001` §5.1 第 5 条的关系**：ADR 原文写为“`sccache` + `actions/cache`”。本方案**提请负责人批准将其实现替换为 `mozilla-actions/sccache-action` + `SCCACHE_GHA_ENABLED: "true"`**（不直接缓存 `out/b/` 目录，由 `sccache` 直接读写 GitHub Actions 原生缓存后端；配额与驱逐规则与 Actions cache 相同，Static/Shared 因编译命令行不同不会串用对象）。
  - 零侵入现有 `CMakeLists.txt` / `CMakePresets.json`，本地保持 MSVC 默认 `/Zi`（PDB）调试体验。
- **方案 B2：在根 `CMakeLists.txt` 全局设置 MSVC `Embedded`（`/Z7`）** — 改动已验收的 `CMakeLists.txt`，增大本地 `.obj` 体积。
- **方案 B3：不使用 `sccache`，仅用 `actions/cache` 缓存 `out/b/`** — Ninja 时间戳与路径易致缓存失效，不符 ADR 方向。

### 4.3 自动化脚本实现与依赖

- **方案 A1：纯 Python 3.11+ 标准库实现 3 个单一职责脚本**
  - `Scripts/CheckEnvironment.py`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py`（后两者共用同一套 front matter 解析实现，不引入新 PyPI 包，不改 `requirements.txt`）。
- **方案 A2：引入 `PyYAML`、`markdown-it-py` 等第三方包** — 需额外依赖评估并增大环境安装开销，项目元数据无需复杂嵌套 YAML。

## 5. 方案对比

| 维度 | 推荐（C1 + B1 + A1） | 备选（C2 + B2 + A2） | 极简（C3 + B3 + A1） |
|---|---|---|---|
| **性能 / CI 耗时** | **高**：文档改动数秒；PR 并行 2 组；`sccache` + `/Z7` 加速 | 中：顶层过滤易卡死；依赖安装慢 | 低：每次全量串行 |
| **开发成本** | 中：一次性写清门禁与 3 个脚本 | 高：多份 YAML + 依赖评估 | 低 |
| **维护成本** | **低**：单工作流结构清晰；纯标准库零额外包 | 中～高：分支保护易配错 | 低 |
| **兼容性** | **高**：零改 `CMakeLists.txt`/`CMakePresets.json`；B1 实现替换显式提请批准 | 改动根 `CMakeLists.txt` 与 `requirements.txt` | 与 `ADR-0001` 缓存方向不一致 |
| **扩展性** | **好**：后续 Mesa 渲染测试、Linux Job 直接挂入 `CI.yml` 与 `ci-gate` | 跨工作流门禁难以统一 | 难以扩展多平台矩阵 |

## 6. 推荐方案

- **推荐**：**C1 + B1 + A1**（含提请负责人审批确认 B1 对 `ADR-0001` `actions/cache` 写法的实现替换及外部 Action 列表）。

### 6.1 CI 工作流详细设计（`.github/workflows/CI.yml`）

- **顶层权限**：`permissions: { contents: read }`。
- **外部 Action 版本锁定**：实施时将全部 5 个外部 Action 锁定为已核对的完整 40 位 commit SHA（注释标注对应 tag）；`mozilla-actions/sccache-action` 显式传入 ≥ `0.11.0` 的 `version`。
- **工作流显示名**：`CI`；交由负责人在 GitHub 分支保护中配置的**唯一 Required Status Check** 为 `ci-gate`（或 `CI / ci-gate`）。

| Job | Runner | 权限与条件 | 主要步骤 |
|---|---|---|---|
| `changes` | `ubuntu-latest` | `pull-requests: read`；始终运行 | 不再计算无消费者的 `docs` 输出。`workflow_dispatch` 不调 `paths-filter`，直接 `code=true`。`pull_request` 使用 `dorny/paths-filter`（列表异常/截断时 fail-closed `code=true`）。`push`（含 `main`）使用 `actions/checkout` `fetch-depth: 0`；若 `github.event.before` 为 40 个 `0` 或该提交对象不存在，fail-closed `code=true` 且作业本身成功，否则用 `paths-filter` 对比 `before` 与当前 SHA。`code` glob：`Source/**`、`Tests/**`、`Examples/**`、`CMake/**`、`CMakeLists.txt`、`CMakePresets.json`、`Scripts/**`、`.github/workflows/**`、`.clang-format`、`.clang-tidy`、`requirements.txt`、`ThirdParty/**` |
| `docs-check` | `ubuntu-latest` | 始终运行 | `actions/setup-python`（`python-version: '3.11'`，**不安装** `requirements.txt`）→ `python Scripts/CheckDocs.py --self-test` → `python Scripts/CheckDocs.py` → `python Scripts/GenerateDocIndex.py --self-test` → `python Scripts/GenerateDocIndex.py --check` |
| `code-check` | `windows-2022` | `needs: changes`，`if: needs.changes.outputs.code == 'true'` | `ilammy/msvc-dev-cmd`（`arch: x64`, `toolset: '14.44'`，找不到直接失败不静默回落）→ `actions/setup-python`（`python-version: '3.11'`, `cache: 'pip'`, `cache-dependency-path: requirements.txt`）→ `python -m venv .venv` → **全部使用 `.venv\Scripts\python.exe`**：`-m pip install -r requirements.txt` → `Scripts/CheckEnvironment.py --self-test` → `Scripts/CheckEnvironment.py --ci` → `Scripts/CheckCode.py --self-test` → `cmake --preset windows-msvc`（不注入 sccache / `Embedded`，不编译）→ `Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug`（tidy 基线为 `windows-msvc` + `Debug`）。不缓存 `.venv` 目录本身 |
| `build-test` | `windows-2022` | `needs: changes`，`if: needs.changes.outputs.code == 'true'`；`permissions: { contents: read, actions: write }`；`strategy.fail-fast: false` | 显式 `include` 矩阵：PR 2 组（`windows-msvc`/`Debug`、`windows-msvc-shared`/`Release`）；`main`/`workflow_dispatch` 6 组（Static & Shared × `Debug`/`Release`/`RelWithDebInfo`）。作业环境 `SCCACHE_GHA_ENABLED: "true"`。每腿步骤：`msvc-dev-cmd`（`toolset: '14.44'`）→ `sccache-action`（显式 `version` ≥ `0.11.0`，并导出 `ACTIONS_RUNTIME_TOKEN`/`ACTIONS_RESULTS_URL`）→ 以下 5 条命令严格绑定构型：<br>1. `cmake --preset <configurePreset> -DCMAKE_C_COMPILER_LAUNCHER=sccache -DCMAKE_CXX_COMPILER_LAUNCHER=sccache -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded`<br>2. `cmake --build --preset <buildPreset>`<br>3. `ctest --preset <testPreset>`<br>4. `cmake --install out/b/<configurePreset> --config <Config>`<br>5. `ConsumerTest`：`cmake -S Tests/ConsumerTest -B out/consumer/<configurePreset>-<Config> -G Ninja -DCMAKE_BUILD_TYPE=<Config> -DCMAKE_PREFIX_PATH=<repo>/out/i/<configurePreset>` → `cmake --build ...` → 运行可执行文件（Shared 腿将 `out/i/<configurePreset>/bin` 前置到进程 `PATH`）。<br>最后 `sccache --show-stats` 与缓存上传允许失败（`continue-on-error: true`） |
| `ci-gate` | `ubuntu-latest` | `needs: [changes, docs-check, code-check, build-test]`，`if: always()` | **失败关闭判定**：<br>1. `changes` 与 `docs-check` 必须均为 `success`（`skipped` 即失败）；<br>2. 当 `needs.changes.outputs.code != 'true'` 时，`code-check` 与 `build-test` 仅允许 `skipped` 或 `success`；<br>3. 当 `needs.changes.outputs.code == 'true'` 时，`code-check` 与 `build-test` 必须均为 `success`；<br>4. 任何其他结果值（`failure`、`cancelled`、空等）一律非零退出 |

### 6.2 三个自动化脚本设计（均位于 `Scripts/`，纯标准库）

统一退出码：`0` 通过、`1` 检查发现违规、`2` 运行环境/参数/标记结构错误。

1. **`Scripts/CheckEnvironment.py`**
   - 检查项（对齐 `EnvironmentRequirements.md`）：
     - `E02` MSVC / VS 2022+（`cl.exe`、`VCToolsVersion` / `vswhere.exe`，提示与基准 14.44 的差异）
     - `E03` CMake ≥ 3.27
     - Ninja 可用性（先查 `PATH`，未找到再探测 VS 安装目录下的 `CommonExtensions/Microsoft/CMake/Ninja/ninja.exe`）
     - `E04` `WindowsSDKVersion`（去除末尾 `\`，仅报告检测到的版本，因 ADR 尚未锁定 SDK 版本）
     - `E05` Git ≥ 2.40
     - `E06` GitHub CLI（`gh`）：本地缺失记 `[WARN]`，`--ci` 记 `[INFO]`
     - `E07` Python ≥ 3.11
     - `E08` 从 `sys.executable` 同环境（`.venv\Scripts`）及 `PATH` 查找 `clang-format` / `clang-tidy` 并与 `requirements.txt` 精确比对
     - `E09` / `E10`（显卡与 Mesa）：`--ci` 下记 `[INFO]`
   - `--ci` 明确限定为 Windows CI 模式（检查 E02/E03/E04/E05/E07/E08；E06/E09/E10 为 INFO）。另支持 `--strict`（WARN 视作失败）与 `--self-test`（临时验证版本解析、比较、尾斜杠剥离与退出码）。

2. **`Scripts/CheckDocs.py`**
   - **仅解析文件起始 front matter**（正文代码块内的 `ID: PROP-xxxx` 不计入解析与唯一性）；front matter 解析逻辑与 `GenerateDocIndex.py` 共用（可放在 `CheckDocs.py` 内供导入，或独立为同目录辅助模块；为保持“不需要额外脚本”的清爽约定，直接放在 `CheckDocs.py` 中并由 `GenerateDocIndex.py` 导入复用）。
   - **按路径分类的元数据与 `Status` 矩阵**（严格对齐 `DocumentationRules.md` §4.1/4.2）：

     | 路径 | 合法 `Status` | 额外必填 / 豁免 |
     |---|---|---|
     | `Docs/**`、`AI/**`（除 Templates） | `Draft`、`Approved`、`Superseded`、`Deprecated` | 基础 7 项必填（`Title`/`Summary`/`ReadWhen`/`Status`/`Owner`/`Created`/`Updated`）；`Superseded` 时 `SupersededBy` 非空 |
     | `AI/Templates/**` | 同上 | 基础 7 项仍须存在；不检查占位 `ID`、`Related` 中的 `xxxx`、`YYYY-MM-DD` 日期与 `Level: M \| L` |
     | `Work/Requests/**` | `Draft`、`Confirmed`、`Rejected` | 额外要求 `ID`、`Version`、`Level`（`S`/`M`/`L`） |
     | `Work/Proposals/PROP-*-ThirdParty-*.md` | `Draft`、`Final` | 基础必填；**不要求** `ID`、`Version`、`Level` |
     | 其余 `Work/Proposals/**` | `Draft`、`Approved`、`Rejected` | 额外要求 `ID`、`Version`、`Level`（`S`/`M`/`L`） |
     | `Work/Tasks/**` | `Draft`、`Active`、`Completed` | 基础必填；首版不解析正文表格内的 `Todo`/`InProgress`/`Blocked`/`Done` |
     | `Work/Deliveries/**/DevelopmentReport.md` | `Draft`、`Accepted`、`Rejected` | 基础必填 |
     | 其余 `Work/Deliveries/**` | `Draft`、`Final` | 基础必填 |

   - **ID 唯一性与 `Related` 混合语法**：
     - 唯一性仅以起始 front matter 的 `ID` 为准（不以文件名编号为准，兼容 `PROP-0001-ThirdParty-Catch2.md`）；跳过模板占位 `xxxx`。
     - `Related` 按逗号拆分并 trim：匹配 `^(REQ|PROP|ADR)-\d{4}$` 时检查 ID 存在；否则按下方相对链接规则检查相对该文件的路径存在；模板文件跳过含 `xxxx` 的片段。
   - **命名检查范围与例外**：
     - 范围限定：`Docs/`、`AI/`、`Work/`、`Source/`、`Tests/`、`Examples/`、`Scripts/`、`CMake/`。
     - 例外：`.github/`、`ThirdParty/`、`out/`、`.venv/`、`.git/`、点开头的临时 Markdown 文件，以及 `README.md`、`AGENTS.md`、`CLAUDE.md`、`copilot-instructions.md`、`Upstream.md`、`FailureReport.md`、`FailureReport-NN.md`。
   - **相对链接解析（Windows/Linux 一致）**：
     1. 仅检查正文行内链接与图片，跳过 ```` ``` ```` 与 `~~~` 围栏代码块及行内代码；
     2. 忽略 `http://`、`https://`、`mailto:`、`#anchor`、`file://`；
     3. 相对路径相对于**该 Markdown 文件所在目录**；
     4. 去掉可选链接 title（`](path "title")` 中的 title）；
     5. URL 解码（处理 `%20` 与中文百分号编码）；
     6. 路径中含反斜杠 `\` **直接判违规**（不做规范化放行）；
     7. 路径每一段做**大小写敏感**比对（不依赖 Windows 大小写不敏感的 `Path.exists`）；
     8. `#anchor` 只剥离、不校验（在脚本 docstring 中明确）。
   - **`--self-test` 负例覆盖**：缺元数据、非法 `Status`、重复 `ID`、`Related` 混合写法（ID 不存在、路径不存在）、坏命名、围栏代码内假链接不误报、百分号编码中文路径、带 title 链接、反斜杠违规、大小写不一致违规。

3. **`Scripts/GenerateDocIndex.py`**
   - **数据来源**：`Docs/**/*.md` 与 `AI/**/*.md` 中起始 front matter 同时具有非空 `Summary` 和 `ReadWhen` 的文件（含 `AI/Roles/`、`AI/Templates/`、`AI/Lessons.md`）；按仓库正斜杠相对路径稳定排序。
   - **行为变化说明**：原 `AGENTS.md` 第 5 节手工表中的 `AI/Templates/`、`AI/Roles/`、`Docs/Decisions/` 三条目录汇总行将改为逐文件行，以满足 `DocumentationRules.md` §4.1/12 “来源于各文档头部”。
   - **安全替换协议**：`AGENTS.md` 中 `<!-- DOC_INDEX:START -->` 与 `<!-- DOC_INDEX:END -->` 必须各自恰好出现 1 次且 START 在 END 之前；否则退出码 `2` 且不修改文件。写入仅替换两标记之间的字节，UTF-8 无 BOM、LF 换行，连续两次运行结果完全相同。`--check` 仅比较该区块，漂移则返回退出码 `1` 并打印 diff 摘要。
   - **`--self-test`**：验证生成内容、幂等性、漂移检测以及标记缺失/重复/颠倒时返回退出码 `2` 且不破坏原文件。

### 6.3 风险及应对

1. **`windows-2022` 实际 MSVC toolset 子版本**：工作流显式请求 `14.44` 且失败即停（不静默回落）；若远端镜像更新导致无 `14.44`，据实报告并提请负责人决定是否调整基准或工作流版本。
2. **存量文档首次扫描暴露瑕疵**：需求卡已授权允许修复，实施时仅做形式修复（不改文档语义结论）。
3. **`sccache` 缓存上传竞争或限流**：并行矩阵下统计与上传允许失败（`continue-on-error: true`），不影响已通过的编译与测试判定。
4. **未推送前远端不可验**：本地完成 YAML 语法解析校验与全部脚本实测；获 L3 同意提交推送后再核验远端 CI 实际运行结果。

## 7. 实施概要

- **涉及的模块和文件**：
  - 新建：`.github/workflows/CI.yml`、`Scripts/CheckEnvironment.py`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py`。
  - 修改：`AGENTS.md`（第 5 节添加 `<!-- DOC_INDEX:START/END -->` 标记并同步生成内容；第 6 节补充新脚本用法；第 1 节更新进度）。
  - 视实测修复：存量 Markdown 文档中 `CheckDocs.py` 检出的形式瑕疵。
  - 联动更新：`Docs/Standards/DocumentationRules.md` 第 12 节、`Docs/Environment/EnvironmentRequirements.md` 第 4 节（均按规则追加审批记录）。
  - 交付文档：`Work/Tasks/CIPipelineAndAutomation/` 与 `Work/Deliveries/CIPipelineAndAutomation/`。
- **对公共 API 的影响**：**无**。
- **外部依赖说明**：
  - **不新增**任何 Python 或 C++ 第三方库（`requirements.txt` 保持不变）。
  - **随本方案一并请求批准的 5 个 GitHub Action**（实施时均锁定完整 commit SHA）：
    1. `actions/checkout`（`v4`）
    2. `actions/setup-python`（`v5`）
    3. `dorny/paths-filter`（`v3`）
    4. `ilammy/msvc-dev-cmd`（`v1`）
    5. `mozilla-actions/sccache-action`（`v0.0.11`，显式 `version` ≥ `0.11.0`）
- **测试思路**：
  1. 本地 `.venv\Scripts\python.exe` 运行三个脚本各自的 `--self-test`、全量扫描与 `GenerateDocIndex.py --check`。
  2. 本地校验 `.github/workflows/CI.yml` 语法。
  3. 本地模拟 PR 精简组合完整执行 configure/build/ctest/install/`ConsumerTest`（含 Shared `PATH` 前置）与 `Scripts/CheckCode.py --all`。
  4. 获 L3 同意提交推送后，验证 GitHub Actions 远端 `docs-check`、`code-check`、`build-test`、`ci-gate` 全部通过并核查 `sccache --show-stats`。
- **预计工作量**：1 个实施批次（约 8～10 个小任务）。

## 8. 交叉评审意见（L 级）

- **评审模型**：独立外部审查会话（结论：**修改后通过**）。
- **评审意见摘要**：共提出 R01–R18（8 项必须修改、5 项建议修改、5 项仅供参考）。
- **对意见的处理**：**18 项全部采纳**，已完整合入本版（v2）：
  - **必须修改（R01–R08）**：
    - R01：`push`（含 `main`）改为按路径过滤（`fetch-depth: 0` + `before` 全 0/缺失 fail-closed）；仅文档变更跳过 Windows 作业；`workflow_dispatch` 直接 `code=true`；写明 `code` glob。
    - R02：`ci-gate` 改为严格失败关闭判定；矩阵显式 `include` 且 `fail-fast: false`；写明唯一 Required Check 名称。
    - R03：每条矩阵腿写死 5 条绑定构型的 preset / install / `ConsumerTest` 命令，Shared 腿前置 `out/i/<preset>/bin` 到 `PATH`。
    - R04：明确 B1 是对 `ADR-0001` `actions/cache` 写法的实现替换（提请审批确认）；`build-test` 增加 `actions: write`、`ACTIONS_RUNTIME_TOKEN`/`ACTIONS_RESULTS_URL`、`SCCACHE_GHA_ENABLED: "true"`。
    - R05：`code-check` 全程通过 `.venv\Scripts\python.exe` 调用 pip 与脚本；用 `cache-dependency-path: requirements.txt`，不缓存 `.venv`。
    - R06：按路径分类重写 `CheckDocs.py` 元数据与 `Status` 矩阵；兼容 `PROP-*-ThirdParty-*.md` 与 `AI/Templates/**`；补齐 `.github/` 与 `FailureReport-NN.md` 命名例外；ID 唯一性仅看起始 front matter。
    - R07：补齐跨平台严格相对链接解析（URL 解码、剥离 title、反斜杠违规、逐段大小写敏感、围栏代码含 `~~~`）。
    - R08：明确 `GenerateDocIndex.py` 纳入 `Docs/**/*.md` 与 `AI/**/*.md` 含 `Summary`/`ReadWhen` 的文件；标记缺失/重复/颠倒退出码 `2` 且不写文件；与 `CheckDocs.py` 共用 front matter 解析。
  - **建议修改（R09–R13）**：写明 PR 未覆盖的 4 组及 `MJQEngined.dll` 仅在 `main` 验证（R09）；5 个 Action 锁定 commit SHA、`sccache` 显式 ≥ `0.11.0`、上传与统计允许失败、`toolset: 14.44` 缺失即停（R10）；锁定 `python-version: '3.11'`、明确 `--ci` 为 Windows 模式、Ninja 探测 VS 内置路径、`code-check` 跑 `CheckEnvironment.py --self-test`（R11）；`Related` 混合语法与负例（R12）；5 个外部 Action 列为随方案批准的外部依赖（R13）。
  - **仅供参考（R14–R18）**：移除无消费者的 `docs` 输出（R14）；注明 tidy 基线 `windows-msvc/Debug`（R15）；记录 `Embedded` 与预设兼容（R16）；记录 `main` 不取消旧运行取舍（R17）；PR 文件列表截断 fail-closed `code=true`（R18）。

## 9. 审批结论（负责人）

- **结论**：批准（2026-12-16）
- **意见**：批准方案 v2（`C1 + B1 + A1`）；批准 B1 对 `ADR-0001` §5.1 第 5 条 `actions/cache` 写法的实现替换；批准 §7 列出的 5 个 GitHub Action 外部依赖（实施时锁完整 commit SHA）。
- **授权**：授予 **L2 开发权限**，按 §7 文件清单创建/修改工作流、脚本与相关文档并执行本地验证（不含 git 提交与推送）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-16 | 初版 | 依据已确认的 REQ-0003 v2 与官方 A/B 级文档调研起草，提交负责人初审 |
| 2 | 2026-12-16 | 全部采纳交叉评审意见 R01–R18，完善工作流门禁、缓存授权替换、5 条绑定构型命令、文档检查分类矩阵、跨平台链接算法、索引生成边界及外部 Action 审批清单 | 外部独立模型交叉评审（修改后通过）修订 |

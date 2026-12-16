---
ID: REQ-0003
Version: 2
Title: CI 流水线与工程自动化脚本
Summary: 搭建 GitHub Actions CI 流水线与阶段 1 所需的工程自动化脚本（环境预检、文档自动检查与 AGENTS 索引生成）
ReadWhen: 处理 REQ-0003 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-16
Updated: 2026-12-16
Level: L
Related: ADR-0001, ADR-0002, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Standards/DocumentationRules.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md, ../../AI/Workflow.md
---

# REQ-0003 CI 流水线与工程自动化脚本

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 整理自 `AGENTS.md` 第 1 节、`Docs/Project/ProjectOverview.md` 第 6/7 节、`Docs/Environment/EnvironmentRequirements.md` E02/E07/E08/E10 与第 4 节、`Docs/Standards/DocumentationRules.md` 第 12 节及 `AI/Lessons.md` L0004：

- **任务**：REQ-0003（CI 流水线与工程自动化脚本），级别 L（暂定，待需求卡确认）。
- **目标**：在最小 CMake 工程骨架（`ADR-0001`）与编码规范/代码检查工具（`ADR-0002`）已落地的基础上，建立 GitHub Actions CI 流水线与工程自动化脚本，使环境要求、代码质量检查、文档规范检查与构建测试均可由机器自动验证，推进阶段 1（架构与工程基础）收尾准备。

## 2. 需求理解（AI 复述）

- **要解决的问题**：目前仓库虽然已具备 `CMakePresets.json`、`Catch2` 测试骨架与 `Scripts/CheckCode.py`，但尚无自动运行的 GitHub Actions CI 流水线，也缺少环境预检、文档元数据/链接/命名检查和 `AGENTS.md` 文档索引自动生成脚本。相关约束目前仍主要依赖人工和 AI 自觉遵守，存在换机环境不一致、文档索引漂移、推送后编译/测试静默回退等风险。
- **背景**：
  - `ADR-0001` 已约定 CI 固定 `runs-on: windows-2022`、通过 `vcvarsall.bat` 初始化 MSVC 14.44 环境，并采用 `sccache` + `actions/cache` 与 `CMP0141` / `/Z7`（`Embedded`）加速编译缓存；同时要求通过独立安装后 `find_package(MJQEngine)` 验证公共头文件与导出正确性。
  - `ADR-0002` 已落地 `requirements.txt`（锁版 `clang-format==23.1.4` / `clang-tidy==23.1.4`）与 `Scripts/CheckCode.py` 作为本地与 CI 复用的统一代码检查入口。
  - `Docs/Standards/DocumentationRules.md` 第 12 节规划了由脚本在 CI 自动检查文档头部元数据、ID 唯一性与引用、文件/目录命名、相对链接，以及自动生成 `AGENTS.md` 文档索引。
  - `Docs/Environment/EnvironmentRequirements.md` 第 4 节与 `AI/Lessons.md` L0004 明确提出在阶段 1 编写环境检查脚本。
- **目标**：形成可本地复现、并在 GitHub Actions 上稳定运行的 CI 流水线与工程自动化 Python 脚本集合，将可机器检查的项目规范固化为自动门禁。

## 3. 范围

- **包含**：
  1. **GitHub Actions CI 工作流**（`.github/workflows/`）：
     - 在 `windows-2022` 上通过 `vcvarsall.bat` 初始化 MSVC 环境，使用 `Ninja Multi-Config` 与现有 `CMakePresets.json` 执行配置、编译与 CTest 测试；
     - 接入 `sccache` + `actions/cache` 与 `/Z7` 调试信息格式以加速构建（对齐 `ADR-0001` 第 5.1 节）；
     - 复用 `Scripts/CheckCode.py` 执行格式、异常/RTTI 词法检查与 `clang-tidy` 静态分析（对齐 `ADR-0002`）；
     - 运行新增的文档自动检查与索引漂移校验。
  2. **环境预检脚本**（`Scripts/` 下，具体命名在阶段 2 方案确认）：检查当前机器是否满足 `EnvironmentRequirements.md` 核心要求（操作系统、VS 2022+ / MSVC 14.44、CMake ≥ 3.27、Ninja、Python ≥ 3.11、`.venv` 工具包版本、Git 版本等），输出清晰 PASS/FAIL/WARN 与修复建议。
  3. **文档自动检查脚本**（对齐 `DocumentationRules.md` 第 12 节）：
     - 检查文档头部元数据字段完整性（含 `Summary`、`ReadWhen`）与 `Status` 取值合法性；
     - 检查编号文档 `ID` 唯一性、`Related` 中引用的 ID 是否存在；
     - 检查目录与 Markdown 文件命名是否符合 PascalCase 与行业惯例例外；
     - 检查文档内相对路径链接是否有效。
  4. **`AGENTS.md` 文档索引自动生成脚本**：从各相关文档头部 `Summary` 与 `ReadWhen` 自动生成索引区块，支持写入更新与 `--check` 校验模式（供 CI 检测未同步漂移）。
  5. **脚本规范与测试**：新增 Python 脚本遵循 `NamingConventions.md`（`PascalCase.py`）、UTF-8 无 BOM 与 LF 换行，优先使用 Python 标准库（如确需新增第三方包，在方案中评估并锁定至 `requirements.txt`）；提供必要的负例自检或单元测试验证。
  6. **文档影响识别**：明确 CI 工作流与脚本落地后需联动更新的 `Docs/` 文档（如 `EnvironmentRequirements.md`、`DocumentationRules.md` 第 12 节、`AGENTS.md` 第 5/6 节等）。
- **不包含**：
  1. 不编写任何引擎运行时业务模块（Platform、Core、RHI、Renderer、Resource、Scene、Runtime、Debug）功能代码。
  2. 不在本需求中接入 Mesa 软件渲染（`llvmpipe`）与渲染回归截图比对（当前尚无 OpenGL/RHI 渲染代码，待阶段 2 渲染模块落地时另行立项）。
  3. 不在本需求中编写 `Docs/Environment/BuildAndRun.md`、`Docs/Standards/GitWorkflow.md`、`Docs/Standards/ThirdPartyPolicy.md`（如需并入，请在第 6 节澄清）。
  4. 不修改已批准的 `ADR-0001`、`ADR-0002` 结论或 `.clang-format`、`.clang-tidy` 规则语义。
  5. 不包含 SDK 发布打包、Release 上传或由 AI 直接修改 GitHub 远端仓库设置/分支保护规则（如有建议，在交付时交由负责人配置）。
- **是否在 `Scope.md` 范围内**：是。本需求属于阶段 1（架构与工程基础）的 CI 与工程自动化建设，符合 `ProjectOverview.md` 第 6、7 节与 `DocumentationRules.md` 第 12 节。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 确认后产出 `Work/Proposals/PROP-0003-CIPipelineAndAutomation.md`，就 CI 作业结构与构建矩阵、缓存策略、环境预检与文档检查实现方式、索引生成边界及异常处理策略提供 2～3 个候选方案与客观对比，给出推荐方案。
3. 若维持 L 级：征得负责人同意后完成独立模型交叉评审，并将评审意见附在方案末尾。
4. 方案批准后，在 `.github/workflows/` 与 `Scripts/` 下落地经批准的 CI 工作流和自动化脚本，并遵循 `NamingConventions.md` 与 `ADR-0001` / `ADR-0002` 全部约束。
5. 列出并同步更新受影响的 `Docs/` 文档及 `AGENTS.md`（若方案批准修改）。
6. 在已获 L2 授权后，本地实际运行所有新增脚本（含负例自检），记录命令、工具版本与输出证据；涉及 GitHub Actions 的工作流须通过本地校验并（在获负责人同意推送后，L3 权限）在远端实际运行通过或给出可复查证据。
7. 完成独立审查与 `Work/Deliveries/` 下的交付报告，通过关卡 4（交付关卡）验收。

## 5. 约束与影响

- **技术约束**：
  - 工具链与构建（`ADR-0001` 第 5.1/5.2 节、`EnvironmentRequirements.md` E02/E03/E04）：基准 VS 2022 17.14（MSVC 14.44），兼容 VS 2026；CMake ≥ 3.27；`Ninja Multi-Config`；CI 使用 `runs-on: windows-2022`、`vcvarsall.bat`、`sccache` + `actions/cache` 与 `CMP0141` / `/Z7`。
  - 代码检查（`ADR-0002`、`CodingStandards.md`）：复用 `requirements.txt` 固定版本（`clang-format==23.1.4`、`clang-tidy==23.1.4`）与 `Scripts/CheckCode.py`；不误扫描 `ThirdParty/**`。
  - 文档与文本规范（`DocumentationRules.md`、`EnvironmentRequirements.md` E05）：文件编码 UTF-8 无 BOM，换行符 LF；脚本按 `PascalCase.py` 命名；PowerShell 兼容 Windows PowerShell 5.1（避免依赖 `utf8NoBOM` 等仅 PS 7+ 支持的特性，参见 `AI/Lessons.md` L0003）。
  - 权限约束（`AI/Workflow.md` 第 6 节）：提交、推送与远端操作必须另行征得负责人同意（L3）。
- **受影响的模块**：
  - `.github/workflows/`（新建 CI 工作流）。
  - `Scripts/`（新建环境预检、文档检查、索引生成脚本；必要时最小化配合 CI 的参数调整须在方案中说明）。
  - `CMakePresets.json` / `CMakeLists.txt`（仅当方案需要支持 `/Z7` 或 `sccache` 注入时评估，当前尚未决定修改）。
  - `AGENTS.md`（若启用文档索引自动生成，仅更新索引区块标记与第 6 节说明）。
  - `Docs/Environment/EnvironmentRequirements.md`、`Docs/Standards/DocumentationRules.md`（视最终批准方案同步状态说明）。
- **性能要求**：CI 需具备合理的缓存策略（`sccache` + Python `.venv`/pip 缓存）和并发/路径过滤设计，避免文档类改动触发不必要的全量 C++ 编译，并控制单次 CI 运行时间。
- **任务级别**：L（暂定）。理由：CI 门禁配置与全项目自动检查脚本将长期约束所有后续提交、PR 合并条件、文档元数据规范与 `AGENTS.md` 索引维护方式，并涉及 `ADR-0001` 所定缓存与构建矩阵落地，建议按 `AI/Workflow.md` 第 3 节走完整四道关卡与外部交叉评审。

## 6. 待澄清的问题

以下问题已在 2026-12-16 关卡 1 确认中由负责人澄清：

1. **任务级别确认**：维持 **L 级**（完整四道关卡 + 外部交叉评审）。
2. **CI 构建与测试矩阵**：`windows-msvc`（Static）与 `windows-msvc-shared`（Shared）**都覆盖**；采用 **PR 跑精简组合 / 主分支跑全量**（具体矩阵拆分在阶段 2 方案中给出并审批）；**包含** `cmake --install` 与 `Tests/ConsumerTest`（`find_package(MJQEngine)` 端到端验证）。
3. **脚本范围确认**：**不需要额外脚本**，仅包含环境预检、文档自动检查（元数据、ID 唯一/引用、命名、相对链接）、`AGENTS.md` 索引自动生成（含 `--check`），并复用既有 `Scripts/CheckCode.py`。
4. **历史文档存量问题处理**：**允许修复**首次检查发现的历史文档元数据/链接瑕疵。
5. **CI 触发与路径过滤**：**是**，启用 `push` / `pull_request`（`main`） / `workflow_dispatch`，并对“仅改文档”的提交跳过 C++ 编译与 `clang-tidy`（仅跑文档检查）。
6. **Mesa 软件渲染（E10）与补充文档**：**确认**本需求暂不接入 Mesa `llvmpipe` 渲染回归，且不包含 `BuildAndRun.md` / `GitWorkflow.md` / `ThirdPartyPolicy.md`。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2026-12-16
- **意见**：
  1. 维持 L 级。
  2. Static 与 Shared 预设都覆盖，PR 跑精简组合 / 主分支跑全量，包含 `cmake --install` 与 `Tests/ConsumerTest`。
  3. 不需要额外脚本。
  4. 允许修复历史文档存量问题。
  5. 启用 `push` / `pull_request`（`main`） / `workflow_dispatch` 与仅改文档路径过滤。
  6. 确认暂不接入 Mesa 软件渲染（E10），且不包含 `BuildAndRun.md` / `GitWorkflow.md` / `ThirdPartyPolicy.md`。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-16 | 初版 | 根据 `AGENTS.md` 第 1 节起草 REQ-0003 需求卡，提交关卡 1 确认 |
| 2 | 2026-12-16 | 记录第 6 节澄清结论，状态改为 `Confirmed` | 负责人完成关卡 1 需求确认与澄清 |

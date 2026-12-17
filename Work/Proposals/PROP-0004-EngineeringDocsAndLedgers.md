---
ID: PROP-0004
Version: 2
Title: 配套工程规范与项目台账方案
Summary: 确定 4 份阶段 1 工程规范文档与 3 份项目基础台账的结构边界、与已批准 ADR 的引用分工及联动更新策略，推荐方案 A（操作指南+单一权威引用，零重复定义）
ReadWhen: 审批 REQ-0004 方案时；实施 4+3 配套工程文档与台账时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Level: M
Related: REQ-0004, ADR-0001, ADR-0002, ADR-0003, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Standards/DocumentationRules.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md, ../../AI/Workflow.md
---

# PROP-0004 配套工程规范与项目台账方案

## 1. 问题

- **对应需求**：REQ-0004（版本 3，已 `Confirmed`，**M 级**）
- **要解决的问题**：在 `ADR-0001`、`ADR-0002`、`ADR-0003` 已批准并落地工程骨架、编码检查与 CI 流水线的基础上，补齐 `4+3` 配套文档（`BuildAndRun.md`、`GitWorkflow.md`、`ThirdPartyPolicy.md`、`TestingStrategy.md` + `FeatureCapabilities.md`、`TechDebt.md`、`Glossary.md`），同时避免与既有 ADR / `DocumentationRules.md` / `AI/Workflow.md` 产生规则重复定义或事实偏差。
- **决策点**：
  1. 4 份工程规范文档与既有 ADR / `AI/Workflow.md` 的内容边界如何划分（避免重复定义与口径漂移）。
  2. 3 份项目基础台账的初始内容口径（如实区分占位工程骨架与 1.0 业务能力，不编造技术债务）。
  3. 对 `AGENTS.md` 与 `Docs/Standards/DocumentationRules.md` 第 2 节目录树的最小化联动更新范围。

## 2. 现状分析

- **目录预留**：`Docs/Standards/DocumentationRules.md` 第 2 节目录树已列出 `Docs/Environment/BuildAndRun.md`、`Docs/Standards/GitWorkflow.md`、`Docs/Standards/ThirdPartyPolicy.md`、`Docs/Project/{FeatureCapabilities,TechDebt,Glossary}.md`；`Docs/Testing/` 下目前仅写“阶段 1 起补充”，尚未列出具体文件名 `TestingStrategy.md`。
- **已落地的工程实操**：
  - `CMakePresets.json` 定义了 2 套 configure 预设（`windows-msvc`、`windows-msvc-shared`）、6 个 build 预设（`windows-msvc[-shared]-{debug,release,relwithdebinfo}`）与 6 个 test 预设（`test[-shared]-{debug,release,relwithdebinfo}`）；构建输出在 `out/b/${presetName}`，安装目录在 `out/i/${presetName}`。
  - `CMakeLists.txt` 定义了 `MJQ_REQUIRED_WINDOWS_SDK`（默认空，即不强制）与 `MJQ_EXTERNAL_APP_DIR`（`CACHE PATH`，不进入 `install(EXPORT)`）；`ADR-0001` §5.2.2 约定未锁定 SDK 时 `vcvarsall.bat` 省略 `<sdk_ver>`。
  - `Tests/ConsumerTest/CMakeLists.txt` 为独立单配置工程（`project(MJQConsumerTest)`），不在 `ctest` preset 内，须用 `cmake --install out/b/<preset> --config <Config>` 安装后通过 `find_package(MJQEngine REQUIRED)` 构建验证，Shared 腿运行须将 `out/i/<preset>/bin` 前置到 `PATH`。
  - `Source/CMakeLists.txt` 已提供 `MJQ::Core` 与 `MJQ::Engine` 占位目标（`EngineInfo.h` 仅用于验证 C++20、导出宏与安装链接，并非 `Scope.md` §2 所列的 Core 业务能力）。
  - `.github/workflows/CI.yml` 与 `ADR-0003` 定义了 `code` glob 路径过滤与 `ci-gate` 门禁。

## 3. 调研

本任务为项目内部既有规范与工程实践的文档沉淀，依据仓库内 A 级权威约束：

| 结论 | 来源 | 可信度 |
|---|---|---|
| 同一规则只在一处定义，其他地方引用它；规范类文档保留“审批记录”表，台账类文档不设审批记录表 | `Docs/Standards/DocumentationRules.md` §4.3、§8 | A |
| `FeatureCapabilities.md` 必须与引擎实际能力严格一致，不得把占位目标标为“已支持” | `Docs/Standards/DocumentationRules.md` §4.2、§7、`EngineInfo.h` | A |
| Windows SDK 版本按 `ADR-0001` §5.2.2 与 `REQ-0004` v3 澄清暂不锁定；`EnvironmentRequirements.md` E04 暂不修改 | `ADR-0001` §5.2.2、`REQ-0004` v3、`AI/Workflow.md` §5 | A |
| `CheckDocs.py` 校验 `Docs/` 7 项元数据、4 类合法 Status、Related、PascalCase 与严格相对链接，不校验 BOM/LF/审批记录表存在性 | `Scripts/CheckDocs.py`、`EnvironmentRequirements.md` E05 | A |

## 4. 候选方案

### 方案 A：操作指南 + 单一权威引用（零重复定义）

- **做法**：
  - **`Docs/Environment/BuildAndRun.md`**（规范类，保留审批记录表）：
    - 按序写清：安装前置工具（工具版本引用 `EnvironmentRequirements.md`，**Windows SDK 明确以 `ADR-0001` §5.2.2 与 REQ-0004 澄清为准：暂不锁定，初始化环境不传 `<sdk_ver>`、`MJQ_REQUIRED_WINDOWS_SDK` 留空，不把 E04“阶段 1 确定”作为当前步骤**）→ 初始化 `.venv` 与 IDE 格式化指向 → `vcvars64.bat` / Developer PowerShell 初始化 → 列出全部 6 个 build/test 预设（`windows-msvc[-shared]-{debug,release,relwithdebinfo}`、`test[-shared]-{debug,release,relwithdebinfo}`）→ `cmake --install out/b/<configure_preset> --config <Config>` → 独立 `Tests/ConsumerTest`（`-G Ninja -DCMAKE_BUILD_TYPE=<Config> -DCMAKE_PREFIX_PATH=...` 及 Shared 腿前置 `out/i/<preset>/bin` 到 `PATH`）→ 挂载外部调试入口 `MJQ_EXTERNAL_APP_DIR`（`CACHE PATH`、推荐写入 `CMakeUserPresets.json`、目录内须含 `CMakeLists.txt`、不进入 `install(EXPORT)`）→ 4 个检查脚本命令与常见排错。
  - **`Docs/Standards/GitWorkflow.md`**（规范类，保留审批记录表）：
    - 权限与提交规则直接引用 `AI/Workflow.md` §6（L2 不含提交、每次提交与推送须负责人同意后以 L3 执行、同一批相关改动合并为一次提交、英文提交信息）；
    - CI 触发与跳过逻辑严格引用 `ADR-0003` §5 与 `CI.yml` 的 `code` glob（`Source/**`、`Tests/**`、`Examples/**`、`CMake/**`、`CMakeLists.txt`、`CMakePresets.json`、`Scripts/**`、`.github/workflows/**`、`.clang-format`、`.clang-tidy`、`requirements.txt`、`ThirdParty/**`）——仅当上述路径均未变更时跳过 `code-check` 与 `build-test`（文档与 `Scripts/` 同批改不跳过 Windows），`docs-check` 始终运行；
    - 说明 `main` 为集成分支及应在 GitHub 设置中启用 `ci-gate` 为唯一 Required Status Check 的政策（不写成远端已启用）。
  - **`Docs/Standards/ThirdPartyPolicy.md`**（规范类，保留审批记录表）：
    - 严格按 `ADR-0001` §5.1 列全流程步骤与条款：默认源码入库、特例预编译准入条件（纯 C ABI 或体量极大且官方同时提供可用 Debug + Release 包）、系统级 SDK 不入库；试配置确认传递依赖与必需目录 → 裁剪 → 原样提交 → 补丁提交；`Upstream.md`（URL、Tag、Commit、官方归档 SHA-256、裁剪或预编译构型清单）与 `Patches/*.patch`；`.gitattributes` `linguist-vendored`；体积门槛（单库 > 15 MB 或总量 > 80 MB 重新评估）与检查豁免；菱形依赖与老库兼容（`if(NOT TARGET ...)`、`CMAKE_FIND_PACKAGE_REDIRECTS_DIR`、`cmake_minimum_required < 3.5` 打补丁或 `CMAKE_POLICY_VERSION_MINIMUM`）。
    - `block(SCOPE_FOR VARIABLES)` 隔离上游选项作为实施手段单独说明并引用 `ADR-0001` §5.3.1 与 §5.4.3（不修改全局 `BUILD_SHARED_LIBS`）；CI 缓存仅引用 `ADR-0003`（不将缓存写入第三方规则）；数字与准入条件声明以 ADR 为准。
  - **`Docs/Testing/TestingStrategy.md`**（规范类，按 `DocumentationRules.md` §4.3 保留审批记录表）：
    - 清晰分为三块：1）**当前已有的自动化测试**（`Catch2 v3` 单元测试与 `ConsumerTest` 安装端到端测试；引用 `ADR-0001` §5.3.2–5.3.3：仅 `Tests/` 链接 `Catch2::Catch2WithMain`、安装树不含 Catch2、工作线程仅用 `CHECK` 禁止 `REQUIRE`；注明 `ConsumerTest` 在 `CI.yml` `build-test` 中执行，不在 `ctest` preset 内）；2）**阶段 2 才立项的 E10 渲染回归**（Mesa `llvmpipe`）；3）**人工测试边界**（视觉、驱动、稳定性，引用 `AI/Workflow.md` 阶段 4）。
  - **`Docs/Project/FeatureCapabilities.md`**（台账类，**不设**审批记录表）：
    - 分两栏：**已验证的工程基础能力**（`windows-msvc` / `windows-msvc-shared` 预设、占位 `MJQ::Core` API 与 `MJQ::Engine` 导出、Catch2 烟雾测试、安装后 `ConsumerTest`、4 个自动化脚本与 `ci-gate` 工作流）；**未实现的 1.0 目标能力**（`Scope.md` §2 全部 9 项，显式注明当前占位 `MJQ::Core` 仅用于验证构建与导出，不是 `Scope.md` 中的 Core 业务能力）。
  - **`Docs/Project/TechDebt.md`**（台账类，**不设**审批记录表）：
    - 初始化登记表格式，仅登记真实可追溯的待跟进项（例如 `ADR-0001` §6 明确指出的“阶段 3 打包时复核私有第三方导出合并与 `ThirdPartyNotices`”）；如实说明“已批准的覆盖差异”（如 `ADR-0003` §6 PR 精简矩阵未覆盖的 4 组仅在 `main` 验证）不属于未完成债务，不在表中硬凑条目。
  - **`Docs/Project/Glossary.md`**（台账类，**不设**审批记录表）：
    - 仅收录已在批准文档中出现的术语（如 RHI、SDK、Preset、Static/Shared 单聚合 DLL、`ConsumerTest`、E1 策略、`ci-gate`、Front Matter）并链接定义出处，不在术语表内新增规则。
- **优点**：完全符合 `DocumentationRules.md` §4.3 与 §8；无重复定义、无口径冲突；日常可操作性强。
- **缺点**：阅读时需按链接跳转查看被引用 ADR 的背景细节。

### 方案 B：每份文档独立自包含（完整复述 ADR 与环境表）

- **做法**：在每份新文档中完整复制环境版本表、编译选项表、AI 审批流程全文。
- **优点**：单文件即可看完所有上下文。
- **缺点**：违反 `DocumentationRules.md` §8“不重复”约束，极易产生维护漂移。

## 5. 方案对比

| 维度 | 方案 A：操作指南 + 单一权威引用（推荐） | 方案 B：独立自包含复制 |
|---|---|---|
| 检索时是否要跳转 | 需按相对链接跳转到权威 ADR / 环境清单 | 单文件内自包含 |
| 开发成本 | 低～中 | 中 |
| 维护成本 | **低**，单点维护不漂移 | **高**，改一处需同步多处 |
| 与现有架构/规范兼容性 | **完全符合** `DocumentationRules.md` §4.3 与 §8 | 违反“不重复”规则 |
| 对后续扩展的影响 | **好**，阶段 2 新增模块与渲染测试直接按表追加 | 后续演进易出现互相矛盾 |

## 6. 推荐方案

- **推荐**：**方案 A（操作指南 + 单一权威引用）**。
- **关键落地约定**：
  1. **状态与索引时机**：实施期新建的 7 份文档先保持 `Status: Approved`（因 `GenerateDocIndex.py` 不按 `Status` 过滤）；待全部校验通过、提交关卡 4 验收前统一切换为 `Status: Approved`（4 份规范类文档写入审批记录日期，3 份台账类文档不设审批记录表），随后运行 `GenerateDocIndex.py` 刷新索引，避免草稿进索引。
  2. **编码与校验边界**：编码与换行（UTF-8 无 BOM、LF）遵守 `EnvironmentRequirements.md` E05 与 `.gitattributes`；`CheckDocs.py` 校验 `Docs/` 7 项元数据、4 类合法 Status、Related、PascalCase 与严格大小写敏感相对链接（BOM、LF、审批记录表有无及正文语言由人工/AI 核对，不依赖脚本）。
  3. **联动更新**：在 `Docs/Standards/DocumentationRules.md` 第 2 节 `Testing/` 下仅补上 `TestingStrategy.md`（不改 §4.3 或其他条款，不把未落地的 `SystemArchitecture.md`/`ProductRequirements.md`/`Roadmap.md` 标为已存在）；更新 `AGENTS.md` 第 6 节指向 `Docs/Environment/BuildAndRun.md` 并由 `GenerateDocIndex.py` 自动更新第 5 节。
- **风险及应对**：
  - 风险：`BuildAndRun.md` 命令与仓库实际预设/脚本存在偏差。
  - 应对：编写时逐一核对 `CMakePresets.json`、`CMakeLists.txt`、`Scripts/*.py` 与 `.github/workflows/CI.yml`；交付前实测至少 1 次 Static + 1 次 Shared 的 `install` + `ConsumerTest`（不能只跑 `ctest --preset test-debug`）。

## 7. 实施概要

- **允许修改的文件范围**：
  - **新建（7 份）**：`Docs/Environment/BuildAndRun.md`、`Docs/Standards/GitWorkflow.md`、`Docs/Standards/ThirdPartyPolicy.md`、`Docs/Testing/TestingStrategy.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/TechDebt.md`、`Docs/Project/Glossary.md`。
  - **修改（2 份）**：`AGENTS.md`（第 1 节进度、第 5 节自动生成索引、第 6 节指向 `BuildAndRun.md`）、`Docs/Standards/DocumentationRules.md`（仅第 2 节 `Testing/` 补 `TestingStrategy.md`，不改其他条款）。
  - **交付文档**：`Work/Tasks/EngineeringDocsAndLedgers/TaskList.md`、`Work/Deliveries/EngineeringDocsAndLedgers/{DevelopmentReport.md,AutomatedTestReport.md}`。
  - **明确禁止修改**：`Source/`、`Tests/`、`CMakeLists.txt`、`CMakePresets.json`、`Scripts/`、`.github/`。
- **对公共 API 的影响**：**无**。
- **是否引入第三方库**：**否**。
- **测试思路**：
  1. 运行 `.venv\Scripts\python.exe Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check`；
  2. 在 `vcvars64` 环境下实测 `CheckEnvironment.py`、`CheckCode.py --all`，以及至少 1 次 Static（`windows-msvc` Debug）与 1 次 Shared（`windows-msvc-shared` Release）的 preset 构建、ctest、`cmake --install` 与 `ConsumerTest`（Shared 腿前置 `PATH`）。
- **预计工作量**：1 个实施批次（约 5～6 个任务）。

## 8. 交叉评审意见（M 级，负责人另行发起）

- **评审模型**：独立外部审查会话（结论：**修改后通过**）。
- **评审意见摘要**：共提出 R01–R12（7 项必须修改、3 项建议修改、2 项仅供参考）。
- **对意见的处理**：**12 项全部采纳**，已完整合入本版（v2）：
  - **必须修改（R01–R07）**：
    - R01：`FeatureCapabilities.md` 分为“已验证工程基础能力”与“未实现的 1.0 目标能力”，明确占位 `MJQ::Core` 不是 `Scope.md` 业务 Core。
    - R02：`TechDebt.md` 不把 `ADR-0003` 已接受的 PR/main 覆盖差异写成债务，`ThirdPartyNotices` 口径改为“阶段 3 打包时复核”（`ADR-0001` §6）。
    - R03：`ThirdPartyPolicy.md` 严格对齐 `ADR-0001` §5.1 全部条款、`block()` 归属 §5.3.1/§5.4.3、缓存只引用 `ADR-0003`。
    - R04：`BuildAndRun.md` 明确 Windows SDK 暂不锁定（以 `ADR-0001` §5.2.2 与 REQ-0004 为准），不引用 E04 过时日程且不改 E04。
    - R05：写明全部 6 个 build/test preset、`cmake --install`、`ConsumerTest` 与 `MJQ_EXTERNAL_APP_DIR` 命令；交付实测覆盖 Static + Shared 的 install 与 `ConsumerTest`。
    - R06：`GitWorkflow.md` 严格引用 `AI/Workflow.md` §6 与 `ADR-0003` `code` glob，准确描述 `ci-gate` 政策。
    - R07：将 `Docs/Standards/DocumentationRules.md` 加入 §7 允许修改清单（仅第 2 节 `Testing/` 补 `TestingStrategy.md`）。
  - **建议修改（R08–R10）**：`TestingStrategy.md` 拆清三块并注明 `ConsumerTest` 不在 `ctest` preset 内（R08）；明确脚本不检查 BOM/LF/审批记录表，`TestingStrategy.md` 保留审批记录表而 3 份台账不设（R09）；实施期新文档先保持 `Draft`、验收前切 `Approved` 再更新索引，§7 明确负面文件边界，`Glossary.md` 只收已批准文档术语（R10）。
  - **仅供参考（R11–R12）**：§5 对比表“性能”改为“检索时是否要跳转”（R11）；维持方案 A（R12）。

## 9. 审批结论（负责人）

- **结论**：批准（2026-12-17）
- **意见**：批准方案 v2（方案 A，M 级）。
- **授权**：授予 **L2 开发权限**，按 §7 允许文件范围创建 7 份文档、修改 `AGENTS.md` 与 `DocumentationRules.md`（仅第 2 节 `Testing/` 补 `TestingStrategy.md`）并执行全量检查与实测验证（不含 git 提交与推送）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-17 | 初版 | 依据已确认的 REQ-0004 v3 起草，提交关卡 2 审批与 L2 授权 |
| 2 | 2026-12-17 | 全部采纳交叉评审意见 R01–R12，修正能力台账/技术债务/第三方条款归属/Windows SDK 口径/安装与 ConsumerTest 命令/GitWorkflow 描述及 DocumentationRules 允许修改范围 | 外部独立模型交叉评审（修改后通过）修订 |

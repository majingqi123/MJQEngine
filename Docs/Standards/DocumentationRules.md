---
Title: 文档与知识库规范
Summary: 规定所有文档的分类、目录、命名、元数据、状态、变更控制、更新机制，以及知识库的建设规则
ReadWhen: 新建、修改或归档任何文档时；判断某份文档是否具有约束力时；引用知识库内容时
Status: Approved
Owner: MJQ
Created: 2026-12-09
Updated: 2026-12-27
Related: ../Project/ProjectOverview.md, ../../AI/Workflow.md
---

# 文档与知识库规范

> 本文档规定项目中所有文档放在哪里、如何命名、如何书写、如何更新，以及知识库如何逐步建设。所有新建或修改文档的行为都须遵守本文档。

## 1. 文档分类与权威性

项目中的文档分为五类，性质不同，不能混放。

| 类别 | 位置 | 性质 |
|---|---|---|
| 项目文档 | `Docs/` | 项目当前状态、正式规范、已批准决策 |
| AI 研发体系 | `AI/` | AI 研发行为、工作流程、操作规范 |
| 工作记录 | `Work/` | 任务级工作空间：需求、方案、计划、交付 |
| 代码内文档 | 源码中 | 公共 API 的说明，是 API 文档的唯一来源 |
| 知识库 | 暂不建立（见第 11 节） | 更广泛的技术资料，如图形学原理、业界方案 |

**核心规则：**

1. `Docs/` 是项目当前状态、正式规范和已批准决策的**唯一权威来源**。
2. `AI/` 是 AI 研发行为、工作流程和操作规范的**权威来源**。
3. `Work/` 是**任务级工作空间**。已确认的需求、已批准的方案和正在执行的任务文档，对对应任务具有约束力，但不得自动视为项目的长期规范或当前架构事实。
4. AI 执行任务时，必须读取该任务关联的需求卡、已批准方案、实施计划和测试计划。
5. 任务完成后，经过验收的有效结论必须同步到 `Docs/`，不能仅保留在 `Work/` 中。
6. `Work/` 中已完成任务的过程记录仅用于追溯、审计和经验总结，不得覆盖 `Docs/` 中的当前状态。
7. 只有 `Approved` 状态的文档具有约束力（状态定义见第 4.2 节）。候选方案、被否决的方案只能留在 `Work/` 中；ADR 在方案批准后才创建，不存在 `Draft` 状态的 ADR。
8. 知识库只作参考，不代表引擎已实现相应功能。

## 2. 目录结构

```
MJQEngine/
  AGENTS.md                   AI 主规则（唯一），含文档索引
  CLAUDE.md                   Claude Code 入口文件，仅导入 AGENTS.md
  README.md                   项目简介（面向人）
  .github/copilot-instructions.md   GitHub Copilot 入口文件，仅指向 AGENTS.md
  Docs/
    Project/                  项目定义
      ProjectOverview.md        项目总纲
      Scope.md                  范围边界
      ProductRequirements.md    产品需求（功能清单与验收标准）
      TechStack.md              技术选型汇总
      Roadmap.md                里程碑
      NonFunctionalRequirements.md  性能、稳定性等要求
      FeatureCapabilities.md    功能实现现状（与实际能力严格一致）
      TechDebt.md               技术债务
      Glossary.md               术语表
    Architecture/             架构设计（阶段 1 起补充）
      SystemArchitecture.md     总体架构与模块依赖
      Modules/<Module>.md       各模块职责、接口、用法
    Decisions/                决策记录
      ADR-0001-<Name>.md
    Standards/                开发规范
      DocumentationRules.md     本文档
      CodingStandards.md        C++ 编码规范
      NamingConventions.md      代码命名规范
      ThirdPartyPolicy.md       第三方库引入规范
      GitWorkflow.md            分支、提交、PR 规范
    Testing/                  测试策略与规范（阶段 1 起补充）
      TestingStrategy.md      测试层次、自动化测试与人工验收边界
    Environment/              环境与构建
      EnvironmentRequirements.md  环境需求清单
      BuildAndRun.md            配置、编译、运行、测试的完整步骤
    SDK/                      SDK 配套文档（ADR-0013）
      QuickStart.md             快速入门
      ApiOverview.md            API 总览与契约导航
      KnownLimitations.md       已知限制、排查与版本兼容性
  AI/
    Workflow.md               AI 研发体系设计
    Lessons.md                经验记录（自我改进闭环的输入）
    Templates/                各阶段产出物模板
    Roles/                    角色提示词
    Skills/                   可复用操作手册
  Work/
    Requests/                 需求卡 REQ-xxxx-<Name>.md
    Proposals/                方案 PROP-xxxx-<Name>.md；第三方库评估 PROP-xxxx-ThirdParty-<Lib>.md（按需）
    Tasks/<Feature>/          实施计划、任务列表、接口设计、测试计划；失败报告 FailureReport.md（按需）
    Deliveries/<Feature>/     交付报告、测试报告、截图等
```

- Cursor、Codex、Google Antigravity 直接读取根目录的 `AGENTS.md`，不另设入口文件。只有不能直接读取 `AGENTS.md` 的工具才增加入口文件，入口文件中不得写规则。
- 上述文件**按需创建**，不预先建立空文件。
- 新增顶层目录，或在 `Docs/` 下新增子目录，须经负责人批准。
- 引擎源码、示例、测试等目录的结构由后续 ADR 决定，不在本文档范围内。

## 3. 命名规范

| 对象 | 规范 | 示例 |
|---|---|---|
| 目录 | 首字母大写驼峰式（PascalCase） | `Docs/`、`Decisions/`、`Deliveries/` |
| Markdown 文件 | 首字母大写驼峰式 | `ProjectOverview.md`、`BuildAndRun.md` |
| 专有名词和缩写 | 按习惯大小写，不拆写 | `AI/`、`RHI`、`OpenGL`、`DirectX12`、`API`、`glTF` |
| 编号文档 | `前缀-四位编号-名称.md`，名称用驼峰式 | `ADR-0001-DependencyManagement.md`、`REQ-0003-GPUInstancing.md` |
| 方案附件（第三方库评估） | `PROP-四位编号-ThirdParty-库名称.md` | `PROP-0001-ThirdParty-Catch2.md` |
| 失败报告 | `FailureReport.md`（同一任务多次失败加两位序号） | `FailureReport.md`、`FailureReport-02.md` |
| 功能目录 | 驼峰式，与需求名称一致 | `Work/Tasks/GPUInstancing/` |
| 行业惯例文件 | 保持惯例名称 | `AGENTS.md`、`README.md`、`CLAUDE.md`、`LICENSE` |

代码中的命名规范见 [NamingConventions.md](../Standards/NamingConventions.md)。

## 4. 文档元数据与状态

### 4.1 元数据字段

`Docs/`、`AI/`、`Work/` 下的每份 Markdown 文档都以 YAML 头部开始：

```yaml
---
ID: PROP-0003              # 仅编号文档（REQ、PROP、ADR）需要
Version: 2                 # 仅需求卡和方案需要
Level: M                   # 仅需求卡和方案需要
Title: 文档标题
Summary: 一句话说明本文档是什么
ReadWhen: 什么情况下需要读本文档
Status: Draft
Owner: MJQ
Created: 2026-12-09
Updated: 2026-12-09
Related: REQ-0003, ../Architecture/SystemArchitecture.md
Supersedes:                # 可选，仅 ADR 取代旧 ADR 时填写
SupersededBy:              # 可选，仅文档状态为 Superseded 时填写
---
```

| 字段 | 要求 |
|---|---|
| `ID` | 编号文档的唯一标识，全项目唯一、不重复使用。关联编号文档时**用 ID 引用**，不只依赖文件路径 |
| `Version` | 需求卡和方案的版本号，从 1 开始，每次实质性修改加 1（见第 5 节） |
| `Level` | 需求卡和方案的任务级别：`S`、`M`、`L`（定义见 `AI/Workflow.md` 第 3 节）。级别变化属于实质性变化 |
| `Summary` | 一句话，说明文档内容。AI 可以只读取各文档的头部，就判断是否需要打开全文 |
| `ReadWhen` | 说明什么情况下需要读本文档。这是 AI 选择阅读哪些文档的主要依据 |
| `Related` | 编号文档写 ID，其他文档写相对路径 |
| `Supersedes` / `SupersededBy` | 可选字段，用于记录 ADR 的替代关系；无替代关系时可省略或留空 |

- `Summary` 和 `ReadWhen` 必须随文档内容同步更新。
- `AGENTS.md` 中的文档索引以各文档的 `Summary` 和 `ReadWhen` 为来源，以后由脚本自动生成。

### 4.2 状态定义

**`Docs/` 和 `AI/` 下的文档：**

| 状态 | 含义 |
|---|---|
| `Draft` | 草稿，不具备约束力 |
| `Approved` | 已批准，按照文档性质生效 |
| `Superseded` | 已被新文档取代，须在头部注明 `SupersededBy` |
| `Deprecated` | 已废弃，不再推荐使用 |

**批准不等于实现：**

- 架构设计文档的 `Approved`，代表设计方案已获批准。
- 开发规范文档的 `Approved`，代表规范正式生效。
- 功能是否实现、是否测试通过、是否验收，以 `FeatureCapabilities.md` 和交付记录为准。
- 不得仅根据文档状态推断功能实现状态。

**`Work/` 下的文档：**

| 文档 | 状态取值 |
|---|---|
| 需求卡 | `Draft`、`Confirmed`（需求关卡通过）、`Rejected` |
| 方案 | `Draft`、`Approved`、`Rejected` |
| 计划类（实施计划、任务列表文件、测试计划、接口设计） | `Draft`、`Active`、`Completed` |
| 任务列表中的单个任务 | `Todo`、`InProgress`、`Blocked`、`Done` |
| 交付报告 | `Draft`、`Accepted`（验收通过）、`Rejected` |
| 报告与评估类（自动测试报告、人工测试说明、性能报告、已知问题、失败报告、第三方库评估） | `Draft`、`Final`（随关联方案审批或交付验收定稿） |

### 4.3 审批记录

- **规范、定义、决策类文档**（如 `Docs/Project/ProjectOverview.md`、`Docs/Project/Scope.md`、`Docs/Standards/`、`Docs/Environment/`、`Docs/Architecture/`、`AI/Workflow.md`）：在末尾保留“审批记录”表，记录每次批准的日期和要点。修改此类已批准文档时，须重新经负责人批准，并在表中追加一行。
- **台账与事实同步类文档**（如 `AI/Lessons.md`、`Docs/Project/TechDebt.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`）：允许 AI 按相应规则直接追加记录或随功能验收同步更新，不设审批记录表。
- **`AI/Roles/` 与 `AI/Templates/`**：属于 `AI/Workflow.md` 配套体系，修改仍须经负责人批准，审批记录统一记入 `AI/Workflow.md` 末尾，不单独设表。

## 5. 需求与方案的版本和变更控制

1. `Confirmed` 的需求卡修改后，必须重新经过需求确认。
2. `Approved` 的方案发生实质性变化时，必须重新审批。
3. 已经开始实施的任务，如果需求或方案发生变化，必须重新评估对任务的影响：哪些已完成的工作需要调整、任务列表如何变化。评估结果须经负责人确认后才能继续实施。
4. 重大架构决策发生变化时，必须通过新 ADR 记录（见第 6 节）。
5. 历史版本和变更原因必须能够追溯：
   - 需求卡和方案末尾保留“变更记录”表，记录每个版本的日期、变更内容、变更原因；
   - 修改时更新 `Version` 字段；
   - 完整的历史内容通过 Git 历史追溯。

**实质性变化**指影响功能范围、验收标准、架构、公共 API、技术选型或工作量的修改。修正错别字、补充说明等不改变含义的修改不算实质性变化，但仍须在变更记录中注明。

## 6. ADR 规则

1. ADR 只记录 L 级决策（架构、公共 API、第三方库等），由已批准的方案转写而来，并在 `Related` 中引用来源方案的 ID。
2. 内容包括：问题背景、要解决的问题、候选方案、对比（性能、开发成本、维护成本）、推荐理由、风险、最终决策、交叉评审意见摘要、决策人和日期。
3. **已批准的 ADR 不得修改结论。** 决策变更时新建一份 ADR，在新 ADR 中说明取代原因；旧 ADR 状态改为 `Superseded`，并注明 `SupersededBy`。
4. 允许对已批准 ADR 做不改变含义的修订，如修正错别字、补充链接。

## 7. 更新机制

**每次代码变更都必须做文档影响评估**，判断是否需要更新文档，但不要求每次都更新。

- 评估结论写入交付报告；S 级任务可写在提交说明中。结论应明确为“需要更新以下文档：……”或“无需更新文档，原因：……”。
- 评估结论为需要更新但没有更新的，视为任务未完成。
- 更新文档时同步修改头部的 `Updated` 日期。

以下情况通常需要更新文档，评估时重点检查：

| 触发事件 | 通常需要更新的文档 | 由谁更新 |
|---|---|---|
| 方案批准（L 级） | 新增 ADR；如影响范围或架构，同步更新对应文档 | AI 起草，负责人批准 |
| 功能验收通过 | 模块文档、`FeatureCapabilities.md`、`BuildAndRun.md`（如有变化） | AI |
| 修改公共 API | 代码内 API 注释、模块文档、示例 | AI |
| 发现技术债务 | `TechDebt.md` | AI |
| 范围变更 | `Scope.md` | AI 起草，负责人批准 |
| 研发体系改进 | `AI/` 下相关文件、`AGENTS.md` | AI 起草，负责人批准 |

`FeatureCapabilities.md` 必须与引擎实际能力严格一致：未完成或未验收的功能不得标为“已支持”。

## 8. 写作规范

1. **语言**：文档用中文；代码标识符、公共 API 注释、提交信息用英文。中文中出现的专有名词保留英文原文，例如 RHI、Render Graph、Descriptor Set。
2. **术语统一**：同一概念全项目使用同一叫法，以 `Glossary.md` 为准。新术语首次使用时加入术语表。
3. **单一职责**：一份文档只讲一件事，不写巨型文档。超过约 500 行时考虑拆分。
4. **面向 AI 可读**：结构清晰、标题分层、多用表格和列表；规则写成明确的“必须 / 不得”，避免模糊表述。
5. **引用**：引用编号文档用 ID；引用其他仓库内文档用相对路径。
6. **不重复**：同一规则只在一处定义，其他地方引用它，避免多处内容不一致。

## 9. 代码内文档

- 所有公共 API（引擎对外暴露的类、函数、枚举、结构）必须有 Doxygen 风格的英文注释，至少包括：用途、参数、返回值、前置条件、线程安全性（如适用）、错误行为。
- 内部实现只在需要说明约束或非显而易见的原因时写注释。
- 具体格式在 `CodingStandards.md` 中规定。

## 10. 工作记录的管理

- `Work/` 下的文件在任务完成后保留，作为追溯、审计和经验总结的依据。
- 任务关闭前，确认有效结论已同步到 `Docs/`（见第 1 节核心规则第 5 条）。
- `Work/` 中的文件数量较多后，可按年份归档到 `Work/Archive/<Year>/`，届时再决定。

## 11. 知识库规划

知识库服务于两个目标：帮助 AI 开发引擎，以及（G4）帮助 AI 使用引擎开发应用。知识库按阶段逐步建设，**不提前引入复杂技术**。

### 11.1 知识类别

| 类别 | 内容 | 来源 |
|---|---|---|
| 项目内部知识 | 架构、模块、接口、技术决策 | `Docs/` 和代码内文档，不另外复制 |
| 开发案例知识 | 示例、使用方法、最佳实践、常见问题 | 示例程序、项目模板、交付记录 |
| 引擎技术知识 | RHI、渲染器、资源、场景等业界做法 | 调研报告中可复用的部分 |
| 图形学知识 | PBR、阴影、GPU 管线等原理 | 外部资料整理 |

### 11.2 知识库与项目文档的区别

- 项目文档描述“**本引擎现在是什么样**”；知识库描述“**这类技术一般是怎么做的**”。
- AI 不得因为知识库中有某项技术，就认为引擎已经实现。引擎实际能力只以 `FeatureCapabilities.md` 和交付记录为准。

### 11.3 来源与可信度

外部知识条目必须标注：来源（链接或书目）、版本或日期、适用范围、可信度等级。

| 等级 | 来源类型 | 示例 |
|---|---|---|
| A | 官方规范和官方文档 | Khronos 的 OpenGL/Vulkan 规范、Microsoft 的 DirectX 文档、第三方库官方文档 |
| B | 权威书籍、论文、主流开源引擎源码、GPU 厂商技术文档 | 《Real-Time Rendering》、SIGGRAPH 论文、Godot/Filament 源码、NVIDIA/AMD 开发者文档 |
| C | 技术博客、教程、论坛问答 | 个人博客、Stack Overflow 回答 |
| D | AI 生成且未经核实的内容 | AI 调研中的推断和总结 |

- AI 生成的内容默认为 D 级，经负责人核实或找到更高等级的来源佐证后，才能提升等级。
- 方案中的关键结论（例如某个图形 API 的行为、某个库的许可证）必须有 A 或 B 级来源支持；只有 C、D 级来源时，必须在方案中明确标出。

### 11.4 内容冲突规则

1. **项目事实优先**：知识库内容与 `Docs/` 冲突时，以 `Docs/` 为准。知识库只说明“一般怎么做”，不能推翻项目已批准的决策。
2. **文档与代码不一致**：`Docs/` 与实际代码或测试结果不一致时，不得自行选择一方继续工作，必须报告负责人，判断是文档过时还是代码有误。
3. **外部来源之间冲突**：等级高的优先；等级相同时，优先选择版本更新、与项目所用版本一致的来源。无法判断时，在知识条目或方案中同时列出各方说法，标为“存在争议”。
4. **知识过期**：依赖的规范、库或驱动版本更新后，相关知识条目须重新核实；无法核实的，标为“可能过期”。

### 11.5 建设阶段

| 阶段 | 形式 | 触发条件 |
|---|---|---|
| 初期（当前） | Markdown + Git + 关键词检索；项目内部知识直接使用 `Docs/` | 默认 |
| 中期 | 建立独立的知识目录，整理外部知识和可复用的调研结论 | 调研结论开始被反复引用时 |
| 后期 | 引入向量检索（RAG）、MCP 服务等 | 文档量大到关键词检索明显不够用时，经 ADR 批准 |

### 11.6 面向应用开发者（含 AI）的 SDK 文档

从阶段 2 起随模块交付逐步积累，阶段 3 整理为 SDK 配套资料：

| 文档 | 作用 |
|---|---|
| `GettingStarted.md` | 快速入门：从项目模板创建项目到运行 |
| API 参考 | 由代码内 Doxygen 注释生成 |
| `Tutorials/` | 功能教程 |
| `Examples/` | 示例项目说明 |
| `FeatureCapabilities.md` | 当前支持的功能及限制 |
| `Limitations.md` | 已知限制 |
| `Troubleshooting.md` | 常见问题 |
| `VersionCompatibility.md` | 版本兼容性 |

这些文档的存放位置已由 `ADR-0013` 确定为 `Docs/SDK/`（随 SDK 归档至 `docs/SDK/`）：`GettingStarted.md` 对应 `Docs/SDK/QuickStart.md`，API 参考以 `Docs/SDK/ApiOverview.md` 与 8 份模块文档导航（零 Doxygen CLI 依赖），`Examples/` 对应 `Templates/SkyboxTemplate/README.md`，`Limitations.md`/`Troubleshooting.md`/`VersionCompatibility.md` 合并至 `Docs/SDK/KnownLimitations.md`，`Tutorials/` 暂不纳入 1.0。

## 12. 自动检查（阶段 1 已落地）

以下规则已由脚本在本地与 GitHub Actions CI（`.github/workflows/CI.yml`）中自动检查（详见 `ADR-0003`）：

- 文档头部元数据是否完整（包括 `Summary`、`ReadWhen`），状态取值是否按文档类型合法（`Scripts/CheckDocs.py`）；
- 编号文档的 `ID` 是否唯一，`Related` 中引用的 ID 与相对路径是否存在（`Scripts/CheckDocs.py`）；
- 文件和目录命名是否符合第 3 节（`Scripts/CheckDocs.py`）；
- 文档中的相对链接是否有效且跨平台大小写一致（`Scripts/CheckDocs.py`）；
- 根据 `Docs/` 与 `AI/` 下各文档头部自动生成并校验 `AGENTS.md` 中的文档索引（`Scripts/GenerateDocIndex.py`）。

## 13. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-09 | 初版批准。采用负责人给出的核心规则和状态定义；新增 ID、Version、Summary、ReadWhen 字段；增加需求与方案的变更控制；文档更新改为影响评估；增加知识来源可信度分级和冲突规则。 |
| 2026-12-09 | 增加对 Google Antigravity 的支持；Cursor、Codex、Antigravity 直接读取 `AGENTS.md`，取消 `.cursor/rules/` 入口文件。 |
| 2026-12-09 | 第 4.1 节增加 `Level` 字段。 |
| 2026-12-09 | 第 2、3 节补充第三方库评估与失败报告的路径及命名约定；第 4.1 节补充 `Supersedes` / `SupersededBy` 字段说明；第 4.2 节补充 `Work/` 下计划类、报告与评估类文档的 `Status` 取值；第 4.3 节区分规范/决策类、台账类与配套体系文档的审批记录要求。 |
| 2026-12-15 | 随 `ADR-0002` 批准更新第 3 节对 `NamingConventions.md` 的引用（去除“待编写”标注）。 |
| 2026-12-16 | 随 `ADR-0003` 批准更新第 12 节，标注文档检查与索引生成已由 `Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py` 与 `.github/workflows/CI.yml` 落地。 |
| 2026-12-27 | 随 `REQ-0014` / `ADR-0013` 批准更新第 2 节目录树（新增 `Docs/SDK/`）与第 11.6 节映射说明。 |

# MJQEngine AI 主规则

> 本文件是所有 AI 工具在本项目中的唯一主规则。其他工具的入口文件（`CLAUDE.md`、`.github/copilot-instructions.md`）只指向本文件。本文件只放必须始终记住的约束和文档索引；详细规则在各自的文档中定义，以那些文档为准。

## 1. 项目简介

MJQEngine 是一个从零开发的通用实时 3D 引擎运行时（C++20 + CMake，Windows 优先，不含编辑器），同时用于建设一套“人做决策、AI 做调研与执行”的研发体系。详见 `Docs/Project/ProjectOverview.md`。

**当前阶段：阶段 1（架构与工程基础）。** 阶段 0（AI 研发体系建设与 REQ-0001 试运行）已完成，项目总纲、范围、研发流程、文档规范、环境要求、模板与 `ADR-0001` 均已批准；仓库已具备最小 CMake 工程骨架与 Catch2 单元测试验证（尚无正式引擎业务模块实现）。

**当前任务：REQ-0003（CI 流水线与工程自动化脚本），级别 L（暂定，待需求卡确认），尚未开始。** 下一步只做这一件事：按 `AI/Templates/FeatureRequest.md` 起草 `Work/Requests/REQ-0003-CIPipelineAndAutomation.md`，交给负责人做关卡 1 需求确认。确认前不得调研、不得写方案、不得修改工作流或脚本文件。任务进行中以 `Work/` 里的文件为准，并同步更新本节。（最近完成：REQ-0002 C++ 编码与命名规范及代码检查配置，级别 L，已于 2026-12-15 验收通过并归档 `ADR-0002`，交付记录见 `Work/Deliveries/CodingStandardsAndChecks/`。）

## 2. 开始任何任务前

1. 阅读 `AI/Workflow.md`，判断任务级别（S/M/L）和需要经过的关卡。
2. 根据下方文档索引中的 `ReadWhen`，阅读与任务相关的文档。
3. 如果任务已有记录，阅读 `Work/` 中对应的需求卡、方案、实施计划和任务列表，确认进度后再继续。
4. 未获得授权时，只做调研和分析（权限等级 L1）。

## 3. 必须遵守的约束

以下为摘要，完整定义见括号中的文档。

**决策边界**（`AI/Workflow.md` 第 5 节）：
- 修改架构、新增或删除模块、修改公共 API、引入或升级第三方库、修改 AI 研发体系、发布版本，只能提出方案，必须经负责人批准。
- 已批准的方案才能实施；实施时只能修改任务允许范围内的文件。
- 发起交叉评审前，必须先告知负责人并获得同意。
- 提交和推送前必须征得负责人同意。同一批相关改动合并为一次提交，不要频繁提交。
- 任务验收通过后，更新本节的“当前任务”。下一件任务由负责人决定；未约定时写“等待负责人提出下一个需求”。

**禁止行为**（`AI/Workflow.md` 第 7.3 节）：
- 未经批准引入第三方依赖；擅自修改公共 API；随意改变模块职责或依赖关系。
- 为通过测试而删除、跳过或弱化测试；忽略编译警告和运行时错误。
- 修改代码后不做文档影响评估，或评估后该更新却未更新。
- 把未经批准的内容写成 `Docs/` 中的既定事实。

**失败处理**（`AI/Workflow.md` 第 7.2 节）：同一问题自动修复最多 3 次，仍失败则停止并输出失败报告。

**文档权威性**（`Docs/Standards/DocumentationRules.md` 第 1 节）：
- `Docs/` 是项目当前状态和正式规范的唯一权威来源；只有 `Approved` 状态的文档具有约束力。
- `Work/` 中的文档只对对应任务有约束力，不代表项目的长期规范或当前架构。
- 文档状态为 `Approved` 不代表功能已实现；功能实现状态以 `FeatureCapabilities.md` 和交付记录为准。

**范围**（`Docs/Project/Scope.md`）：不得自行实现范围之外的功能。“做 A 需要顺便做 B”而 B 不在范围内时，必须停下来提出。

## 4. 约定

- **交流语言**：与负责人交流用中文。
- **文档**：中文书写；专有名词保留英文原文。
- **代码**：标识符、公共 API 注释（Doxygen 风格）、提交信息用英文。
- **命名**：目录和 Markdown 文件名用首字母大写驼峰式（PascalCase），专有名词按习惯大小写（如 `AI/`、`OpenGL`）；行业惯例文件名保持不变。
- **新建文档**：使用 `AI/Templates/` 中的模板，头部元数据按 `Docs/Standards/DocumentationRules.md` 第 4 节填写。

## 5. 文档索引

| 文档 | 内容 | 什么时候读 |
|---|---|---|
| `Docs/Project/ProjectOverview.md` | 项目目标、引擎定位、交付形态、技术方向、阶段划分、完成标准、核心原则 | 首次接触项目时；评估需求或方案是否符合项目方向时 |
| `Docs/Project/Scope.md` | 1.0 做什么、不做什么、后续方向、对未来功能的设计约束、范围变更流程 | 接到新需求时；设计 Renderer 或 RHI 时；发现可能需要额外功能时 |
| `AI/Workflow.md` | 角色、任务分级、五阶段四关卡流程、审批边界、权限、失败处理、交叉评审、自我改进 | 开始任何任务前；判断操作是否需要审批时；任务失败时 |
| `Docs/Standards/DocumentationRules.md` | 文档分类与权威性、目录、命名、元数据、状态、变更控制、更新机制、知识库规则 | 新建或修改任何文档时；引用知识库内容时 |
| `AI/Templates/` | 需求卡、方案、ADR、实施计划、任务列表、测试计划、交付报告等模板 | 产出对应文档时 |
| `AI/Roles/` | 调研员、实现者、审查者的职责和工作方式 | 承担对应角色时 |
| `AI/Lessons.md` | AI 工作中发现的问题和经验 | 开始任务前浏览；发现规则缺陷或反复出错时记录 |
| `Docs/Environment/EnvironmentRequirements.md` | 开发、构建、测试和 CI 所需的工具与版本要求 | 配置新机器时；新增或升级工具时；环境相关的构建或测试失败时 |
| `Docs/Decisions/` | 已批准的技术决策（ADR） | 涉及架构、公共 API、第三方库的任何工作 |

本索引目前手工维护，阶段 1 起改为由脚本根据各文档头部的 `Summary` 和 `ReadWhen` 自动生成。

## 6. 构建与测试

> 请在 Developer PowerShell for VS 2022（或已执行 `vcvars64.bat` 的终端）中执行；完整构建与运行说明将在阶段 1 补充至 `Docs/Environment/BuildAndRun.md`。

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc-debug
ctest --preset test-debug
```

单聚合动态库预设为 `windows-msvc-shared` / `windows-msvc-shared-debug` / `test-shared-debug`。

代码格式、异常/RTTI 词法检查与 `clang-tidy` 静态分析（需先在 `.venv` 安装 `requirements.txt`）：

```powershell
.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug
```

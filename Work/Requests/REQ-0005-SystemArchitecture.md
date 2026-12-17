---
ID: REQ-0005
Version: 2
Title: 引擎总体架构与模块依赖设计
Summary: 确定 MJQEngine 总体分层架构、模块职责边界、严格单向依赖关系、生命周期总览及渲染/多线程扩展预留，产出 SystemArchitecture.md 与 ADR-0004
ReadWhen: 处理 REQ-0005 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Level: L
Related: ADR-0001, ADR-0002, ADR-0003, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/DocumentationRules.md, ../../Docs/Standards/CodingStandards.md, ../../AI/Workflow.md
---

# REQ-0005 引擎总体架构与模块依赖设计

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> “下一个需求：引擎总体架构与模块依赖设计”

## 2. 需求理解（AI 复述）

- **要解决的问题**：目前项目已完成阶段 1 的工程骨架、编码规范、CI 与配套文档，但尚无正式的总体架构文档（`Docs/Architecture/SystemArchitecture.md`）。若在没有统一架构蓝图的情况下直接进入阶段 2 编写 `Core`、`Platform`、`RHI`、`Renderer` 等模块，极易出现模块间循环依赖、全局状态耦合、破坏静态/单聚合动态库边界，以及无法满足 `Scope.md` 对延迟渲染与多线程渲染预留的返工风险。
- **背景**：
  - `ProjectOverview.md` 第 6/7 节规定引擎采用纯运行时架构，渲染分层为 `Renderer → RHI → 图形 API 后端`（OpenGL → Vulkan → DirectX 12），阶段 1 完成标志包含“核心 ADR 获批”。
  - `Scope.md` 第 2 节列出了 1.0 的模块划分，并对 Renderer 可切换管线、逻辑与渲染数据分离、RHI 命令录制与提交分离、线程归属及无隐式全局状态提出了硬性设计约束。
  - `ADR-0001` 第 5.4 节规定内部目标为 `MJQ::<Module>`、对外聚合入口为 `MJQ::Engine`（静态聚合 / 单一 `MJQEngine.dll`），且内部模块间禁止互相链接全量 `MJQ::Engine`。
  - `ADR-0002` 第 5 节规定 `Source/` 运行时禁用 C++ 异常与 RTTI（E1 策略），公共 API 一律 `noexcept`。
- **目标**：产出经批准的 `Docs/Architecture/SystemArchitecture.md` 与 `Docs/Decisions/ADR-0004-SystemArchitecture.md`，明确全引擎的模块职责、有向无环依赖图、公共 API 组织与生命周期、渲染/多线程扩展预留边界，作为阶段 2 所有模块开发的上位架构约束。

## 3. 范围

- **包含**：
  1. **总体分层与模块职责边界**：定义 `Core`、`Platform`、`RHI`、`Renderer`、`Resource`、`Scene`、`Runtime`、`Debug` 各模块的职责与“不做什么”。
  2. **严格单向依赖关系（DAG）**：明确模块间允许的依赖方向、禁止的跨层/逆向/循环依赖，以及与 `CMake` 目标（`MJQ::<Module>` / `MJQ::Engine`）和源码目录（`Source/<Module>/{Include,Src}/`）的映射关系。
  3. **公共 API 与 ABI 边界总约定**：明确应用层通过 `MJQ::Engine` 访问引擎的头文件组织、`noexcept`/错误码传递总原则（对齐 `ADR-0002` E1）、以及单聚合动态库下的内部模块隔离方式（对齐 `ADR-0001` §5.4）。
  4. **生命周期与扩展预留架构**：定义引擎初始化、主循环、帧内数据流与销毁顺序；落实 `Scope.md` §2 约束（可切换渲染管线抽象边界、逻辑/渲染帧数据提取、RHI 命令列表录制与提交分离、线程归属模型、避免全局可变状态）。
  5. **交付文档与决策归档**：`Work/Proposals/PROP-0005-SystemArchitecture.md`（含候选对比与独立模型交叉评审）、`Docs/Decisions/ADR-0004-SystemArchitecture.md`、`Docs/Architecture/SystemArchitecture.md`，以及 `AGENTS.md` 联动更新。
- **不包含**：
  1. 不编写任何运行时业务模块的 C++ 实现代码或修改现有 `Source/Core/` 占位代码。
  2. 不引入新的第三方 C++ 库（如 GLFW、glm 等具体选型留待阶段 2 各模块需求）。
  3. 不展开单模块内部类/函数的逐个详细接口设计（留待阶段 2 各模块需求与 `Docs/Architecture/Modules/<Module>.md`）。
- **是否在 `Scope.md` 范围内**：是。属于阶段 1 核心架构决策建设，直接支撑阶段 2 运行时开发。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0005-SystemArchitecture.md`，就分层粒度、模块依赖拓扑（如 `Resource`/`Debug`/`Scene`/`Platform` 间的边界取舍）、应用入口驱动模式（回调驱动 vs 显式主循环驱动）等关键架构决策点给出 2～3 个候选方案与客观对比，经外部独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0004-SystemArchitecture.md`。
3. 交付 `Docs/Architecture/SystemArchitecture.md`（`Status: Approved`），结构清晰、含依赖关系图（Mermaid）、职责表、生命周期与扩展预留约束，且不把未实现模块写成已支持（严格与 `FeatureCapabilities.md` 一致）。
4. `Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check` 与 GitHub Actions `CI.yml` 全部通过。
5. 通过关卡 4（交付关卡）验收。

## 5. 约束与影响

- **技术约束**：
  - 严格遵守 `ProjectOverview.md`、`Scope.md`、`ADR-0001`（`MJQ::<Module>` 与 `MJQ::Engine` 链接模型）、`ADR-0002`（E1 无异常/RTTI 策略、`.h`/`.cpp`、`MJQ::<Module>` 零缩进命名空间）、`ADR-0003`（文档与 CI 检查）。
  - 遵守 `DocumentationRules.md` 第 4、8 节（规范类文档保留审批记录表，不写未实现功能为既定事实）。
- **受影响的模块**：仅 `Docs/Architecture/`、`Docs/Decisions/`、`AGENTS.md` 与 `Work/`（不修改 `Source/`、`Tests/`、`CMakeLists.txt`）。
- **任务级别**：L（暂定）。理由：定义全引擎总体架构、模块划分与依赖方向，影响阶段 2 所有模块设计与公共 API 边界，按 `AI/Workflow.md` 第 3 节执行完整四道关卡与外部交叉评审。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认维持 L 级**（完整四道关卡 + 外部交叉评审 + 转写 `ADR-0004`）。
2. **模块划分范围**：**已确认**严格按 `Scope.md` 第 2 节的 8 个运行时模块（`Core`、`Platform`、`RHI`、`Renderer`、`Resource`、`Scene`、`Runtime`、`Debug`）进行总体架构设计，无额外合并或拆分要求。
3. **主循环驱动方式偏好**：**已确认选择方式 A**（应用注册/继承生命周期回调，由引擎 `Runtime` 托管主循环）。
4. **本地 Git 分支同步**：REQ-0004 PR 已合并，本地已同步 `main` 并切出 `docs/req-0005-system-architecture` 分支。
5. **组件生命周期边界**：阶段 2 前已与负责人确认，组件级生命周期（如 `Start`/`Update` 等）留待阶段 2 `Scene` 模块设计时再行决策，不在 REQ-0005 中展开。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-17
- **意见**：1. L 级；2. 无其他模块要求；3. 方式 A（回调托管主循环）；4. REQ-0004 PR 已完成合并；5. 组件生命周期后续再做（阶段 2 `Scene` 模块处理）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-17 | 初版 | 根据负责人需求“引擎总体架构与模块依赖设计”起草 REQ-0005 需求卡，提交关卡 1 确认 |
| 2 | 2026-12-17 | 记录关卡 1 确认结论，状态设为 Confirmed | 负责人确认 L 级、8 模块范围、方式 A 主循环驱动及 Git 分支同步；后续补充确认组件生命周期留待阶段 2 `Scene` 模块设计，并修正 AC3 状态笔误为 `Approved` |

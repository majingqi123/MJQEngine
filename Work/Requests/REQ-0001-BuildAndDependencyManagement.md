---
ID: REQ-0001
Version: 2
Level: L
Title: 第三方库管理与 CMake 工程组织
Summary: 确定 MJQEngine 的第三方依赖管理方案、CMake 工程组织结构、预设配置与测试框架选型，并完成最小工程与测试验证
ReadWhen: 处理 REQ-0001 及其方案、ADR-0001 和阶段 1 工程搭建任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-11
Updated: 2026-12-11
Related: ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Standards/DocumentationRules.md, ../../AI/Workflow.md
---

# REQ-0001 第三方库管理与 CMake 工程组织

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 整理自 `AGENTS.md` 第 1 节与 `Docs/Environment/EnvironmentRequirements.md` 第 2 节：

- **任务**：REQ-0001（第三方库管理与 CMake 工程组织），级别 L。
- **需要调研决定的事项**：
  - 依赖管理方式（vcpkg、CPM/FetchContent、git submodule 等），以及是否需要额外安装工具（例如 vcpkg）；
  - CMake 生成器（Visual Studio 生成器还是 Ninja），以及 CMakePresets 的组织方式；
  - 测试框架。
- **目标**：作为阶段 0 的真实试运行课题，按研发流程完成需求确认、方案对比、交叉评审（征得同意后）与 `ADR-0001` 决策，并将试运行中发现的问题记入 `AI/Lessons.md`。

## 2. 需求理解（AI 复述）

- **要解决的问题**：在开始编写任何引擎源码前，确定一套统一、可复现、兼容多台开发机与 CI 的第三方依赖管理机制、CMake 工程组织规范与构建预设方式，以及单元测试框架选型，避免后续各模块接入第三方库、扩展平台或渲染后端时发生工程结构冲突与返工；同时借此完整试运行并检验 `AI/Workflow.md` 规定的需求与设计决策流程。
- **背景**：项目已批准 `ProjectOverview.md`、`Scope.md`、`AI/Workflow.md`、`DocumentationRules.md` 与 `EnvironmentRequirements.md`。其中 `EnvironmentRequirements.md` 第 2 节将依赖管理方式、CMake 生成器与 CMakePresets 组织方式、测试框架明确划归 REQ-0001 调研决定；`DocumentationRules.md` 第 2 节明确引擎源码、示例、测试等目录结构由后续 ADR 决定。目前仓库尚无任何引擎代码或 CMake 构建脚本。
- **目标**：明确并拍板第三方库管理方案、CMake 工程目录与目标（Target）组织规范、生成器与 `CMakePresets.json` 规范以及测试框架选型，形成可落地的 `ADR-0001`，并为阶段 1 搭建构建、测试和 CI 环境提供无歧义的设计输入。

## 3. 范围

- **包含**：
  1. **第三方依赖管理方案**：遵循“仅在引入时需要联网，日常开发配置好本地环境后完全离线进行、第三方库引入工程内部管理”的原则，对比候选依赖管理方式，明确依赖引入、源码/版本管理、多机离线一致性与 CI 缓存策略。
  2. **CMake 生成器与预设组织**：确定基准生成器选型（如 Visual Studio 生成器与 Ninja 的取舍）及 `CMakePresets.json` 组织方式，兼顾 Visual Studio 2022/2026 日常开发体验与 GitHub Actions CI 自动化构建；确定在 Preset/工具链中预留固定 Windows SDK 版本号的机制（具体版本号暂不锁定）。
  3. **CMake 工程结构与目标组织规范**：一并确定顶层代码与资源目录结构（源码、测试、示例、第三方依赖、构建脚本目录）、引擎目标链接形态（静态库 / 动态库 / 可配置）、为 1.0 SDK 交付预留的 `install` / `export` / `find_package` 约定、工程级编译选项与警告策略（如 `/W4`、`/WX`、C++20、`/utf-8`），以及跨平台条件组织方式。
  4. **单元测试框架选型**：评估并选定 1 个 C++20 单元测试框架，按 `ThirdPartyEvaluation.md` 输出评估报告。
  5. **最小工程与测试验证**：在 `ADR-0001` 获批并取得 L2 授权后，搭建最小 CMake 工程骨架并接入所选单元测试框架，跑通配置、编译与自动化测试验证（含独立审查与交付报告）。
  6. **环境文档影响识别**：明确最终方案对 `EnvironmentRequirements.md`（如是否增加必需工具）的联动修订要求。
  7. **流程试运行经验记录**：将试运行过程中发现的规则不清、模板缺项或流程摩擦记录到 `AI/Lessons.md`。
- **不包含**：
  1. 不编写任何引擎运行时模块（Platform、Core、RHI、Renderer、Resource、Scene、Runtime、Debug）的业务代码。
  2. 不在本需求中选型具体的渲染、数学、资源加载等业务第三方库（已确认方向的 GLFW 等具体版本与接入评估由对应模块需求处理；本需求只定义通用的第三方库引入机制与测试框架选型）。
  3. 不在本需求中制定完整的 C++ 代码风格与命名细则（该部分属于后续 `CodingStandards.md` 与 `NamingConventions.md`）。
  4. 不在本需求中搭建完整图形渲染回归测试环境（如 CI 中的 Mesa `llvmpipe` 配置），但 CMake 与测试预设需支持后续接入 CI。
  5. 不涉及编辑器、非规划平台（移动端、主机、Web）或其他 `Scope.md` 第 4 节明确不做的构建目标。
- **是否在 `Scope.md` 范围内**：是。本需求属于阶段 0 试运行课题与阶段 1 工程基础决策，完全符合 `ProjectOverview.md` 第 6～7 节、`Scope.md` 及 `EnvironmentRequirements.md` 第 2 节的规划。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 在确认后产出 `Work/Proposals/PROP-0001-BuildAndDependencyManagement.md`（及对应第三方库评估 `Work/Proposals/PROP-0001-ThirdParty-<Name>.md`），提供 2～3 个候选方案，包含客观优缺点、构建性能、开发与维护成本、多机/CI/跨平台兼容性对比，关键结论有 A 级或 B 级来源支撑。
3. 征得负责人同意后完成独立模型的交叉评审，并将评审意见附在方案末尾。
4. 方案经负责人批准后，形成正式决策文档 `Docs/Decisions/ADR-0001-<Name>.md`，并列出需要同步更新的 `Docs/` 文档清单（如 `EnvironmentRequirements.md`）。
5. 完成最小 CMake 工程骨架与单元测试样例的搭建、构建、自动化测试及独立审查，产出 `Work/Deliveries/` 下的交付物，且在全新配置下配置/编译/测试全部通过、无编译警告。
6. 试运行期间发现的流程、规则或模板问题已按规范记录在 `AI/Lessons.md`。

## 5. 约束与影响

- **技术约束**：
  - 语言与构建（`ProjectOverview.md` 第 6 节、`EnvironmentRequirements.md` E01–E05）：C++20；CMake 最低 3.27；Windows 10 22H2 / Windows 11 x64；VS 2022 17.14（MSVC 14.44）为基准且工程兼容 VS 2026，不承诺兼容 VS 2019；文件 UTF-8 无 BOM，LF 换行，MSVC 使用 `/utf-8` 编译。
  - 平台演进（`ProjectOverview.md` 第 6 节、`Scope.md` 第 3 节）：首个平台为 Windows，但工程与架构必须保留跨平台（如后续 Linux）及后续多图形后端（OpenGL → Vulkan → DirectX 12）的扩展能力。
  - 交付形态（`ProjectOverview.md` 第 5 节）：1.0 最终交付形态为 SDK（头文件、库文件、着色器与内置资源、API 文档）+ 天空盒项目模板。
  - 设计原则（`Scope.md` 第 2 节）：避免可变全局状态与隐式单例依赖；工程与目标划分应有利于控制模块间依赖方向、支持自动化测试及后续多线程渲染演进。
  - CI 与工具（`EnvironmentRequirements.md` E06–E07）：GitHub Actions 做 CI，Python 3.11+ 用于辅助脚本。
- **受影响的模块**：
  - 全项目未来的顶层目录结构、CMake 构建系统、测试体系、CI 流水线及所有引擎模块（Platform、Core、RHI、Renderer、Resource、Scene、Runtime、Debug、SDK）。
  - `Docs/Environment/EnvironmentRequirements.md`（视选型结果决定是否需要增补工具要求）。
- **性能要求**：配置（Configure）与增量编译需保持高效，支持依赖本地/CI 缓存，避免每次配置或干净构建都重复下载或全量重编译第三方库；具体耗时与缓存表现将在方案对比中作为评估指标。
- **任务级别**：L。理由：涉及项目级构建架构、全局目录组织、第三方依赖管理机制及测试框架（第三方库）选型，直接影响后续所有模块与开发环境要求，符合 `AI/Workflow.md` 第 3 节对 L 级任务的定义。

## 6. 待澄清的问题

以下问题已在 2026-12-11 关卡 1 确认中由负责人全部澄清：

1. **REQ-0001 的结束边界**：须完成最小 CMake 功能与测试验证才算结束（覆盖阶段 1～5 完整流程）。
2. **多机与网络约束**：第三方依赖仅在引入时需要联网；日常开发在本地环境配置好后须支持完全离线工作，即第三方库等都引入工程内部进行管理。
3. **CMake 工程组织覆盖深度**：顶层代码与资源目录结构、引擎库链接形态与 SDK 导出约定、工程级编译选项与警告策略均需在本次 `ADR-0001` 中一并确定。
4. **测试框架偏好或禁用项**：无偏好，按调研对比选优。
5. **Windows SDK 版本号**：暂不锁定具体版本号（先明确机制，后续搭建工程时按需确定）。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2026-12-11
- **意见**：
  1. 要完成最小 CMake 功能与测试验证才算结束。
  2. 第三方依赖仅在引入时需要联网，日常开发配置好本地环境后须可离线进行，第三方库引入工程内部进行管理。
  3. 顶层目录结构、链接形态与 SDK 导出约定、工程级编译选项与警告策略都需要一并确定。
  4. 测试框架没有偏好。
  5. Windows SDK 具体版本号暂时不锁定。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-11 | 初版 | 根据 `AGENTS.md` 第 1 节起草 REQ-0001 需求卡，提交关卡 1 确认 |
| 2 | 2026-12-11 | 确认第 6 节 5 项待澄清问题，更新范围与验收标准，状态改为 `Confirmed` | 负责人完成关卡 1 需求确认与澄清 |

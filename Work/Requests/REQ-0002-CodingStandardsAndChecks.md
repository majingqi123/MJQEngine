---
ID: REQ-0002
Version: 2
Level: L
Title: C++ 编码与命名规范及代码检查配置
Summary: 制定 MJQEngine 的 C++20 编码规范、代码命名规范，以及配套的 .clang-format / .clang-tidy 配置、Python 工具依赖与一键检查脚本
ReadWhen: 处理 REQ-0002 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-15
Updated: 2026-12-15
Related: ADR-0001, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Standards/DocumentationRules.md, ../../AI/Workflow.md
---

# REQ-0002 C++ 编码与命名规范及代码检查配置

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 整理自 `AGENTS.md` 第 1 节、`Docs/Standards/DocumentationRules.md` 第 2/3/9 节与 `Docs/Environment/EnvironmentRequirements.md` E08：

- **任务**：REQ-0002（C++ 编码与命名规范及代码检查配置），级别 L（暂定，待需求卡确认）。
- **核心产出**：`Docs/Standards/CodingStandards.md`、`Docs/Standards/NamingConventions.md` 以及仓库根目录的 `.clang-format` / `.clang-tidy` 配置等。
- **目标**：在正式编写各引擎业务模块代码前，统一全项目 C++20 编码风格、命名规则与公共 API 注释格式，并将可机器检查的规则固化为 `clang-format` / `clang-tidy` 配置，为阶段 1 工程基础与后续模块开发提供明确约束。

## 2. 需求理解（AI 复述）

- **要解决的问题**：目前仓库仅完成最小 CMake 工程骨架（`ADR-0001`），尚无正式的 C++ 编码规范、代码命名规范与自动化格式/静态检查配置。若不提前定规，后续多模块并行开发与 AI 编码将出现风格分裂、公共 API 命名与注释不一致、MSVC/Clang 静态问题难以统一拦截等风险。
- **背景**：`DocumentationRules.md` 第 3 节与第 9 节明确将代码命名规范与 Doxygen 注释细则分别划归 `NamingConventions.md` 与 `CodingStandards.md`；`EnvironmentRequirements.md` E08 要求使用固定 LLVM 版本的 `clang-format` + `clang-tidy`；`ADR-0001` 已确定采用 `Ninja Multi-Config` 并开启 `CMAKE_EXPORT_COMPILE_COMMANDS=ON` 以支持单一构型下的 `clang-tidy` 分析，同时规定 `ThirdParty/**` 豁免上述检查。
- **目标**：形成经批准、面向人与 AI 均清晰可执行的编码与命名规范文档，以及与规范严格对齐、可在本地实测跑通的 `.clang-format` 和 `.clang-tidy` 配置文件，明确工具固定版本与后续 CI 复用方式。

## 3. 范围

- **包含**：
  1. **`Docs/Standards/CodingStandards.md`**：制定 C++20 编码规范，涵盖格式与排版原则、头文件与 `#include` 顺序、C++20 特性使用边界、现代 C++ 安全与性能约定（所有权、常量性、移动语义、全局状态约束）、错误处理与断言原则、公共 API 的 Doxygen 英文注释格式（对齐 `DocumentationRules.md` 第 9 节）、跨平台与 MSVC/DLL 导出编码约束（对齐 `ADR-0001` 第 5.4 节）。
  2. **`Docs/Standards/NamingConventions.md`**：制定代码命名规范，涵盖命名空间、类/结构体/接口、函数/方法、局部变量/参数/成员变量、常量/编译期常量、枚举与枚举值、宏、模板参数、C++ 源码/头文件命名及专有名词大小写规则，并与 `ADR-0001` 已确立的 CMake 目标/导出宏命名保持一致。
  3. **`.clang-format` 与 `.clang-tidy` 配置及工具固定**：优先采用 Python 包固定 LLVM 版本（写入 `requirements.txt`），将可自动化的格式与静态检查规则落地为配置文件；明确基于 `compile_commands.json`（指定单一构型）的调用规范；确保 `ThirdParty/**` 受到豁免（对齐 `ADR-0001` 第 5.1 节）。
  4. **一键检查脚本**：在 `Scripts/` 下提供便于人与 AI 本地复现及后续 CI 复用的一键运行 `clang-format` / `clang-tidy` 的 Python 脚本。
  5. **环境文档影响识别**：明确固定 LLVM 版本、Python 包安装方式及 `requirements.txt` 对 `Docs/Environment/EnvironmentRequirements.md` E07/E08 的联动更新内容。
  6. **最小工程实测验证**：在方案批准并获 L2 授权后，通过脚本对仓库现有最小 CMake 工程源码与测试代码实际执行 `clang-format` 检查与 `clang-tidy` 检查，确保配置语法有效、无误报阻塞，构建与测试保持通过。
- **不包含**：
  1. 不编写任何引擎运行时业务模块（Platform、Core、RHI、Renderer、Resource、Scene、Runtime、Debug）的功能代码。
  2. 不在本需求中搭建完整 GitHub Actions CI 流水线（仅保证规范与配置文件可被本地命令行和后续 CI 直接复用）。
  3. 不在本需求中编写 `Docs/Standards/GitWorkflow.md`、`Docs/Standards/ThirdPartyPolicy.md`、`Docs/Environment/BuildAndRun.md`。
  4. 不在本需求中开发文档元数据检查脚本、索引生成脚本或环境预检脚本（如 `AI/Lessons.md` L0004 所述任务）。
  5. 不格式化或修改 `ThirdParty/**` 中的第三方源码。
- **是否在 `Scope.md` 范围内**：是。本需求属于阶段 1（架构与工程基础）的工程规范建设，符合 `ProjectOverview.md` 第 7 节、`DocumentationRules.md` 第 2/3/9 节及 `EnvironmentRequirements.md` E08。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 确认后产出 `Work/Proposals/PROP-0002-CodingStandardsAndChecks.md`，就风格基线、关键规范取舍（如 C++ 异常/RTTI、宏/命名风格、检查严格度）、LLVM 固定版本与安装方式提供 2～3 个候选方案及客观对比，给出推荐方案。
3. 若维持 L 级：征得负责人同意后完成独立模型交叉评审，并将评审意见附在方案末尾。
4. 方案批准后，产出并按规范定稿 `Docs/Standards/CodingStandards.md`、`Docs/Standards/NamingConventions.md`、`.clang-format`、`.clang-tidy`、`requirements.txt` 及 `Scripts/` 下的一键检查脚本（均为明确、可执行的规则，且中英文分工与 `DocumentationRules.md` 一致）。
5. 列出并同步更新受影响的 `Docs/` 文档（如 `EnvironmentRequirements.md` E07/E08、`DocumentationRules.md` 中“待编写”引用说明等）。
6. 在已获 L2 授权后，使用脚本对现有最小 CMake 工程源码与测试代码实际运行 `clang-format` 与 `clang-tidy`，记录实际命令、工具版本与检查结果；如有格式或静态检查问题按批准规范修复并确保原有构建与 CTest 全部通过。
7. 完成独立审查与 `Work/Deliveries/` 下的交付报告，通过关卡 4（交付关卡）验收。

## 5. 约束与影响

- **技术约束**：
  - 语言与文本规范（`ProjectOverview.md` 第 6 节、`EnvironmentRequirements.md` E05）：C++20；代码标识符与公共 API 注释用英文；文档用中文；文件编码 UTF-8 无 BOM，换行符 LF，MSVC 使用 `/utf-8`；公共头文件仅限纯 ASCII（`ADR-0001` 第 5.4 节）。
  - 工具链与构建（`ADR-0001` 第 5.1/5.2/5.4 节、`EnvironmentRequirements.md` E02/E03/E08）：基准 VS 2022 17.14（MSVC 14.44），兼容 VS 2026；`Ninja Multi-Config` + `CMAKE_EXPORT_COMPILE_COMMANDS=ON`（`clang-tidy` 需约定单一构型执行）；私有编译选项 `/W4`、`/Zc:__cplusplus`、`/Zc:preprocessor` 及原生 `CMAKE_COMPILE_WARNING_AS_ERROR`；`ThirdParty/**` 豁免 `clang-format` / `clang-tidy`；动态模式避免公共 ABI 直接导出 STL 成员（不全局屏蔽 `C4251`）。
  - 架构约束（`Scope.md` 第 2 节）：避免可变的全局状态和隐式单例依赖。
  - 文档权威性（`DocumentationRules.md` 第 3/8/9 节）：目录与 Markdown 文件用 PascalCase；规范文档须保留“审批记录”表；`CodingStandards.md` 与 `NamingConventions.md` 经负责人批准后状态方可设为 `Approved`。
- **受影响的模块**：
  - 全项目后续所有 C++ 源码、头文件、单元测试与示例代码（当前仅影响已有的最小工程骨架文件）。
  - `Docs/Standards/CodingStandards.md`、`Docs/Standards/NamingConventions.md`（新建）。
  - `.clang-format`、`.clang-tidy`、`requirements.txt`（新建）。
  - `Scripts/` 下一键 `clang-format` / `clang-tidy` 检查脚本（新建）。
  - `Docs/Environment/EnvironmentRequirements.md` E07/E08、`Docs/Standards/DocumentationRules.md`（视最终批准方案联动修订引用与工具版本）。
- **性能要求**：`clang-tidy` 检查范围与规则集应避免造成过高的本地开发与 CI 耗时（尤其应避免误扫描 `ThirdParty/**`）；具体耗时与增量检查策略在方案中评估。
- **任务级别**：L（已确认）。理由：编码与命名规范及静态检查基线将约束全项目所有未来模块、公共 API 样式与开发环境工具版本（E08），属于项目级长期规范决策，按 `AI/Workflow.md` 第 3 节执行完整四道关卡与外部交叉评审。

## 6. 待澄清的问题

以下问题已在 2026-12-15 关卡 1 确认中由负责人澄清：

1. **任务级别确认**：维持 **L 级**（完整四道关卡 + 外部交叉评审）。
2. **风格与命名偏好**：
   - 大括号换行：独占一行（Allman）；
   - 缩进：4 空格；
   - 列宽：无偏好（由阶段 2 方案提出推荐）；
   - 类/结构体名等：PascalCase 无前缀；
   - 成员变量：`m_` + 小驼峰（`m_camelCase`）。
3. **C++ 异常与 RTTI 策略**：交由阶段 2 方案调研对比后提出建议。
4. **LLVM 工具安装方式与检查严格度**：优先采用 Python 包固定版本（写入 `requirements.txt`）；`clang-tidy` 严格度与规则集分层在阶段 2 方案中给出对比与推荐。
5. **便捷脚本范围**：本需求需在 `Scripts/` 下提供一键运行 `clang-format` / `clang-tidy` 的脚本。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2026-12-15
- **意见**：
  1. 维持 L 级。
  2. 大括号独占一行，缩进 4 格，列宽无偏好，类/结构体名等采用 PascalCase 无前缀，成员变量采用 `m_` + 驼峰。
  3. C++ 异常与 RTTI 策略在阶段 2 方案调研对比后提出建议。
  4. 优先采用 Python 包固定 LLVM 版本。
  5. 提供一键检查脚本。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-15 | 初版 | 根据 `AGENTS.md` 第 1 节起草 REQ-0002 需求卡，提交关卡 1 确认 |
| 2 | 2026-12-15 | 记录第 6 节澄清结论，纳入 Python 包与一键检查脚本范围，状态改为 `Confirmed` | 负责人完成关卡 1 需求确认与澄清 |

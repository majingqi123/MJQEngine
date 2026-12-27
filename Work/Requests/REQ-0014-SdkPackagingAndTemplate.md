---
ID: REQ-0014
Version: 2
Title: 1.0 SDK 打包、天空盒项目模板与配套文档
Summary: 将现有最小 CMake 导出骨架升级为可分发的 1.0 SDK 包（静态/共享双形态、ThirdPartyNotices 与配套文档）并提供开箱即用的独立天空盒项目模板，闭环 TD-0001
ReadWhen: 处理 REQ-0014 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Level: L
Related: ADR-0001, ADR-0002, ADR-0003, ADR-0004, ADR-0012, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Project/FeatureCapabilities.md, ../../Docs/Project/TechDebt.md, ../../Docs/Environment/BuildAndRun.md, ../../Docs/Standards/ThirdPartyPolicy.md
---

# REQ-0014 1.0 SDK 打包、天空盒项目模板与配套文档

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 下一步：SDK 打包、天空盒项目模板与配套文档；并且提交推送（注：`REQ-0013` 已合并提交并推送为 `f07b194`）。

## 2. 需求理解（AI 复述）

- **要解决的问题**：阶段 2（运行时核心）全部 8 个模块均已验收实现，但目前仓库仅具备最小 `CMake/PackageConfig.cmake` 导出骨架，尚无一键可分发的 1.0 SDK 包、可脱离仓库源码树独立编译运行的天空盒项目模板、以及面向外部使用者与 AI 消费的 SDK 配套文档（快速入门、API 总览与已知限制）；同时 `TechDebt.md` 中的 `TD-0001`（静态 SDK 导出依赖复核与 `ThirdPartyNotices` 汇总）尚未闭环。
- **背景**：
  - `ProjectOverview.md` 第 5 节与第 7 节定义引擎最终交付形态为 **SDK + 项目模板**（含头文件、库文件、着色器、API 文档、快速入门、示例、功能支持清单与已知限制），且阶段 3（1.0 发布）核心目标是完成 SDK 打包、项目模板与配套资料。
  - `Scope.md` 第 2 节将 **SDK（SDK 打包、天空盒项目模板）** 列为 1.0 唯一尚未实现的模块项。
  - `TechDebt.md` 中 `TD-0001` 约定在阶段 3 打包前复核静态 SDK 传递链接依赖并生成 `ThirdPartyNotices`。
- **目标**：构建可复现的 1.0 SDK 打包脚本与导出配置（支持静态与共享 DLL 双形态）、提供脱离仓库源码树即可通过 `find_package(MJQEngine REQUIRED)` 编译运行的天空盒项目模板、并配套整理兼顾人类与 AI 知识库的 Markdown 文档集（快速入门、API 导航、已知限制），闭环 `TD-0001`。

## 3. 范围

- **包含**：
  1. **1.0 SDK 打包脚本与导出完善（闭环 `TD-0001`）**：
     - 编写纯标准库 Python 一键打包脚本（如 `Scripts/PackageSdk.py`），将安装产物整理为标准目录与 `.zip` 归档（`include/`、`lib/`、`bin/`、`share/MJQEngine/Shaders/`、`lib/cmake/MJQEngine/`、`templates/SkyboxTemplate/`、`docs/`、`ThirdPartyNotices.txt`、`LICENSE`）；
     - 复核并验证 `CMake/PackageConfig.cmake` 与 `CMake/MJQEngineConfig.cmake.in` 在静态与共享双形态下的 `find_package(MJQEngine REQUIRED)` 传递依赖完整性；
     - 汇总仓库内全部已接入运行时第三方库（GLFW、Glad、stb_image、cgltf 等）的许可证与版本信息至 `ThirdPartyNotices.txt`（不含仅测试用 Catch2 或显式标注）。
  2. **独立天空盒项目模板**：
     - 新增独立项目模板目录（待第 6 节问题 3 确认路径），不依赖 MJQEngine 仓库源码树，仅通过 `CMAKE_PREFIX_PATH` / `find_package(MJQEngine REQUIRED)` 配置、编译并运行显示天空盒场景（支持 ESC 退出），含最小 `README.md`、`CMakeLists.txt` 与 `Main.cpp`。
  3. **SDK 配套文档（兼顾人类与 AI 知识库）**：
     - 快速入门（`QuickStart.md`：解压/安装、创建项目、配置构建、运行）；
     - API 总览与 `<MJQ/Engine.h>` 使用契约导航（复用已批准的 8 份模块文档，标注能力边界与错误处理约定）；
     - 已知限制与常见问题排查（含无头/最小化/资产路径/`TD-0004` 说明），与 `FeatureCapabilities.md` 保持一致。
  4. **端到端隔离验证与文档归档**：
     - 从打包 `.zip` 解压后的全新隔离目录配置、构建并运行天空盒模板项目（静态与共享 SDK）及 `Tests/ConsumerTest`；
     - 产出 `ADR-0013`（若确认为 L 级）、更新 `TechDebt.md`（闭环 `TD-0001`）、`FeatureCapabilities.md`、`AGENTS.md` 与 `Work/Deliveries/SdkPackagingAndTemplate/`。
- **不包含**：
  1. 阶段 3 后续的“AI 独立开发基础示例应用可行性验证”（`ProjectOverview.md` §8 第 5 条，将在 SDK 与文档交付后作为独立验证任务执行）。
  2. 修复 `TD-0004`（`RHI.RenderPassAndReadback` 1px 线段采样测试失败）或修改 `Source/Core`～`Source/Runtime` 公共 API/行为。
  3. Linux / macOS 打包或自动上传 GitHub Release。
  4. 引入任何新的第三方 C++ 运行时库。
- **是否在 `Scope.md` 范围内**：是。严格对应 `Scope.md` 第 2 节 1.0 `SDK` 职责与 `ProjectOverview.md` 第 5、7、8 节要求。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 完成技术方案 `Work/Proposals/PROP-0014-SdkPackagingAndTemplate.md` 审批（关卡 2）及对应 `ADR-0013` 转写（若为 L 级）。
3. `Scripts/PackageSdk.py` 可在 Windows MSVC 环境下无错误生成静态与共享双形态 SDK 目录及 `.zip` 归档，内含完整头文件、库文件、`Shaders/`、`MJQEngineConfig.cmake`、`templates/SkyboxTemplate/`、`docs/`、`ThirdPartyNotices.txt`（准确反映已接入第三方库许可证）。
4. 将生成的 `.zip` 解压至仓库外全新隔离目录后，天空盒项目模板仅通过 `CMAKE_PREFIX_PATH` + `find_package(MJQEngine REQUIRED)` 即可在静态与共享 SDK 下零错误配置、编译并运行显示天空盒场景（支持 ESC 退出）。
5. 配套文档（快速入门、API 总览、已知限制）与 8 份已批准模块文档及 `FeatureCapabilities.md` 保持一致，`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 零错误。
6. `TD-0001` 复核闭环并更新 `Docs/Project/TechDebt.md`、`Docs/Project/FeatureCapabilities.md`、`AGENTS.md` 及 `Work/Deliveries/SdkPackagingAndTemplate/`。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`（单一对外 `MJQ::Engine` 入口与 `CMakePackageConfigHelpers` 导出）、`ADR-0003`（纯标准库 Python 脚本）、`ThirdPartyPolicy.md`（第三方许可证合规汇总）及 `DocumentationRules.md`。
  - 不修改任何已验收的运行时模块（`Core`～`Runtime`）公共 API/ABI。
- **受影响的模块**：`CMake/`、`Scripts/PackageSdk.py`（新增）、`Templates/`（新增，视问题 3 确认）、`Docs/`（新增 SDK 配套文档并更新 `TechDebt.md`/`FeatureCapabilities.md`）、`Tests/`（如需补充打包验证脚本）、`AGENTS.md` 与 `Work/`。
- **性能要求**：无运行时性能要求；打包脚本应支持跳过重复编译或按指定构型（如 Debug/Release）快速打包。
- **任务级别**：**L 级（暂定）**。理由：涉及 SDK 公开分发目录结构、CMake 包导出契约、独立项目模板及 `TD-0001` 闭环，面向外部所有消费者与 AI 应用开发；按 `AI/Workflow.md` 第 3 节建议走完整四道关卡与 `ADR-0013`。

## 6. 待澄清的问题

1. **任务级别确认**：建议按 **L 级**执行（四道关卡 + 异源交叉评审 + 转写 `ADR-0013`）。是否确认？
2. **SDK 打包产物形态**：
   - **(a) 推荐**：提供 `Scripts/PackageSdk.py`（纯标准库 Python），同时支持静态与共享（DLL）双形态输出标准目录与 `.zip` 归档（支持按需选择 `Debug`/`Release`/`RelWithDebInfo`）；
   - **(b)**：仅使用 CPack 自动生成单一形态。
3. **天空盒项目模板存放路径与资产策略**：
   - **(a) 推荐**：置于仓库根目录 `Templates/SkyboxTemplate/`（并随 SDK 一并打包进 `templates/SkyboxTemplate/`），复用 SDK 内置 `share/MJQEngine/Shaders/`，保持零大体积二进制贴图（纯色天空盒 + 调试网格/坐标轴 + ESC 退出）；
   - **(b)**：附带 6 张 Cubemap 示例贴图。
4. **API 文档生成形态**：
   - **(a) 推荐**：以仓库内纯 Markdown 配套文档（`QuickStart.md`、模块 API 导航与 `<MJQ/Engine.h>` 契约摘要，直接复用已验收的 8 份模块文档，零新增 Doxygen CLI 工具依赖）为主，公共头保留完整英文 Doxygen 注释供 IDE/工具按需生成；
   - **(b)**：强制引入 Doxygen CLI 在打包期生成 HTML 文档。
5. **是否在本需求内顺带修复 `TD-0004`（`RHI.RenderPassAndReadback` 1px 线段采样测试）**：
   - **(a) 推荐**：本需求保持专注，不修改 `Source/RHI/` 与 `Tests/RHI/`，将 `TD-0004` 单独拆为 S 级小任务清理；
   - **(b)**：并入本需求一并修改。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed
- **日期**：2026-12-27
- **意见**：第 6 节 5 项待澄清问题均按推荐项确认：
  1. 确认 **L 级**（四道关卡 + 异源交叉评审 + 转写 `ADR-0013`）；
  2. 采用纯标准库 `Scripts/PackageSdk.py`，支持静态与共享（DLL）双形态输出标准目录与 `.zip` 归档；
  3. 天空盒项目模板置于仓库根目录 `Templates/SkyboxTemplate/`（并打包进 SDK `templates/SkyboxTemplate/`），复用内置着色器，零大体积二进制贴图；
  4. API 文档采用仓库内纯 Markdown 配套文档（快速入门、API 导航、已知限制），零新增 Doxygen CLI 依赖；
  5. 不修改 `Source/RHI/` 与 `Tests/RHI/`，`TD-0004` 单独拆为 S 级小任务。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-27 | 初版 | 进入阶段 3，起草 REQ-0014 需求卡并提交关卡 1 确认 |
| 2 | 2026-12-27 | 状态改为 `Confirmed`，填写第 7 节需求确认结论 | 负责人确认 5 项决策，通过关卡 1（需求关卡） |

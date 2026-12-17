---
Title: 测试策略与规范
Summary: 定义 MJQEngine 当前的 Catch2 单元测试、ConsumerTest 端到端测试、阶段 2 渲染回归规划与人工验收边界
ReadWhen: 编写或组织测试用例、排查测试策略边界或规划阶段 2 渲染测试时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: ADR-0001, ADR-0003, ../Environment/BuildAndRun.md, ../../AI/Workflow.md
---

# 测试策略与规范

> 本文档整理 MJQEngine 各阶段测试层次与执行规范。测试框架选型与导出约束以 `ADR-0001` 为权威来源，流程分类以 [Workflow.md](../../AI/Workflow.md) 第 4 节为权威来源。

## 1. 当前已落地的自动化测试（阶段 1）

1. **Catch2 单元测试（`Tests/`）**：
   - 框架为 `ThirdParty/Catch2/` 中的 `Catch2 v3`（`v3.16.1`，`ADR-0001` 第 5.3 节）。
   - **隔离约束**：仅允许 `Tests/` 目标链接 `Catch2::Catch2WithMain` 并通过 `catch_discover_tests()` 接入 CTest；`Source/` 绝对禁止包含或链接 Catch2；安装树中不得出现任何 Catch2 文件。
   - **多线程断言约定（`ADR-0001` §5.3.3）**：多线程测试中工作线程仅使用 `CHECK` 系列断言，禁止在工作线程触发 `REQUIRE`。
   - **运行方式**：通过 `CMakePresets.json` 的 6 个 test 预设执行（`test-debug`、`test-release`、`test-relwithdebinfo`、`test-shared-debug`、`test-shared-release`、`test-shared-relwithdebinfo`）。
2. **SDK 安装与消费端端到端测试（`Tests/ConsumerTest/`）**：
   - `Tests/ConsumerTest` 是独立单配置 CMake 工程，通过 `find_package(MJQEngine REQUIRED)` 链接 `MJQ::Engine`，验证公共头文件纯 ASCII（`ADR-0001` §5.4）、导出目标、Static/Shared 宏定义与安装树完整性。
   - **执行范围**：`ConsumerTest` 不在顶层 `ctest` 预设内，而在本地验证与 `.github/workflows/CI.yml` 的 `build-test` 作业中于 `cmake --install` 之后独立配置、编译并运行（详见 [BuildAndRun.md](../Environment/BuildAndRun.md)）。
3. **工程与文档自动化门禁**：
   - 代码格式/词法/静态分析由 `Scripts/CheckCode.py`（含 `--self-test`）覆盖；
   - 环境、文档与索引检查由 `Scripts/CheckEnvironment.py`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py`（均含 `--self-test`）覆盖。

## 2. 阶段 2 规划中的自动化渲染回归（E10，暂未接入）

- 按 `EnvironmentRequirements.md` E10 与 `REQ-0003` 范围界定，在 GitHub 托管 Windows CI 上接入 Mesa 软件渲染（`llvmpipe`，OpenGL 4.5）及渲染结果截图比对（`Screenshots/`）属于**阶段 2（RHI / OpenGL 后端落地后）**的独立建设任务，当前阶段暂未接入。

## 3. 人工测试边界（阶段 4 交付验收）

按 [Workflow.md](../../AI/Workflow.md) 第 4 节，以下内容由项目负责人通过人工测试覆盖（涉及视觉或交互时随交付附 `ManualTestGuide.md`）：
- 真实显卡与不同驱动版本的渲染表现；
- 最终视觉效果与交互体验；
- 长时间运行的稳定性与性能体感。

## 4. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-17 | 初版批准（REQ-0004）：明确 Catch2 单元测试、`ConsumerTest` 端到端测试、阶段 2 Mesa 渲染回归边界及人工测试范围。 |

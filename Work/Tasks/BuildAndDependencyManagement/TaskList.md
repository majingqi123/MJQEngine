---
Title: 第三方库管理与 CMake 工程组织 任务列表
Summary: REQ-0001 实施阶段的任务拆分、依赖关系、允许修改文件范围与验收标准
ReadWhen: 审批关卡 3 时；执行 REQ-0001 各项任务或中断恢复时
Status: Completed
Owner: MJQ
Created: 2026-12-14
Updated: 2026-12-14
Related: REQ-0001, PROP-0001, ADR-0001
---

# 第三方库管理与 CMake 工程组织 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 获取并精简入库 Catch2 v3.16.1 | 关卡 3 授权 | Done |
| T02 | 编写 CMake 工程模块、根目录构建脚本与 Preset | T01 | Done |
| T03 | 创建最小引擎验证目标、资源占位与最小示例 | T02 | Done |
| T04 | 编写并执行自动化单元测试与独立安装使用方测试 | T01, T02, T03 | Done |
| T05 | 更新环境文档、记录经验并完成独立审查与交付报告 | T04 | Done |

## 任务详情

### T01 获取并精简入库 Catch2 v3.16.1

- **输入**：`ADR-0001` 第 5.1/5.3 节、`PROP-0001-ThirdParty-Catch2.md`
- **输出**：
  - `ThirdParty/Catch2/`（先用上游 `CMakeLists.txt` 试配置确认所需路径后，精简保留 `src/`、`CMake/`、`extras/`、`CMakeLists.txt`、`LICENSE.txt`）
  - `ThirdParty/Catch2/Upstream.md`（含上游 URL、Tag `v3.16.1`、Commit 哈希、官方归档 SHA-256、裁剪清单与实际入库体积）
  - 更新 `.gitattributes`（仅追加 `ThirdParty/** linguist-vendored`）
- **允许修改的文件**：`ThirdParty/Catch2/**`、`.gitattributes`
- **验收标准**：
  1. 精简后 `ThirdParty/Catch2` 可独立被 CMake 配置通过，不缺少 `extras/Catch.cmake` 等构建文件；
  2. 不包含预编译二进制、上游 `tests/`、`docs/` 或超阈值（15 MB）体积；
  3. `.gitattributes` 原有 `* text=auto eol=lf` 等规则完整保留。
- **备注**：执行中如实记录 SHA-256 与裁剪前后体积。已完成：归档 SHA-256 `7509086E230246C393E82A4065B0C2B3B934C3F9E0572B7AB4927A74CF50EFC0`，未裁剪 `9,125,803` 字节，裁剪后 `2,314,025` 字节（313 文件），试配置通过。

### T02 编写 CMake 工程模块、根目录构建脚本与 Preset

- **输入**：`ADR-0001` 第 5.2/5.4 节、T01
- **输出**：
  - `CMakeLists.txt`
  - `CMakePresets.json`
  - `CMake/CompilerOptions.cmake`、`CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in`
- **允许修改的文件**：`CMakeLists.txt`、`CMakePresets.json`、`CMake/**`
- **验收标准**：
  1. 严格满足 `ADR-0001`：使用 `Ninja Multi-Config`（`Debug`/`Release`/`RelWithDebInfo`）、短路径 `out/b/${presetName}`、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`、`MJQ_REQUIRED_WINDOWS_SDK` 两层校验；
  2. 落实 `MJQ_BUILD_SHARED`、`MJQ_BUILD_TESTS`、`MJQ_BUILD_EXAMPLES`、`MJQ_EXTERNAL_APP_DIR`、`PROJECT_IS_TOP_LEVEL`、`CMAKE_COMPILE_WARNING_AS_ERROR`、`CMAKE_DEBUG_POSTFIX=d`、`CMAKE_MSVC_RUNTIME_LIBRARY`；
  3. 仅在顶层对 MSVC 前端全局施加 `/utf-8`，`MJQBuildOptions` 以 `$<BUILD_INTERFACE:...>` 私有链接，第三方通过 `block()` 强制静态且 `add_subdirectory(... SYSTEM)` 接入。
- **备注**：须保证纯 LF 换行与 UTF-8 无 BOM。

### T03 创建最小引擎验证目标、资源占位与最小示例

- **输入**：`ADR-0001` 第 5.4 节、T02
- **输出**：
  - `Source/CMakeLists.txt`、`Source/Core/Include/MJQ/Core/EngineInfo.hpp`（纯 ASCII）、`Source/Core/Src/EngineInfo.cpp`
  - `Assets/.gitkeep`、`Shaders/.gitkeep`、`Scripts/.gitkeep`
  - `Examples/CMakeLists.txt`、`Examples/MinimalApp/Main.cpp`
- **允许修改的文件**：`Source/**`、`Assets/**`、`Shaders/**`、`Scripts/**`、`Examples/**`
- **验收标准**：
  1. 目标设置 `EXPORT_NAME` 与 `MJQ::` 同名 `ALIAS`，且暴露 `MJQ::Engine`；
  2. 静态模式与单聚合 DLL 模式（`GenerateExportHeader` + `STATIC_DEFINE`）均可在零警告下编译链接通过；
  3. `Examples/MinimalApp` 仅通过公开头文件链接 `MJQ::Engine` 可正常运行输出基础构建信息，不越界实现 Core 业务功能。
- **备注**：注意遵守 `GenerateExportHeader` 与 `C4251` ABI 约束。

### T04 编写并执行自动化单元测试与独立安装使用方测试

- **输入**：T01、T02、T03、`TestPlan.md`
- **输出**：
  - `Tests/CMakeLists.txt`、`Tests/SmokeTests.cpp`
  - `Tests/ConsumerTest/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp`
  - 实际构建、测试与安装验证日志证据
- **允许修改的文件**：`Tests/**`（及临时调试目录验证后清理）
- **验收标准**：
  1. `MJQ_BUILD_SHARED=OFF` 与 `ON`、`Debug`/`Release`/`RelWithDebInfo` 全量构建零警告通过；
  2. `ctest` 发现并全部通过 Catch2 用例；
  3. `cmake --install` 产物含 `d` 后缀与导出的 `MJQEngineConfig.cmake`，安装树无 Catch2 文件，且 `Tests/ConsumerTest/` 在独立构建目录通过 `find_package(MJQEngine REQUIRED)` 编译运行通过；
  4. `MJQ_EXTERNAL_APP_DIR` 挂载临时项目验证通过并清理；断网/离线清理构建目录后重配编译测试全通过；
  5. 在满足 E02 的 VS IDE 环境实测打开文件夹、切换构型、F5 与测试发现。
- **备注**：如当前机器缺少 VS 2022 17.14，此任务在环境就绪前标为 `Blocked` 并及时汇报。

### T05 更新环境文档、记录经验并完成独立审查与交付报告

- **输入**：T01–T04、`TestPlan.md`
- **输出**：
  - 按文档影响评估更新 `Docs/Environment/EnvironmentRequirements.md`、`AGENTS.md`、`AI/Lessons.md`
  - 独立上下文的审查者审查记录
  - `Work/Deliveries/BuildAndDependencyManagement/DevelopmentReport.md`、`AutomatedTestReport.md`
- **允许修改的文件**：`Docs/Environment/EnvironmentRequirements.md`、`AGENTS.md`、`AI/Lessons.md`、`Work/Deliveries/BuildAndDependencyManagement/**`、`Work/Tasks/BuildAndDependencyManagement/**`
- **验收标准**：
  1. 独立审查结论为“通过”；
  2. 所有测试报告仅陈述实际运行并观察到的结果；
  3. 文档影响评估完整落地，`AI/Lessons.md` 真实沉淀本次阶段 0 试运行发现的流程经验。
- **备注**：未征得负责人明确同意前不得执行 `git commit` 或 `git push`。

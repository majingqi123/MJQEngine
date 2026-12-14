---
Title: 第三方库管理与 CMake 工程组织 实施计划
Summary: 按 ADR-0001 搭建最小 CMake 工程骨架、接入精简 Catch2 v3、完成双模式构建与安装使用方测试并收口阶段 0 试运行交付
ReadWhen: 审批关卡 3 授权时；实施 REQ-0001 时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-14
Updated: 2026-12-14
Related: REQ-0001, PROP-0001, ADR-0001
---

# 第三方库管理与 CMake 工程组织 实施计划

## 1. 依据

- **需求**：REQ-0001（版本 2，`Confirmed`）
- **方案与决策**：PROP-0001（版本 4，`Approved`）、ADR-0001（`Approved`）
- **授权**：待关卡 3 确认授予 **L2 开发权限**；允许修改的范围见第 3 节。

## 2. 实施步骤

按顺序列出主要步骤，具体拆分、依赖与验收条件见 [TaskList.md](TaskList.md)：

1. **获取并精简入库 Catch2 v3.16.1（T01）**：联网下载官方 Tag `v3.16.1`，先用上游原始 `CMakeLists.txt` 试配置确认全部引用目录后，裁剪保留核心源码与 `extras/` 存入 `ThirdParty/Catch2/`，填写 `Upstream.md`（归档 SHA-256、裁剪清单、实测体积），并更新 `.gitattributes`；
2. **编写 CMake 构建系统与预设（T02）**：实现根 `CMakeLists.txt`、`CMakePresets.json`（`Ninja Multi-Config`）及 `CMake/` 公共模块，落实编译选项隔离、双模式链接、ABI/导出约定、Windows SDK 校验与 `MJQ_EXTERNAL_APP_DIR` 入口；
3. **建立最小引擎验证目标、资源占位与最小示例（T03）**：创建 `Source/` 最小占位符号（`EngineInfo`）、`Assets/`/`Shaders/` 占位及 `Examples/MinimalApp/`，验证静态与单聚合 DLL 编译及示例运行；
4. **编写并执行全量自动化测试（T04）**：完成 Catch2 单元测试、多构型与双模式编译测试、安装后独立使用方 `find_package(MJQEngine)` 端到端测试、外部挂载 `MJQ_EXTERNAL_APP_DIR` 实测（测后清理临时目录）与断网/离线重配测试；
5. **文档影响评估、独立审查与交付收口（T05）**：按需更新 `EnvironmentRequirements.md` 与 `AGENTS.md`，将阶段 0 试运行经验记入 `AI/Lessons.md`，经独立上下文的审查者（Reviewer）审查并产出 `Work/Deliveries/BuildAndDependencyManagement/` 交付报告，提交关卡 4 验收。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `ThirdParty/Catch2/**` | Catch2 v3.16.1 精简源码、`LICENSE.txt` 与 `Upstream.md` |
| 新增 | `CMakeLists.txt`、`CMakePresets.json` | 根 CMake 工程与 `Ninja Multi-Config` 预设 |
| 新增 | `CMake/CompilerOptions.cmake`、`CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in` | 公共编译选项、第三方依赖隔离与 SDK 导出模块 |
| 新增 | `Source/CMakeLists.txt`、`Source/Core/Include/MJQ/Core/EngineInfo.hpp`、`Source/Core/Src/EngineInfo.cpp` | 最小构建验证目标与占位查询接口（不含业务功能） |
| 新增 | `Assets/.gitkeep`、`Shaders/.gitkeep`、`Scripts/.gitkeep` | 顶层资源、着色器与脚本预留目录占位 |
| 新增 | `Examples/CMakeLists.txt`、`Examples/MinimalApp/Main.cpp` | 最小控制台运行调试入口示例 |
| 新增 | `Tests/CMakeLists.txt`、`Tests/SmokeTests.cpp`、`Tests/ConsumerTest/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp` | Catch2 单元测试与安装后独立使用方测试 |
| 新增 | `Work/Deliveries/BuildAndDependencyManagement/**` | 交付报告与自动化测试报告 |
| 修改 | `.gitattributes` | 追加 `ThirdParty/** linguist-vendored`，保留现有规则 |
| 修改 | `Docs/Environment/EnvironmentRequirements.md` | 同步由 REQ-0001 决定的第 2 节状态及环境口径（按评估结果） |
| 修改 | `AI/Lessons.md` | 记录阶段 0 试运行过程中发现的流程与工具经验 |
| 修改 | `AGENTS.md` | 任务进度与验收后同步更新第 1 节“当前任务”及第 6 节（如适用） |
| 修改 | `Work/Tasks/BuildAndDependencyManagement/**` | 实施期间同步更新 `TaskList.md` 等状态 |

不在此表中的文件不得修改；确需修改时，先停下来说明原因。

## 4. 接口变化

仅在 `Source/Core/Include/MJQ/Core/EngineInfo.hpp` 中建立用于验证静态库/动态库导出宏、C++20 与纯 ASCII 公共头的最小构建信息查询接口（如版本与构建模式查询），属于最小骨架验证占位，不构成正式 `Core` 模块设计（正式 `Core` API 将在后续模块 ADR 中定义）。

## 5. 测试

采用多维度自动化验证（详见 [TestPlan.md](TestPlan.md)）：
- 静态与单聚合 DLL 双模式、`Debug`/`Release`/`RelWithDebInfo` 全构型零警告编译（`CMAKE_COMPILE_WARNING_AS_ERROR=ON`）；
- `ctest` 执行 Catch2 发现与用例通过；
- `cmake --install` 产物核查（确认 `DEBUG_POSTFIX=d`、无 Catch2 文件）与独立目录 `Tests/ConsumerTest/` `find_package(MJQEngine)` 编译运行；
- 临时外部项目挂载 `MJQ_EXTERNAL_APP_DIR` 验证与完全离线重配构建验证；
- VS 2022 17.14（或具备条件的目标机器）打开文件夹、构型切换、F5 调试与测试发现实测。

## 6. 风险与回退

1. **当前操作机本地编译器环境缺口**：前期检查本机仅发现 VS 2019 Enterprise（`C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise`），未检测到符合 `EnvironmentRequirements.md` E02 基准的 VS 2022 17.14 或 VS 2026。实施 T02～T04 的实际构建与测试前，须先在满足 E02 的本地或目标机器上执行，不得为迁就 VS 2019 降低工程基线。
2. **VS IDE 下 `Ninja Multi-Config` 体验风险**：如实测发现 VS 2022 17.14 下构型切换或 Catch2 测试发现存在阻塞问题，按 `ADR-0001` 第 6 节预案停下来汇报并切换至单配置 `Ninja`（G2）。

## 7. 文档影响预估

- **必然更新**：`Docs/Environment/EnvironmentRequirements.md`（第 2 节“由 REQ-0001 调研决定的事项”已通过 `ADR-0001` 决定，须同步更新状态并指向 `ADR-0001`）、`AI/Lessons.md`（记录阶段 0 试运行经验）、`AGENTS.md`（同步第 1 节“当前任务”状态，待全部验收后决定是否补充第 6 节基础构建命令）。
- **暂不新增**：`Docs/Environment/BuildAndRun.md` 计划在阶段 1 完整工程与环境检查脚本就绪时建立，届时在交付报告中做最终文档影响评估。

---
Title: 第三方库管理与 CMake 工程组织 测试计划
Summary: 定义 REQ-0001 最小 CMake 工程与依赖管理验证的自动化测试用例、安装使用方验证与环境要求
ReadWhen: 编写或执行 REQ-0001 的测试与验收时
Status: Completed
Owner: MJQ
Created: 2026-12-14
Updated: 2026-12-14
Related: REQ-0001, PROP-0001, ADR-0001
---

# 第三方库管理与 CMake 工程组织 测试计划

## 1. 测试范围

对应 `REQ-0001`（版本 2）第 4 节验收标准第 5 条及 `PROP-0001` 第 7 节验证清单，覆盖配置、双模式构建、Catch2 单元测试、安装导出、独立使用方消费、外部项目挂载、离线构建以及 VS IDE 集成。

## 2. 自动化测试（AI 独立完成）

| 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| `AT-01` 多构型静态构建 | 集成 | `MJQ_BUILD_SHARED=OFF` 下以 `Ninja Multi-Config` 配置并编译 `Debug`、`Release`、`RelWithDebInfo`，开启 `CMAKE_COMPILE_WARNING_AS_ERROR=ON` | 验收 5（零警告） |
| `AT-02` 多构型单聚合 DLL 构建 | 集成 | `MJQ_BUILD_SHARED=ON` 下编译 `Debug`/`Release`，验证生成单一 `MJQEngine.dll`（含 `d` 后缀）至 `bin/$<CONFIG>` 且零警告 | 验收 5（双模式） |
| `AT-03` Catch2 单元测试与 CTest 发现 | 单元 | 运行 `Tests/SmokeTests.cpp`（含 C++20 特性、UTF-8、`EngineInfo` 公开 API 调用），验证 `catch_discover_tests()` 与 `ctest` 全通过 | 验收 5 |
| `AT-04` 安装产物与纯净度检查 | 集成 | 执行 `cmake --install`（Debug+Release 同一前缀），检查 `MJQEngineConfig.cmake`、`MJQEngineTargets.cmake`、`d` 后缀及**安装目录不含任何 Catch2 文件** | 验收 5 |
| `AT-05` 独立使用方 `find_package` 测试 | 集成 | 在独立目录以 `Tests/ConsumerTest/` 执行外部配置，分别链接静态版和 DLL 版安装结果并成功运行 | 验收 5（API 隔离兜底） |
| `AT-06` `MJQ_EXTERNAL_APP_DIR` 挂载调试 | 集成 | 通过临时外部工程路径配置 `MJQ_EXTERNAL_APP_DIR`，验证联合编译出可执行文件并运行通过（测后清理临时目录） | 方案调试入口 |
| `AT-07` 离线清洁重构与 SDK 校验钩子 | 集成 | 清空 `out/b/` 在断网/无网络前提下完成配置、编译、测试；测试传入与当前不匹配的 `MJQ_REQUIRED_WINDOWS_SDK` 时能准确报错拦截 | 验收 5 + 离线约束 |

## 3. 自动化辅助测试（AI 执行并分析）

无（本需求不涉及图形渲染输出，无需截图比对）。

## 4. 人工测试（负责人）

1. 在本地 **VS 2022 17.14**（或 **VS 2026**）中以“打开本地文件夹”打开仓库，确认 `CMakePresets.json` 自动识别并配置通过；
2. 在 IDE 中切换 `Debug` / `Release` / `RelWithDebInfo`，选择 `Examples/MinimalApp` 按 F5 启动并单步步入 `Source/Core/Src/EngineInfo.cpp`；
3. 在 IDE 测试资源管理器确认可见 Catch2 用例并运行通过；
4. （可选）通过 `CMakeUserPresets.json` 指向本地一个外部测试项目验证 `MJQ_EXTERNAL_APP_DIR` 实际开发体验。

## 5. 性能测试

记录并观察干净配置时间、首次编译时间与增量修改 `EngineInfo.cpp` 后的重编时间作为基线参考（无硬性耗时阈值要求）。

## 6. 测试环境

- **标准要求**：符合 `Docs/Environment/EnvironmentRequirements.md` E01–E05（Windows 10/11 x64、**Visual Studio 2022 17.14 / MSVC 14.44 为基准并兼容 VS 2026**、含“适用于 Windows 的 C++ CMake 工具”、CMake ≥ 3.27）。
- **当前状态提示**：此前在本机探测到 `cmake 3.27.4`、`git 2.55.0`、`python 3.14.10`，但 Visual Studio 仅检测到 `2019 Enterprise`（未检测到 VS 2022 17.14 / VS 2026）。执行本测试计划前须确认目标构建机器已具备 VS 2022 17.14（或 VS 2026）。

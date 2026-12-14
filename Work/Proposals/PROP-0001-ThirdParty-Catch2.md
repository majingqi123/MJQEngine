---
Title: Catch2 第三方库评估
Summary: 评估引入 Catch2 v3 作为 MJQEngine C++20 单元测试框架的可行性、许可证、维护状况、替代品逐项对比与集成方案
ReadWhen: 审批 PROP-0001 引入 Catch2 时；后续升级或替换单元测试框架时
Status: Final
Owner: MJQ
Created: 2026-12-11
Updated: 2026-12-14
Related: PROP-0001
---

# Catch2 第三方库评估

> 本评估作为 [PROP-0001](PROP-0001-BuildAndDependencyManagement.md) 的附件，随方案一起审批；存放于 `Work/Proposals/PROP-0001-ThirdParty-Catch2.md`。

## 1. 用途

为 MJQEngine 提供统一的 C++20 自动化单元测试框架，用于后续 `Core`、`Platform`、`RHI`、`Renderer`、`Resource`、`Scene` 等模块的单元测试与基础微基准测试，并集成到 CMake/CTest 流水线。

**为什么不自研**：现代 C++ 单元测试框架涉及测试自动注册、异常与断言捕获、表达式分解打印、浮点误差近似比较、数据驱动生成器（`GENERATE`）、分层夹具（`SECTION`）以及 CTest 自动发现脚本（`catch_discover_tests`）等大量基础设施；自研不仅重复造轮子，而且难以获得可靠、易维护且符合 AI 与开发者直觉的测试表达力，违背 `ProjectOverview.md`“鼓励使用成熟开源库”的原则。

## 2. 基本信息

| 项目 | 内容 |
|---|---|
| 名称与仓库地址 | Catch2（`https://github.com/catchorg/Catch2`） |
| 建议版本 | `v3.16.1`（发布于 2026-10-08，Catch2 v3 系列当前最新稳定版；来源等级 A） |
| 许可证 | Boost Software License 1.0（`BSL-1.0`） |
| 语言与标准 | 最低要求 C++14，完整支持 C++17 与 C++20（含 Concepts / `STATIC_REQUIRE` 等特性） |
| 体积 | 完整仓库浅克隆约 10～20 MB（未含历史，属 B/C 级参考估算，阶段 3 实际裁剪入库后在 `Upstream.md` 实测记录准确体积）；精简入库时将剔除 `docs/`、`tests/`、`examples/`，仅保留构建核心目录与 `extras/` |
| 依赖 | 无外部强制第三方依赖（仅依赖标准 C++ 库与 CMake） |
| 维护状况 | 非常活跃（2025-02 发布 v3.8.0，2026-10-08 发布 v3.16.1），是 C++ 图形/游戏/工具链项目主流测试框架之一 |
| 平台支持 | 跨平台（Windows MSVC / Clang-CL、Linux GCC / Clang、macOS） |

## 3. 许可证检查

- **是否允许以 SDK 形式分发**：是（`BSL-1.0` 允许商用、闭源或开源分发；且 Catch2 本身仅作为测试依赖链接至 `Tests/` 可执行目标，**不会打包进引擎 SDK 产物**，阶段 3 安装测试将检查安装目录不含任何 Catch2 文件）。
- **分发时的义务**：分发源码形式时须保留版权声明与 `LICENSE.txt`；`BSL-1.0` 明确免除纯二进制分发时附加许可证文本的义务。在 `ThirdParty/Catch2/` 归档源码中将完整保留 `LICENSE.txt`。
- **是否为 GPL 类许可证**：否（完全无传染性）。

## 4. 替代品逐项对比

版本与发布日期核实自各项目官方 GitHub Release（A 级）；编译耗时与体量对比除官方架构说明（Catch2 v3 拆分编译 vs doctest 单头文件，A 级）外，相对耗时定性判断依据社区评测汇总（C 级，尚未在本机实测对比）：

| 对比维度 | Catch2 v3（`v3.16.1`，2026-10-08） | doctest（`v2.5.3`，v2.5.0 于 2026-03-27 发布） | GoogleTest（`v1.18.0`，2025-08-10） |
|---|---|---|---|
| **许可证** | `BSL-1.0` | `MIT` | `BSD-3-Clause`（含姓名不得用于背书条款） |
| **源码体量与集成** | 多文件静态库（含 `extras/Catch.cmake`）；源码大于 doctest | 单头文件极简（`doctest.h` + `CMake/`）；体量最小 | 多文件静态库（含 `gmock`）；体量最大 |
| **编译性能（架构评估，C 级）** | 首次静态库编译慢于 doctest；增量编译单个测试文件快（v3 已解决 v2 痛点） | 首次与增量编译均为三者最快 | 宏与模板展开重，头文件开销大，编译相对最慢 |
| **CMake 自动入口与 CTest** | `Catch2::Catch2WithMain` + `catch_discover_tests()` | `doctest::doctest_with_main` + `doctest_discover_tests()` | `GTest::gtest_main` + `gtest_discover_tests()` |
| **子用例与模板测试** | `SECTION`、`BDD`、`TEMPLATE_TEST_CASE` | `SUBCASE`、`TEST_CASE_TEMPLATE` | `TEST_F` 夹具、`TYPED_TEST` |
| **浮点近似比较** | 丰富浮点匹配器（`WithinRel` / `WithinAbs` / `WithinULP`） | `doctest::Approx` | `EXPECT_NEAR` / `EXPECT_FLOAT_EQ` |
| **参数化生成器（`GENERATE`）** | **原生支持** | **不支持** | `TEST_P` + `INSTANTIATE_TEST_SUITE_P`（写法较繁琐） |
| **内置微基准测试** | **原生支持**（`BENCHMARK`） | **不支持** | **不支持**（需另接 Google Benchmark） |
| **多线程断言安全** | `CHECK` 系列与 `INFO`/`CAPTURE` 线程安全；`REQUIRE` 在子线程抛异常会中止进程；`SECTION`/生成器须在主线程 | 所有断言与日志宏均线程安全；子线程避免 `REQUIRE`；`SUBCASE` 须在主线程 | 支持多线程断言（依赖平台配置与特定构建选项） |
| **死亡测试（Death Test）** | **不支持原生进程级**（需自研断言模块回调钩子测试） | **不支持原生进程级**（需自研断言模块回调钩子测试） | **原生支持**（`EXPECT_DEATH`） |
| **Mock 打桩框架** | 无（RHI/接口验证建议优先设计可测纯数据/状态机或 Fake 实现，而非重度 Mock） | 无 | **内置 GoogleMock** |

**对比结论与选型说明**：
- `doctest` 在体积与绝对编译速度上占优，且同样具备 `SUBCASE`、`Approx` 与 `doctest::doctest_with_main`；其真实短板仅在于缺乏 `GENERATE` 数据生成器、丰富区间/浮点匹配器体系与内置微基准测试。
- 面向 3D 引擎测试，数学/颜色/矩阵/资源边界与格式组合测试大量需要 `GENERATE` 与精准浮点误差匹配器（如 ULP 与相对误差），且在未来多线程渲染与断言模块测试中：多线程场景统一约定在工作线程只用 `CHECK`（严禁子线程 `REQUIRE`），而 `Core` 断言触发测试后续由 `Core` 模块设计自定义断言失败回调钩子（不依赖高开销的跨进程 Death Test），RHI 则结合纯状态验证与软件后端（如 Mesa `llvmpipe`）真实执行验证，因此对 `GoogleMock` 依赖极低。综合权衡下推荐引入 **Catch2 v3**（若负责人更看重极致仓库轻量与首编速度，`doctest` 亦是完全可行的替代选项）。

## 5. 集成方式

- **获取和构建方式**：
  - 引入时从官方 GitHub Tag `v3.16.1` 获取源码，先用上游 `CMakeLists.txt` 试配置确认所需全部路径后，裁剪保留核心构建文件（含 `src/`、`CMake/`、`extras/`、`CMakeLists.txt`、`LICENSE.txt`）并随主仓库存入 `ThirdParty/Catch2/`；同时编写 `ThirdParty/Catch2/Upstream.md`（记录官方归档 SHA-256 与裁剪清单）。
  - 根工程在 `CMake/Dependencies.cmake` 中使用 `block(SCOPE_FOR VARIABLES)` 显式固定 `BUILD_SHARED_LIBS=OFF`（**Catch2 官方明确不支持在 Windows 下作为 DLL 编译，缺少导出注解**），设置 `CATCH_INSTALL_DOCS=OFF`、`CATCH_INSTALL_EXTRAS=OFF` 与 `if(NOT TARGET Catch2::Catch2WithMain)` 保护后，调用 `add_subdirectory(ThirdParty/Catch2 SYSTEM)` 接入。
  - 在 `Tests/CMakeLists.txt` 中追加 `list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/ThirdParty/Catch2/extras")`（或从 `Catch2_SOURCE_DIR/extras` 追加），链接 `Catch2::Catch2WithMain` 并调用 `include(Catch)` 与 `catch_discover_tests(<target>)` 自动注册 CTest。
- **封装模块与公共头文件暴露**：
  - Catch2 **仅允许在 `Tests/` 目录下的测试目标中链接与包含**；
  - 引擎本体目标（`Source/` 下的所有运行时库）**绝对禁止**链接或包含 Catch2，确保绝不暴露到引擎公共头文件或 SDK 安装树中。

## 6. 风险

1. **第三方源码体积与漏裁剪风险**：曾误漏 `extras/` 会导致 `catch_discover_tests()` 失效；应对措施是入库前先跑通上游试配置并核验 `Catch.cmake` 可用性，剔除非必要目录（`docs/`、`tests/`、`examples/`）并记录在 `Upstream.md`。
2. **严格编译选项警告风险**：引擎内部警告选项仅挂载于私有目标 `MJQBuildOptions`，不会作用于 Catch2 自身 `.cpp` 编译；`add_subdirectory(... SYSTEM)` 负责将 Catch2 头文件标记为系统头文件（`/external:I`），避免测试文件包含 Catch2 头文件时触发 `/W4` 警告。对于 Catch2 宏展开在测试源码自身引发的偶发警告，仅允许在测试目标上按具体警告编号局部抑制，不得关闭全局 `/W4`。
3. **共享库开关与多线程测试约束**：不得以全局 `BUILD_SHARED_LIBS=ON` 影响 Catch2（已通过 `block()` 隔离）；后续在多线程渲染/任务系统测试中须遵循“工作线程仅使用 `CHECK` 断言，不在工作线程触发 `REQUIRE`”的规则。

## 7. 结论

**推荐引入 Catch2（`v3.16.1`，`BSL-1.0`）** 作为 MJQEngine 的单元测试框架。其许可证安全、无外部依赖、原生支持 C++20、与 CTest 无缝集成，并在参数化测试（`GENERATE`）、浮点误差匹配器和内置基准测试上契合 3D 引擎测试需求；Catch2 v3 静态库模型避免了旧版单头文件的增量编译瓶颈，且通过 `extras/` 保留与 `block()` 静态隔离可规避所有已识别的集成风险。

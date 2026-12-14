---
ID: ADR-0001
Title: 第三方库管理与 CMake 工程组织
Summary: 确定采用仓库内 ThirdParty 归档（默认源码、经评估允许特定库用官方预编译包）、Ninja Multi-Config、Catch2 v3 及统一 CMake 工程与 SDK 导出规范
ReadWhen: 引入或升级任何第三方库时；修改 CMake 构建、预设、目录结构、编译选项或 SDK 导出逻辑时
Status: Approved
Owner: MJQ
Created: 2026-12-14
Updated: 2026-12-14
Related: PROP-0001, REQ-0001
Supersedes:
SupersededBy:
---

# ADR-0001 第三方库管理与 CMake 工程组织

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 是从零开发的通用实时 3D 引擎运行时（C++20 + CMake，Windows 优先、架构保留跨平台能力，无编辑器，最终以 SDK + 天空盒项目模板交付）。在正式编写引擎代码前，`Docs/Environment/EnvironmentRequirements.md` 第 2 节与 `Docs/Standards/DocumentationRules.md` 第 2 节将第三方库管理方式、CMake 生成器与预设组织、测试框架及引擎源码/示例/测试目录结构留待本决策确定。

负责人同时明确要求：第三方库仅在引入时需要联网，日常开发在配置好本地环境后必须支持完全离线，将依赖引入工程内部管理；且无 GUI 运行时引擎需支持在 CMake 中直接引用调试入口项目联合调试引擎底层源码。

## 2. 要解决的问题

1. 确定支持日常离线开发的仓库内第三方依赖管理机制（源码与预编译特例规则、菱形依赖处理、版本溯源与 CI 缓存）。
2. 确定兼顾 VS 2022 17.14、VS 2026、Linux 扩展与 `clang-tidy`（`compile_commands.json`）的 CMake 生成器、`CMakePresets.json` 及 Windows SDK 校验机制。
3. 确定 C++20 单元测试框架。
4. 确定顶层源码/资源/测试/示例目录结构、目标命名与聚合方式、静态库/单聚合 DLL 切换及 SDK 导出规范、工程级编译选项，以及运行时调试入口机制。

## 3. 候选方案

方案对比采用正交维度拆解，详细论证与来源见 [PROP-0001](../../Work/Proposals/PROP-0001-BuildAndDependencyManagement.md) 及附件 [PROP-0001-ThirdParty-Catch2.md](../../Work/Proposals/PROP-0001-ThirdParty-Catch2.md)：

- **第三方库管理**：D1 仓库内 `ThirdParty/` 精简归档（默认源码，经评估允许特定库用官方预编译包）；D2 Git Submodule；D3 `vcpkg` Manifest + 离线资产/二进制缓存。
- **CMake 生成器**：G1 `Ninja Multi-Config`；G2 单配置 `Ninja`；G3 `Visual Studio 17 2022`（MSBuild）。
- **单元测试框架**：T1 `Catch2 v3`（`v3.16.1`，`BSL-1.0`）；T2 `doctest`（`v2.5.3`，`MIT`）；T3 `GoogleTest`（`v1.18.0`，`BSD-3-Clause`）。

## 4. 方案对比

| 决策维度 | 胜出选择（性能 / 开发成本 / 维护成本综合结论） | 否决选项的主要原因 |
|---|---|---|
| **依赖管理** | **D1**：单次 `git clone` 即完全离线，零外挂包管理器，本地补丁直接可追溯；CI 借助 `sccache` + `/Z7` 缓解重复编译 | D2 换机/切分支易漏同步且难打本地补丁；D3 须每台机器安装维护 `vcpkg` 并同步仓库外离线缓存 |
| **生成器与预设** | **G1**：复用 VS C++ CMake 工具自带 Ninja，同时兼容 VS 2022/2026 与 Linux，支持 `compile_commands.json` 与单目录多构型快速切换 | G2 预设数量倍增且多份第三方编译缓存；G3 不兼容仅装 VS 2026 的机器、不支持 `compile_commands.json` 且不可跨平台 |
| **测试框架** | **T1**：`Catch2 v3` 编译型静态库避免旧版单文件增量瓶颈，原生 `GENERATE` 参数化、浮点匹配器与 `BENCHMARK` 契合 3D 引擎测试 | `doctest` 虽体积更小、编得更快但缺生成器/匹配器/基准测试；`GoogleTest` 头文件/宏偏重且含 BSD-3 背书条款 |

## 5. 决策

- **采用**：**D1（默认源码入库、经评估允许特定库用官方预编译包）+ G1（`Ninja Multi-Config`）+ T1（`Catch2 v3`）+ 统一工程/导出/编译/调试入口规范**。

### 5.1 第三方库管理规则（D1）
1. **默认源码 + 特例预编译**：常规 C++ 开源库默认以源码放入 `ThirdParty/<Lib>/` 随引擎构型与 `/MD[d]` 编译；仅对纯 C ABI 或体量极大且官方提供完整 `Debug` + `Release` 预编译包的特定库，经该库 `ThirdPartyEvaluation` 专项批准后方可以 `IMPORTED` 目标接入 `.lib`/`.dll`（并负责 `.dll` 自动部署至 `bin/$<CONFIG>`）。系统级 SDK（`Windows SDK`、`Vulkan SDK`、`DX12`）不进仓库，仍由本机安装 + `find_package` 接入。
2. **试配置裁剪与双提交补丁**：引入源码库前先列出传递依赖树，用上游原始 `CMakeLists.txt` 试配置确认全部必需目录（例如 Catch2 须包含 `extras/`）后再裁剪；先原样提交精简源码，再单独提交本地补丁并保存至 `ThirdParty/<Lib>/Patches/*.patch`；每个库附 `Upstream.md` 记录上游 URL、Tag、Commit、官方归档 SHA-256、裁剪清单（或预编译构型清单）。`.gitattributes` 中为 `ThirdParty/**` 设置 `linguist-vendored`。
3. **体积门槛与检查豁免**：单库入库 > 15 MB 或 `ThirdParty/` 总量 > 80 MB 时触发重新评估。`ThirdParty/**` 豁免项目 PascalCase 命名、文档元数据及 `clang-format` / `clang-tidy` 检查。
4. **菱形依赖与老库兼容**：关闭上游内置捆绑依赖并路由到 `ThirdParty/` 唯一一份；利用 `CMAKE_FIND_PACKAGE_REDIRECTS_DIR` 满足上游 `find_package`；引入前检查 `if(NOT TARGET ...)`；对 `cmake_minimum_required(< 3.5)` 的旧库打补丁或设置 `CMAKE_POLICY_VERSION_MINIMUM`。
5. **CI 缓存**：GitHub Actions 固定 `runs-on: windows-2022` 并通过 `vcvarsall.bat` 初始化环境；使用 `sccache` + `actions/cache` 与 CMake `CMP0141` / `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded`（`/Z7`）加速第三方库编译复用。

### 5.2 生成器、预设与 Windows SDK 规则（G1）
1. 主预设使用 `Ninja Multi-Config`，支持 `Debug`、`Release`、`RelWithDebInfo`，构建目录使用短路径 `${sourceDir}/out/b/${presetName}`；开启 `CMAKE_EXPORT_COMPILE_COMMANDS=ON`（静态分析约定指定单一构型执行）。
2. **Windows SDK 两层机制**：命令行与 CI 通过 `vcvarsall.bat x64 <sdk_ver> -vcvars_ver=14.44`（未锁定时省略 `<sdk_ver>`）选定 SDK；CMake 通过 `MJQ_REQUIRED_WINDOWS_SDK` 校验 `$ENV{WindowsSDKVersion}`，不一致则报错。当前暂不锁定具体版本号。
3. **基准 CMake 版本**：最低 3.27（E03），实测覆盖本地基准版本及 CI 镜像版本。

### 5.3 单元测试框架规则（T1）
1. 在 `ThirdParty/Catch2/` 接入 `Catch2 v3`（`v3.16.1`，`BSL-1.0`），在 `block(SCOPE_FOR VARIABLES)` 内强制 `BUILD_SHARED_LIBS=OFF`（Catch2 不支持 Windows DLL）、`CATCH_INSTALL_DOCS=OFF`、`CATCH_INSTALL_EXTRAS=OFF`。
2. 仅允许 `Tests/` 目标链接 `Catch2::Catch2WithMain` 并通过 `catch_discover_tests()` 接入 `ctest`；`Source/` 绝对禁止包含或链接 Catch2；安装树中不得出现任何 Catch2 文件。
3. 多线程测试中工作线程仅使用 `CHECK` 系列断言，禁止在工作线程触发 `REQUIRE`。

### 5.4 目录、目标、链接、导出、编译选项与调试入口规范
1. **顶层目录**：`CMake/`、`Source/<Module>/{Include,Src}/`（平台实现置于 `Src/Platform/<Platform>/`）、`Assets/`、`Shaders/`、`Tests/`（含 `Tests/Assets/`）、`Examples/`（含后续 `SkyboxTemplate/`）、`ThirdParty/`、`Scripts/`。跨平台 CMake 条件统一采用 `if(WIN32)` / `elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")`。
2. **目标命名与链接形态**：内部目标如 `MJQCore` 设置 `EXPORT_NAME Core` 与 `ALIAS MJQ::Core`。提供统一对外入口 `MJQ::Engine`：静态模式（默认 `MJQ_BUILD_SHARED=OFF`）聚合运行时模块；动态模式（`MJQ_BUILD_SHARED=ON`）合成为单一 `MJQEngine.dll`（内部模块用 `OBJECT` 库保持源码边界，避免多 DLL 静态状态分裂与对外暴露第三方静态依赖）。引擎内部模块间禁止互相链接全量 `MJQ::Engine`。
3. **导出与 ABI**：绝不修改全局 `BUILD_SHARED_LIBS`；启用 `GenerateExportHeader` 与 `STATIC_DEFINE MJQENGINE_STATIC_DEFINE`（静态模式 `PUBLIC` 传递该宏）；设置 `CMAKE_DEBUG_POSTFIX=d`；统一 `CMAKE_MSVC_RUNTIME_LIBRARY` 为 `MultiThreaded$<$<CONFIG:Debug>:Debug>DLL`（`/MD[d]`）；动态模式公共 ABI 避免直接导出 STL 成员（不全局屏蔽 `C4251`）；通过 `CMakePackageConfigHelpers` 与 `install(EXPORT ...)` 导出 `MJQEngineConfig.cmake`。
4. **编译选项**：所有引擎目标设置 `target_compile_features(... PUBLIC cxx_std_20)` 与 `CXX_EXTENSIONS OFF`。禁止在顶层使用 `add_compile_options` 或 `CMAKE_CXX_FLAGS` 注入警告选项；仅在 `PROJECT_IS_TOP_LEVEL` 时对 MSVC 前端全局施加 `/utf-8`（公共头文件限纯 ASCII）。前端判断统一用 `CMAKE_<LANG>_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC"`。内部私有目标 `MJQBuildOptions` 包含 `/W4`、`/Zc:__cplusplus`、`/Zc:preprocessor`（以及 GCC/Clang `-Wall -Wextra -Wpedantic`），以 `PRIVATE $<BUILD_INTERFACE:MJQBuildOptions>` 链接；原生 `CMAKE_COMPILE_WARNING_AS_ERROR` 默认设为 `${PROJECT_IS_TOP_LEVEL}`；第三方头文件通过 `add_subdirectory(... SYSTEM)` 隔离。平台目标单独定义 `NOMINMAX`、`WIN32_LEAN_AND_MEAN`（及按需 `UNICODE`）。
5. **运行与调试入口**：以 `MJQ_BUILD_TESTS`、`MJQ_BUILD_EXAMPLES`（默认值 `${PROJECT_IS_TOP_LEVEL}`）和 `enable_testing()` 控制测试与示例；根 `CMakeLists.txt` 提供 `MJQ_EXTERNAL_APP_DIR`（推荐写入 `CMakeUserPresets.json`）挂载外部调试项目直接 F5 步入 `Source/`（不进入 `install(EXPORT)`，不受 `MJQBuildOptions` 约束）；同时支持外部项目 `add_subdirectory(MJQEngine)` 反向嵌入。顶层构建时统一设 `CMAKE_RUNTIME_OUTPUT_DIRECTORY` 为 `${CMAKE_BINARY_DIR}/bin/$<CONFIG>`。

- **理由**：在满足离线工程内部管理的前提下，兼顾跨工具链一致性（VS 2022/2026/CI/`clang-tidy`）、纯运行时源码级联合调试便利性及 1.0 SDK 清晰交付路径。

## 6. 后果

- **带来的约束**：后续所有新增模块、第三方库评估与构建脚本必须遵守第 5 节全部条款；外部消费者应用规范（仅使用公共头文件）由独立安装后使用方 `find_package(MJQEngine)` 端到端测试兜底验证。
- **风险**：仓库历史随第三方库增长而扩大；VS IDE 下 `Ninja Multi-Config` 的实际体验与双模式导出细节须在 REQ-0001 阶段 3～4 实测闭环；静态 SDK 下后续新增私有第三方库的导出合并与 `ThirdPartyNotices` 须在阶段 3 打包时复核。
- **以后可能需要重新评估的条件**：
  1. 阶段 3 实测发现 VS 2022 17.14 / VS 2026 对 `Ninja Multi-Config` 存在构型切换或测试发现阻塞时，按预案切回 G2（单配置 `Ninja`）；
  2. 单库入库体积超过 15 MB 或 `ThirdParty/` 总量超过 80 MB 时；
  3. 后续引入传递依赖极为复杂的大型库且 `ThirdParty/` 手工维护成本过高时。

## 7. 交叉评审意见摘要

- **评审模型**：Claude Opus 5.5 Medium（独立只读审查，结论：修改后通过）。
- **关键意见及采纳结果**：共提出 R01–R34（9 项必须修改、17 项建议修改、8 项仅供参考），经官方 A/B 级文档核实后已全部采纳修订（包括补齐 Catch2 `extras/`、菱形依赖重定向、`sccache + /Z7` CI 缓存、Ninja 下两层 Windows SDK 校验、`$<BUILD_INTERFACE:MJQBuildOptions>`、单聚合 DLL + `STATIC_DEFINE` + `DEBUG_POSTFIX=d`、资源目录与安装后使用方端到端测试、全局 `/utf-8` 与原生 `CMAKE_COMPILE_WARNING_AS_ERROR` 等）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-14
- **取代的 ADR**：无

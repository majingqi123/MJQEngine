---
ID: PROP-0014
Version: 3
Title: 1.0 SDK 打包、天空盒项目模板与配套文档方案
Summary: 通过增强 CMakePackageConfigHelpers 导出、纯标准库 Scripts/PackageSdk.py 双形态打包、独立 Templates/SkyboxTemplate/ 与 Docs/SDK/ 配套文档交付 1.0 SDK 并闭环 TD-0001
ReadWhen: 审批 PROP-0014 方案时；实施 REQ-0014 或后续维护 SDK 打包与导出规则时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Level: L
Related: REQ-0014, ADR-0001, ADR-0002, ADR-0003, ADR-0004, ADR-0012, ../../Docs/Project/TechDebt.md, ../../Docs/Project/FeatureCapabilities.md
---

# PROP-0014 1.0 SDK 打包、天空盒项目模板与配套文档方案

## 1. 问题

- **对应需求**：`REQ-0014`（版本 2，已通过关卡 1 确认）
- **要解决的问题**：
  1. 阶段 2 的 8 个运行时模块（`Core`、`Platform`、`RHI`、`Debug`、`Resource`、`Scene`、`Renderer`、`Runtime`）已全部验收实现，但仓库目前仅有最小 `CMake/PackageConfig.cmake` 导出骨架，缺乏可复现的一键 SDK 打包脚本、标准分发目录布局与 `.zip` 归档。
  2. `Docs/Project/TechDebt.md` 中的 `TD-0001` 约定在阶段 3 打包前复核静态 SDK 导出传递依赖并汇总生成 `ThirdPartyNotices.txt`。
  3. 缺少脱离仓库源码树即可仅通过 `CMAKE_PREFIX_PATH` + `find_package(MJQEngine REQUIRED)` 编译运行的独立天空盒项目模板，以及面向人类开发者与 AI 消费的 SDK 配套文档（快速入门、API 总览与已知限制）。
  4. 现有 `Tests/ConsumerTest/CMakeLists.txt` 依赖读取 `CMAKE_PREFIX_PATH[0]` 猜测资源根目录，且动态模式下需用户手动将 `bin/` 加入 `PATH`，消费体验不足以直接作为模板对外交付。
- **决策点（需负责人拍板）**：
  - **D1（SDK 目录结构、归档命名与多构型共存规则）**：采用 `MJQEngine-SDK-<version>-windows-x64-<static|shared>.zip` 命名，默认支持 `Debug` + `Release` 共存（依托既有 `CMAKE_DEBUG_POSTFIX="d"`）。**每个 variant 必须使用一次性干净 staging 前缀**（严禁复用已有 `out/i/<preset>`），同时拒绝同一归档内混打 `Release` 与 `RelWithDebInfo`，并在打包后校验请求的 `.lib`/`.dll` 与 `MJQEngineTargets-<config>.cmake` 齐全、无任何未请求构型的残留文件（吸收 R04）。
  - **D2（CMake 包配置增强与消费端自动部署）**：在 `CMake/PackageConfig.cmake` 与 `CMake/MJQEngineConfig.cmake.in` 中通过 `PATH_VARS` 导出可重定位的 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR` 以及 `MJQEngine_IS_SHARED`；`set_and_check()` **仅作用于** `share/MJQEngine` 与 `Shaders/`，不对可能为空的 `Assets/` 做存在性断言（吸收 R06）。模板与 `Tests/ConsumerTest` 通过 `POST_BUILD` 自动拷贝 `Shaders/`，并在 `get_target_property(_mjq_type MJQ::Engine TYPE)` 为 `SHARED_LIBRARY` 时采用 CMake 3.27 官方写法 `cmake -E copy -t $<TARGET_FILE_DIR:tgt> $<TARGET_RUNTIME_DLLS:tgt>` + `COMMAND_EXPAND_LISTS` 自动拷贝 `MJQEngine[d].dll` 至可执行文件同目录（吸收 R05、R07）。
  - **D3（`Templates/SkyboxTemplate/` 结构、资源根解析与分层验收）**：置于仓库根目录 `Templates/SkyboxTemplate/`（含 `CMakeLists.txt`、`Main.cpp`、`README.md`，纯色天空盒 + 调试网格/坐标轴 + ESC 退出，零大体积贴图），并打包至 SDK `templates/SkyboxTemplate/`。运行期通过公共 API `MJQ::Platform::FileSystem::GetExecutableDirectory()` **确定性解析资源根**：优先 `<exeDir>`（当 `<exeDir>/Shaders` 目录存在时），否则回退 `"."`（吸收 R01）。验收拆分为两层：自动化 `--verify` 负责隔离解压配置、编译、`Shaders/` 与 DLL 部署完整性、文档链接检查及 `ConsumerTest` 无头运行（含 GPU 缺失 `SKIP` 语义）；窗口天空盒显示与 ESC 退出列入 `ManualTestGuide.md` 由负责人人工验收（吸收 R02、R17）。
  - **D4（SDK 配套文档归属与链接策略）**：按 `DocumentationRules.md` §11.6，在仓库内新增 `Docs/SDK/`（`QuickStart.md`、`ApiOverview.md`、`KnownLimitations.md`），并在 SDK 归档 `docs/` 下保留 `docs/SDK/`、`docs/Architecture/Modules/` 与 `docs/Project/FeatureCapabilities.md`。**打包脚本在拷入 `docs/Project/FeatureCapabilities.md` 时自动重写指向包外文档（`../Standards/DocumentationRules.md`、`Scope.md`）的相对链接为纯文本说明**，避免断链；`docs/README.md` 注明模块文档头部 YAML `Related` 为仓库溯源字段；`--verify` 执行打包后 `docs/**/*.md` 相对链接校验（吸收 R03、R10、R16）。
  - **D5（版本号时机）**：实查 `CMakeLists.txt` 与 `Source/Core/Src/BuildInfo.cpp` 当前版本号均为 `0.1.0`。建议 `REQ-0014` 不修改 `Source/Core/`，打包脚本直接读取 `CMakeLists.txt` 的 `PROJECT_VERSION`（当前 **`0.1.0`**），归档名、`QuickStart.md` 与对外材料均使用真实版本 `0.1.0`（避免将尚未满足全部 1.0 完成标准的包写成 `1.0.0`），待后续 AI 示例应用验证等全部完成标准通过后在正式发布提交统一升版（吸收 R15）。
  - **D6（仓库根目录 `LICENSE` 文件）**：实查仓库根目录当前不存在 `LICENSE` 文件。不代负责人选定项目许可证；`PackageSdk.py` 将 `LICENSE` 视为“存在则必选拷贝”，`ThirdPartyNotices.txt` 始终为必选。正式对外分发前由负责人补充仓库根目录 `LICENSE`。
  - **D7（静态 SDK 导出目标面，吸收 R12、R2-06）**：`SystemArchitecture.md` §3.2 描述 SDK 安装面“不向外部消费者导出 8 个独立模块目标”，但现有 `CMake/PackageConfig.cmake` 与 `MJQEngineTargets.cmake` 实际在静态模式下导出了 `MJQ::Core`～`MJQ::Runtime`（作为 `MJQ::Engine` `INTERFACE` 目标的内部链接闭包）。请负责人确认 1.0 静态 SDK 是：**（a）推荐**：维持现有导出面（`MJQ::Engine` 为唯一官方消费入口，模板、`QuickStart.md` 与 `ApiOverview.md` 仅演示 `target_link_libraries(... MJQ::Engine)`，禁止示例直接链接 `MJQ::Core`～`MJQ::Runtime`；8 个内部目标仅作为静态链接传递闭包存在，并在 `ADR-0013` 与 `SystemArchitecture.md` §3.2 同步记录该事实差异）；还是 **（b）**：收口为不导出 8 个独立模块目标（需评估重构为合并静态库或其它机制）。

## 2. 现状分析

> 以下结论均基于本轮对仓库实际文件的核查，严格区分事实（Fact）、推断（Inference）与建议（Recommendation）。

### 2.1 构建、导出与测试现状（Fact）

1. **顶层工程配置**（`CMakeLists.txt`）：
   - `project(MJQEngine VERSION 0.1.0 ...)`，最低 CMake 版本 `3.27`。
   - 提供 `MJQ_BUILD_SHARED`（默认 `OFF`）、`MJQ_BUILD_TESTS`、`MJQ_BUILD_EXAMPLES`（默认 `${PROJECT_IS_TOP_LEVEL}`）开关。
   - 顶层默认启用 `CMAKE_CXX_EXTENSIONS OFF`、`CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"`（`/MD[d]`）与 `CMAKE_COMPILE_WARNING_AS_ERROR ON`。
2. **预设矩阵**（`CMakePresets.json`）：
   - `windows-msvc`（静态，`MJQ_BUILD_SHARED=OFF`）与 `windows-msvc-shared`（单聚合 DLL，`MJQ_BUILD_SHARED=ON`）均使用 `Ninja Multi-Config`，支持 `Debug;Release;RelWithDebInfo`。
   - 构建目录 `out/b/<preset>`，安装目录 `out/i/<preset>`。
3. **当前导出规则**（`CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in`）：
   - 静态模式导出 `MJQEngine` 及 8 个模块目标（`MJQCore`～`MJQRuntime`），命名空间 `MJQ::`（与 `SystemArchitecture.md` §3.2 措辞存在差异，见决策点 D7）。
   - 共享模式仅导出单聚合目标 `MJQEngine`（`MJQ::Engine`，`SHARED IMPORTED`）。
   - 安装 8 个模块的 `Include/` 目录与生成头文件 `MJQ/EngineExport.h`；`Assets/`（当前仅 `.gitkeep`）与 `Shaders/`（6 个 GLSL 文件）安装至 `share/MJQEngine/`。
   - `install(TARGETS)` 当前**不安装** `.pdb` 调试符号文件。
   - `MJQEngineConfig.cmake.in` 当前仅包含 `@PACKAGE_INIT@`、`find_dependency(Threads)`、`include(.../MJQEngineTargets.cmake)` 与 `check_required_components(MJQEngine)`，**未导出**可重定位的数据/着色器目录变量与共享标志。
4. **运行时资源路径与多构型安装行为**（Fact）：
   - `Source/Core/Src/BuildInfo.cpp` 硬编码 `0.1.0`；`Source/CMakeLists.txt` 设置 `set(CMAKE_DEBUG_POSTFIX "d")`。
   - `Debug` 与 `Release` 合并安装至同一干净前缀时，`MJQEngineTargets-debug.cmake` 与 `MJQEngineTargets-release.cmake` 及各自带/不带 `d` 后缀的 `.lib`/`.dll` 可无冲突共存；而 `RelWithDebInfo` 与 `Release` 均无后缀，先装 `RelWithDebInfo` 再装 `Release` 会覆盖二进制但同时遗留两个 `MJQEngineTargets-*.cmake` 指向同一文件（经交叉评审临时前缀实证）。
   - `ResourceManager::Create` 将相对 `assetRoot` 解析为**当前工作目录**；`Platform::FileSystem::GetExecutableDirectory()`（`Source/Platform/Include/MJQ/Platform/FileSystem.h`）已是公开可用 API。
5. **现有示例与消费端测试**（Fact）：
   - `Examples/SkyboxApp/Main.cpp` 依赖编译宏 `MJQ_SKYBOX_REPO_ROOT` 指向仓库根目录。
   - `Tests/ConsumerTest/CMakeLists.txt` 通过 `list(GET CMAKE_PREFIX_PATH 0 _mjq_consumer_prefix)` 拼接 `share/MJQEngine`；共享模式运行前需手动前置 `bin/` 到 `PATH`。
6. **现有质量与文档门禁**（Fact）：
   - `Scripts/CheckDocs.py` 的 `NAMING_ROOTS` 不含 `Templates`；`classify_doc` 对 `Docs/` 下全部 `.md` 强制校验 YAML 元数据、`Status` 与相对路径大小写一致性。
   - `Scripts/CheckCode.py` 的 `CHECK_ROOTS` 不含 `Templates`；`--tidy` 仅分析引擎构建树 `compile_commands.json` 中的翻译单元。
   - `.github/workflows/CI.yml` 的 `changes` 过滤器当前未包含 `Templates/**`。
7. **根目录 `LICENSE` 与 `FeatureCapabilities.md` 链接**（Fact）：
   - 仓库根目录目前不存在 `LICENSE` 文件。
   - `Docs/Project/FeatureCapabilities.md` 正文含 `[DocumentationRules.md](../Standards/DocumentationRules.md)` 与 `[Scope.md](Scope.md)` 两个相对链接；8 份模块文档正文无 Markdown 链接（仅 YAML 头部 `Related` 含仓库内路径）。

### 2.2 `TD-0001` 静态 SDK 传递依赖核查（Fact）

经实查 `CMake/Dependencies.cmake`、`Source/CMakeLists.txt`、`MJQEngineTargets.cmake` 与 5 个 `ThirdParty/*/Upstream.md`：

| 第三方库 | 版本 / Tag | 许可证 | 接入方式（`CMake/Dependencies.cmake`） | 是否进入运行时目标 | 是否外泄至 `MJQEngineTargets.cmake` | 需在 `ThirdPartyNotices.txt` 中声明 |
|---|---|---|---|---|---|---|
| `GLFW` | `3.5.1` | `Zlib`（`ThirdParty/GLFW/LICENSE.md`） | `GLFW_LIBRARY_TYPE=OBJECT`，以 `$<TARGET_OBJECTS:glfw>` 归并至 `MJQPlatform`（静态）或 `MJQEngine`（共享） | 是 | **否** | **是** |
| `Glad` | `v2.0.8` | 生成代码 `(WTFPL OR CC0-1.0) AND Apache-2.0`，`KHR/khrplatform.h` 与生成器为 `MIT`（`ThirdParty/Glad/LICENSE`） | `OBJECT` 库，以 `$<TARGET_OBJECTS:glad>` 归并至 `MJQRHI`（静态）或 `MJQEngine`（共享） | 是 | **否** | **是**（需补齐 Apache-2.0 正文，见 R09） |
| `stb_image` | `v2.34` | `MIT / Public Domain` 双许可（`ThirdParty/StbImage/LICENSE`） | `INTERFACE` 头文件，私有包含于 `MJQResource` 并仅在 `StbImageDecoder.cpp` 静态编译 | 是 | **否** | **是** |
| `cgltf` | `v1.15` | `MIT`（`ThirdParty/Cgltf/LICENSE`） | `INTERFACE` 头文件，私有包含于 `MJQResource` 并仅在 `CgltfModelDecoder.cpp` 编译 | 是 | **否** | **是** |
| `Catch2` | `v3.16.1` | `BSL-1.0`（`ThirdParty/Catch2/LICENSE.txt`） | 仅 `MJQ_BUILD_TESTS` 开启时在 `Tests/` 链接 | **否** | **否** | **否**（注明仅用于开发期单元测试，未打包进 SDK） |

- **事实结论**：静态 `MJQ::Platform` 仅导出 `Threads::Threads` 与 `user32;gdi32;shell32`，静态 `MJQ::RHI` 仅导出 `opengl32;gdi32;user32`；共享 `MJQ::Engine` 为单一 DLL，系统库已链入 DLL。`MJQEngineConfig.cmake.in` 现有 `find_dependency(Threads)` 与此匹配。**`TD-0001` 经补齐 `ThirdPartyNotices.txt` 与隔离 `find_package` 实证后即可正式闭环。**

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| CMake `CMakePackageConfigHelpers` 的 `configure_package_config_file()` 配合 `PATH_VARS` 与 `set_and_check()` 生成完全可重定位的包配置，基于 `CMAKE_CURRENT_LIST_DIR` 反推安装前缀 | CMake 3.27 官方文档（`CMakePackageConfigHelpers`：`https://cmake.org/cmake/help/v3.27/module/CMakePackageConfigHelpers.html`） | A |
| `$<TARGET_RUNTIME_DLLS:tgt>`（CMake 3.21+）配合官方推荐的 `cmake -E copy -t $<TARGET_FILE_DIR:tgt> $<TARGET_RUNTIME_DLLS:tgt>` 与 `COMMAND_EXPAND_LISTS` 自动部署依赖 DLL；静态模式下求值为空列表，因此须通过 `get_target_property(... TYPE)` 仅在 `SHARED_LIBRARY` 时挂载 `POST_BUILD` | CMake 3.27 官方文档（`cmake-generator-expressions`） | A |
| CMake `GNUInstallDirs` 约定标准目录：`include/`、`lib/`、`bin/`、`share/<Project>/` 与 `lib/cmake/<Project>/`；`find_package(<Pkg> CONFIG)` 通过 `CMAKE_PREFIX_PATH` 自动搜索 `lib/cmake/<Pkg>/` | CMake 3.27 官方文档（`GNUInstallDirs`、`find_package`） | A |
| 开源软件二进制/SDK 分发合规要求完整保留各已链接第三方库的版权声明与许可证正文（含 Apache-2.0 正文，不可仅保留声明与 URL） | SPDX / `Zlib`、`Apache-2.0`、`MIT` 官方许可证条款 | A |
| `ADR-0003` 规定工程脚本统一采用纯标准库 Python 3.11+；`DocumentationRules.md` §11.6 列出阶段 3 SDK 配套文档清单及存放位置由本 ADR 确定 | `ADR-0003`、`Docs/Standards/DocumentationRules.md` §11.6 | A |

### 3.2 成熟引擎对标分析

| 引擎 / SDK（含版本） | 核心做法（布局 / 消费 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Google Filament**（`v1.54.5`，`filament-v1.54.5-windows.tgz`） | 发布归档采用扁平标准目录 `bin/`（宿主工具）、`include/`（按模块组织）、`lib/`（按平台/构型划分静态或动态库）与根目录 `LICENSE`；内置材质/着色器资源独立打包 | **优点**：目录极简、与构建工具解耦、解压即用。<br>**缺点**：不强制附带标准 CMake `Config.cmake` 与独立应用模板 | **借鉴**：扁平标准 `include/`、`lib/`、`bin/` 与根目录 `LICENSE` / `ThirdPartyNotices.txt` 布局。<br>**不照搬**：不引入离线着色器编译器工具链（`matc`/`cmgen`），保持运行时直接加载 `share/MJQEngine/Shaders/` | Filament 官方 Release `v1.54.5`（`https://github.com/google/filament/releases/tag/v1.54.5`） / B |
| **Diligent Engine**（`v2.5.6`，参见 GitHub Issue `#352`） | 传统安装仅拷贝 `include/` 与 `lib/`/`bin/`，未原生生成 `DiligentEngineConfig.cmake`，官方主要推荐通过 `FetchContent` 或子目录源码集成 | **优点**：多子模块源码联调灵活。<br>**缺点**：外部消费者无法直接用 `find_package()` 一行接入，与“二进制 SDK 发布”目标冲突 | **借鉴**：保留仓库内 `add_subdirectory` / `MJQ_EXTERNAL_APP_DIR` 联调能力。<br>**不照搬**：**明确避免**缺失 `Config.cmake` 的做法，MJQEngine 必须通过 `find_package(MJQEngine REQUIRED)` 闭环消费 | DiligentEngine `v2.5.6` 文档与 Issue `#352`（`https://github.com/DiligentGraphics/DiligentEngine`） / B |
| **SDL3**（`3.2.4`，`SDL3-devel-3.2.4-VC.zip`） | 归档内置 `include/SDL3/`、`lib/*.lib`、`lib/cmake/SDL3/SDL3Config.cmake`、`README.txt`；用户仅需传 `CMAKE_PREFIX_PATH` 或 `SDL3_DIR` 并 `find_package(SDL3 REQUIRED)` + `target_link_libraries(... SDL3::SDL3)` | **优点**：Windows MSVC 下零门槛集成，CMake 目标与导出文件标准化程度极高。<br>**缺点**：官方将开发包（`.lib`/`.h`）与运行时 DLL 包拆分为两个压缩包，易漏拷 DLL | **借鉴**：严格遵循 `lib/cmake/MJQEngine/MJQEngineConfig.cmake` 与单一导入目标 `MJQ::Engine`。<br>**不照搬**：不拆分 devel/runtime 两个 zip；MJQEngine 共享 SDK 将 `.dll` 与导入库 `.lib` 合并在同一归档，并由模板 `POST_BUILD` 自动拷贝 DLL | SDL3 官方 Release `3.2.4`（`https://github.com/libsdl-org/SDL/releases`） / B |

## 4. 候选方案

### 方案 A（推荐）：增强 CMake 导出 + 纯标准库 `Scripts/PackageSdk.py` + `Templates/SkyboxTemplate/` + `Docs/SDK/`

- **做法**：在 `CMake/PackageConfig.cmake` 与 `CMake/MJQEngineConfig.cmake.in` 中导出可重定位的 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR` 与 `MJQEngine_IS_SHARED`；由纯标准库 `Scripts/PackageSdk.py` 使用干净 staging 前缀安装、聚合 `ThirdPartyNotices.txt`、`LICENSE`（若存在）、`templates/SkyboxTemplate/` 与 `docs/`（含断链重写），生成 `.zip` 归档并支持 `--verify` 隔离解压验证。
- **优点**：完全符合 `ADR-0003` 与关卡 1 决策；可精确控制干净 staging、构型残留拦截、许可证正文补齐、文档链接重写与隔离验证。
- **缺点**：需维护约 350～450 行单文件 Python 脚本；基础 `install()`（CMake）与附加打包组装（Python）分两处协作。

### 方案 B：纯 CPack（`ZIP` 生成器）

- **做法**：在 `CMake/PackageConfig.cmake` 中配置 `CPACK_GENERATOR "ZIP"` 并 `include(CPack)`，通过 `cpack -C Release` 生成归档。
- **优点**：原生 CMake 机制，无需新增 Python 脚本。
- **缺点**：`Ninja Multi-Config` 下单次 `cpack` 仅打包单一配置，难以合并 `Debug` + `Release` 并做残留构型拦截、许可证正文拼装、文档链接重写与隔离解压验证。

### 方案 C：引入私有包管理器（`vcpkg` Overlay Port / Conan）

- **做法**：编写 `vcpkg` portfile 或 Conan recipe 通过包管理器构建分发。
- **优点**：业界大型团队常用的多平台依赖分发方案。
- **缺点**：与 `ADR-0001` “日常完全离线、零外挂包管理器”决策冲突，增加消费门槛。

## 5. 方案对比

| 维度 | 方案 A（推荐：`PackageSdk.py`） | 方案 B（纯 CPack） | 方案 C（`vcpkg` / Conan） |
|---|---|---|---|
| 性能 / 打包效率 | 支持 `--skip-build` 复用现有 `out/b/`，纯标准库 `zipfile` 秒级打包 | 同样快，但双构型/双形态需多次手动调用合并 | 引入额外缓存与元数据开销 |
| 开发成本 | 中低（复用现有预设与 `install()`，新增 1 个单文件脚本） | 中（复杂后处理仍需额外脚本辅助） | 高（须维护额外 recipe/portfile） |
| 维护成本 | 低（纯标准库 Python，易读易测，含 `--self-test`） | 中（逻辑分散在 CMake/CPack 宏中难调试） | 高（破坏离线零外挂承诺） |
| 与现有架构的兼容性 | **极佳**（严格遵循 `ADR-0001`、`ADR-0003`、`ADR-0004`） | 良好，但与关卡 1 决策不符 | **冲突**（违背 `ADR-0001`） |
| 对后续扩展的影响 | 极佳（易扩展平台后缀、CI Release 附件与新资产目录） | 良好 | 良好 |

## 6. 推荐方案详细设计

- **推荐**：**方案 A**（增强 CMake 包导出 + `Scripts/PackageSdk.py` + `Templates/SkyboxTemplate/` + `Docs/SDK/`）。

### 6.1 SDK 归档命名与目录树

归档命名：`MJQEngine-SDK-<version>-windows-x64-<static|shared>.zip`（当前 `<version>` 为 `0.1.0`，直接读取 `CMakeLists.txt` 的 `PROJECT_VERSION`；解压后包含同名顶层目录）。

```text
MJQEngine-SDK-<version>-windows-x64-<static|shared>/
├── bin/                                    # 仅 shared 形态：MJQEngine.dll / MJQEngined.dll
├── lib/
│   ├── *.lib                               # 静态：MJQCore/Platform/RHI/Debug/Resource/Scene/Renderer/Runtime[d].lib
│   │                                       # 共享：MJQEngine[d].lib（导入库）
│   └── cmake/MJQEngine/
│       ├── MJQEngineConfig.cmake           # 含 PATH_VARS 可重定位目录与 MJQEngine_IS_SHARED
│       ├── MJQEngineConfigVersion.cmake
│       └── MJQEngineTargets*.cmake
├── include/
│   └── MJQ/
│       ├── Engine.h                        # 聚合入口头
│       ├── EngineExport.h
│       └── {Core,Platform,RHI,Debug,Resource,Scene,Renderer,Runtime}/...
├── share/MJQEngine/
│   ├── Shaders/                            # 6 个内置 GLSL 430 core 着色器
│   └── Assets/                             # 预留目录（zip 显式写入空目录项，但不对其做 set_and_check）
├── templates/
│   └── SkyboxTemplate/
│       ├── CMakeLists.txt
│       ├── Main.cpp
│       └── README.md
├── docs/
│   ├── README.md                           # SDK 文档入口、版本说明与 YAML Related 溯源说明
│   ├── SDK/
│   │   ├── QuickStart.md
│   │   ├── ApiOverview.md
│   │   └── KnownLimitations.md
│   ├── Architecture/Modules/               # 8 份已批准模块文档原样拷贝
│   └── Project/
│       └── FeatureCapabilities.md          # 拷贝时重写指向包外文件的相对链接为纯文本说明
├── ThirdPartyNotices.txt                   # 汇总 4 个运行时库许可证原文（Glad 含 Apache-2.0 正文）
└── LICENSE                                 # 若仓库根目录存在 LICENSE 则必选拷贝（D6）
```

- **调试符号（`.pdb`）策略（R08）**：1.0 SDK **不分发** `.pdb` 调试符号，并在 `KnownLimitations.md` 中明确说明；需要源码级调试时请按 `Docs/Environment/BuildAndRun.md` §5 使用 `MJQ_EXTERNAL_APP_DIR`。
- **多构型共存规则（D1 / R04）**：因 `CMAKE_DEBUG_POSTFIX="d"`，`Debug` 与 `Release`（或 `Debug` 与 `RelWithDebInfo`）可在同一归档内无冲突共存。`PackageSdk.py` 必须：
  1. 同时出现 `Release` 与 `RelWithDebInfo` 时立即报错退出（退出码 `2`）；
  2. 为每个 variant 创建**一次性干净 staging 前缀**（不复用 `out/i/<preset>`）；
  3. `--skip-build` 时若对应构型构建产物缺失则立即报错退出；
  4. 安装后校验：请求的 `.lib`/`.dll` 与 `MJQEngineTargets-<config>.cmake` 全部存在，未请求构型的库文件与 Targets 文件零残留。

### 6.2 `CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in` 与 `Tests/ConsumerTest` 增强（D2 / R05 / R06 / R07）

- `CMake/PackageConfig.cmake`：
  - 定义 `set(_mjq_install_datadir "${CMAKE_INSTALL_DATADIR}/MJQEngine")` 与 `set(_mjq_install_shadersdir "${CMAKE_INSTALL_DATADIR}/MJQEngine/Shaders")`。
  - 定义 `set(MJQ_CONFIG_IS_SHARED "OFF")`（`if(MJQ_BUILD_SHARED)` 则为 `"ON"`）。
  - 调用 `configure_package_config_file(... PATH_VARS _mjq_install_datadir _mjq_install_shadersdir)`。
- `CMake/MJQEngineConfig.cmake.in`：
  ```cmake
  @PACKAGE_INIT@

  include(CMakeFindDependencyMacro)
  find_dependency(Threads)

  set_and_check(MJQEngine_DATA_DIR "@PACKAGE__mjq_install_datadir@")
  set_and_check(MJQEngine_SHADERS_DIR "@PACKAGE__mjq_install_shadersdir@")
  set(MJQEngine_IS_SHARED @MJQ_CONFIG_IS_SHARED@)

  include("${CMAKE_CURRENT_LIST_DIR}/MJQEngineTargets.cmake")

  check_required_components(MJQEngine)
  ```
  > 注：`set_and_check` 仅作用于 `share/MJQEngine` 与 `Shaders/`，不对可能为空的 `Assets/` 做断言。
- `Tests/ConsumerTest/CMakeLists.txt`（必选修改，R05、R2-03）：`Tests/ConsumerTest/Main.cpp` 继续通过编译宏 `MJQ_CONSUMER_ASSET_ROOT` 获取资产根，`CMakeLists.txt` 中将其取值改为 `${MJQEngine_DATA_DIR}`（不再读取 `CMAKE_PREFIX_PATH[0]`），并在 `MJQ::Engine` 为 `SHARED_LIBRARY` 时复用与模板相同的 `POST_BUILD` DLL 自动拷贝逻辑。

### 6.3 `Scripts/PackageSdk.py` 设计

- 纯标准库 Python 3.11+（`argparse`、`pathlib`、`re`、`shutil`、`subprocess`、`tempfile`、`zipfile`、`sys`）。
- CLI 参数：
  - `--variant {static,shared,both}`（默认 `both`）
  - `--configs <cfg...>`（默认 `Debug Release`；拒绝 `Release` + `RelWithDebInfo`）
  - `--output-dir <path>`（默认 `out/sdk`）
  - `--skip-build`（跳过 `cmake --preset` / `cmake --build`，仅对已有 `out/b/<preset>` 执行干净 staging 安装与打包；产物缺失则报错）
  - `--no-zip`（仅生成目录，不压缩）
  - `--verify`（分层自动化验证，见下）
  - `--self-test`（临时目录负例自测：构型冲突拒绝、版本号解析、`ThirdPartyNotices.txt` 含全部 4 个运行时库且非空、Glad 含 Apache-2.0 正文、文档链接检查器负例）
- **`ThirdPartyNotices.txt` 规则（R09）**：
  - 按 `GLFW`（`3.5.1`, `Zlib`）、`Glad`（`v2.0.8`, `(WTFPL OR CC0-1.0) AND Apache-2.0` + `MIT`）、`stb_image`（`v2.34`, `MIT / Unlicense`）、`cgltf`（`v1.15`, `MIT`）顺序写入条目头（库名、版本、SPDX、上游 URL）及完整许可证正文；
  - 对 `Glad` 额外附带完整 `Apache License 2.0` 标准正文（因仓库内 `ThirdParty/Glad/LICENSE` 中 Khronos 部分仅含声明与 URL）；
  - 文末声明：`Catch2 v3.16.1 (BSL-1.0) is used solely for development-time unit tests and is NOT compiled into or distributed with MJQEngine SDK binaries.`
- **`--verify` 分层验证流程（R02 / R03 / R05 / R07 / R17）**：
  1. 在系统临时目录解压生成的 `.zip`；
  2. 对打包后 `docs/**/*.md` 运行相对链接存在性与大小写校验（忽略 YAML 头部与代码块）；
  3. 遍历 `--configs` 全部构型，对解压后的 `templates/SkyboxTemplate/` 执行独立单配置 `-G Ninja` 配置与编译（**必须将 `-DCMAKE_PREFIX_PATH` 指向解压后的 SDK 根目录，并显式传入 `-DCMAKE_BUILD_TYPE=<Config>`**），断言 `Shaders/` 已自动拷贝至 `.exe` 同目录，共享模式下断言 `MJQEngine[d].dll` 已自动拷贝至 `.exe` 同目录；
  4. 遍历 `--configs` 全部构型，对 `Tests/ConsumerTest` 执行独立配置、编译并无头运行（同样**将 `-DCMAKE_PREFIX_PATH` 指向解压后的 SDK 根目录，并显式传入 `-DCMAKE_BUILD_TYPE=<Config>`**，R2-03）：返回 `0` 且含 `ConsumerTest OK` 记为 `PASS`；返回 `0` 且含 `ConsumerTest SKIP`（OpenGL 4.3 不可用）记为 `SKIP`（不误杀无显示 CI）；其他退出码记为 `FAIL`。
  5. **不**在 `--verify` 中阻塞启动窗口化 `SkyboxTemplate.exe`；实际窗口天空盒显示与 ESC 退出列入 `ManualTestGuide.md` 人工验收。

### 6.4 `Templates/SkyboxTemplate/` 设计（D3 / R01 / R07 / R14 / R18）

- 文件清单：`CMakeLists.txt`、`Main.cpp`、`README.md`。
- `CMakeLists.txt` 关键契约：
  - `cmake_minimum_required(VERSION 3.27)`、`project(SkyboxTemplate LANGUAGES CXX)`、`find_package(MJQEngine REQUIRED)`。
  - `target_link_libraries(SkyboxTemplate PRIVATE MJQ::Engine)`，关闭 `CXX_EXTENSIONS`。
  - `POST_BUILD` 拷贝 `${MJQEngine_SHADERS_DIR}` 至 `$<TARGET_FILE_DIR:SkyboxTemplate>/Shaders`。
  - 仅当 `get_target_property(_mjq_type MJQ::Engine TYPE)` 为 `SHARED_LIBRARY` 时挂载：
    ```cmake
    add_custom_command(
        TARGET SkyboxTemplate POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t $<TARGET_FILE_DIR:SkyboxTemplate> $<TARGET_RUNTIME_DLLS:SkyboxTemplate>
        COMMAND_EXPAND_LISTS
    )
    ```
- `Main.cpp` 确定性资源根解析（R01、R2-01）：
  - 启动时调用 `MJQ::Platform::FileSystem::GetExecutableDirectory()` 获取可执行文件目录，用 `JoinPath(exeDir, "Shaders")` 检查 `IsDirectory(...)`；
  - 若任一 `Result` 失败或 `Shaders/` 不存在，则安全回退 `"."`；
  - **存活期契约**：保存可执行目录的 `MJQ::Platform::Utf8String` 必须驻留在 `main()` 作用域内直至 `MJQ::Runtime::Run(config, app)` 返回之后，确保 `config.resource.assetRoot`（借用 `const char*`）在整个引擎运行期间有效、不悬垂；
  - 彻底去除 `MJQ_SKYBOX_REPO_ROOT` 仓库宏，无论从双击、VS 调试器还是任意 CWD 启动均可可靠加载 `Shaders/`。
- `README.md` 显式写明（R18）：Windows x64、CMake ≥ 3.27、MSVC `/MD[d]`、静态/共享 SDK 不可混用。
- 门禁覆盖说明（R14）：将 `Templates` 纳入 `Scripts/CheckCode.py` 的 `CHECK_ROOTS`、`Scripts/CheckDocs.py` 的 `NAMING_ROOTS` 与 `.github/workflows/CI.yml` 的 `changes.filters.code`；`Templates/SkyboxTemplate/Main.cpp` 会被 `clang-format` 与 E1 词法禁令覆盖，因模板是独立 `find_package` 工程不在引擎构建树 `compile_commands.json` 中，`clang-tidy` 会显式跳过（不误称已覆盖静态分析）。

### 6.5 `Docs/SDK/` 配套文档与 `DocumentationRules.md` §11.6 映射（D4 / R03 / R10 / R16）

| `DocumentationRules.md` §11.6 项 | `REQ-0014` 对应交付 | 说明 |
|---|---|---|
| `GettingStarted.md` | `Docs/SDK/QuickStart.md` | 快速入门（解压、环境要求、复制模板、配置构建运行，含 `/MD[d]` 与静态/共享说明） |
| API 参考（Doxygen） | `Docs/SDK/ApiOverview.md` + 8 份 `Docs/Architecture/Modules/*.md` | 关卡 1 已确认 1.0 零 Doxygen CLI 依赖，提供 `<MJQ/Engine.h>` 契约导航；头文件保留完整英文 Doxygen 注释 |
| `Examples/` | `Templates/SkyboxTemplate/README.md` | 随 SDK `templates/SkyboxTemplate/` 交付 |
| `FeatureCapabilities.md` | `Docs/Project/FeatureCapabilities.md` | 打包进 SDK 时重写包外链接（`DocumentationRules.md`、`Scope.md`）为纯文本说明 |
| `Limitations.md` / `Troubleshooting.md` / `VersionCompatibility.md` | `Docs/SDK/KnownLimitations.md` | 合并收录已知限制（无 `.pdb`、`TD-0003`/`TD-0004`、单线程/OpenGL 4.3+）、常见报错与版本兼容性说明 |
| `Tutorials/` | 后续按需新增 | 1.0 范围外，不强行编造空文档 |

- 打包生成 `docs/README.md` 作为 SDK 文档总入口，注明版本号 `0.1.0` 及“模块文档头部 YAML `Related` 字段为仓库内溯源信息，不保证在 SDK 压缩包内可点击”。
- **大小写与元数据规范（R2-02、R2-05）**：`Docs/SDK/*.md` 引用模板目录/文件时统一使用反引号代码路径（不写跨目录相对 Markdown 链接），规避仓库 `Docs/`/`Templates/` 与 SDK `docs/`/`templates/` 的大小写差异；3 份 `Docs/SDK/*.md` 均补齐完整 YAML 头部元数据（含 `Summary`、`ReadWhen` 等必填字段）。
- 实施时同步更新 `Docs/Standards/DocumentationRules.md`（目录树与 §11.6 映射说明）并运行 `Scripts/GenerateDocIndex.py` 刷新 `AGENTS.md` 索引。

### 6.6 风险及应对

| 风险 | 影响 | 应对措施 |
|---|---|---|
| 静态模式下误执行 `TARGET_RUNTIME_DLLS` 拷贝命令 | 构建失败 | 仅在 `get_target_property(_mjq_type MJQ::Engine TYPE)` 为 `SHARED_LIBRARY` 时挂载 `POST_BUILD` |
| 复用 `out/i/<preset>` 导致残留未请求构型的库/Targets 文件 | SDK 包污染或误链 | 每个 variant 使用一次性干净 staging 前缀 + 安装后零残留校验 |
| 从非 exe 目录启动模板导致找不到 `Shaders/` | 运行报错 `ShaderLoadFailed` | 通过 `GetExecutableDirectory()` 优先解析 `<exeDir>/Shaders`（R01） |
| `FeatureCapabilities.md` 中指向包外文档的相对链接在 SDK 内失效 | 文档断链 | 打包脚本重写为纯文本说明并在 `--verify` 检查 `docs/**/*.md` 相对链接（R03） |
| 无显示/无 OpenGL 4.3 环境导致 `--verify` 失败 | CI 误报 | 复用 `ConsumerTest` 的 `SKIP` 语义并区分 `PASS`/`SKIP`/`FAIL`（R17） |

## 7. 实施概要

- **涉及的模块和文件**：
  - 修改：`CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in`、`Tests/ConsumerTest/CMakeLists.txt`（必选，R05）
  - 修改（门禁与已批准文档同步，**须在关卡 2/3 授权中明确同意**，R2-04）：`Scripts/CheckCode.py`、`Scripts/CheckDocs.py`、`.github/workflows/CI.yml`、`Docs/Standards/DocumentationRules.md`（R10）、`Docs/Environment/BuildAndRun.md`（R13）、`Docs/Architecture/SystemArchitecture.md` §3.2（若 D7 选 a）
  - 新增：`Scripts/PackageSdk.py`
  - 新增：`Templates/SkyboxTemplate/CMakeLists.txt`、`Templates/SkyboxTemplate/Main.cpp`、`Templates/SkyboxTemplate/README.md`
  - 新增：`Docs/SDK/QuickStart.md`、`Docs/SDK/ApiOverview.md`、`Docs/SDK/KnownLimitations.md`
  - 验收/收尾更新：`Docs/Decisions/ADR-0013-SdkPackagingAndTemplate.md`、`Docs/Architecture/SystemArchitecture.md`（视 D7 决定）、`Docs/Project/TechDebt.md`（闭环 `TD-0001`）、`Docs/Project/FeatureCapabilities.md`、`AGENTS.md`、`Work/Deliveries/SdkPackagingAndTemplate/*`（含 `ManualTestGuide.md`）
  - 可选新增（取决于决策点 D6）：根目录 `LICENSE`
- **对公共 API 的影响**：**零修改**（不触及 `Source/Core`～`Source/Runtime` 任何 C++ 公共头文件、符号或 ABI）。
- **是否引入第三方库**：**否**（`Scripts/PackageSdk.py` 仅使用 Python 3.11+ 标准库）。
- **测试思路**：
  1. `Scripts/PackageSdk.py --self-test`；
  2. `Scripts/PackageSdk.py --variant both --configs Debug Release --verify`（涵盖干净 staging、零残留校验、`docs/` 链接校验、`SkyboxTemplate` 多构型编译部署与 `ConsumerTest` 无头运行）；
  3. `Scripts/CheckCode.py`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check`；
  4. 按 `ManualTestGuide.md` 由负责人人工验证解压后的 `SkyboxTemplate.exe` 窗口显示与 ESC 退出。
- **预计工作量**：中小。

## 8. 交叉评审意见（L 级）

- **评审模型**：Grok 4.7（第 1 轮独立只读交叉评审，2026-12-27）
- **第 1 轮总体结论**：不通过（共提出 `R01`～`R18`：4 项`必须修改`、11 项`建议修改`、3 项`仅供参考`）
- **评审意见摘要及 Version 2 处理结果**：

| 编号 | 级别 | 摘要 | 处理 | 修订位置 |
|---|---|---|---|---|
| R01 | 必须修改 | 模板仅设 `assetRoot="."` 无法保证非 exe 工作目录下找到 `Shaders/` | **采纳** | D3、§6.4（改为优先 `GetExecutableDirectory()` 解析 `<exeDir>/Shaders`） |
| R02 | 必须修改 | `--verify` 与窗口阻塞式 `SkyboxTemplate` 运行验证口径矛盾 | **采纳** | D3、§6.3（自动化与 `ManualTestGuide.md` 分层验收） |
| R03 | 必须修改 | `FeatureCapabilities.md` 含指向包外 `DocumentationRules.md`/`Scope.md` 的链接 | **采纳** | D4、§6.3、§6.5（打包期重写包外链接 + `--verify` 校验 `docs/**/*.md`） |
| R04 | 必须修改 | 仅拒绝命令内 Release+RelWithDebInfo 不足，复用 `out/i/` 会残留旧构型 | **采纳** | D1、§6.1（干净 staging 前缀 + 零残留校验 + `--skip-build` 缺失报错） |
| R05 | 建议修改 | `Tests/ConsumerTest` 升级应列为必选而非可选 | **采纳** | D2、§6.2、§7 |
| R06 | 建议修改 | 明确 `set_and_check` 不断言空 `Assets/`；zip 显式处理空目录 | **采纳** | D2、§6.1、§6.2 |
| R07 | 建议修改 | 采用官方 `cmake -E copy -t` 并覆盖多构型验证 | **采纳** | D2、§6.3、§6.4 |
| R08 | 建议修改 | 明确 1.0 SDK 不分发 `.pdb` 并在已知限制中说明 | **采纳** | §6.1、§6.5 |
| R09 | 建议修改 | `Glad` 需补齐 Apache-2.0 许可证正文，自测校验 4 个库非空 | **采纳** | §2.2、§6.3 |
| R10 | 建议修改 | 补齐 `DocumentationRules.md` §11.6 逐项映射并纳入文档更新清单 | **采纳** | §6.5、§7 |
| R11 | 建议修改 | 成熟引擎对标补充具体版本与归档标识 | **采纳** | §3.2（Filament `v1.54.5`、Diligent `v2.5.6`、SDL3 `3.2.4`） |
| R12 | 建议修改 | 现有静态导出含 8 个模块目标与 `SystemArchitecture.md` §3.2 措辞差异 | **采纳** | 新增决策点 **D7** |
| R13 | 建议修改 | 补充 `Docs/Environment/BuildAndRun.md` 至实施文件清单 | **采纳** | §7 |
| R14 | 建议修改 | 说明 `CheckCode.py --tidy` 会跳过独立模板工程 TU | **采纳** | §6.4 |
| R15 | 建议修改 | 明确当前归档与对外文档使用真实版本 `0.1.0` | **采纳** | D5、§6.1、§6.5 |
| R16 | 仅供参考 | 在 `docs/README.md` 说明模块 YAML `Related` 为仓库溯源字段 | **采纳** | §6.5 |
| R17 | 仅供参考 | `--verify` 复用 `ConsumerTest` 的 OpenGL 不可用 `SKIP` 语义 | **采纳** | §6.3 |
| R18 | 仅供参考 | 文档明示 Windows x64 / CMake ≥ 3.27 / MSVC `/MD[d]` / 不可混用 | **采纳** | §6.4、§6.5 |

### 8.2 第 2 轮独立复审（Grok 4.7，2026-12-27）

- **总体结论**：**修改后通过**（第 1 轮 `R01`～`R18` 全部已闭环，零必须修改项）
- **第 2 轮新发现问题及 Version 3 处理结果**：

| 编号 | 级别 | 摘要 | 处理 | 修订位置 |
|---|---|---|---|---|
| R2-01 | 建议修改 | `GetExecutableDirectory()`/`JoinPath()` 失败兜底与 `Utf8String` 存活期须覆盖 `Run()` | **采纳** | §6.4（明确失败回退 `"."` 且 `Utf8String` 驻留 `main()` 至 `Run()` 返回后） |
| R2-02 | 建议修改 | 仓库 `Docs/`/`Templates/` 与 SDK `docs/`/`templates/` 目录大小写差异 | **采纳** | §6.5（`Docs/SDK/*.md` 引用模板路径统一用反引号文字，不写跨目录相对链接） |
| R2-03 | 建议修改 | `ConsumerTest` 沿用 `MJQ_CONSUMER_ASSET_ROOT` 宏；`--verify` 须显式传解压前缀与 `CMAKE_BUILD_TYPE` | **采纳** | §6.2、§6.3 |
| R2-04 | 建议修改 | 已批准规范/架构文档（`DocumentationRules.md`、`BuildAndRun.md`、`SystemArchitecture.md`）须显式纳入关卡 2/3 授权 | **采纳** | §7 |
| R2-05 | 仅供参考 | 提醒 `Docs/SDK/*.md` 补齐 YAML 头部元数据并刷新 `AGENTS.md` 索引 | **采纳** | §6.5 |
| R2-06 | 仅供参考 | D7(a) 下模板与文档禁止示例直接链接 `MJQ::Core`～`MJQ::Runtime` | **采纳** | D7 |

## 9. 审批结论（负责人）

- **结论**：批准
- **日期**：2026-12-27
- **意见**：D1～D7 全按推荐项批准（含 D7(a) 维持静态导出面并在 `ADR-0013` 与 `SystemArchitecture.md` §3.2 记录差异；D6 根目录 `LICENSE` 暂缺，存在则打包、`ThirdPartyNotices.txt` 必选；D5 版本暂维持 `0.1.0`）。
- **授权**：授予 **L2 开发权限**；同意修改本方案第 7 节所列全部文件（含已批准文档 `Docs/Standards/DocumentationRules.md`、`Docs/Environment/BuildAndRun.md` 与 `Docs/Architecture/SystemArchitecture.md` §3.2）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-27 | 初版起草 | 完成 `REQ-0014` 关卡 1 确认后，基于现状实查与 3 个成熟项目对标起草阶段 2 技术方案 |
| 2 | 2026-12-27 | 全面吸收 Grok 4.7 第 1 轮交叉评审 R01–R18 意见，新增决策点 D7 并完善打包、验证与文档映射设计 | 完成第 1 轮交叉评审意见闭环 |
| 3 | 2026-12-27 | 吸收 Grok 4.7 第 2 轮复审（修改后通过）全部 6 条建议/参考意见（`R2-01`～`R2-06`） | 完成第 2 轮交叉评审收口，提交关卡 2 审批 |

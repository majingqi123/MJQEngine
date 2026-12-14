---
ID: PROP-0001
Version: 4
Level: L
Title: 第三方库管理与 CMake 工程组织方案
Summary: 正交对比依赖管理、CMake 生成器与测试框架，确定“默认源码入库、经评估允许特定库用官方预编译包” + Ninja Multi-Config + Catch2 v3 及完整工程/导出/编译/调试规范
ReadWhen: 评审、审批 PROP-0001 方案时；编写 ADR-0001 与实施 REQ-0001 最小工程骨架时
Status: Approved
Owner: MJQ
Created: 2026-12-11
Updated: 2026-12-14
Related: REQ-0001, PROP-0001-ThirdParty-Catch2.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Standards/DocumentationRules.md
---

# PROP-0001 第三方库管理与 CMake 工程组织方案

## 1. 问题

- **对应需求**：REQ-0001（版本 2，`Confirmed`）
- **要解决的问题**：在引擎正式编码前，确立满足“引入时联网、配置好本地环境后日常开发完全离线、第三方库引入工程内部管理”的依赖管理机制，确立兼顾 VS 2022/2026、CI 与静态检查工具链的 CMake 生成器与预设组织方式，确定顶层代码与资源目录结构、目标链接形态与 SDK 导出规范、纯运行时引擎的项目入口源码联合调试机制、工程级编译警告策略，以及 C++20 单元测试框架选型，并在批准后完成最小 CMake 工程与测试验证。
- **决策点**（正交拆解，负责人可独立拍板或按推荐组合批准）：
  1. **第三方库管理方式**：仓库内精简 Vendoring（`ThirdParty/`）、Git Submodule，还是离线缓存型 `FetchContent` / `vcpkg`？
  2. **CMake 生成器与 `CMakePresets.json` 策略**：`Ninja Multi-Config`、单配置 `Ninja`，还是 `Visual Studio 17 2022` 生成器？
  3. **单元测试框架选型**：`Catch2 v3`、`doctest`，还是 `GoogleTest`？（详见附件 [PROP-0001-ThirdParty-Catch2.md](PROP-0001-ThirdParty-Catch2.md)）
  4. **工程组织、链接形态与 SDK 导出规范**：顶层代码/资源目录、`MJQ::` 命名空间与模块聚合方式、默认静态库与单聚合 DLL 切换（`MJQ_BUILD_SHARED`）、静态库下私有依赖处理策略，以及 `MJQ_EXTERNAL_APP_DIR` / `PROJECT_IS_TOP_LEVEL` 双模式调试入口。
  5. **工程级编译选项与跨平台约定**：原生 `CMAKE_COMPILE_WARNING_AS_ERROR`、全局 `/utf-8` + `/Zc:__cplusplus` + `/Zc:preprocessor`、`CMAKE_CXX_COMPILER_FRONTEND_VARIANT` 判断、MSVC `/MD[d]` ABI 统一、Windows SDK 两层锁定校验机制，以及跨平台源码隔离规范。

## 2. 现状分析

- **代码与构建现状**：仓库当前处于阶段 0（AI 研发体系建设），尚无任何 C++ 源码、`CMakeLists.txt`、`CMakePresets.json` 或 `Source/`/`Tests/`/`ThirdParty/` 目录。根目录已存在 [.gitignore](../../.gitignore)（已忽略 `/build/`、`/out/`、`CMakeUserPresets.json`、`compile_commands.json`、`.vs/` 等）和 [.gitattributes](../../.gitattributes)（强制 `* text=auto eol=lf`）。
- **已批准的环境与项目约束**：
  - `ProjectOverview.md` 第 5、6、9 节：C++20、CMake、日常开发环境 Visual Studio 2022、首个平台 Windows（架构上保留跨平台能力）、最终交付形态为 **SDK（头文件、库文件、着色器与内置资源、API 文档）+ 天空盒项目模板**、GitHub Actions CI；“引擎开发与应用开发分离”（应用仅使用公共 API）。
  - `EnvironmentRequirements.md` E01–E08：Windows 10 22H2 / Windows 11 x64；VS 2022 17.14（MSVC 14.44）为基准且兼容 VS 2026（不承诺兼容 VS 2019），必装组件包含“适用于 Windows 的 C++ CMake 工具”；CMake 最低 **3.27**；文件 UTF-8 无 BOM、LF 换行、MSVC 使用 `/utf-8`；`clang-format` + `clang-tidy`（E08）；Windows SDK 版本号在 REQ-0001 暂不锁定，但需确定后续固定机制。
  - `Scope.md` 第 2 节：架构上避免可变全局状态与隐式单例，保持清晰模块边界以预留多线程渲染与可切换渲染管线。
  - `DocumentationRules.md` 第 2 节：引擎源码、示例、测试等目录结构由本 ADR 决定。

## 3. 调研

以下关键技术事实均来自官方手册与项目官方文档（A 级）或主流开源文档（B 级）：

| 结论 | 来源 | 可信度 |
|---|---|---|
| CMake 3.25 起 `add_subdirectory(... SYSTEM)` 将子目录非导入目标的头文件对外标记为系统包含路径（MSVC `/external:I` + `/external:W0`），避免**使用方**包含第三方头文件时触发 `/W4 /WX`；第三方自身 `.cpp` 不受引擎私有目标警告影响 | [CMake `add_subdirectory` 官方文档](https://cmake.org/cmake/help/latest/command/add_subdirectory.html)；[CMake `SYSTEM` 属性文档](https://cmake.org/cmake/help/latest/prop_tgt/SYSTEM.html) | A |
| CMake 3.24+ 原生提供 `CMAKE_COMPILE_WARNING_AS_ERROR` / `COMPILE_WARNING_AS_ERROR` 与 `--compile-no-warning-as-error` 覆盖标志；`CMAKE_CXX_COMPILER_FRONTEND_VARIANT`（值为 `MSVC` 或 `GNU`）可同时正确识别 `cl.exe` 与 `clang-cl` | [CMake `CMAKE_COMPILE_WARNING_AS_ERROR`](https://cmake.org/cmake/help/latest/variable/CMAKE_COMPILE_WARNING_AS_ERROR.html)；[CMake `CMAKE_CXX_COMPILER_FRONTEND_VARIANT`](https://cmake.org/cmake/help/latest/variable/CMAKE_LANG_COMPILER_FRONTEND_VARIANT.html) | A |
| CMake 3.24+ 的 `CMAKE_FIND_PACKAGE_REDIRECTS_DIR` 允许将子目录/本地依赖重定向满足上游 `find_package()` 调用；CMake 4.0 引入 `CMAKE_POLICY_VERSION_MINIMUM` 用于兼容声明了旧版 `cmake_minimum_required(< 3.5)` 的第三方库 | [CMake `CMAKE_FIND_PACKAGE_REDIRECTS_DIR`](https://cmake.org/cmake/help/latest/variable/CMAKE_FIND_PACKAGE_REDIRECTS_DIR.html)；[CMake `CMAKE_POLICY_VERSION_MINIMUM`](https://cmake.org/cmake/help/latest/variable/CMAKE_POLICY_VERSION_MINIMUM.html) | A |
| CMake 3.25+ 提供 `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT`（配合 `CMP0141`）可将 MSVC 调试信息设为 `Embedded`（`/Z7`），配合 `sccache` + `actions/cache` 实现无 `.pdb` 锁冲突的 CI 编译缓存 | [CMake `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT`](https://cmake.org/cmake/help/latest/variable/CMAKE_MSVC_DEBUG_INFORMATION_FORMAT.html) | A |
| `CMAKE_EXPORT_COMPILE_COMMANDS` 仅在 Makefile 与 Ninja 类生成器中有效，Visual Studio 生成器忽略它；CMake 3.26+ 为 `Ninja Multi-Config` 的 `compile_commands.json` 补充了 `output` 字段以区分多构型条目 | [CMake `CMAKE_EXPORT_COMPILE_COMMANDS`](https://cmake.org/cmake/help/latest/variable/CMAKE_EXPORT_COMPILE_COMMANDS.html) | A |
| `"Visual Studio 17 2022"` 生成器不识别仅有 VS 2026 的机器，而 `"Visual Studio 18 2026"` 需 CMake 4.2+（高于 E03 最低 3.27）；VS 2022 17.4+ 已修复早期 `Ninja Multi-Config` 在 IDE 下的启动项/构型切换对齐问题 | [CMake Generators 官方文档](https://cmake.org/cmake/help/latest/manual/cmake-generators.7.html)；[Microsoft Learn: CMake Presets in VS](https://learn.microsoft.com/en-us/cpp/build/cmake-presets-visual-studio) | A |
| 使用 Ninja + MSVC 时，`CMAKE_SYSTEM_VERSION` 不决定 Ninja 下的 Windows SDK 版本；SDK 由预初始化环境（`vcvarsall.bat x64 <sdk_ver> -vcvars_ver=14.44` 或 VS IDE）与 `WindowsSDKVersion` 环境变量决定，`strategy: external` 仅对 IDE 生效 | [Microsoft Learn: `vcvarsall.bat` 语法](https://learn.microsoft.com/en-us/cpp/build/building-on-the-command-line)；[CMake `cmake-presets(7)`](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html) | A |
| CMake `CMakePackageConfigHelpers`、`install(EXPORT ...)`、`GenerateExportHeader`（含 `STATIC_DEFINE`）与 `PROJECT_IS_TOP_LEVEL`（CMake 3.21+）支持可重定位 SDK 导出、静态/动态符号切换与子工程嵌入模式 | [CMake `CMakePackageConfigHelpers`](https://cmake.org/cmake/help/latest/module/CMakePackageConfigHelpers.html)；[CMake `GenerateExportHeader`](https://cmake.org/cmake/help/latest/module/GenerateExportHeader.html)；[CMake `PROJECT_IS_TOP_LEVEL`](https://cmake.org/cmake/help/latest/variable/PROJECT_IS_TOP_LEVEL.html) | A |
| Catch2 v3（`v3.16.1`，2026-10-08，`BSL-1.0`）的 `Catch.cmake` 位于 `extras/` 目录；Catch2 官方明确**不支持 Windows DLL（无导出注解）**，须强制静态编译；多线程下仅 `CHECK` 系列断言安全，`REQUIRE` 抛异常会中止子线程 | [Catch2 CMake 集成与 FAQ 文档](https://github.com/catchorg/Catch2/blob/devel/docs/cmake-integration.md) | A |
| `vcpkg` Manifest 离线模式须额外在仓库外配置 `X_VCPKG_ASSET_SOURCES`、`VCPKG_BINARY_SOURCES` 及 Git 注册表镜像（`x-block-origin`）并安装 vcpkg 本体 | [Microsoft Learn: Asset caching with vcpkg](https://learn.microsoft.com/en-us/vcpkg/consume/asset-caching)；[Offline Usage of vcpkg](https://learn.microsoft.com/en-us/vcpkg.helpers/offline-use) | A |

## 4. 候选方案（按核心决策点拆解）

为避免“打包绑定”导致单个决策的取舍连带否决其他独立选项，本节对**依赖管理**、**CMake 生成器**、**测试框架**分别列出候选方案，并在第 4.4 节给出各方案通用的**工程结构、编译策略、SDK 导出与调试入口规范**。

### 4.1 决策点一：第三方库管理方式

#### 方案 D1（推荐）：仓库内 `ThirdParty/` 精简管理（默认源码归档，经评估允许特定库用官方预编译包）
- **做法**：
  - **引入原则（默认源码 + 特例预编译）**：常规 C++ 开源库（如 `Catch2` 等）默认以源码形式进入 `ThirdParty/<Lib>/`，随引擎当前构型与 `/MD[d]` 统一编译。对于**纯 C ABI 或体量极大、且官方同时提供可用平台/构型（`Debug` + `Release`）预编译包**的特定库，经该库对应的 `ThirdPartyEvaluation` 专项批准后，允许以 `IMPORTED` 目标接入官方预编译 `.lib` / `.dll`（并配套解决 `.dll` 自动复制至 `bin/$<CONFIG>` 目录及构型映射问题）；系统级 SDK（如 `Windows SDK`、`Vulkan SDK`、`DX12`）仍走本机系统安装 + `find_package`，不进仓库。
  - **源码引入与裁剪流程**：引入源码库时先按 `ThirdPartyPolicy` 审查并列出其**完整传递依赖树**。首次联网获取官方稳定 Tag 归档后，先用上游原始 `CMakeLists.txt` 本地试配置一次确认全部引用目录（例如 Catch2 除 `src/`、`CMake/`、`LICENSE.txt`、`CMakeLists.txt` 外还必需 `extras/`），剔除上游大型测试/文档/示例资产后，按“**双提交法**”入库：① 先原样提交精简后的上游源码；② 如有本地修改，再单独提交补丁并同步导出 `.patch` 存档于 `ThirdParty/<Lib>/Patches/*.patch`，便于后续升级重放。阶段 1 在 `Scripts/` 提供 Python 导入/校验辅助脚本。
  - **元数据与体积管控**：每库保留 `LICENSE*` 与 `ThirdParty/<Lib>/Upstream.md`（PascalCase 命名），记录上游仓库 URL、Tag、Commit 哈希、**官方发布归档 SHA-256**、裁剪保留目录清单（或预编译包来源与构型清单）及补丁列表。源码库严禁顺带入库上游预编译二进制与大型测试媒体资产；设置重新评估阈值：**单库裁剪后（或经批准的预编译包）> 15 MB** 或 **`ThirdParty/` 总量 > 80 MB** 时须专项复审引入方式。`.gitattributes` 追加 `ThirdParty/** linguist-vendored`。
  - **菱形依赖与老旧库兼容**：① 统一通过选项关闭上游内置捆绑依赖（如 `ASSIMP_BUILD_ZLIB=OFF`），路由至 `ThirdParty/` 唯一一份；② 通过 CMake `CMAKE_FIND_PACKAGE_REDIRECTS_DIR` 或预先提供标准导入目标满足上游的 `find_package()` 调用；③ 引入前通过 `if(NOT TARGET ...)` 防止子工程模式下与父工程同名目标冲突；④ 若遇旧库 `cmake_minimum_required(< 3.5)` 在 CMake 4.x 下失败，优先通过 `Patches/` 升级或针对性设置 `CMAKE_POLICY_VERSION_MINIMUM`；⑤ `ThirdParty/**` 豁免项目 PascalCase 文件名、文档元数据与 `clang-format` / `clang-tidy` 检查（通过 `.clang-format` 配置 `DisableFormat`、`clang-tidy` 配置 `HeaderFilterRegex`）。
  - **CI 缓存策略**：因源码入库后每次 CI 干净构建需从头编译第三方库，在 GitHub Actions 中使用 `sccache` + `actions/cache` 缓存目标文件（通过 CMake `CMP0141` / `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT` 在 CI 设为 `Embedded` 即 `/Z7` 以兼容 `sccache`）；缓存键包含 OS/镜像版本、MSVC 工具链版本、预设名及 `ThirdParty/` 目录与构建配置哈希。
- **优点**：单次 `git clone` 即 100% 离线、零额外包管理器安装、本地打补丁直接可追溯、分支切换/历史回退零错位。
- **缺点**：增大主仓库 Git 历史体积（即使删库也无法消除历史对象），大型库升级时 diff 仍较大，需人工核查传递依赖与维护 `Patches/`。

#### 方案 D2：Git Submodule（挂载至 `ThirdParty/<Lib>`）
- **做法**：主仓库仅记录上游 commit gitlink，新机器初始化需执行 `git submodule update --init --recursive`，配置好本地后可离线开发，配合 `add_subdirectory(... SYSTEM)` 使用。
- **优点**：主仓库 Git 体积最小，第三方变更在主仓库 diff 中仅体现为单行哈希。
- **缺点**：新机克隆、切分支或 CI 若漏执行递归同步会直接失败或使用错位版本；本地打哪怕一行补丁都须另建 fork 或外挂 patch 脚本；国内网络批量同步多子模块/嵌套子模块稳定性差；依然需要人工处理菱形依赖与 CI 编译缓存。

#### 方案 D3：`vcpkg` Manifest 模式 + 离线资产/二进制缓存（或 `FetchContent` 离线缓存）
- **做法**：用 `vcpkg.json` + baseline 声明依赖，由开发机和 CI 预先联网并将下载资产与预编译包缓存至独立目录（`X_VCPKG_ASSET_SOURCES`、`VCPKG_BINARY_SOURCES`、`x-block-origin`），消费端走 `find_package()`。
- **优点**：自动解析复杂传递依赖与菱形依赖，二进制缓存复用效率高，适合大型复杂库。
- **缺点**：不符合“第三方库引入工程内部管理、零外挂工具离线开发”的目标——每台开发机须安装并维护 `vcpkg` 且在仓库外同步离线资产/二进制缓存与注册表镜像，仅 `git clone` 主仓库无法离线构建。

---

### 4.2 决策点二：CMake 生成器与 `CMakePresets.json`

#### 方案 G1（推荐）：`Ninja Multi-Config` 作为统一基准生成器
- **做法**：
  - 使用 VS“适用于 Windows 的 C++ CMake 工具”（E02 必装项）内置的 `ninja.exe`，无需额外安装构建工具；支持在单一构建目录 `${sourceDir}/out/b/${presetName}`（短路径以规避 Windows 260 字符路径限制）下同时构建 `Debug`、`Release`、`RelWithDebInfo`（显式设 `CMAKE_CONFIGURATION_TYPES` 与 `CMAKE_DEFAULT_BUILD_TYPE`），`testPresets` 显式指定 `configuration`。
  - 开启 `CMAKE_EXPORT_COMPILE_COMMANDS=ON` 生成含 `output` 字段的多构型 `compile_commands.json`（后续 E08 `clang-tidy` 规定以 `Debug` 构型条目或专用单配置辅助预设执行，避免重复分析）。
  - **Windows SDK 两层锁定机制**（替代原先不准确的 `CMAKE_SYSTEM_VERSION`）：① **选定层**：命令行/CI 通过 `vcvarsall.bat x64 <sdk_ver> -vcvars_ver=14.44`（若未锁定则省略 `<sdk_ver>`）激活指定 SDK，IDE 侧通过 VS 环境管理；② **校验层**：CMake 提供缓存变量 `MJQ_REQUIRED_WINDOWS_SDK`（当前置空，暂不锁定具体版本号），非空时在配置期校验 `$ENV{WindowsSDKVersion}` 是否匹配，不匹配立即报错中止。
  - **CI 策略**：GitHub Actions 固定 `runs-on: windows-2022`（不使用会漂移的 `windows-latest`），通过 VS 安装路径调用 `vcvarsall.bat` 初始化 MSVC 14.44 与内置 Ninja（避免未经审批引入第三方 Action；如后续改用第三方 Action 须按 Commit SHA 固定），脚本首步检查 `cl`、`ninja` 与 SDK 版本。
  - **基准 CMake 版本**：遵循 E03 最低 `3.27`，阶段 3 实测覆盖本地基准版本与 CI 镜像实际版本（后续有 VS 2026 环境时补充测试）。
- **优点**：同一预设同时兼容 VS 2022、VS 2026、命令行与未来 Linux；多构型免重配置切换；支持输出 `compile_commands.json` 供 `clang-tidy` 使用；并行编译快。
- **缺点**：脱离 VS IDE 的普通命令行必须先初始化 MSVC 环境（Developer PowerShell / `vcvarsall.bat`），因为 `strategy: external` 仅由 IDE 识别；不生成传统 `.sln` 文件；VS 2022/2026 下 Multi-Config 的构型切换/F5/测试发现需在阶段 3 实测验证（若实测发现 IDE 集成缺陷，则退回方案 G2）。

#### 方案 G2：单配置 `Ninja`（按构型拆分 `ninja-debug` / `ninja-release` / `ninja-relwithdebinfo` 预设）
- **做法**：Microsoft Learn 官方示例默认形式，每个构型对应独立的 `binaryDir` 与配置预设。
- **优点**：VS IDE、VS Code、`clangd`、`clang-tidy` 对单配置 `compile_commands.json` 兼容性最稳妥，路径也更扁平。
- **缺点**：每新增一种平台/编译选项组合，构型预设数量乘以 3；切换 Debug/Release 需切配置预设并占用多份完整构建缓存（含重复编译的第三方库）。

#### 方案 G3：`Visual Studio 17 2022`（MSBuild 原生生成器）
- **做法**：生成原生 `.sln` / `.vcxproj`，无需预初始化终端环境变量即可直接 `cmake --build`。
- **优点**：传统 VS 用户最熟悉。
- **缺点**：与 E02（兼容 VS 2026）及 E08（`clang-tidy`）存在直接冲突——仅有 VS 2026 的机器报错，VS 2026 生成器需 CMake 4.2+（超过 E03 最低 3.27），且 MSBuild 生成器完全忽略 `CMAKE_EXPORT_COMPILE_COMMANDS`，也无法跨平台到 Linux。

---

### 4.3 决策点三：单元测试框架选型

采用正交独立评估（完整对比表见 [PROP-0001-ThirdParty-Catch2.md](PROP-0001-ThirdParty-Catch2.md) 第 4 节）：
- **方案 T1（推荐）：`Catch2 v3`（`v3.16.1`，`BSL-1.0`）**——支持 `SECTION`、`GENERATE` 参数化、浮点匹配器、内置 `BENCHMARK` 与 `Catch2::Catch2WithMain` / `catch_discover_tests()`；缺点是源码体积与首次静态库编译耗时高于 `doctest`，且多线程测试仅 `CHECK` 安全（`REQUIRE` 不可在子线程调用），死亡测试需后续断言模块提供回调钩子。
- **方案 T2：`doctest`（`v2.5.3`，`MIT`）**——单头文件极简体积、编译极快、支持 `SUBCASE` / `Approx` / `TEST_CASE_TEMPLATE` / `doctest::doctest_with_main` 及全断言宏线程安全；缺点是缺少 `GENERATE` 数据生成器、丰富匹配器与基准测试，且同样无原生死亡测试。
- **方案 T3：`GoogleTest`（`v1.18.0`，`BSD-3-Clause`）**——自带 `GoogleMock` 与原生 Death Test，企业生态最广；缺点是头文件/宏体量重、编译耗时高、`BSD-3` 含姓名背书条款。

---

### 4.4 统一工程规范（目录、目标、链接形态、SDK 导出、编译选项与调试入口）

以下工程规范作为统一基线，适用于上述推荐组合：

1. **顶层目录结构与资源规划**：
   - `CMake/`：公共构建模块、编译选项、依赖接入、导出配置模板；
   - `Source/`：引擎源码按模块划分子目录，模块内分离 `Include/`（公共头文件，**强制仅使用 ASCII 字符**）与 `Src/`（私有实现与私有头）；平台相关源码统一置于模块内 `Src/Platform/<Platform>/`，CMake 条件判断统一采用 `if(WIN32)` / `elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")`；
   - `Assets/` 与 `Shaders/`：引擎内置运行时资源与着色器（构建期复制到 `bin/$<CONFIG>/...`，安装期部署至 `share/MJQEngine/`）；
   - `Tests/`：单元测试代码与 `Tests/Assets/`（小体积测试夹具/参考图，**不进入 SDK 安装树**）；
   - `Examples/`：引擎示例与未来天空盒项目模板原型（如 `Examples/SkyboxTemplate/`）；
   - `ThirdParty/`：内部托管第三方源码；
   - `Scripts/`：阶段 1 起存放文档、环境、导入辅助 Python 脚本（E07）。

2. **目标规范、链接形态（`MJQ_BUILD_SHARED`）与 SDK 导出**：
   - **目标命名与依赖边界**：内部目标名如 `MJQCore`，统一设置 `EXPORT_NAME`（如 `Core`）并建立 `add_library(MJQ::Core ALIAS MJQCore)`，保证构建期与安装后 `MJQ::` 名称完全一致。定义统一对外入口目标 `MJQ::Engine`：**静态模式下**聚合必要运行时模块供应用/示例一键链接，**动态模式下**编译为**单一共享库 `MJQEngine.dll`**（引擎内部各模块在动态模式下可先以 `OBJECT` 库组织保持清晰模块源码边界，最终链接为单一 DLL，避免多 DLL 静态状态分裂违反 `Scope.md` 第 2 节，同时把私有静态第三方库隐藏在 DLL 内部）；引擎内部模块之间互相引用具体模块目标，**禁止互相链接聚合目标 `MJQ::Engine`**，以防削弱依赖方向控制。
   - **第三方库隔离与 `GenerateExportHeader`**：**绝不修改全局 `BUILD_SHARED_LIBS`**；在 `CMake/Dependencies.cmake` 中使用 `block(SCOPE_FOR VARIABLES)` 显式令 `BUILD_SHARED_LIBS=OFF`，确保 `Catch2` 等第三方库始终静态编译。启用 `GenerateExportHeader` 时配置 `STATIC_DEFINE MJQENGINE_STATIC_DEFINE`：静态模式下通过 `$<$<NOT:$<BOOL:${MJQ_BUILD_SHARED}>>:MJQENGINE_STATIC_DEFINE>` 将该宏作为 `PUBLIC` 编译定义传给使用方，防止消费端误展开为 `dllimport`。动态模式下公共 ABI 类避免直接暴露 STL 成员（如采用 PIMPL 或稳定 ABI 封装），不全局屏蔽 MSVC `C4251`。
   - **多构型安装与 ABI 约定**：设置 `CMAKE_DEBUG_POSTFIX` 为 `d`（防止 `Debug`/`Release` 安装到同一前缀时覆盖库文件）；统一 `CMAKE_MSVC_RUNTIME_LIBRARY` 为 `"MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"`（`/MD` 与 `/MDd`）；通过 `CMakePackageConfigHelpers` + `install(EXPORT ...)` 导出 `MJQEngineConfig.cmake`；**静态 SDK 模式下**，后续引入的被引擎私有静态依赖的第三方库须随引擎统一导出或封装隔离策略（并附 `ThirdPartyNotices`），在各模块引入第三方库时做专项复核。

3. **工程级编译选项与警告策略**：
   - **C++20 特性与前端识别**：所有引擎目标直接设置 `target_compile_features(... PUBLIC cxx_std_20)` 与 `CXX_EXTENSIONS OFF`（使导出后的 SDK 使用方也能继承 C++20 要求）；编译前端判断统一使用 `CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC"`（及 C 语言对应变量），以同时兼容 `cl.exe` 与 `clang-cl`。
   - **严禁全局污染警告选项，规范全局编码**：**禁止**在根 `CMakeLists.txt` 使用全局 `add_compile_options` 或 `CMAKE_CXX_FLAGS` 注入警告选项。仅在 `PROJECT_IS_TOP_LEVEL` 时对 MSVC 前端全局施加 `/utf-8`（同时作用于 C 与 CXX 源码及第三方库，避免中文 Windows 936 代码页产生 C4819 警告与字符串转码错误）。
   - **私有警告目标与导出隔离**：内部接口目标 `MJQBuildOptions` 包含 `/W4`、`/Zc:__cplusplus`、`/Zc:preprocessor`（`/std:c++20` 已隐含 `/permissive-`）；Linux/GCC/Clang 预留 `-Wall -Wextra -Wpedantic`。引擎目标链接方式必须写为 `target_link_libraries(MJQCore PRIVATE $<BUILD_INTERFACE:MJQBuildOptions>)`，防止 `install(EXPORT)` 报错要求导出私有目标。使用 CMake 3.24+ 原生 `CMAKE_COMPILE_WARNING_AS_ERROR`（默认值设为 `${PROJECT_IS_TOP_LEVEL}`），支持命令行 `--compile-no-warning-as-error` 临时关闭。平台相关库目标上单独定义 `NOMINMAX`、`WIN32_LEAN_AND_MEAN`（及按需 `UNICODE`）。
   - **第三方库隔离机理**：第三方库源码不受 `/W4 /WX` 影响的根本原因是警告选项仅挂载于引擎私有目标（`MJQBuildOptions`）而非全局生效；`add_subdirectory(... SYSTEM)` 负责将第三方头文件标为系统包含路径（`/external:I`），屏蔽头文件引入时的警告。对于测试代码因 Catch2 宏展开偶发触发的警告，仅允许在测试目标上按特定警告编号局部抑制，禁止关闭全局 `/W4`。

4. **纯运行时引擎的运行入口与源码级联合调试机制**：
   - 顶层开关使用 `option(MJQ_BUILD_TESTS "..." ${PROJECT_IS_TOP_LEVEL})` 与 `option(MJQ_BUILD_EXAMPLES "..." ${PROJECT_IS_TOP_LEVEL})`，使用 `enable_testing()`（避免 `include(CTest)` 产生多余 Dashboard 目标）。
   - **入口 1（内置示例）**：`Examples/` 下可执行目标链接 `MJQ::Engine`，在 VS 中直接选为启动项调试。
   - **入口 2（挂载外部调试项目）**：根 `CMakeLists.txt` 提供 `set(MJQ_EXTERNAL_APP_DIR "" CACHE PATH "...")`（开发者可写入已被 `.gitignore` 忽略的 `CMakeUserPresets.json`），非空且存在 `CMakeLists.txt` 时自动 `add_subdirectory` 纳入工作区，实现修改引擎代码后一键 F5 启动外部项目并单步步入 `Source/` 源码；外部项目不进 `install(EXPORT)`，且不受 `MJQBuildOptions` 的 `/W4 /WX` 约束；以工程约定限制其只调用公开接口，并由阶段 3 的**独立安装后使用方测试**兜底验证公共 API 自足性（`ProjectOverview.md` 第 9.7 节）。
   - **入口 3（子工程反向嵌入）**：当外部项目自身调用 `add_subdirectory(MJQEngine)` 时，利用 `PROJECT_IS_TOP_LEVEL` 自动关闭引擎自身测试、安装与 `/WX` 默认强制，并向外暴露与 `find_package(MJQEngine)` 完全一致的 `MJQ::Engine` 别名目标；外部项目只需写 `if(NOT TARGET MJQ::Engine) find_package(MJQEngine REQUIRED) endif()` 即可无缝切换“挂载调试 / 子工程嵌入 / 已安装 SDK”三种模式（文档中注明子工程模式下运行时 DLL 部署由父工程负责）。
   - **统一输出目录**：仅在 `PROJECT_IS_TOP_LEVEL` 时设置 `CMAKE_RUNTIME_OUTPUT_DIRECTORY` 为 `${CMAKE_BINARY_DIR}/bin/$<CONFIG>`，保证动态库模式下 DLL 与所有可执行文件（测试、示例、外部挂载项目）同目录，F5 调试零障碍。

## 5. 正交维度对比与推荐组合

### 5.1 第三方库管理对比

| 维度 | D1（推荐）：精简 Vendoring + 双提交补丁 | D2：Git Submodule | D3：vcpkg 离线缓存 |
|---|---|---|---|
| **日常离线与零外挂** | **极高**：`git clone` 一次即完全离线，不装额外工具 | **中高**：需记住递归同步，切分支易错位 | **低**：依赖外部 `vcpkg` 安装与仓库外缓存目录同步 |
| **本地打补丁与升级** | **直接**：双提交 + `Patches/*.patch` 清晰可追溯；但仓库历史体积增长 | **较麻烦**：本地改一行需维护 fork 或外挂脚本；仓库体积最小 | **受限**：受制于 vcpkg port 与内部镜像维护 |
| **菱形依赖与构建缓存** | 须关闭上游内置依赖并配 `CMAKE_FIND_PACKAGE_REDIRECTS_DIR`；CI 靠 `sccache` + `/Z7` | 同 D1 | 自动解析传递依赖，自带二进制缓存 |

### 5.2 生成器与预设对比

| 维度 | G1（推荐）：Ninja Multi-Config | G2：单配置 Ninja | G3：Visual Studio 17 2022 |
|---|---|---|---|
| **VS 2022 / VS 2026 / Linux 兼容** | **全兼容**（同一预设） | **全兼容**（但预设数量×3） | **冲突**（不兼容仅装 VS 2026 的机器与 Linux） |
| **`compile_commands.json`（E08）** | **支持**（需约定单一分析构型） | **支持**（单构型最纯粹） | **不支持**（MSBuild 忽略） |
| **多构型切换与开发体验** | 单构建树直接切 Debug/Release/RelWithDebInfo；命令行须先跑 `vcvarsall` | 每切一次构型用独立构建目录 | 原生 `.sln`，免终端预初始化环境 |

### 5.3 单元测试框架对比摘要（详见附件）

| 维度 | T1（推荐）：Catch2 v3 | T2：doctest | T3：GoogleTest |
|---|---|---|---|
| **许可证与体积** | `BSL-1.0`；源码较轻（含 `extras/`，高于 doctest） | `MIT`；单头文件极小 | `BSD-3`（含背书条款）；体量较大 |
| **编译速度** | 首编静态库略慢，增量快 | **最快** | 较慢（重宏/重模板） |
| **3D 引擎测试能力** | `SECTION`、`GENERATE` 参数化、浮点匹配器、微基准测试 | `SUBCASE`、`Approx`、模板测试（缺生成器/基准测试） | `GoogleMock` 打桩、原生 Death Test |
| **多线程断言** | `CHECK` 安全（`REQUIRE` 不可在子线程调用） | 全断言宏线程安全（同样避开子线程 `REQUIRE`） | 线程安全（受平台配置影响） |

## 6. 推荐方案

- **推荐组合**：**D1（仓库内精简 Vendoring）+ G1（`Ninja Multi-Config`）+ T1（`Catch2 v3`）+ 第 4.4 节统一工程规范**。
- **核心理由**：完美契合“工程内部管理第三方库、一次拉取日常离线开发”的需求，统一兼容 VS 2022/2026、Linux 与 `clang-tidy`，且以正交设计清晰隔离了静态/动态导出、调试入口与编译选项边界。
- **风险与兜底**：若阶段 3 在 VS IDE 实测中发现 `Ninja Multi-Config` 对测试资源管理器或构型切换支持不如预期，按 R09 预设回退路径立即切换为 **G2（单配置 `Ninja`）**；若后续单库体积突破 15 MB 或总量突破 80 MB 门槛，按规则重新专项评估。

## 7. 实施概要（批准并取得 L2 授权后执行）

- **涉及文件**：
  - 根配置：`CMakeLists.txt`、`CMakePresets.json`、`.gitattributes`（追加 `ThirdParty/** linguist-vendored`）
  - 构建模块：`CMake/CompilerOptions.cmake`、`CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in`
  - 第三方库：`ThirdParty/Catch2/`（`v3.16.1`，按试配置确认的清单保留 `src/`、`CMake/`、`extras/`、`CMakeLists.txt`、`LICENSE.txt`）与 `ThirdParty/Catch2/Upstream.md`
  - 最小可验证引擎目标：`Source/CMakeLists.txt`、`Source/Core/Include/MJQ/Core/EngineInfo.hpp`（纯 ASCII 公开头）、`Source/Core/Src/EngineInfo.cpp`（含 UTF-8 最小构建信息验证，不实现业务模块）
  - 预留目录：`Assets/` / `Shaders/`、`Examples/MinimalApp/`（最小控制台验证入口）、`Tests/CMakeLists.txt`、`Tests/SmokeTests.cpp`、`Scripts/`（如有）
  - 文档联动：`Docs/Decisions/ADR-0001-BuildAndDependencyManagement.md`、`Docs/Environment/EnvironmentRequirements.md`（确认 E02/E03/E04 与 `MJQ_REQUIRED_WINDOWS_SDK` 口径一致性）
- **验证清单（阶段 3～4）**：
  1. **静态与动态双模式构建测试**：分别在 `MJQ_BUILD_SHARED=OFF` 与 `ON`、`Debug` / `Release` / `RelWithDebInfo` 下配置、编译（开启原生警告视为错误零警告）并运行 `ctest`；
  2. **VS IDE 与命令行实测**：验证 `Ninja Multi-Config` 在 VS 2022 17.14（及具备条件的环境）中构型切换、F5 启动 `Examples/MinimalApp` 步入 `Source/` 源码以及 Catch2 测试发现；
  3. **独立安装使用方端到端测试**：执行 `cmake --install` 到临时前缀（含 `d` 后缀与资源目录），确认安装树**无任何 Catch2 文件**，并在**完全独立的外部测试工程目录**中通过 `find_package(MJQEngine REQUIRED)` 完成编译、链接与运行；
  4. **外部项目挂载调试验证**：通过 `MJQ_EXTERNAL_APP_DIR` 挂载临时外部工程（测试后清理），验证可联合编译并运行调用 `MJQ::Engine`；
  5. **离线配置与重构测试**：在断网/离线状态下清除构建目录后重新配置编译测试全通过。

## 8. 交叉评审意见（L 级）

- **评审模型**：Claude Opus 5.5 Medium（独立只读会话，依据 `AI/Roles/Reviewer.md`）
- **评审结论**：修改后通过（共提出 R01～R34 共 34 条意见，其中必须修改 9 项：R01–R04、R08、R15–R18；建议修改 17 项；仅供参考 8 项）。
- **评审意见摘要与处理记录**：

| 编号 | 意见摘要 | 处理 | 说明 |
|---|---|---|---|
| R01 | Catch2 裁剪清单漏了 `extras/`（含 `Catch.cmake`） | **已采纳** | 已将 `extras/` 列入保留清单，并在 D1 制定“先试配置确认路径再裁剪”原则 |
| R02 | 菱形依赖缺具体机制（内置开关与 `find_package` 重定向） | **已采纳** | 已在 D1 明确关闭内置依赖 + `CMAKE_FIND_PACKAGE_REDIRECTS_DIR` + 传递依赖树审查 |
| R03 | 静态库 SDK 下私有依赖第三方库的导出与符号冲突风险 | **已采纳** | 已在第 4.4 节第 2 条明确静态导出/动态单 DLL 隐藏策略与后续复核机制 |
| R04 | 缺失需求卡要求的 CI 缓存策略 | **已采纳** | 已在 D1 补充 `sccache` + `actions/cache` + `CMP0141` (`/Z7`) 及缓存键设计 |
| R05 | 仓库体积缺少量化阈值与二进制禁令 | **已采纳** | 已补充禁止预编译二进制入库，设定单库 15 MB / 总量 80 MB 重新评估阈值 |
| R06 | 本地补丁无法自动重放、校验字段不明确 | **已采纳** | 已确定双提交法 + `Patches/*.patch` + 官方归档 SHA-256 + 阶段 1 导入脚本 |
| R07 | `ThirdParty/` 豁免命名/格式/静态检查与 `UPSTREAM.md` 命名冲突 | **已采纳** | 已明确 `ThirdParty/**` 豁免规则并将文件名改为 PascalCase 的 `Upstream.md` |
| R08 | Ninja 下 `CMAKE_SYSTEM_VERSION` 不能锁定 Windows SDK | **已采纳** | 已核实并更正为 `vcvarsall.bat` 选定 + `MJQ_REQUIRED_WINDOWS_SDK` 校验两层机制 |
| R09 | 缺少单配置 `Ninja` 与 `Ninja Multi-Config` 对比及 VS IDE 实测验收 | **已采纳** | 已增加对比（G1 vs G2）与阶段 3 VS IDE 实测及退回条款 |
| R10 | 缺少基准 CMake 版本及 CMake 4.x 兼容老旧三方库策略 | **已采纳** | 已明确最低 3.27 + 实测版本覆盖与 `CMAKE_POLICY_VERSION_MINIMUM` 对策 |
| R11 | `strategy: external` 命令行无效，CI 初始化与固定镜像缺失 | **已采纳** | 已明确 `runs-on: windows-2022`、命令行/CI `vcvarsall` 初始化与首步工具检测 |
| R12–R14 | `compile_commands.json` 多构型条目、短路径 `out/b/`、`RelWithDebInfo` | **已采纳** | 已全部吸纳至 G1 与第 4.2 节 |
| R15 | `MJQBuildOptions` 私有链接会导致 `install(EXPORT)` 报错且 C++20 传不出 | **已采纳** | 已改为 `$<BUILD_INTERFACE:MJQBuildOptions>` 与 `PUBLIC cxx_std_20` |
| R16 | `MJQ_BUILD_SHARED` 多处缺口（全局开关误伤 Catch2、`*_STATIC_DEFINE`、C4251、DLL 粒度、缺失测试） | **已采纳** | 已核实 Catch2 不支持 Windows DLL；全部补齐单聚合 DLL、`block()` 隔离开关、`STATIC_DEFINE` 与双模式测试 |
| R17 | 缺少着色器、内置资源、测试资产与天空盒模板目录规划 | **已采纳** | 已补充 `Assets/`、`Shaders/`、`Tests/Assets/` 与 `Examples/SkyboxTemplate/` 规划 |
| R18 | 缺少安装后独立使用方测试、`DEBUG_POSTFIX` 与 `/MD[d]` ABI 约定 | **已采纳** | 已全部纳入第 4.4 节第 2 条与第 7 节验证清单 |
| R19 | “外部项目只见公开头/不受 `/WX` 约束”缺机制保证 | **已采纳** | 已修正措辞为约定 + 安装使用方测试兜底，并禁止顶层 `add_compile_options` |
| R20 | `MJQ::Engine` 性质未定义、缺 `EXPORT_NAME` 与防内部模块反向依赖约束 | **已采纳** | 已明确聚合/单 DLL 定位、`EXPORT_NAME` 与禁止内部模块互链 `MJQ::Engine` |
| R21 | 子工程模式下重名冲突、`/WX` 默认值与 DLL 部署说明 | **已采纳** | 已增加 `if(NOT TARGET ...)`、`/WX` 默认 `${PROJECT_IS_TOP_LEVEL}` 与文档说明 |
| R22 | 缺少跨平台源码组织与 CMake 条件判断约定 | **已采纳** | 已补充 `Src/Platform/<Platform>/` 与 `WIN32` / `CMAKE_SYSTEM_NAME` 规范 |
| R23 | 缺少 `MJQ_BUILD_TESTS` 显式开关及改用 `enable_testing()` | **已采纳** | 已在第 4.4 节第 4 条补充 |
| R24 | `SYSTEM` 隔离开关与“第三方不受 `/WX` 影响”理由表述错误且附件前后矛盾 | **已采纳** | 已全面更正理由并同步修订 Catch2 评估附件第 6 节 |
| R25 | `/utf-8` 需全局作用于 C/CXX（含三方库）且公共头文件限纯 ASCII | **已采纳** | 已修改为顶层全局施加 `/utf-8` 并规定公共头文件仅用 ASCII |
| R26–R28 | 补 `/Zc:__cplusplus`、`/Zc:preprocessor`、Windows 宏、原生 `CMAKE_COMPILE_WARNING_AS_ERROR`、`FRONTEND_VARIANT` | **已采纳** | 已全部吸纳（采用原生 `CMAKE_COMPILE_WARNING_AS_ERROR`，兼容 `clang-cl`） |
| R29–R31 | Catch2 vs doctest 对比公平性、多线程/死亡测试、发布日期与来源等级标注 | **已采纳** | 已在附件 [PROP-0001-ThirdParty-Catch2.md](PROP-0001-ThirdParty-Catch2.md) 中逐项修订补齐 |
| R32 | 三大决策不宜打包绑定，应允许正交选择 | **已采纳** | 已重构第 4、5 节为 D/G/T 正交对比结构 |
| R33–R34 | 验证安装目录无 Catch2；修正头部 `Related` 相对路径格式 | **已采纳** | 已补入第 7 节验证项并修改头部 `Related` 字段 |

## 9. 审批结论（负责人）

- **结论**：修改后批准
- **意见**：
  1. 依赖管理规则调整为“默认源码、经评估允许特定库用官方预编译包”；
  2. 批准推荐组合 **D1（经上述调整）+ G1（`Ninja Multi-Config`）+ T1（`Catch2 v3`）+ 第 4.4 节统一工程规范**，形成 `ADR-0001`。
- **授权**：已进入阶段 2 收口与 `ADR-0001` / 实施计划生成；正式编码与文件修改前须在关卡 3 确认 `TaskList.md` 允许修改文件范围与 **L2 开发权限**。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-11 | 初版 | 基于 REQ-0001（版本 2）完成调研与 3 组方案对比，等待负责人同意发起交叉评审 |
| 2 | 2026-12-11 | 补充纯运行时引擎的项目入口源码调试机制（`Examples/`、`MJQ_EXTERNAL_APP_DIR`、`PROJECT_IS_TOP_LEVEL`、统一 `bin/$<CONFIG>` 输出目录） | 采纳负责人审阅前补充意见，完善无 GUI 运行时引擎的日常运行与调试入口设计 |
| 3 | 2026-12-14 | 按交叉评审意见（R01–R34）全面修订并完成 A/B 级来源核实；正交拆分依赖/生成器/测试框架决策；补全 SDK 导出、共享库、CI 缓存、Windows SDK 校验与测试思路 | 响应 Claude Opus 5.5 Medium 独立交叉评审意见，提交负责人关卡 2 审批 |
| 4 | 2026-12-14 | 调整 D1 为“默认源码、经评估允许特定库用官方预编译包”；记录负责人关卡 2 批准结论，状态更新为 `Approved` | 响应负责人拍板意见并完成关卡 2 审批定稿 |

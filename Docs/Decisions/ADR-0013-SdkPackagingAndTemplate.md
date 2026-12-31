---
ID: ADR-0013
Title: 1.0 SDK 打包、天空盒项目模板与配套文档
Summary: 确定采用增强 CMakePackageConfigHelpers 导出、纯标准库 Scripts/PackageSdk.py 双形态打包、Templates/SkyboxTemplate/ 与 Docs/SDK/ 交付 1.0 SDK 并闭环 TD-0001
ReadWhen: 维护 SDK 打包脚本、CMake 包导出、项目模板或 SDK 配套文档时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: PROP-0014, REQ-0014, ADR-0001, ADR-0003, ADR-0004, ADR-0012
Supersedes:
SupersededBy:
---

# ADR-0013 1.0 SDK 打包、天空盒项目模板与配套文档

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 阶段 2 全部 8 个运行时模块（`Core`、`Platform`、`RHI`、`Debug`、`Resource`、`Scene`、`Renderer`、`Runtime`）均已验收实现，但仓库仅有最小 `CMake/PackageConfig.cmake` 导出骨架，缺乏可复现的 SDK 打包工具、独立天空盒项目模板与面向人类及 AI 消费的配套文档；同时 `TD-0001`（静态 SDK 导出依赖复核与 `ThirdPartyNotices.txt` 汇总）待闭环。

## 2. 要解决的问题

1. 确定可复现的 1.0 SDK 打包机制、归档命名、目录布局与多构型共存/残留拦截规则。
2. 增强 `MJQEngineConfig.cmake` 可重定位导出变量与消费端 `Shaders/`、共享 DLL 自动部署机制。
3. 确定独立天空盒项目模板的存放路径、运行期资源根解析契约与分层验收方式。
4. 确定面向应用开发者与 AI 消费的 SDK 配套文档归属与 `DocumentationRules.md` §11.6 映射。
5. 明确静态 SDK 导出目标面与 `SystemArchitecture.md` §3.2 现行措辞的差异。

## 3. 候选方案

详细论证、来源与成熟项目对标（Google Filament `v1.54.5`、Diligent Engine `v2.5.6`、SDL3 `3.2.4`）见 [PROP-0014](../../Work/Proposals/PROP-0014-SdkPackagingAndTemplate.md)：

- **方案 A**：增强 CMake 导出 + 纯标准库 `Scripts/PackageSdk.py` + `Templates/SkyboxTemplate/` + `Docs/SDK/`。
- **方案 B**：纯 CPack（`ZIP` 生成器）。
- **方案 C**：私有包管理器（`vcpkg` Overlay Port / Conan）。

## 4. 方案对比

| 维度 | 方案 A（胜出） | 方案 B（纯 CPack） | 方案 C（`vcpkg` / Conan） |
|---|---|---|---|
| 性能 / 打包效率 | 支持 `--skip-build` 复用 `out/b/`，纯标准库秒级打包 | 快，但多构型合并需外挂脚本 | 引入额外元数据与缓存开销 |
| 开发与维护成本 | 低（复用预设与 `install()`，单文件标准库 Python） | 中（后处理逻辑散落 CMake/CPack 宏） | 高（须维护额外 recipe） |
| 架构与离线兼容性 | 严格遵循 `ADR-0001`、`ADR-0003`、`ADR-0004` | 难以一站式完成干净 staging 与隔离验证 | 冲突（违背 `ADR-0001` 离线零外挂） |

## 5. 决策

- **采用**：**方案 A**，并落实 D1～D7 决策：
  1. **D1（命名、布局与多构型共存）**：归档命名 `MJQEngine-SDK-<version>-windows-x64-<static|shared>.zip`（含同名顶层目录），默认支持 `Debug` + `Release` 共存（依托 `CMAKE_DEBUG_POSTFIX="d"`）。每个 variant 使用一次性干净 staging 前缀，拒绝同时打包 `Release` + `RelWithDebInfo`，并校验请求构型齐全且未请求构型零残留。1.0 SDK 不分发 `.pdb`。
  2. **D2（可重定位导出与自动部署）**：`CMake/MJQEngineConfig.cmake.in` 通过 `PATH_VARS` 与 `set_and_check` 导出 `MJQEngine_DATA_DIR`（`share/MJQEngine`）、`MJQEngine_SHADERS_DIR`（`share/MJQEngine/Shaders`）及 `MJQEngine_IS_SHARED`（不对可能为空的 `Assets/` 做断言）。模板与 `Tests/ConsumerTest` 均通过 `POST_BUILD` 自动拷贝 `Shaders/`；共享模式下（以 `get_target_property(... TYPE)` 判定 `SHARED_LIBRARY`）使用 `cmake -E copy -t $<TARGET_FILE_DIR:tgt> $<TARGET_RUNTIME_DLLS:tgt>` + `COMMAND_EXPAND_LISTS` 自动部署 DLL。
  3. **D3（独立天空盒模板与分层验收）**：置于 `Templates/SkyboxTemplate/` 并随 SDK 打包至 `templates/SkyboxTemplate/`（纯色天空盒 + 调试网格/坐标轴 + ESC 退出，零大贴图）。`Main.cpp` 优先通过 `MJQ::Platform::FileSystem::GetExecutableDirectory()` 解析 `<exeDir>/Shaders`（失败或缺失回退 `"."`，`Utf8String` 驻留至 `Run()` 返回后）。自动化 `--verify` 覆盖解压验证、文档链接校验、模板与 `ConsumerTest` 编译部署及 `ConsumerTest` 无头运行（含 GPU 缺失 `SKIP`）；窗口显示与 ESC 退出交人工验收。
  4. **D4（SDK 配套文档）**：仓库内新增 `Docs/SDK/`（`QuickStart.md`、`ApiOverview.md`、`KnownLimitations.md`，零 Doxygen CLI 依赖），打包进 SDK `docs/SDK/` 并保留 `docs/Architecture/Modules/`、`docs/Project/FeatureCapabilities.md`（打包期重写指向包外的相对链接为纯文本）与自动生成的 `docs/README.md`；`Docs/SDK/*.md` 引用模板统一使用反引号代码路径。
  5. **D5（版本号时机）**：当前 `CMakeLists.txt` 与 `BuildInfo.cpp` 为 `0.1.0`，本次不修改 `Source/Core/`，归档与对外文档统一使用真实版本 `0.1.0`，待 1.0 全部完成标准通过后再升版。
  6. **D6（根目录 `LICENSE`）**：仓库根暂缺 `LICENSE`，不代填引擎许可证；`LICENSE` 存在则必选打包，`ThirdPartyNotices.txt`（含 4 个运行时库原文，为 `Glad` 补齐 Apache-2.0 正文，排除测试专用 `Catch2`）始终必选。
  7. **D7(a)（静态 SDK 导出目标面）**：维持现有 `CMake/PackageConfig.cmake` 静态模式下导出 `MJQ::Core`～`MJQ::Runtime` 作为 `MJQ::Engine` `INTERFACE` 目标内部链接闭包的现状；官方仅文档化并要求示例链接 `MJQ::Engine`，禁止示例直接链接内部模块目标。同步在 `SystemArchitecture.md` §3.2 记录该事实说明。
- **理由**：在零 `Source/` 公共 API/ABI 改动与零新增第三方依赖的前提下，完整交付可分发、可重定位、经隔离验证的 SDK 包、项目模板与配套文档，闭环 `TD-0001`。

## 6. 后果

- **带来的约束**：后续新增运行时第三方库时必须同步更新 `Scripts/PackageSdk.py` 中的 `ThirdPartyNotices.txt` 清单；新增或重命名 `Docs/SDK/` 文档须维护 YAML 头部并通过 `CheckDocs.py` 与 `GenerateDocIndex.py`。
- **风险**：仓库根目录仍缺 `LICENSE`（对外正式发布前须由负责人补齐）；`Templates/SkyboxTemplate/Main.cpp` 仅受 `clang-format` 与 E1 词法禁令检查，`clang-tidy` 因独立工程不在引擎 `compile_commands.json` 中而跳过。
- **以后可能需要重新评估的条件**：
  1. 后续需要支持 Linux/macOS SDK 打包或自动上传 GitHub Release 时；
  2. 未来将静态 8 模块合并为单一静态库并收口导出目标面时；
  3. 需要随 SDK 分发调试符号（`.pdb`）或接入 Doxygen HTML 生成流水线时。

## 7. 交叉评审意见摘要

- **评审模型**：Grok 4.7（独立只读交叉评审，共 2 轮，2026-12-27）
- **第 1 轮结论**：不通过（`R01`～`R18`：4 项必须修改、11 项建议修改、3 项仅供参考）→ 全部采纳修订至 `PROP-0014` v2。
- **第 2 轮结论**：**修改后通过**（`R01`～`R18` 全部闭环，零必须修改项；新增 `R2-01`～`R2-06` 共 4 项建议修改、2 项仅供参考）→ 全部采纳修订至 `PROP-0014` v3。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-27
- **取代的 ADR**：无

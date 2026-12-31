---
Title: 1.0 SDK 打包、天空盒项目模板与配套文档 开发报告
Summary: 记录 REQ-0014 实际完成内容、改动清单、与方案的一致性、两轮独立代码审查整改记录及文档影响评估
ReadWhen: 验收 REQ-0014 SDK 打包与模板或追溯其实施与审查过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-31
Updated: 2026-12-31
Related: REQ-0014, PROP-0014, ADR-0013, AutomatedTestReport.md, ManualTestGuide.md
---

# 1.0 SDK 打包、天空盒项目模板与配套文档 开发报告

## 1. 完成情况概述

- **对应需求**：[REQ-0014](../../Requests/REQ-0014-SdkPackagingAndTemplate.md)（Version 2，`Confirmed`，L 级）
- **批准方案与 ADR**：[PROP-0014](../../Proposals/PROP-0014-SdkPackagingAndTemplate.md)（Version 3，`Approved`）、[ADR-0013](../../../Docs/Decisions/ADR-0013-SdkPackagingAndTemplate.md)（`Approved`）
- **完成内容**：
  1. **CMake 可重定位导出与消费测试增强**：在 `CMake/PackageConfig.cmake` 与 `CMake/MJQEngineConfig.cmake.in` 中通过 `PATH_VARS` 与 `set_and_check` 导出 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR` 与 `MJQEngine_IS_SHARED`；升级 `Tests/ConsumerTest/CMakeLists.txt` 改用 `MJQEngine_DATA_DIR` 并在共享模式下自动部署 `MJQEngine[d].dll`。
  2. **独立天空盒项目模板**：新增 `Templates/SkyboxTemplate/{CMakeLists.txt,Main.cpp,UserApp.h,UserApp.cpp,README.md}`，`Main.cpp` 作为固定引导入口（默认配置与资源根解析），`UserApp.h`/`UserApp.cpp` 承载用户配置覆盖与天空盒业务，仅链接唯一官方入口 `MJQ::Engine`，优先通过 `MJQ::Platform::FileSystem::GetExecutableDirectory()` 解析 `<exeDir>/Shaders`（失败回退 `"."`，`Utf8String` 驻留至 `Run()` 返回后），自动部署 `Shaders/` 与共享 DLL，零大体积二进制贴图。
  3. **纯标准库 SDK 打包脚本**：新增 `Scripts/PackageSdk.py`（Python 3.11+ 标准库），支持静态/共享双形态、一次性干净 staging、构型冲突与零残留校验（含静态零 DLL、全形态零 `.pdb`）、生成含 4 个运行时库及官方完整 `Apache License 2.0` 正文的 `ThirdPartyNotices.txt`、`FeatureCapabilities.md` 包外链接重写、`--self-test`（含越界链接负例）与分层 `--verify` 隔离验证。
  4. **SDK 配套文档与门禁同步**：新增 `Docs/SDK/{QuickStart.md,ApiOverview.md,KnownLimitations.md}`（真实版本 `0.1.0`）；将 `Templates/` 纳入 `Scripts/CheckCode.py`、`Scripts/CheckDocs.py` 与 `.github/workflows/CI.yml`；同步 `DocumentationRules.md`、`BuildAndRun.md`、`SystemArchitecture.md` §3.2 与 `AGENTS.md`。
  5. **闭环 `TD-0001`**：完成静态 SDK 传递依赖复核（无第三方库外泄至 `MJQEngineTargets.cmake`）与 `ThirdPartyNotices.txt` 合规汇总。

## 2. 改动文件清单

- **新增**：
  - `Docs/Decisions/ADR-0013-SdkPackagingAndTemplate.md`
  - `Docs/SDK/{QuickStart.md,ApiOverview.md,KnownLimitations.md}`
  - `Scripts/PackageSdk.py`
  - `Templates/SkyboxTemplate/{CMakeLists.txt,Main.cpp,UserApp.h,UserApp.cpp,README.md}`
  - `Work/Requests/REQ-0014-SdkPackagingAndTemplate.md`
  - `Work/Proposals/PROP-0014-SdkPackagingAndTemplate.md`
  - `Work/Tasks/SdkPackagingAndTemplate/{ImplementationPlan.md,TaskList.md}`
  - `Work/Deliveries/SdkPackagingAndTemplate/{DevelopmentReport.md,AutomatedTestReport.md,ManualTestGuide.md}`
- **修改**：
  - `CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in`
  - `Tests/ConsumerTest/CMakeLists.txt`
  - `Scripts/CheckCode.py`、`Scripts/CheckDocs.py`、`.github/workflows/CI.yml`
  - `Docs/Standards/DocumentationRules.md`、`Docs/Environment/BuildAndRun.md`、`Docs/Architecture/SystemArchitecture.md`
  - `Docs/Project/TechDebt.md`、`Docs/Project/FeatureCapabilities.md`
  - `AGENTS.md`
- **零修改红线确认**：`Source/` 下全部文件均零修改，公共 C++ API / ABI 零变更，未引入任何新的第三方库。

## 3. 与已批准方案的偏差

无实质性偏离。仅记录一项非阻断实现说明：
1. `Scripts/CheckCode.py` 的 `CHECK_ROOTS` 已纳入 `"Templates"`（`clang-format` 已覆盖 `Templates/SkyboxTemplate/Main.cpp`），但 `scan_banned_tokens()` 仍限定 `rel.parts[0] != "Source"`，E1 词法扫描实际未扫描 `Templates/`；经人工逐行核查确认 `Templates/SkyboxTemplate/Main.cpp` 不含任何 C++ 异常或 RTTI 关键字（对应审查意见 `R05`）。
2. 人工验收期间按负责人反馈增加两项体验优化：`Templates/SkyboxTemplate/CMakeLists.txt` 在未设置 `MJQEngine_DIR`/`CMAKE_PREFIX_PATH` 且上两级存在 `lib/cmake/MJQEngine/MJQEngineConfig.cmake` 时自动回退到所在 SDK 根目录；模板拆分为固定引导入口 `Main.cpp` 与用户应用 `UserApp.h`/`UserApp.cpp`（支持 `Configure(EngineConfig&)` 按需覆盖默认配置）。两项优化均已完成双形态 `--skip-build --verify` 与免 `CMAKE_PREFIX_PATH` 零配置编译验证（全部 `OK`）。

## 4. 独立代码审查与整改记录

- **审查日期**：2026-12-31
- **审查基准**：`REQ-0014`（v2）、`PROP-0014`（v3）、`ADR-0013`、`ImplementationPlan.md`，提交 `2a05314` 及整改后工作区 diff。
- **第 1 轮结论**：**不通过**（1 项必须修改 `R01`，3 项建议修改 `R02`–`R04`，1 项仅供参考 `R05`）：
  - **R01（必须修改）**：`Scripts/PackageSdk.py` 内嵌 `APACHE_2_0_TEXT` 存在多处错漏与条款缺失（第 4(b)/4(d)/6/7/8/9 条失真）→ **已修复**：使用本机 `.venv\Lib\site-packages\pip\_vendor\packaging\LICENSE.APACHE` 官方逐字全文替换，并在 `run_self_test()` 增加关键条款与损坏文本双向断言。
  - **R02（建议修改）**：`--skip-build` 静态模式未检查全部 8 个 `.lib`，`verify_staging_contents()` 未检查静态零 DLL 与全形态零 `.pdb` → **已修复**：补齐全部 8 模块静态 `.lib` 检查、共享导入库 `.lib` 检查、静态 `bin/*.dll` 零残留及全目录 `*.pdb` 零残留校验。
  - **R03（建议修改）**：`resolve_case_sensitive()` 未拦截 `../` 逃逸包边界 → **已修复**：增加 `boundary_root` 参数并在 `check_docs_links()` 传入 `docs_root`，在 `--self-test` 补充 `../../outside.txt` 越界负例。
  - **R04（建议修改）**：`Docs/SDK/QuickStart.md` 第 56 行 `CMake/MJQEngineConfig.cmake` 路径不准确 → **已修复**：修正为 `` `MJQEngineConfig.cmake`（位于 `lib/cmake/MJQEngine/`） ``。
  - **R05（仅供参考）**：`scan_banned_tokens()` 范围仅覆盖 `Source/` → 保留现状并在本文第 3 节如实说明。
- **第 2 轮复审结论**：**修改后通过**。`R01`–`R04` 全部经一手证据（含已打包 `.zip` 内 `ThirdPartyNotices.txt` 与官方 Apache-2.0 原文逐字节比对、产物目录清单及全量 `--verify` 复测）确认闭环，七维度逐项核查未发现新问题。

## 5. 文档影响评估

| 文档 | 是否需要更新 | 当前状态 |
|---|---|---|
| `Docs/Decisions/ADR-0013-SdkPackagingAndTemplate.md` | 是（新建） | 已创建（`Approved`） |
| `Docs/SDK/{QuickStart.md,ApiOverview.md,KnownLimitations.md}` | 是（新建） | 已创建并修正 `R04`（`Approved`） |
| `Docs/Standards/DocumentationRules.md` | 是 | 已更新目录树与 §11.6 映射 |
| `Docs/Environment/BuildAndRun.md` | 是 | 已更新第 4 节并补充 `PackageSdk.py` 说明 |
| `Docs/Architecture/SystemArchitecture.md` | 是 | 已更新 §3.2 静态导出传递闭包说明 |
| `Docs/Project/TechDebt.md` | 是 | 已闭环 `TD-0001`（`已解决`） |
| `Docs/Project/FeatureCapabilities.md` | 是 | 已将 `SDK` 更新为 `已实现（待人工验收）` |
| `AGENTS.md` | 是 | 已更新当前任务状态与文档索引 |

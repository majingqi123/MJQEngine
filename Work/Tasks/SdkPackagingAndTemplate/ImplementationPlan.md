---
Title: 1.0 SDK 打包、天空盒项目模板与配套文档 实施计划
Summary: 按 PROP-0014 v3 / ADR-0013 分步骤完成 CMake 导出增强、SkyboxTemplate、PackageSdk.py、Docs/SDK 与全量隔离验证
ReadWhen: 实施 REQ-0014 时；中断后恢复工作时
Status: Active
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0014, PROP-0014, ADR-0013
---

# 1.0 SDK 打包、天空盒项目模板与配套文档 实施计划

## 1. 依据

- **需求**：`REQ-0014`（版本 2，`Confirmed`）
- **方案**：`PROP-0014`（版本 3，`Approved`）
- **决策**：`ADR-0013`（`Approved`）
- **授权**：权限等级 **L2**；允许修改的范围见第 3 节（含已批准文档 `DocumentationRules.md`、`BuildAndRun.md`、`SystemArchitecture.md` §3.2）。

## 2. 实施步骤

1. **T01（CMake 导出与 `ConsumerTest` 增强）**：在 `CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in` 中导出可重定位的 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR`、`MJQEngine_IS_SHARED`；升级 `Tests/ConsumerTest/CMakeLists.txt` 改用 `MJQEngine_DATA_DIR` 与自动 DLL 部署。
2. **T02（独立天空盒项目模板）**：创建 `Templates/SkyboxTemplate/{CMakeLists.txt,Main.cpp,README.md}`，通过 `GetExecutableDirectory()` 确定性解析资源根并自动部署 `Shaders/` 与共享 DLL。
3. **T03（纯标准库打包脚本）**：创建 `Scripts/PackageSdk.py`，实现干净 staging、构型冲突与零残留校验、`ThirdPartyNotices.txt`（含 Glad Apache-2.0 正文）、`docs/` 链接重写、`.zip` 归档、`--self-test` 与分层 `--verify`。
4. **T04（SDK 配套文档）**：创建 `Docs/SDK/{QuickStart.md,ApiOverview.md,KnownLimitations.md}`（真实版本 `0.1.0`，完整 YAML 头部）。
5. **T05（门禁与已批准文档同步）**：更新 `Scripts/CheckCode.py`、`Scripts/CheckDocs.py`、`.github/workflows/CI.yml`、`Docs/Standards/DocumentationRules.md`、`Docs/Environment/BuildAndRun.md`、`Docs/Architecture/SystemArchitecture.md` §3.2，并运行 `GenerateDocIndex.py`。
6. **T06（全量构建、打包与门禁验证）**：实跑 `--self-test`、`--variant both --configs Debug Release --verify`、`CheckCode.py`、`CheckDocs.py` 与 `GenerateDocIndex.py --check`。
7. **T07（独立代码审查与交付）**：向负责人请示发起阶段 4 异源独立代码审查，闭环后生成交付物并更新 `TechDebt.md`、`FeatureCapabilities.md`、`AGENTS.md`。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Docs/Decisions/ADR-0013-SdkPackagingAndTemplate.md` | 已批准决策转写 |
| 新增 | `Work/Tasks/SdkPackagingAndTemplate/{ImplementationPlan.md,TaskList.md}` | 实施计划与任务列表 |
| 修改 | `CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in` | 导出 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR`、`MJQEngine_IS_SHARED` |
| 修改 | `Tests/ConsumerTest/CMakeLists.txt` | 改用 `MJQEngine_DATA_DIR` 与自动 DLL 部署 |
| 新增 | `Templates/SkyboxTemplate/{CMakeLists.txt,Main.cpp,README.md}` | 独立天空盒项目模板 |
| 新增 | `Scripts/PackageSdk.py` | 纯标准库 SDK 双形态打包与校验脚本 |
| 新增 | `Docs/SDK/{QuickStart.md,ApiOverview.md,KnownLimitations.md}` | 面向开发者与 AI 的 SDK 配套文档 |
| 修改 | `Scripts/CheckCode.py`、`Scripts/CheckDocs.py`、`.github/workflows/CI.yml` | 覆盖 `Templates/` 门禁与 CI 过滤 |
| 修改 | `Docs/Standards/DocumentationRules.md`、`Docs/Environment/BuildAndRun.md`、`Docs/Architecture/SystemArchitecture.md` | 已批准文档同步（获关卡 2/3 授权） |
| 修改 | `AGENTS.md` | 当前任务状态与文档索引同步 |

不在此表中的文件不得修改；确需修改时先停下来说明原因。严禁修改 `Source/` 下任何文件。

## 4. 接口变化

- **C++ 公共 API / ABI**：零修改。
- **CMake 包配置变量**：新增 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR`、`MJQEngine_IS_SHARED`。

## 5. 测试

1. `Scripts/PackageSdk.py --self-test`
2. `Scripts/PackageSdk.py --variant both --configs Debug Release --verify`
3. `Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug`
4. `Scripts/CheckDocs.py --self-test` 与 `Scripts/CheckDocs.py`
5. `Scripts/GenerateDocIndex.py --check`

## 6. 风险与回退

- 若隔离解压验证失败，检查 staging 产物、CMake `PATH_VARS` 与 `POST_BUILD` 拷贝表达式，按同一根因最多修复 2 次后上报。
- 所有改动均位于 `CMake/`、`Scripts/`、`Templates/`、`Tests/ConsumerTest/` 与 `Docs/`，不影响 `Source/` 运行时行为，可整体干净回退。

## 7. 文档影响预估

已涵盖 `ADR-0013`、`Docs/SDK/`、`DocumentationRules.md`、`BuildAndRun.md`、`SystemArchitecture.md`、`AGENTS.md`；交付验收后同步更新 `TechDebt.md`（闭环 `TD-0001`）与 `FeatureCapabilities.md`。

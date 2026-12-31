---
Title: 1.0 SDK 打包、天空盒项目模板与配套文档 任务列表
Summary: REQ-0014 实施任务拆分、依赖关系与实时进度
ReadWhen: 实施 REQ-0014 时；中断后恢复工作时
Status: Active
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-31
Related: REQ-0014, PROP-0014, ADR-0013
---

# 1.0 SDK 打包、天空盒项目模板与配套文档 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 增强 CMake 导出与 `Tests/ConsumerTest` | 无 | Done |
| T02 | 创建 `Templates/SkyboxTemplate/` | T01 | Done |
| T03 | 编写 `Scripts/PackageSdk.py` | T01, T02 | Done |
| T04 | 创建 `Docs/SDK/` 配套文档 | 无 | Done |
| T05 | 同步已批准文档与门禁脚本 | T02, T04 | Done |
| T06 | 执行打包隔离验证与全量自动化门禁 | T03, T05 | Done |
| T07 | 阶段 4 独立代码审查与阶段 5 交付 | T06 | Done |

## 任务详情

### T01 增强 CMake 导出与 `Tests/ConsumerTest`
- **允许修改的文件**：`CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in`、`Tests/ConsumerTest/CMakeLists.txt`
- **验收标准**：导出可重定位 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR`、`MJQEngine_IS_SHARED`；`ConsumerTest` 改用 `MJQEngine_DATA_DIR` 并自动部署共享 DLL。

### T02 创建 `Templates/SkyboxTemplate/`
- **允许修改的文件**：`Templates/SkyboxTemplate/{CMakeLists.txt,Main.cpp,README.md}`
- **验收标准**：仅链接 `MJQ::Engine`；优先 `GetExecutableDirectory()` 解析 `<exeDir>/Shaders` 且 `Utf8String` 驻留至 `Run()` 返回后；自动拷贝 `Shaders/` 与共享 DLL；注明 `/MD[d]` 与环境要求。

### T03 编写 `Scripts/PackageSdk.py`
- **允许修改的文件**：`Scripts/PackageSdk.py`
- **验收标准**：纯标准库 Python 3.11+；干净 staging + 零残留校验；拒绝 `Release`+`RelWithDebInfo`；生成含 `Glad` Apache-2.0 正文的 `ThirdPartyNotices.txt`；重写 `FeatureCapabilities.md` 包外链接；支持 `--self-test` 与分层 `--verify`。

### T04 创建 `Docs/SDK/` 配套文档
- **允许修改的文件**：`Docs/SDK/{QuickStart.md,ApiOverview.md,KnownLimitations.md}`
- **验收标准**：真实版本 `0.1.0`；完整 YAML 头部；模板路径用反引号代码格式；仅演示链接 `MJQ::Engine`。

### T05 同步已批准文档与门禁脚本
- **允许修改的文件**：`Scripts/CheckCode.py`、`Scripts/CheckDocs.py`、`.github/workflows/CI.yml`、`Docs/Standards/DocumentationRules.md`、`Docs/Environment/BuildAndRun.md`、`Docs/Architecture/SystemArchitecture.md`、`AGENTS.md`
- **验收标准**：`Templates` 纳入格式/E1/命名检查与 CI 过滤；§11.6 映射、`BuildAndRun.md` 与 `SystemArchitecture.md` §3.2 同步完成；索引刷新。

### T06 执行打包隔离验证与全量自动化门禁
- **验收标准**：`PackageSdk.py --self-test`、`PackageSdk.py --variant both --configs Debug Release --verify`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部退出码 `0`。

### T07 阶段 4 独立代码审查与阶段 5 交付
- **验收标准**：经负责人同意后发起异源独立代码审查，闭环后产出 `Work/Deliveries/SdkPackagingAndTemplate/` 并更新 `TechDebt.md`、`FeatureCapabilities.md`、`AGENTS.md`。

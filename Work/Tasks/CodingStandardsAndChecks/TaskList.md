---
Title: REQ-0002 任务列表
Summary: 记录 REQ-0002 编码与命名规范及代码检查配置的实施任务与验证进度
ReadWhen: 跟踪 REQ-0002 实施进度或交付验收时
Status: Completed
Owner: MJQ
Created: 2026-12-15
Updated: 2026-12-15
Related: REQ-0002, PROP-0002, ADR-0002
---

# REQ-0002 任务列表

| 编号 | 任务 | 状态 | 允许修改/创建的文件 | 验收标准 |
|---|---|---|---|---|
| T1 | 方案批准与归档 `ADR-0002` | Done | `Work/Proposals/PROP-0002-CodingStandardsAndChecks.md`、`Docs/Decisions/ADR-0002-CodingStandardsAndChecks.md` | `PROP-0002` 标记 `Approved`、`ADR-0002` 创建 |
| T2 | 创建工具锁版、配置文件与一键检查脚本 | Done | `requirements.txt`、`.clang-format`、`.clang-format-ignore`、`.clang-tidy`、`Scripts/CheckCode.py` | 配置对齐 `ADR-0002`、脚本支持 `--format/--fix/--tidy/--all/--changed/--jobs/--self-test` |
| T3 | 编写正式规范并同步引用 | Done | `Docs/Standards/CodingStandards.md`、`Docs/Standards/NamingConventions.md`、`Docs/Environment/EnvironmentRequirements.md`、`Docs/Standards/DocumentationRules.md`、`AGENTS.md` | 规范为 `Approved` 且“审批记录”已追加 |
| T4 | 迁移最小工程骨架 | Done | `Source/Core/Include/MJQ/Core/EngineInfo.h`（删 `.hpp`）、`Source/Core/Src/EngineInfo.cpp`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/SmokeTests.cpp`、`Tests/ConsumerTest/Main.cpp`、`Examples/MinimalApp/Main.cpp` | 全部切换为 `MJQ::Core`、`NamespaceIndentation: None` 与 `.h` |
| T5 | 安装工具并执行全量实测验证 | Done | 仅 `out/` 与 `.venv/`（及少量脚本/格式/示例微调） | 删除 `out/` 后双预设配置/构建/测试、`ConsumerTest`、`CheckCode.py --all` 与 `--self-test` 全通过 |
| T6 | 输出交付报告并更新任务状态 | Done | `Work/Deliveries/CodingStandardsAndChecks/*`、`AGENTS.md` | 报告齐备，提交关卡 4 验收 |

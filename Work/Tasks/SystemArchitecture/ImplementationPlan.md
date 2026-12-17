---
Title: REQ-0005 实施计划
Summary: 说明 REQ-0005（引擎总体架构与模块依赖设计）批准后的文档转写、台账同步、索引刷新与校验步骤
ReadWhen: 实施或追溯 REQ-0005 时
Status: Completed
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: REQ-0005, PROP-0005, ADR-0004
---

# REQ-0005 实施计划

## 1. 依据

- **需求**：`REQ-0005`（版本 2）
- **方案**：`PROP-0005`（版本 3，已通过关卡 2）
- **授权**：权限等级 L2；允许修改的范围见第 3 节。

## 2. 实施步骤

1. 归档 `PROP-0005` v3 审批结论与 L2 授权，设为 `Status: Approved`。
2. 转写 `Docs/Decisions/ADR-0004-SystemArchitecture.md`（`Status: Approved`）。
3. 编写 `Docs/Architecture/SystemArchitecture.md`（`Status: Approved`），控制篇幅精炼在 500 行内。
4. 同步 `Docs/Project/Glossary.md` 新增 4 个核心架构术语。
5. 编写本实施计划、`TaskList.md` 与 `Work/Deliveries/SystemArchitecture/` 交付报告。
6. 更新 `AGENTS.md` 第 1 节进度并运行 `Scripts/GenerateDocIndex.py` 刷新文档索引。
7. 运行 `CheckDocs.py`（含 `--self-test`）、`GenerateDocIndex.py --check`（含 `--self-test`）及编码/LF 校验，提交关卡 4 验收。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Docs/Decisions/ADR-0004-SystemArchitecture.md` | 架构决策记录 |
| 新增 | `Docs/Architecture/SystemArchitecture.md` | 引擎总体架构与模块依赖规范 |
| 新增 | `Work/Tasks/SystemArchitecture/ImplementationPlan.md` | 本实施计划 |
| 新增 | `Work/Tasks/SystemArchitecture/TaskList.md` | 实施任务列表 |
| 新增 | `Work/Deliveries/SystemArchitecture/DevelopmentReport.md` | 开发交付报告 |
| 新增 | `Work/Deliveries/SystemArchitecture/AutomatedTestReport.md` | 自动化检查报告 |
| 修改 | `Work/Proposals/PROP-0005-SystemArchitecture.md` | 归档关卡 2 审批结论 |
| 修改 | `Docs/Project/Glossary.md` | 补充 4 条架构术语 |
| 修改 | `AGENTS.md` | 更新第 1 节进度与第 5 节自动索引 |

不修改 `Source/`、`Tests/`、`CMakeLists.txt`、`Scripts/`、`.github/`。

## 4. 接口变化

确立未来各模块公共头文件目录规范、`<MJQ/Engine.h>` 聚合入口及 `MJQ_ENGINE_API` + `noexcept` + 无 STL 成员 ABI 边界；不修改现有 `Source/Core/Include/MJQ/Core/EngineInfo.h` 代码。

## 5. 测试

纯文档与架构决策交付，通过 `Scripts/CheckDocs.py`（及 `--self-test`）、`Scripts/GenerateDocIndex.py --check`（及 `--self-test`）、UTF-8 无 BOM 与 LF 换行校验，并经 CI `docs-check` 门禁验证。

## 6. 风险与回退

若校验发现链接、元数据或换行问题，原地修正后重新校验；所有改动均在独立分支 `docs/req-0005-system-architecture` 上，可随时按文件回退。

## 7. 文档影响预估

新增 `ADR-0004` 与 `SystemArchitecture.md`；同步 `Glossary.md` 与 `AGENTS.md`；确认 `FeatureCapabilities.md` 保持不变。

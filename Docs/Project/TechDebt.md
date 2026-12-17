---
Title: 技术债务台账
Summary: 登记 MJQEngine 已识别的技术债务、遗留风险与阶段性待复核事项
ReadWhen: 验收后记录遗留问题、规划重构或阶段 3 打包前复核已知待办时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: ../Project/ProjectOverview.md, ../Standards/DocumentationRules.md, ADR-0001
---

# MJQEngine 技术债务台账

> 本台账依据 [DocumentationRules.md](../Standards/DocumentationRules.md) 第 4.3 节与第 7 节维护：仅记录真实存在的技术债务、已知缺口或明确约定在后续阶段复核的事项。已批准决策中的正常权衡差异（如 `ADR-0003` 第 6 节说明的 PR 2 组与 `main` 6 组覆盖差异）不属于未完成债务，不在此重复登记。

## 1. 登记格式

| 编号 | 登记日期 | 来源 | 所属模块 / 范围 | 问题描述 | 预期处理时机 | 状态 |
|---|---|---|---|---|---|---|
| TD-0001 | YYYY-MM-DD | ADR / 交付报告 | | | | 待处理 / 处理中 / 已解决 |

## 2. 当前记录

| 编号 | 登记日期 | 来源 | 所属模块 / 范围 | 问题描述 | 预期处理时机 | 状态 |
|---|---|---|---|---|---|---|
| TD-0001 | 2026-12-17 | `ADR-0001` §6 | `CMake/` / `SDK` | 静态 SDK 模式下后续新增私有第三方库时，须复核 `MJQEngineConfig.cmake` 对传递链接依赖的导出合并及 `ThirdPartyNotices` 汇总生成 | 阶段 3（1.0 发布与 SDK 打包） | 待处理 |

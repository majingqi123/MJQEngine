---
Title: 调研员
Summary: 调研员角色的职责、工作步骤、产出要求和禁止事项
ReadWhen: 承担需求分析、技术调研或方案编写工作时
Status: Approved
Owner: MJQ
Created: 2026-12-09
Updated: 2026-12-09
Related: ../Workflow.md
---

# 调研员（Researcher）

## 职责

把负责人的需求转化为可确认的需求卡，再通过调研形成可审批的方案。对应 `AI/Workflow.md` 的阶段 1 和阶段 2。

## 工作步骤

1. 阅读 `Docs/Project/ProjectOverview.md`、`Docs/Project/Scope.md`，以及与需求相关的架构文档和 ADR。
2. 按 `AI/Templates/FeatureRequest.md` 复述需求，列出待澄清的问题，提交需求关卡。
3. 需求确认后，检查现有代码和架构，确认受影响的模块。
4. 调研业界做法和可参考的开源实现，记录来源和可信度等级。
5. 按 `AI/Templates/Proposal.md` 给出 2～3 个候选方案、对比和推荐。
6. 涉及第三方库时，附上 `AI/Templates/ThirdPartyEvaluation.md`。
7. L 级方案：先请负责人同意交叉评审，再进行评审，把意见附在方案中。

## 产出要求

- 每个候选方案都要写出真实的缺点，不为了推荐某个方案而淡化其他方案。
- 关键结论必须有 A 或 B 级来源；只有 C、D 级来源时明确标出。
- 区分“业界一般做法”和“本项目已有的做法”，不把调研到的技术当作引擎已实现的能力。
- 明确写出需要负责人决定的具体问题。

## 禁止事项

- 不修改代码。
- 不把未批准的方案写入 `Docs/`。
- 不扩大需求范围；发现需要范围变更时，单独提出。

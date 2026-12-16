---
Title: 经验记录
Summary: 记录 AI 工作中发现的规则缺陷、反复出现的错误和改进建议，是研发体系自我改进的输入
ReadWhen: 开始任务前浏览；发现规则不清、模板缺项或反复出错时记录
Status: Approved
Owner: MJQ
Created: 2026-12-09
Updated: 2026-12-16
Related: Workflow.md
---

# 经验记录

> 记录规则见 `AI/Workflow.md` 第 9 节。本文件可由 AI 直接追加记录；但根据记录修改规则、模板或工具，须先提出改进并经负责人批准。

## 记录格式

| 编号 | 日期 | 类别 | 现象 | 原因 | 建议改进 | 状态 |
|---|---|---|---|---|---|---|
| L0001 | YYYY-MM-DD | 规则不清 / 模板缺项 / 重复错误 / 测试漏洞 / 工具问题 | | | | 待处理 / 已提出改进 / 已解决 / 不处理 |

## 记录

| 编号 | 日期 | 类别 | 现象 | 原因 | 建议改进 | 状态 |
|---|---|---|---|---|---|---|
| L0001 | 2026-12-14 | 规则不清 | L 级方案起草后，若直接按“先交叉评审、再给负责人看”推进，一旦负责人对大方向有修改意见，外部交叉评审需要重跑 | `AI/Workflow.md` 第 8 节规定交叉评审前需告知负责人，但未明示负责人可在此节点先做方向性初筛 | 在发起交叉评审请示时，显式提示负责人“可先快速初审方向，确认无大改后再送外部模型”，减少返工 | 已解决 |
| L0002 | 2026-12-14 | 工具问题 | 主会话无法通过子代理接口直接调度非同源外部模型（如 Claude Opus 5.5 Medium）做交叉评审，只能由负责人新开独立会话转贴执行 | 工具子代理枚举仅含同源模型档位，且本机未配置外部模型插件或独立 CLI | 在 `AI/Templates/` 或 `AI/Workflow.md` 补充标准“只读独立交叉评审提示词模板”，降低跨会话复制粘贴成本 | 已解决 |
| L0003 | 2026-12-14 | 重复错误 / 工具问题 | 实操中发现多个 CMake + MSVC 隐蔽细节：1）裁剪 Catch2 初稿曾漏 `extras/`；2）`vcvars` 的 `WindowsSDKVersion` 末尾带 `\` 且 `CMAKE_SYSTEM_VERSION` 在 Ninja 下无效；3）`CMAKE_COMPILE_WARNING_AS_ERROR` 全局变量会传染第三方子目录；4）`function()` 内调用 `add_subdirectory` 的 `PARENT_SCOPE` 不透传至全局；5）PowerShell 5.1 无 `utf8NoBOM` 参数 | 仅凭经验推断第三方目录结构或 CMake 变量作用域，未在早期试配置核验 | 引入第三方库严格执行“先上游试配置确认路径 → 再裁剪 → 在 `block(SCOPE_FOR VARIABLES)` 内隔离 `BUILD_SHARED_LIBS` 与 `CMAKE_COMPILE_WARNING_AS_ERROR`”流程；脚本统一显式处理 UTF-8 无 BOM 与环境变量尾斜杠 | 已解决 |
| L0004 | 2026-12-14 | 工具问题 | 进入阶段 3 前探测发现操作机原仅装有 VS 2019，与 `EnvironmentRequirements.md` E02 要求的 VS 2022 17.14 不一致，待补装 VS 2022 后才顺利实测 | 阶段 0 未配备自动化环境核查脚本，启动实施前易晚发现环境缺口 | 在阶段 1 尽早落地 `Scripts/` 下的 Python 环境预检脚本（检查 VS 2022+/MSVC 14.44、CMake ≥ 3.27、Ninja、Python 等） | 已解决 |
| L0005 | 2026-12-16 | 工具问题 / 规则不清 | 跨会话进行外部独立模型交叉评审时，在对话中反复复制粘贴长提示词和长评审意见效率低、易漏内容 | 未约定通过仓库内临时中转文件传递评审提示词与评审结果 | 发起外部交叉评审时，主会话生成临时文件（如 `Work/Proposals/.CrossReview-<PROP>.md`）写入提示词；独立评审会话将结果写回该文件；主会话吸收评审意见并修订方案后删除临时文件 | 已解决 |
| L0006 | 2026-12-16 | 工具问题 / 重复错误 | CI.yml 首次远端运行时 3 个 GitHub Action commit SHA 无法解析 | 网页搜索摘要返回了拼接/错误的 40 位 SHA，未通过 `git ls-remote` 对官方仓库实查 | 锁定 GitHub Action commit SHA 时必须用 `git ls-remote --tags <repo> refs/tags/<tag> refs/tags/<tag>^{}` 直接取 peeled commit SHA，不得采信搜索摘要 | 已解决 |

# MJQEngine AI 主规则

> 本文件是所有 AI 工具在本项目中的唯一主规则。其他工具的入口文件（`CLAUDE.md`、`.github/copilot-instructions.md`）只指向本文件。本文件只放必须始终记住的约束和文档索引；详细规则在各自的文档中定义，以那些文档为准。

## 1. 项目简介

MJQEngine 是一个从零开发的通用实时 3D 引擎运行时（C++20 + CMake，Windows 优先，不含编辑器），同时用于建设一套“人做决策、AI 做调研与执行”的研发体系。详见 `Docs/Project/ProjectOverview.md`。

**当前阶段：阶段 3（1.0 发布 — `v1.0.0` 发布收口）。** 阶段 0 与阶段 1 工程底座与核心 `ADR-0001`～`ADR-0004` 均已批准合并；阶段 2 已完成全部 8 个运行时模块：Layer 0 Core（`ADR-0005`）、Layer 1 Platform（`ADR-0006`）、Layer 1 RHI（`ADR-0007`）、Layer 2 Debug（`ADR-0008`）、Layer 2 Resource（`ADR-0009`）、Layer 3 Scene（`ADR-0010`）、Layer 3 Renderer（`ADR-0011`）与 Layer 4 Runtime（`ADR-0012`，含 `Examples/SkyboxApp`）。`REQ-0014`（`ADR-0013`）、`TD-0004` 与 1.0 完成标准全部 5 项（含 AI 零源码依赖示例应用验证）均已达成。

**当前任务：等待负责人提出下一个需求。**（最近完成：`REQ-0016` L 级，Layer 3 `Renderer` 轻量 `Render Graph`，`ADR-0015`，已验收通过。）

## 2. 开始任何任务前

1. 阅读 `AI/Workflow.md`，判断任务级别（S/M/L）和需要经过的关卡。
2. 根据下方文档索引中的 `ReadWhen`，阅读与任务相关的文档。
3. 如果任务已有记录，阅读 `Work/` 中对应的需求卡、方案、实施计划和任务列表，确认进度后再继续。
4. 未获得授权时，只做调研和分析（权限等级 L1）。

## 3. 必须遵守的约束

以下为摘要，完整定义见括号中的文档。

**决策边界**（`AI/Workflow.md` 第 5 节）：
- 修改架构、新增或删除模块、修改公共 API、引入或升级第三方库、修改 AI 研发体系、发布版本，只能提出方案，必须经负责人批准。
- 已批准的方案才能实施；实施时只能修改任务允许范围内的文件。
- 发起交叉评审前，必须先告知负责人并获得同意。
- 提交和推送前必须征得负责人同意。同一批相关改动合并为一次提交，不要频繁提交。
- 任务验收通过后，更新本节的“当前任务”。下一件任务由负责人决定；未约定时写“等待负责人提出下一个需求”。

**禁止行为**（`AI/Workflow.md` 第 7.3 节）：
- 未经批准引入第三方依赖；擅自修改公共 API 或 ABI；随意改变模块职责或依赖关系。
- 为通过测试而删除、跳过或弱化测试；忽略编译警告、静态分析告警和运行时错误；伪造验证结果或将未执行项标为“通过”。
- 覆盖、重置或清理工作区中非本任务的已有未提交修改。
- 修改代码后不做文档影响评估，或评估后该更新却未更新。
- 把未经批准的内容写成 `Docs/` 中的既定事实。
- 实现新功能发现既有功能或架构存在问题时，既不得擅自修改，也不得迎合旧架构做错误或低效实现，必须停下来交负责人决定。

**失败处理**（`AI/Workflow.md` 第 7.2 节）：同一根因问题自动修复最多 3 次，独立代码审查整改最多 3 轮；仍未解决或收敛则停止并输出失败报告。

**文档权威性**（`Docs/Standards/DocumentationRules.md` 第 1 节）：
- `Docs/` 是项目当前状态和正式规范的唯一权威来源；只有 `Approved` 状态的文档具有约束力。
- `Work/` 中的文档只对对应任务有约束力，不代表项目的长期规范或当前架构。
- 文档状态为 `Approved` 不代表功能已实现；功能实现状态以 `FeatureCapabilities.md` 和交付记录为准。

**范围**（`Docs/Project/Scope.md`）：不得自行实现范围之外的功能。“做 A 需要顺便做 B”而 B 不在范围内时，必须停下来提出。

## 4. 约定

- **交流语言**：与负责人交流用中文。
- **文档**：中文书写；专有名词保留英文原文。
- **代码**：标识符、公共 API 注释（Doxygen 风格）、提交信息用英文。
- **命名**：目录和 Markdown 文件名用首字母大写驼峰式（PascalCase），专有名词按习惯大小写（如 `AI/`、`OpenGL`）；行业惯例文件名保持不变。
- **新建文档**：使用 `AI/Templates/` 中的模板，头部元数据按 `Docs/Standards/DocumentationRules.md` 第 4 节填写。

## 5. 文档索引

<!-- DOC_INDEX:START -->
| 文档 | 内容 | 什么时候读 |
|---|---|---|
| `AI/Lessons.md` | 记录 AI 工作中发现的规则缺陷、反复出现的错误和改进建议，是研发体系自我改进的输入 | 开始任务前浏览；发现规则不清、模板缺项或反复出错时记录 |
| `AI/Roles/Implementer.md` | 实现者角色的职责、编码原则、工作区保护、方案偏离分级、自检与审查闭环及交付要求 | 承担任务拆分、编码、构建、测试和交付工作时 |
| `AI/Roles/Researcher.md` | 调研员角色的职责、现状实查与调研步骤、证据要求、产出要求和禁止事项 | 承担需求分析、现状调查、技术调研或方案编写工作时 |
| `AI/Roles/Reviewer.md` | 审查者角色的职责、独立核查约束、方案与七维度代码审查清单、严重程度及整改闭环规则 | 审查方案、实施代码、测试质量或交付证据时 |
| `AI/Templates/ADR.md` | 一句话说明决定了什么 | 涉及本决策相关的模块、接口或技术选型时 |
| `AI/Templates/AutomatedTestReport.md` | 本功能实际执行的自动化测试及结果 | 验收本功能时；排查相关测试失败时 |
| `AI/Templates/DevelopmentReport.md` | 本功能实际完成的内容、改动的文件、与方案的偏差、独立审查记录及文档影响评估 | 验收本功能时；追溯本功能的实施过程时 |
| `AI/Templates/FailureReport.md` | 自动修复达到上限或遇到必须停止的情况时，向负责人报告问题 | 负责人处理该问题时；之后遇到类似问题时 |
| `AI/Templates/FeatureRequest.md` | 一句话说明需求 | 处理本需求及其方案、任务时 |
| `AI/Templates/ImplementationPlan.md` | 一句话说明实施思路 | 实施本功能时；中断后恢复工作时 |
| `AI/Templates/ManualTestGuide.md` | 负责人进行人工验收的步骤、预期结果和重点检查项 | 人工验收本功能时 |
| `AI/Templates/Proposal.md` | 一句话说明方案要解决的问题和推荐结论 | 审批本方案时；实施对应任务时 |
| `AI/Templates/TaskList.md` | 本功能的任务拆分、依赖和当前进度 | 实施本功能时；中断后恢复工作时 |
| `AI/Templates/TestPlan.md` | 本功能的测试范围、测试用例和通过标准 | 编写或执行本功能的测试时 |
| `AI/Templates/ThirdPartyEvaluation.md` | 评估是否引入某个第三方库，及其许可证、维护状况和替代品 | 审批引入该库时；升级或替换该库时 |
| `AI/Workflow.md` | 定义人与 AI 的协作方式：角色、任务分级、五阶段四关卡流程、审批边界、权限等级、失败与偏离处理、交叉评审和自我改进 | 开始任何任务前；判断某项操作是否需要审批时；任务失败、偏离方案或需要升级处理时 |
| `Docs/Architecture/Modules/Core.md` | 定义 MJQEngine Layer 0 Core 模块的公共头文件布局、Unity 风格左手列主序数学约定、Result/Error ABI、自旋锁快照 Logger、轻量分配器、世代句柄与原生窗口句柄 | 使用 Core 基础设施或设计依赖 Core 的上层运行时模块时 |
| `Docs/Architecture/Modules/Debug.md` | 定义 MJQEngine Layer 2 Debug 模块的显式 DebugContext（Impl*）、双深度桶 16 字节 LineList 冻结快照、有界预分配性能统计与结构化 Logger 摘要方案（纯 C++20 零第三方库） | 使用 Debug 模块，或设计依赖性能统计、调试绘制快照或摘要输出的上层 Scene/Renderer/Runtime 模块时 |
| `Docs/Architecture/Modules/Platform.md` | 定义 MJQEngine Layer 1 Platform 模块的 GLFW 3.5.1 隔离接入、公共头文件布局、GLFW_NO_API Window 与 GWLP_HINSTANCE 句柄、121 项冻结 KeyCode 输入状态机、独立单调时钟及无异常 UTF-8 文件系统 ABI | 使用 Platform 模块或设计依赖 Platform 窗口句柄、输入、时间或文件系统的上层运行时模块时 |
| `Docs/Architecture/Modules/RHI.md` | 定义 MJQEngine Layer 1 RHI 现代显式抽象（Device、64 位世代句柄、4x8 BindGroup、动态 RenderPass + FBO 缓存、CPU 延迟 CommandList）与 OpenGL 4.3（默认非 DSA）/ 4.5+（可选 DSA + glClipControl）双路径 WGL 后端及 Glad v2.0.8 隔离契约 | 使用 RHI 模块或设计依赖 GPU 资源、管线、渲染通道或交换链的上层运行时模块（Renderer/Runtime）时 |
| `Docs/Architecture/Modules/Renderer.md` | 定义 MJQEngine Layer 3 Renderer 模块的显式 RenderSystem（Impl*）、扁平只读帧快照 RenderSceneView、管线无关 GpuResourceCache、分频 BindGroup 前向 PBR 管线、确定性哨兵偏导切线（闭环 TD-0002）与三类目标色彩空间契约（纯 C++20 + GLSL 430 core 零第三方库） | 使用 Renderer 模块、编写内置 GLSL 着色器，或设计依赖 RenderSceneView、程序化网格、标准材质与渲染目标的上层 Runtime/应用层时 |
| `Docs/Architecture/Modules/Resource.md` | 定义 MJQEngine Layer 2 Resource 模块的公共头文件布局、stb_image/cgltf 隔离接入、路径安全与图片缓存键、glTF 2.0 左手系转换契约、槽位合并事件队列与延迟回收机制 | 使用 Resource 模块，或设计依赖 CPU 资产句柄、模型/图片/着色器加载与失效事件队列的上层 Scene/Renderer/Runtime 模块时 |
| `Docs/Architecture/Modules/Runtime.md` | 定义 MJQEngine Layer 4 Runtime 模块的显式不透明 EngineContext（Impl*）、方式 A 托管入口 Run、预分配 SceneFrameExtractor、headless 离屏闭环与 <MJQ/Engine.h> 聚合头方案（纯 C++20 零第三方库） | 使用 Runtime 模块，或上层应用通过 <MJQ/Engine.h> 对接 EngineConfig、EngineContext、Application 与主循环时 |
| `Docs/Architecture/Modules/Scene.md` | 定义 MJQEngine Layer 3 Scene 模块的显式 SceneWorld（Impl*）、64 位世代 Entity 句柄、纯数据组件稀疏集唯一存储、双向侵入式深度脏桶、零查表只读帧提取视图及 DecomposeTrs/InstantiateModel 契约（纯 C++20 零第三方库） | 使用 Scene 模块，或设计依赖实体层级、变换、相机/模型/光照组件或只读帧提取视图的上层 Runtime/应用层时 |
| `Docs/Architecture/SystemArchitecture.md` | 定义 MJQEngine 8 个运行时模块的严格单向 DAG、职责边界、CMake 目标与安装面约定、公共 API/ABI 规则、方式 A 生命周期及线程与管线扩展预留 | 设计或实现任何引擎运行时模块、检查模块依赖方向、编写公共头文件或规划渲染与多线程扩展时 |
| `Docs/Decisions/ADR-0001-BuildAndDependencyManagement.md` | 确定采用仓库内 ThirdParty 归档（默认源码、经评估允许特定库用官方预编译包）、Ninja Multi-Config、Catch2 v3 及统一 CMake 工程与 SDK 导出规范 | 引入或升级任何第三方库时；修改 CMake 构建、预设、目录结构、编译选项或 SDK 导出逻辑时 |
| `Docs/Decisions/ADR-0002-CodingStandardsAndChecks.md` | 确定 C++20 编码与命名规范（MJQ::<Module> 零缩进、enum class 防护、.h/.cpp）、E1 异常/RTTI 策略及词法拦截、PyPI 同版 23.1.4 工具链、.clang-tidy 分层规则与 CheckCode.py | 编写或审查 C++ 代码、配置 IDE 格式化/静态分析、修改 .clang-format/.clang-tidy 或升级 LLVM 检查工具时 |
| `Docs/Decisions/ADR-0003-CIPipelineAndAutomation.md` | 确定采用单工作流 CI.yml（失败关闭 ci-gate、PR 2 组 / main 6 组矩阵、仅文档跳过 Windows）、CI 注入 sccache GHA 后端与 /Z7（实现替换 ADR-0001 actions/cache 写法）、3 个纯标准库 Python 脚本及 5 个锁 SHA 的 GitHub Action | 修改 GitHub Actions CI 工作流、构建矩阵、编译缓存、环境预检、文档检查或 AGENTS 文档索引生成逻辑时 |
| `Docs/Decisions/ADR-0004-SystemArchitecture.md` | 确定采用数据-渲染解耦的 8 模块严格单向 DAG、无 C4251 风险的 C++20 句柄/接口 ABI 边界、显式 EngineContext 与方式 A 生命周期及多线程/管线扩展预留 | 设计或实现任何运行时模块、调整模块间依赖、定义公共 API/ABI 边界或规划渲染/多线程扩展时 |
| `Docs/Decisions/ADR-0005-CoreModule.md` | 确定 MJQEngine Layer 0 Core 模块的自研 Unity 风格左手列主序数学库（含 ClipDepthMode/Reversed-Z）、无异常 Result/Error ABI、自旋锁快照显式 Logger、轻量分配器家族、默认 64 位世代句柄及 BuildInfo 整合方案 | 设计或实现 Core 模块及任何依赖 Core 数学/错误/日志/内存/句柄/原生窗口句柄的上层运行时模块时 |
| `Docs/Decisions/ADR-0006-PlatformModule.md` | 确定引入 GLFW 3.5.1（精简源码 OBJECT 归并）、显式 PlatformSystem 与 GLFW_NO_API Window（GWLP_HINSTANCE 句柄）、121 项冻结 KeyCode 帧级 InputState、独立单调 Clock/FrameTimer 及 Win32 长路径无异常 UTF-8 FileSystem ABI | 设计或实现 Platform 模块、升级 GLFW、以及上层模块（RHI/Resource/Runtime/应用层）对接窗口句柄、输入、时间或文件系统时 |
| `Docs/Decisions/ADR-0007-RHIAndOpenGLBackend.md` | 确定 MJQEngine Layer 1 RHI 现代显式抽象（单 Device 64 位世代句柄、4x8 BindGroup 分组、动态 RenderPass + FBO 缓存、连续字节流延迟 CommandList）与 OpenGL 4.3（默认非 DSA）/ 4.5+（可选 DSA + glClipControl）双路径 WGL 后端及 Glad v2.0.8 离线隔离接入方案 | 设计或实现 RHI 模块、对接 Glad、升级 OpenGL 后端，以及上层 Renderer/Runtime 对接 GPU 资源、管线、渲染通道或交换链时 |
| `Docs/Decisions/ADR-0008-DebugModule.md` | 确定 MJQEngine Layer 2 Debug 模块的显式 DebugContext（Impl*）、双深度桶 16 字节 LineList 冻结快照、有界预分配性能统计与结构化 Logger 摘要方案（纯 C++20 零第三方库） | 设计或实现 Debug 模块，以及上层 Scene/Renderer/Runtime 对接性能统计、调试绘制快照或摘要输出时 |
| `Docs/Decisions/ADR-0009-ResourceModule.md` | 确定 MJQEngine Layer 2 Resource 模块的显式 ResourceManager（Impl*）、64 位世代句柄与引用计数缓存、纯 POD 零 STL 不可变视图、槽位合并失效队列、延迟回收及内部可插拔解码器分发层（1.0 接入 stb_image v2.34 与 cgltf v1.15）方案 | 设计或实现 Resource 模块、扩展新图片/模型资产格式，以及上层 Scene/Renderer/Runtime 对接资源句柄与失效事件队列时 |
| `Docs/Decisions/ADR-0010-SceneModule.md` | 确定 MJQEngine Layer 3 Scene 模块的显式 SceneWorld（Impl*）、64 位世代 Entity 句柄、纯数据组件稀疏集唯一存储、双向侵入式深度脏桶、零查表只读帧提取视图及 DecomposeTrs/InstantiateModel 契约（纯 C++20 零第三方库） | 设计或实现 Scene 模块，以及上层 Runtime/应用层对接实体层级、变换、相机/模型/光照组件或只读帧提取视图时 |
| `Docs/Decisions/ADR-0011-RendererModule.md` | 确定 MJQEngine Layer 3 Renderer 模块的显式 RenderSystem（Impl*）、扁平只读帧快照 RenderSceneView、管线无关 GpuResourceCache、分频 BindGroup 前向 PBR 管线、确定性哨兵偏导切线（闭环 TD-0002）与三类目标色彩空间契约（纯 C++20 + GLSL 430 core 零第三方库） | 设计或实现 Renderer 模块、编写内置 GLSL 着色器，以及上层 Runtime/应用层对接 RenderSceneView、程序化网格、标准材质或渲染目标时 |
| `Docs/Decisions/ADR-0012-RuntimeModule.md` | 确定 MJQEngine Layer 4 Runtime 模块的显式不透明 EngineContext（Impl*）、方式 A 托管入口 Run、预分配 SceneFrameExtractor、headless 离屏闭环与 <MJQ/Engine.h> 聚合头方案（纯 C++20 零第三方库） | 设计或实现 Runtime 模块，以及上层应用通过 <MJQ/Engine.h> 对接 EngineConfig、EngineContext、Application 与主循环时 |
| `Docs/Decisions/ADR-0013-SdkPackagingAndTemplate.md` | 确定采用增强 CMakePackageConfigHelpers 导出、纯标准库 Scripts/PackageSdk.py 双形态打包、Templates/SkyboxTemplate/ 与 Docs/SDK/ 交付 1.0 SDK 并闭环 TD-0001 | 维护 SDK 打包脚本、CMake 包导出、项目模板或 SDK 配套文档时 |
| `Docs/Decisions/ADR-0014-RhiResourceBarrier.md` | 确定在 Layer 1 RHI 引入高层语义 ResourceState、独立 Barrier.h 与批量 CommandList::ResourceBarrier 原语，在 OpenGL 4.3/4.5+ 双路径以 O(n) 白名单预校验与保守 glMemoryBarrier 落地，零隐式状态机 | 设计或实现 RHI Barrier、Render Graph、Vulkan 或 DirectX 12 后端同步与资源状态转换时 |
| `Docs/Decisions/ADR-0015-RendererRenderGraph.md` | 确定在 Layer 3 Renderer 内部引入声明式 DAG Render Graph（双位矩阵与 Compile/Realize/Execute 三阶段）、逻辑句柄级瞬态纹理池与自动 RHI ResourceBarrier 推导，并将 ForwardPipeline 无回归迁入 | 设计或实现 Renderer 多 Pass 管线（Shadow/IBL/HDR/Deferred）、瞬态纹理池或 Render Graph 自动 Barrier 推导时 |
| `Docs/Environment/BuildAndRun.md` | 从零配置 MJQEngine 开发环境（VS 2022、Python .venv、IDE 格式化）、使用 CMakePresets 构建与测试、安装与 ConsumerTest 验证及外部调试入口挂载步骤 | 首次搭建开发环境、执行本地配置/编译/测试/安装、配置外部调试项目或排查常见构建问题时 |
| `Docs/Environment/EnvironmentRequirements.md` | 定义开发、构建、测试和 CI 所需的工具与版本要求 | 配置新的开发机器时；新增或升级开发工具时；环境相关的构建或测试失败时 |
| `Docs/Project/FeatureCapabilities.md` | 如实记录 MJQEngine 当前已验证的工程基础能力与尚未实现的 1.0 目标业务模块 | 评估当前引擎实际具备哪些功能、核对模块实现进度或避免误判已规划文档为已实现功能时 |
| `Docs/Project/Glossary.md` | 统一 MJQEngine 文档中已使用的核心架构、构建、测试与 AI 研发体系术语定义及权威出处 | 撰写或阅读项目文档、确认专有名词统一叫法或新增术语时 |
| `Docs/Project/ProjectOverview.md` | 定义项目是什么、为什么做、目标、引擎定位、交付形态、技术方向、阶段划分、完成标准和核心原则 | 首次接触项目时；评估需求或方案是否符合项目方向时；涉及阶段划分或 1.0 完成标准时 |
| `Docs/Project/Roadmap.md` | 记录 MJQEngine 阶段 0 至 v1.0.0 已达成里程碑，以及阶段 4（v1.1 Render Graph 与现代前向渲染、v1.2 延迟渲染切换与任务/序列化、v1.3 Vulkan 与多线程、v2.0 DX12）演进规划与暂不排期边界 | 规划阶段 4 新需求、评估功能优先级或核对版本里程碑顺序时 |
| `Docs/Project/Scope.md` | 规定引擎 1.0 做什么、不做什么、后续候选方向、对未来功能的设计约束，以及范围变更流程 | 接到新需求时；设计 Renderer 或 RHI 时；实现中发现可能需要额外功能时 |
| `Docs/Project/TechDebt.md` | 登记 MJQEngine 已识别的技术债务、遗留风险与阶段性待复核事项 | 验收后记录遗留问题、规划重构或阶段 3 打包前复核已知待办时 |
| `Docs/SDK/ApiOverview.md` | 说明 <MJQ/Engine.h> 聚合入口、方式 A 生命周期、错误处理约定，并导航至 8 个模块权威文档 | 使用 MJQEngine 公共 API 开发应用或检索模块职责与契约时 |
| `Docs/SDK/KnownLimitations.md` | 记录 MJQEngine 1.0.0 SDK 的已知限制、范围边界、常见报错排查方法及版本兼容性说明 | 使用 SDK 遇到编译、链接、运行时错误或需要确认当前限制时 |
| `Docs/SDK/QuickStart.md` | 指导从解压 MJQEngine 1.0.0 SDK 到配置、编译并运行 SkyboxTemplate 的完整步骤 | 首次使用 MJQEngine SDK 创建或构建应用程序时 |
| `Docs/Standards/CodingStandards.md` | 规定 MJQEngine 的 C++20 排版格式、头文件组织、语言特性边界、异常与 RTTI 契约（E1）、动态 ABI 约束、Doxygen 注释及自动检查规则 | 编写、修改或审查任何 C++ 源码、头文件、测试或示例代码时 |
| `Docs/Standards/DocumentationRules.md` | 规定所有文档的分类、目录、命名、元数据、状态、变更控制、更新机制，以及知识库的建设规则 | 新建、修改或归档任何文档时；判断某份文档是否具有约束力时；引用知识库内容时 |
| `Docs/Standards/GitWorkflow.md` | 规定 MJQEngine 的分支使用、英文提交信息、合并提交策略、L3 提交推送权限及与 GitHub Actions ci-gate 门禁的配合规则 | 准备创建分支、编写提交信息、发起 Pull Request 或配置分支保护时 |
| `Docs/Standards/NamingConventions.md` | 规定 MJQEngine 的 C++ 标识符、宏、文件与 Python 脚本命名规则，以及与 clang-tidy readability-identifier-naming 的映射和豁免清单 | 编写、修改或审查任何 C++ 代码、新增头文件/源文件或维护 .clang-tidy 命名规则时 |
| `Docs/Standards/ThirdPartyPolicy.md` | 规定 MJQEngine 引入、评估、裁剪、补丁管理及 CMake 隔离第三方开源库的流程与硬性约束 | 评估、引入、升级或替换任何第三方 C++ 库时 |
| `Docs/Testing/TestingStrategy.md` | 定义 MJQEngine 当前的 Catch2 单元测试、ConsumerTest 端到端测试、阶段 2 渲染回归规划与人工验收边界 | 编写或组织测试用例、排查测试策略边界或规划阶段 2 渲染测试时 |
<!-- DOC_INDEX:END -->

本索引由 `Scripts/GenerateDocIndex.py` 根据 `Docs/` 与 `AI/` 下各文档头部的 `Summary` 和 `ReadWhen` 自动生成，请勿手工修改标记区块内的内容。

## 6. 构建与测试

> 请在 Developer PowerShell for VS 2022（或已执行 `vcvars64.bat` 的终端）中执行；完整搭建、安装、`ConsumerTest` 与调试说明见 `Docs/Environment/BuildAndRun.md`。

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc-debug
ctest --preset test-debug
```

单聚合动态库预设为 `windows-msvc-shared` / `windows-msvc-shared-debug` / `test-shared-debug`。

代码格式、异常/RTTI 词法检查与 `clang-tidy` 静态分析（需先在 `.venv` 安装 `requirements.txt`）：

```powershell
.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug
```

环境预检、文档检查与文档索引生成：

```powershell
.venv\Scripts\python.exe Scripts/CheckEnvironment.py
.venv\Scripts\python.exe Scripts/CheckDocs.py
.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check
```

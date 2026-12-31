---
Title: Renderer 模块开发报告
Summary: REQ-0012（MJQ::Renderer Layer 3 模块）实际完成内容、改动清单、非实质实现细节、四轮独立代码审查闭环记录及文档影响评估
ReadWhen: 验收 Renderer 模块时；追溯 REQ-0012 实施过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0012, PROP-0012, ADR-0011
---

# Renderer 模块开发报告

## 1. 完成情况

| 验收标准（`REQ-0012` v2） | 结果 | 证据 |
|---|---|---|
| 1. 需求卡经负责人确认，通过关卡 1 | 满足 | `Work/Requests/REQ-0012-RendererModule.md`（v2，`Confirmed`，2026-12-25） |
| 2. 方案经异源交叉评审与负责人批准，并转写 `ADR-0011` | 满足 | `PROP-0012` v3（`Approved`，Claude Sonnet 5.5 2 轮交叉评审修改后通过）与 `Docs/Decisions/ADR-0011-RendererModule.md`（`Approved`） |
| 3. `Source/Renderer/` 严守单向 DAG（`PUBLIC` 仅依赖 `Core`/`RHI`/`Resource`/`Debug`，零依赖 `Scene`/`Platform`）、零隐式全局可变单例、纯 C++20 零新增第三方库 | 满足 | `Source/CMakeLists.txt` 与头文件核查通过；`Source/Core/`～`Source/Scene/`、`ThirdParty/` 零修改 |
| 4. 静动态 Debug/Release/RelWithDebInfo 零警告编译（零 `C4251`、E1、全 `noexcept`） | 部分复测（见备注） | 2026-12-25 T06 初版已完成 6 构型编译与 `ctest` 98/98；2026-12-27 第 2–4 轮整改后按负责人指令仅复跑静态 `windows-msvc` Debug，其余五构型未重跑 |
| 5. 7 个公共头文件纯 ASCII、自包含、英文 Doxygen 注释；6 个内置着色器随 SDK 导出至 `share/MJQEngine/Shaders` | 满足 | 全部 7 个公共头与 6 个着色器已核查；临时安装树已验证导出全部 6 个着色器 |
| 6. 自动化测试、`ConsumerTest` 与工程门禁全部通过 | 部分复测（见备注） | 详见 [AutomatedTestReport.md](AutomatedTestReport.md)：最终版静态 Debug 下 `MJQRendererTests` 13/13（166459 断言）、静态 Debug `ConsumerTest OK \| Shared=OFF`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部通过；全量静态 Debug `ctest` 为 101/102（唯一失败为既有 `RHI.RenderPassAndReadback`，非本任务引入）；动态 `ConsumerTest` 与其余五构型未重跑 |
| 7. 完成独立代码审查与整改闭环，交付 `Renderer.md`、更新台账与交付物，通过关卡 4 验收 | 满足 | 第 4 轮独立审查结论 `修改后通过`，负责人已接受审查结论并删除临时中转文件；`Docs/Architecture/Modules/Renderer.md`（`Approved`）、`FeatureCapabilities.md`、`Glossary.md`、`TechDebt.md`、`AGENTS.md` 与本交付包已同步更新 |

## 2. 改动内容

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Renderer/Include/MJQ/Renderer/{RendererError.h, RendererHandles.h, RendererTypes.h, Material.h, RenderSceneView.h, RenderSystem.h, Renderer.h}` | 7 个纯 ASCII、零 STL 成员公共头文件 |
| 新增 | `Source/Renderer/Src/{RendererInternal.h, RendererError.cpp, RenderSystem.cpp, GpuResourceCache.cpp, ForwardPipeline.cpp}` | `RenderSystem`、`GpuResourceCache`、世代池、`DrainEvents` 同步与 `ForwardPipeline` 4 阶段录制 |
| 新增 | `Shaders/{ForwardPbr, Skybox, DebugLine}.{vert, frag}` | 6 个内置 GLSL `#version 430 core` 着色器 |
| 新增 | `Tests/Renderer/{RendererTestSupport.h, RendererCpuTests.cpp, RendererGpuTests.cpp}` | 13 个 Catch2 测试用例（CPU 契约 + `GL43`/`GL45` 离屏像素读回，166459 条断言） |
| 修改 | `Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/CMakeLists.txt` | 新增 `MJQRenderer` / `MJQ::Renderer`、着色器安装导出与 `MJQRendererTests` |
| 修改 | `Tests/ConsumerTest/{Main.cpp, CMakeLists.txt}` | 接入 `<MJQ/Renderer/Renderer.h>` 与安装树 `share/MJQEngine/Shaders` 加载验证 |
| 新增 | `Docs/Decisions/ADR-0011-RendererModule.md`、`Docs/Architecture/Modules/Renderer.md` | 正式 ADR（`Approved`）与模块文档（`Draft`，待关卡 4 转 `Approved`） |
| 新增 / 更新 | `Work/Requests/REQ-0012-RendererModule.md`、`Work/Proposals/PROP-0012-RendererModule.md`、`Work/Tasks/RendererModule/*`、`Work/Deliveries/RendererModule/*`、`AGENTS.md` | 需求、方案、计划、交付报告与实施期进度记录 |

## 3. 与方案的偏差

无实质性偏差（未改变公共 API/ABI、模块职责/依赖或验收标准）。

**内部非实质实现细节**：
- 已批准 `RendererStats` 未单独定义 `clippedDrawItemCount` 字段，故 `skippedDrawItemCount` 同时统计软跳过无效绘制项、`maxExpandedDrawsPerFrame` 展开截断与 PSO 缓存溢出跳过，并在 `RendererTypes.h` 英文 Doxygen 注释中明确说明。
- `Tests/Renderer/RendererTestSupport.h` 中的 `FillCube` 修正了 `+X`/`-X` 面绕序，仅影响测试网格。

## 4. 独立代码审查记录

- **审查方式**：独立新会话（第 1–3 轮 Grok 4.7；第 4 轮 Antigravity / Gemini），严格只读审查，不以同源子代理或实现会话自审替代。
- **审查基准与范围**：对照 `REQ-0012` v2、`PROP-0012` v3、`ADR-0011`、`TestPlan.md` 与 `AI/Roles/Reviewer.md` 七维度清单，核查全部 7 个公共头、5 个实现文件、6 个着色器、CMake 配置、`Tests/Renderer/**`、`Tests/ConsumerTest/**` 与 `git diff`。
- **审查轮次与最终结论**：共 **4 轮**（第 1–3 轮 `不通过`，第 3 轮后经负责人授权继续整改；第 4 轮 **`修改后通过`**，2026-12-27 负责人确认接受结论）。临时审查中转文件 `.CodeReview-RendererModule.md` 已删除。
- **问题与整改记录**：

| 编号 | 维度 | 严重程度 | 问题摘要 | 处理结果 |
|---|---|---|---|---|
| R01 | 1.需求与功能正确性 | 必须修改 | 模型图元 `materialIndex < 0` 误用 `materials[0]` 而非默认白 PBR 材质 | 已修复并复验（第 2 轮确认闭合） |
| R02 | 1.需求与功能正确性 | 必须修改 | `ForwardPbr.frag` 偏导切线 UV 二次翻转 | 已修复并复验（第 2 轮确认闭合） |
| R03 | 1.需求与功能正确性 | 必须修改 | PSO 缓存溢出导致整帧失败而非跳过计数 | 已修复并复验（第 2 轮确认闭合） |
| R04 | 1.需求与功能正确性 | 必须修改 | 展开子图元截断未累加可观察计数与告警 | 已修复并复验（第 2 轮确认闭合） |
| R05 | 5.反临时补丁与错误处理 | 必须修改 | `GenerateMipmaps` 与模型材质 `UpdateBuffer` 忽略 `Core::Result` | 已修复并复验（第 2 轮确认闭合） |
| R06 | 6.可维护性与 C++ 工程质量 | 必须修改 | `EnsureCubemap` 未校验格式/通道/行距即按 4 bpp 拷贝 | 已修复并复验（第 2 轮确认闭合） |
| R07 | 1.需求与功能正确性 / 7.测试质量 | 必须修改 | AC6 / `TestPlan.md` 测试缺口（法线贴图定向受光矩阵、6 朝向双色 Cubemap、色彩空间全要素、`skyboxExposure`、前景遮挡、`colorFormat` 白名单与深度失配、`UnloadImage` 后 Skybox 回退） | 已修复并复验（第 3 轮确认 ②–⑥，第 4 轮确认 ① 与 Skybox 回退全部闭合） |
| R08 | 6.可维护性 | 建议修改 | `estimatedGpuTextureBytes` 恒为 0 | 已采纳（第 2 轮确认闭合） |
| R09 | 6.可维护性 | 建议修改 | 电介质漫反射未乘 `0.96` | 已采纳（第 2 轮确认闭合） |
| R10 | 7.测试质量 | 建议修改 | `ConsumerTest` 无 OpenGL 4.3+ 时应跳过而非硬失败 | 已采纳（第 2 轮确认闭合） |
| R11 | 7.测试质量 | 建议修改 | `BuiltinShaderStrictLoad` 补计数分配器泄漏断言与超长 prefix | 已采纳（第 2 轮确认闭合） |
| R12 | 7.性能与资源 | 建议修改 | 缓存扩容改几何增长并补稳定帧零新增堆分配断言 | 已采纳（第 2 轮确认闭合） |
| R15 | 6.可维护性 | 建议修改 | `skippedDrawItemCount` 公共注释说明三类计数来源 | 已采纳（第 3 轮确认闭合） |
| R16 | 7.测试质量 | 建议修改 | 补金属度/粗糙度响应与合批切换计数断言 | 已采纳（第 3 轮确认闭合） |
| R18 | 7.测试质量 | 建议修改 | `ColorSpaceEquivalence` 跨格式比较前先断言 DebugLine 可见 | 已采纳（第 4 轮确认闭合） |
| R13/R14/R17/R19 | 仅供参考 | 仅供参考 | `AGENTS.md` 进度文案、初版 `RHI.SwapChainAndVsync` 偶发 `SIGSEGV`、占位纹理字节估算、既有 `RHI.RenderPassAndReadback` 失败 | 如实记录，不阻断本任务 |

## 5. 文档影响评估

- **结论**：需要更新以下文档。
- **已更新**：
  - `Docs/Decisions/ADR-0011-RendererModule.md`（`Approved`）；
  - `Docs/Architecture/Modules/Renderer.md`（`Approved`）；
  - `Work/Deliveries/RendererModule/{DevelopmentReport.md, AutomatedTestReport.md, ManualTestGuide.md}`；
  - `Work/Tasks/RendererModule/TaskList.md`（`Completed`，T05/T07 标 `Done`）；
  - `Docs/Project/FeatureCapabilities.md`（将 Renderer 改为已实现）；
  - `Docs/Project/Glossary.md`（增补 `RenderSystem` 与 `GpuResourceCache`）；
  - `Docs/Project/TechDebt.md`（`TD-0002` 更新为已解决，新增 `TD-0004` 跟踪 `RHI.RenderPassAndReadback`）；
  - `AGENTS.md`（更新当前任务为等待负责人提出下一个需求，并刷新自动文档索引）。

## 6. 遗留问题

1. **既有 `RHI.RenderPassAndReadback` 失败（R19）**：`Tests/RHI/RhiOpenGLTests.cpp(118)` 在 8×8 目标中心采样水平 `LineList` 绿线失败，本机独立复跑两次均复现；`Source/RHI/` 与 `Tests/RHI/` 零改动，非本任务引入，建议单独按 RHI 问题登记跟踪。
2. **最终版未重跑构型**：第 2–4 轮整改后仅复跑静态 `windows-msvc` Debug，其余五构型与动态 `ConsumerTest` 未重跑。
3. **1.0 已知限制**：`ManualSrgb` 下 `AlphaMode::Blend` 混合空间差异与单缓冲 `UpdateBuffer` 隐式同步风险已记入 `Renderer.md` 第 8 节。

## 7. 其他交付物

- 自动测试报告：[AutomatedTestReport.md](AutomatedTestReport.md)
- 人工测试说明：[ManualTestGuide.md](ManualTestGuide.md)
- 截图 / 性能报告：未生成（离屏像素断言已覆盖自动化验证）

## 验收结论（负责人）

- **结论**：通过
- **日期**：2026-12-27
- **意见**：接受第 4 轮独立审查结论并批准验收通过，同步更新台账并授予 L3 权限提交推送；既有 `RHI.RenderPassAndReadback` 失败记入 `TD-0004` 单独跟踪。

---
Title: Renderer 轻量 Render Graph 开发报告
Summary: REQ-0016 实际完成内容、改动清单、与方案的非实质偏差、两轮独立代码审查记录及文档影响评估
ReadWhen: 验收 REQ-0016 时；追溯 Renderer 轻量 Render Graph 实施过程时
Status: Accepted
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: REQ-0016, PROP-0016, ADR-0015
---

# Renderer 轻量 Render Graph 开发报告

## 1. 完成情况

| 验收标准（`REQ-0016` v2） | 结果 | 证据 |
|---|---|---|
| 1. 需求卡经负责人确认，通过关卡 1 | 满足 | `Work/Requests/REQ-0016-RenderGraph.md` v2（`Confirmed`） |
| 2. 完成技术方案（含现状实查、成熟引擎对标与异源交叉评审）并获批，转写 `ADR-0015` | 满足 | `Work/Proposals/PROP-0016-RenderGraph.md` v2（经 `Claude Sonnet 5.5` 交叉评审并获批准）、`Docs/Decisions/ADR-0015-RendererRenderGraph.md`（`Approved`） |
| 3. 严格遵守 `ADR-0002` E1、`ADR-0004` 与零新增第三方库约束 | 满足 | 公共头 `Source/Renderer/Include/MJQ/Renderer/**` 零修改（`git diff` 为空）；零虚函数/零 `std::function`/零异常/零 RTTI；`clang-format` 与 `clang-tidy` 全部零告警 |
| 4. `ForwardPipeline` 迁入后 1.0 公共 API、色彩空间、深度策略与渲染行为零回归 | 满足 | `RenderForwardFrame` 通过 `"ForwardMainPass"` 执行；现有全部 `MJQRendererTests`、`MJQRuntimeTests` 及双形态 `ConsumerTest` 均通过 |
| 5. 纯 CPU 单元测试与 OpenGL 4.3/4.5+ 双路径多 Pass 离屏 GPU 集成测试全部通过 | 满足 | `RenderGraphCpuTests.cpp`（`C01`～`C18`）与 `RendererGpuTests.cpp`（`G01`～`G03` GL43/GL45 双路径）全部通过；见 `AutomatedTestReport.md` |
| 6. 静态/共享双形态全量构建与 `ctest`、`Tests/ConsumerTest`、代码/文档门禁与独立代码审查闭环 | 满足 | Static Debug 128/128、Shared Debug 128/128、`ConsumerTest` Static/Shared 均通过、`CheckDocs.py` 与 `GenerateDocIndex.py --check` 通过、Round 2 独立代码审查结论为 **通过**（注：本机 Python→`git.exe` 异常已如实记录，改为直跑 `clang-format` 与 `clang-tidy`） |

## 2. 改动内容

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Renderer/Src/RenderGraphTransientPool.h` | 与 `RHI::Device` 解耦的瞬态纹理池头文件（`RgPoolBackend`、精确规格键、空闲回收与容量淘汰） |
| 新增 | `Source/Renderer/Src/RenderGraphTransientPool.cpp` | 瞬态纹理池实现 |
| 新增 | `Source/Renderer/Src/RenderGraph.h` | 轻量声明式 DAG `RenderGraph` 内部头文件（`RgPassResources`、只读检查接口、`debugName` 静态存储期契约） |
| 新增 | `Source/Renderer/Src/RenderGraph.cpp` | 双 `uint64_t[64]` 位矩阵、隐式版本化、Dead-Pass 剔除、确定性 Kahn、`ADR-0014` 白名单提前校验、`Compile → Realize → Execute` 三阶段实现 |
| 新增 | `Tests/Renderer/RenderGraphCpuTests.cpp` | 纯 CPU 单元测试（零 GL 上下文 + 假池后端，覆盖 `C01`～`C18`） |
| 新增 | `Docs/Decisions/ADR-0015-RendererRenderGraph.md` | 已批准 ADR，沉淀 `PROP-0016` v2 决策与交叉评审结论 |
| 新增 | `Work/Tasks/RenderGraph/{ImplementationPlan,TaskList,TestPlan}.md` | 实施计划、任务列表与测试计划 |
| 新增 | `Work/Deliveries/RenderGraph/{DevelopmentReport,AutomatedTestReport}.md` | 交付报告与自动测试报告 |
| 修改 | `Source/Renderer/Src/RendererInternal.h` | `RenderSystem::Impl` 挂载 `transientPool` 与 `renderGraph` |
| 修改 | `Source/Renderer/Src/RenderSystem.cpp` | 初始化、失败回滚与逆序销毁（图 → 池 → `cache`） |
| 修改 | `Source/Renderer/Src/ForwardPipeline.cpp` | 将 `RenderForwardFrame` 迁入 `"ForwardMainPass"`（`LoadOp::Clear`/`initialState = Undefined`/离屏 `hasFinalState = false`），并在 `End()`/`Submit` 失败分支前调用 `ResetTouchedSlotsToUndefined()` |
| 修改 | `Source/CMakeLists.txt` | 将 4 个内部文件加入 `MJQRenderer` 源文件列表 |
| 修改 | `Tests/CMakeLists.txt` | 为 `MJQRendererTests` 添加 `RenderGraphCpuTests.cpp`、`Source/Renderer/Src` include 与共享形态内部 `.cpp` 直编 |
| 修改 | `Tests/Renderer/RendererGpuTests.cpp` | 新增 `GL43` / `GL45` 双路径 `G01`～`G03`（双输出纹理红/绿像素回读验证帧内复用不串扰、Pass 内非法 Barrier 粘性错误） |
| 修改 | `AGENTS.md` | 更新“当前任务”与自动生成文档索引（57 entries） |

**零修改模块**：`Source/Renderer/Include/MJQ/Renderer/**`、`Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Runtime/`。

## 3. 与方案的偏差

- **无实质性偏离**（公共 API/ABI、模块依赖、三阶段生命周期与验收标准均严格对齐 `PROP-0016` v2 与 `ADR-0015`）。
- **内部非实质实现细节**：
  1. `RenderGraph` 增加 `AddPassDependency(uint32_t fromPass, uint32_t toPass)` 用于显式排序边与环路检测测试（写入 `m_explicitOrderAdj` 并合入 `m_orderAdj`）。
  2. `RenderGraph::TopologicalSortAlivePasses` 保留 `src/dst >= kMaxRenderGraphPasses` 防御守卫（并附注释），以消除 `clang-analyzer-security.ArrayBound` 对 `std::countr_zero` 返回范围的误报，保持零 `NOLINT` 压制。

## 4. 独立代码审查记录

- **审查方式**：异源模型独立只读会话（`Claude Sonnet 5.5` Medium，严格按 `AI/Roles/Reviewer.md` 七维度清单执行，共 **2 轮**）
- **审查结论**：Round 1 `修改后通过`（1 项必须修改 + 6 项建议修改）→ Round 2 **`通过`**（0 项必须修改，0 阻塞项）
- **问题与整改记录**：

| 编号 | 级别 | 问题摘要 | 处理结果 |
|---|---|---|---|
| M1 | 必须修改 | `ForwardPipeline.cpp` 中 `Execute` 成功后若 `End()` 或 `Submit` 失败，未调用 `ResetTouchedSlotsToUndefined()` | 已修复并在 `RenderGraphCpuTests.cpp` 补加回滚断言，Round 2 复核闭环 |
| S1 | 建议修改 | `RendererGpuTests.cpp` G02 仅读回绿色像素，无法检测 `t0`/`t1` 复用串扰 | 已改为 `outColorRed` / `outColorGreen` 双独立输出纹理并在同一 `Execute` 后分别读回验证，Round 2 复核闭环 |
| S2 | 建议修改 | `RenderGraphCpuTests.cpp` 缺少独立 `C12` 用例 | 已新增独立 `C12` 验证 `SwapChain` 零纹理 Barrier 与外部 WAW 同态保留，Round 2 复核闭环 |
| S3 | 建议修改 | `AddPass` 的 `debugName` 未注明静态存储期契约 | 已在 `RenderGraph.h` 补充注释，Round 2 复核闭环 |
| S4 | 建议修改 | `>= kMaxRenderGraphPasses` 防御分支看似死代码 | 已说明为满足 `clang-analyzer-security.ArrayBound`（零 `NOLINT`），并补简短注释，Round 2 接受保留 |
| S5 | 建议修改 | 离屏 `ImportTexture(..., Undefined, ...)` 未注明依赖 `LoadOp::Clear` | 已在 `ForwardPipeline.cpp` 补充注释，Round 2 复核闭环 |
| S6 | 建议修改 | `ResetTouchedSlotsToUndefined` 清除 `touchedThisFrame` 的取舍未注释 | 已在 `RenderGraphTransientPool.h` 补充注释，Round 2 复核闭环 |

## 5. 文档影响评估

- **结论**：需要更新文档。
- **已更新**：
  - `Docs/Decisions/ADR-0015-RendererRenderGraph.md`（方案批准后转写生效）
  - `Docs/Architecture/Modules/Renderer.md`（补充内部 `Render Graph` 章节与已知限制）
  - `Docs/Project/FeatureCapabilities.md`（在阶段 4 演进能力表中登记轻量 `Render Graph` 已实现）
  - `Docs/Project/TechDebt.md`（登记 `TD-0005`：1.1 整资源粒度限制与可选故障注入测试项）
  - `AGENTS.md`（更新“当前任务”为等待负责人提出下一个需求，并自动刷新文档索引至 57 项）

## 6. 遗留问题

1. **1.1 整资源粒度限制**：当前图内仅支持整资源粒度（`kAllMipLevels`/`kAllArrayLayers`/`kWholeBufferSize`），接入 `v1.1` CSM 多层阴影或 IBL 逐面/逐 mip 前须扩展 `(mip, layer)` 粒度跟踪（按 `ADR-0015` 验收后记入 `TechDebt.md`）。
2. **可选测试改进（非阻塞）**：`ForwardPipeline` 的 `End()` / `Submit` 失败分支暂无端到端故障注入测试（需要注入 `CommandList`/`Device` 故障），可后续按需补充。

## 7. 其他交付物

- 自动测试报告：`AutomatedTestReport.md`
- 人工测试说明：不适用（`ForwardPipeline` 保持 1.0 渲染结果零回归，无新增视觉交互）
- 截图：不适用
- 性能报告：不适用（稳态 `Reset`/`Compile` 零堆分配验证已纳入 `C02`）

## 验收结论（负责人）

- **结论**：通过
- **日期**：2027-01-01
- **意见**：验收通过

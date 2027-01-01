---
Title: Renderer 轻量 Render Graph 测试计划
Summary: REQ-0016 的纯 CPU 单元测试、OpenGL 4.3/4.5+ 双路径 GPU 集成测试及工程门禁验证矩阵
ReadWhen: 编写或执行本功能的测试时
Status: Draft
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: REQ-0016, PROP-0016, ADR-0015, ImplementationPlan.md, TaskList.md
---

# Renderer 轻量 Render Graph 测试计划

## 1. 测试范围

对应 [REQ-0016](../../Requests/REQ-0016-RenderGraph.md) v2 全部验收标准：
- 内部 `RenderGraph` 图编译、依赖边（RAW/WAR/WAW）、确定性 Kahn 拓扑排序、Dead-Pass 剔除、自动 `ResourceBarrier` 推导与 `ADR-0014` 白名单提前校验；
- `RenderGraphTransientPool` 跨帧按规格复用、帧内非重叠槽位复用、空闲回收、上限淘汰与 `Compile → Realize → Execute` 失败零泄漏；
- `ForwardPipeline` 迁移后的 1.0 行为与像素零回归；
- 静态与共享双形态构建、单测、`ConsumerTest`、代码检查与文档检查。

## 2. 自动化测试（AI 独立完成）

### 2.1 纯 CPU 单元测试（`Tests/Renderer/RenderGraphCpuTests.cpp`，零 GL 上下文）

| 编号 | 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|---|
| C01 | `Initialize` 参数与容量边界校验 | 单元 | `allocator == nullptr`、`maxPasses == 0` / `> 64` 返回 `InvalidArgument`；超限返回 `CapacityExceeded` | AC3, AC5 |
| C02 | 空图与单 Pass `Forward` 形状 | 单元 | 空图安全通过；单 Pass 写 `SwapChain` 不生成纹理 Barrier | AC4, AC5 |
| C03 | 线性与菱形 DAG 拓扑排序 | 单元 | 正确拓扑序，无多余依赖 | AC5 |
| C04 | 确定性 Kahn tie-break | 单元 | 同拓扑层多节点严格按声明序号最小优先输出 | AC5 |
| C05 | 扇入/扇出 WAR + WAW 排序 | 单元 | `A写→B,C读→D写` 时 D 必在 B、C 之后，Barrier 衔接正确 | AC5 |
| C06 | 环路检测与诊断 | 单元 | 构造环路返回 `InvalidArgument` 且诊断包含涉及 Pass `debugName` | AC5 |
| C07 | 合法性与 `ADR-0014` Usage/Format 校验 | 单元 | 越界句柄、同 Pass 重复访问、Buffer `ShaderRead`、`Present`、目标态 `Undefined`、Usage/Format 不匹配均返回 `InvalidArgument` | AC5 |
| C08 | 读未写瞬态纹理拒绝 | 单元 | 未写入直接读取瞬态纹理返回 `InvalidArgument` | AC5 |
| C09 | 被覆盖死写剔除 | 单元 | `A` 写瞬态/外部前被 `B` 无 `readsPrevious` 覆盖时，`A` 被正确剔除（瞬态链）或按外部根规则处理 | AC5 |
| C10 | `readsPrevious`（`LoadOp::Load`）链保活 | 单元 | `A写→B(isWrite, readsPrevious=true)` 时 `A` 不被剔除 | AC5 |
| C11 | `hasSideEffect` 根规则 | 单元 | 无外部输出但 `hasSideEffect=true` 的 Pass 及其上游被保活，无关死分支被剔除 | AC5 |
| C12 | `SwapChain` 过滤与 WAW 同态保留 | 单元 | `SwapChain` 不发纹理 Barrier；连续写→写（如 `ColorAttachment→ColorAttachment`）保留同态 Barrier | AC5 |
| C13 | 外部 `hasFinalState` 与全剔除 epilogue | 单元 | `hasFinalState=true` 在末尾补齐转换；全部 Pass 剔除时仍发射 `initial→final` | AC5 |
| C14 | 外部 `ImportBuffer` 状态跟踪 | 单元 | `UniformBuffer`/`CopyDst`/`VertexBuffer` 自动推导 `BufferBarrier` | AC5 |
| C15 | 帧内非重叠瞬态复用与首访必写 | 单元 | 同规格且 `prev.lastOrder < next.firstOrder` 复用同一逻辑槽位，验证 `ShaderRead→ColorAttachment` 衔接 | AC5 |
| C16 | 假池跨帧复用、`maxIdleFrames=4` 与上限淘汰 | 单元 | 跨帧复用零重建；空闲 4 帧自动销毁；池满优先淘汰不同规格最久空闲槽；全占用返回 `CapacityExceeded`；resize 抖动无泄漏 | AC5 |
| C17 | `Realize` 失败整体回滚 | 单元 | 第 2 个纹理创建失败时，第 1 个已借槽位被归还且 `lastState` 未污染 | AC5 |
| C18 | `Execute` 失败丢弃写回并重置 `Undefined` | 单元 | 回调失败时触及槽位重置为 `Undefined`，下一帧复用以 `Undefined→*` 开始 | AC5 |

### 2.2 OpenGL 4.3 / 4.5+ 双路径 GPU 集成测试（`Tests/Renderer/RendererGpuTests.cpp`）

| 编号 | 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|---|
| G01 | 多 Pass 离屏写→自动 Barrier→采样闭环 | 集成 | Pass A 绘制/清屏至瞬态纹理 → 自动 Barrier → Pass B 采样至输出目标，像素回读精确匹配（4.3 与 4.5+） | AC5 |
| G02 | 帧内同规格不重叠瞬态纹理复用不串扰 | 集成 | 两张同规格不重叠瞬态纹理复用同一池槽位，各自输出像素与预期一致 | AC5 |
| G03 | Pass 回调内误调 `ResourceBarrier` | 集成 | 验证被 RHI 粘性 `CommandListInvalidState` 捕获且安全失败 | AC5 |
| G04 | `ForwardPipeline` 零回归 | 集成 | 现有 `MJQRendererTests` 全部用例（SwapChain/离屏/PBR/Skybox/DebugLine/双色彩空间/双深度模式）通过 | AC4 |
| G05 | `Runtime` 端到端回归 | 集成 | 现有 `MJQRuntimeTests` 全部用例通过 | AC4 |

### 2.3 工程门禁检查

| 编号 | 检查项 | 命令 | 通过标准 |
|---|---|---|---|
| M01 | 静态预设构建与测试 | `cmake --build --preset windows-msvc-debug` + `ctest --preset test-debug` | 零错误/零警告，全量通过 |
| M02 | 共享预设构建与测试 | `cmake --build --preset windows-msvc-shared-debug` + `ctest --preset test-shared-debug` | 零错误/零警告，全量通过 |
| M03 | SDK 消费端测试 | 安装静态/共享包后构建运行 `Tests/ConsumerTest` | 通过 |
| M04 | 代码格式/E1/静态分析 | `.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug` | 通过 |
| M05 | 文档与索引检查 | `.venv\Scripts\python.exe Scripts/CheckDocs.py` + `Scripts/GenerateDocIndex.py --check` | 0 issues |
| M06 | 公共头纯洁性核查 | 检查 `git diff Source/Renderer/Include/` | 空输出（零修改） |

## 3. 自动化辅助测试（AI 执行并分析）

本期无新增视觉特效（`ForwardPipeline` 保持 1.0 渲染结果零回归），通过 `RendererGpuTests.cpp` 离屏像素回读验证与现有 `MJQRendererTests` / `MJQRuntimeTests` 覆盖。

## 4. 人工测试（负责人）

无强制视觉人工验收项；负责人可按需复核 `DevelopmentReport.md` 与独立代码审查报告。

## 5. 性能测试

本期无硬性帧率基准目标；通过 `RenderGraph` 稳态 `Reset` 零堆分配与 `RenderGraphTransientPool` 跨帧零重复创建/销毁纹理进行设计保障。

## 6. 测试环境

- Windows 10/11 x64，Developer PowerShell for VS 2022（MSVC 14.44），Ninja Multi-Config，`CMake >= 3.27`
- 支持 OpenGL 4.3+ / 4.5+ Core Profile 的 GPU 或驱动
- `.venv` Python 环境（含 `requirements.txt` 中的 `clang-format` / `clang-tidy`）

---
Title: Debug 模块测试计划
Summary: 定义 REQ-0009（Debug 模块）的 Catch2 确定性单元测试、ConsumerTest 消费验证与自动门禁通过标准
ReadWhen: 编写或执行 Debug 模块测试时
Status: Completed
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0009, PROP-0009, ADR-0008
---

# Debug 模块测试计划

## 1. 测试范围

覆盖 `REQ-0009` v2 验收标准 3–6 及 `PROP-0009` v2 §7 / 交叉评审 R16 列出的全部确定性验证项。本模块零 GPU 依赖，全部测试在任意无头 Windows / CI 环境下 100% 确定性执行（禁止使用 `std::this_thread::sleep_for`）。

## 2. 自动化测试（AI 独立完成）

| 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| D01 生命周期与移动安全 | 单元 | `Create()`、默认构造 `IsValid() == false`、移动构造/赋值后原对象安全无操作、`Reset()` | REQ-0009 #3/#4 |
| D02 分配器零泄漏与失败注入 | 单元 | 自定义计数 `Core::Allocator` 验证 `Create`/`Destroy` 分配释放严格配对；逐次注入 `Allocate` 返回 `nullptr`，验证回滚无泄漏并返回 `DebugError::OutOfMemory` | REQ-0009 #4 |
| D03 配置校验与零容量语义 | 单元 | `maxDeltaSeconds <= 0`/NaN/Inf、超上限容量返回 `InvalidConfig`；`frameHistoryCapacity=0` / `maxScopesPerFrame=0` / `maxScopeDepth=0` / `maxMetricsPerFrame=0` / `maxLines=0` 安全退化 | REQ-0009 #4 |
| D04 三级运行时开关 | 单元 | `SetEnabled`/`SetDrawEnabled`/`SetStatsEnabled` 独立生效与关闭零写入 | REQ-0009 #6 |
| D05 帧状态机与非法序列 | 单元 | 未初始化、帧外 `Draw`/`Record`/`BeginScope`/`EndScope`、无 `BeginFrame` 的 `EndFrame`、重复 `BeginFrame`（先归档上一帧）、`ExtractDrawSnapshot()` 后至 `EndFrame()` 前仍允许 `Record*` 与作用域、`frameIndex` 自 `1` 起 | REQ-0009 #6 |
| D06 虚拟时钟、回退与帧钳制 | 单元 | 注入 `DebugClockFn` 精确校验作用域毫秒耗时、时钟回退钳制为 `0.0` 并递增 `clockRollbackCount`、`maxDeltaSeconds` 上下限及 NaN/Inf 钳制 | REQ-0009 #6 |
| D07 作用域嵌套、溢出平衡与未闭合复位 | 单元 | 父子 `depth`/`parentIndex` 前序记录；超深度/超容量触发 `droppedScopes` 且 `ignoredScopeDepth` 保护父作用域不被误弹；未闭合作用域在 `EndFrame`/`BeginFrame` 复位并计数 | REQ-0009 #6 |
| D08 指标追加与环形历史 | 单元 | 同名指标 O(1) 追加、超限 `droppedMetrics`、帧历史超过容量后按从旧到新顺序覆盖并精确计算 avg/min/max/FPS | REQ-0009 #6 |
| D09 ASCII 过滤与字符串截断 | 单元 | `nullptr`/空串、超长 `category`/`name` 截断并保证 `'\0'` 结尾、非可见字节替换为 `'?'` | REQ-0009 #6 |
| D10 9 类图元展开与非有限防护 | 单元 | `DrawLine`/`DrawRay`/`DrawAabb`/`DrawBox`(2 重载)/`DrawSphere`/`DrawCircle`/`DrawAxes`/`DrawGrid`/`DrawFrustum` 线段数与关键顶点；NaN/Inf/负半径/零向量安全忽略 | REQ-0009 #6 |
| D11 `Frustum` 三种 `ClipDepthMode` | 单元 | 校验 `ZeroToOne`、`ReversedZeroToOne`、`MinusOneToOne` 三模式近/远面角点与 12 条边 | REQ-0009 #6 |
| D12 颜色小端字节序与顶点布局 | 单元 | `PackColorRgba8(r,g,b,a)` 内存字节序 `[R, G, B, A]`；`DebugLineVertex` `sizeof == 16`、`offsetof`（0 / 12）与 `is_trivially_copyable` | REQ-0009 #5/#6 |
| D13 双深度桶、定时衰减与稳定压实 | 单元 | `depthTested`/`overlay` 互不串桶；`durationSeconds > 0` 先显示后衰减、`dt=0` 不过期、到期按整线段稳定前移压实（不打乱剩余线段顺序） | REQ-0009 #6 |
| D14 原子整图元丢弃 | 单元 | 剩余配额不足以容纳完整图元（如 Sphere/Box）时整体丢弃零写入，并按完整所需线段数计入 `droppedLines` | REQ-0009 #6 |
| D15 冻结快照稳定性 | 单元 | `ExtractDrawSnapshot()` 返回指针在后续同帧继续 `Draw*` 及下一帧 `BeginFrame` 时保持不变；`GetStatsSnapshot()` 指针在后续帧中保持不变直至下次 `EndFrame()` | REQ-0009 #6 |
| D16 摘要输出与日志安全 | 单元 | `FormatSummary` 返回值不含 `'\0'`、容量不足安全附加 `"..."`、`FormatBuffer` 重载；`LogSummary` 经自定义 `Core::LogSink` 验证包含 `{}` 的指标/作用域名称不会被误解析或崩溃 | REQ-0009 #6 |
| D17 SDK 消费端验证 | 集成 | 安装后 `Tests/ConsumerTest` 通过 `find_package(MJQEngine)` 包含 `<MJQ/Debug/Debug.h>` 并成功链接运行（静态与动态模式） | REQ-0009 #4/#6 |
| D18 代码与文档自动门禁 | 门禁 | `Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check` 全通过 | REQ-0009 #5/#6 |

## 3. 自动化辅助测试（AI 执行并分析）

不适用（本模块为纯 CPU 基础设施，不含窗口、渲染或截图）。

## 4. 人工测试（负责人）

不适用（无可视化界面或 GPU 行为；人工仅需在关卡 4 验收自动化证据与代码审查报告）。

## 5. 性能测试

无硬性基准门限；通过预分配零堆分配验证（D02 中确认帧循环期间 `Allocate` 调用次数为 `0`）确保热路径性能特征符合设计。

## 6. 测试环境

- Windows 10/11 x64，Developer PowerShell for VS 2022（MSVC 14.44+，Ninja Multi-Config）
- `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 `Debug`、`Release`、`RelWithDebInfo` 构型

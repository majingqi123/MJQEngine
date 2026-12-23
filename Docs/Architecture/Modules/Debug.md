---
Title: Debug 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 2 Debug 模块的显式 DebugContext（Impl*）、双深度桶 16 字节 LineList 冻结快照、有界预分配性能统计与结构化 Logger 摘要方案（纯 C++20 零第三方库）
ReadWhen: 使用 Debug 模块，或设计依赖性能统计、调试绘制快照或摘要输出的上层 Scene/Renderer/Runtime 模块时
Status: Approved
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: ADR-0008, ADR-0005, ADR-0004, ADR-0002, ../SystemArchitecture.md, Core.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md
---

# Debug 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0008`（`REQ-0009` v2 / `PROP-0009` v2）编写，已于 2026-12-23 随 `REQ-0009` 关卡 4 验收通过正式生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 2，`MJQDebug` / `MJQ::Debug`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：仅 `PUBLIC` 依赖 Layer 0 `MJQ::Core`；零依赖 `Platform`、`RHI` 及其他上层模块；零第三方库。
- **公共头文件纯洁性**：`Source/Debug/Include/MJQ/Debug/**` 保持 100% 纯 ASCII、自包含，不包含 `<windows.h>` 或第三方头。
- **ABI 与异常契约**：严格遵守 `ADR-0002` E1（禁用异常与 RTTI，公共 API 与析构/移动全 `noexcept`）与 `ADR-0004` 零 `C4251` 边界（`DebugContext` 仅含 `Impl* m_impl`；快照视图仅用 `{const T* data; std::size_t count;}` 风格 POD 指针与计数，零 STL 成员跨 ABI）。
- **注入约定**：`DebugConfig` 中的非拥有 `allocator` / `logger` 指针在非空时必须长于对应 `DebugContext`。`allocator == nullptr` 时使用模块内部静态 `Core::SystemAllocator`；`clockFn == nullptr` 时使用 `std::chrono::steady_clock`。
- **1.0 线程契约**：`DebugContext` 非线程安全，仅由逻辑/主线程调用。未来多线程渲染可将单份冻结快照扩展为 N 缓冲环，无需破坏现有公共 API/ABI。

## 2. 公共头文件布局

聚合入口为 `<MJQ/Debug/Debug.h>`，包含以下 7 个公共头文件（命名空间 `MJQ::Debug`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `DebugError.h` | `enum class DebugError : std::uint32_t`（`1024..1028`）、`ToErrorCode`、`DebugErrorToString`、`MakeDebugError` | 复用 `Core::ErrorCode::DebugBase`（1024 起），无 `Ok = 0`，对齐 `PlatformError` / `RhiError` |
| `DebugTypes.h` | `DebugClockFn`、`DebugConfig` | 可选时钟注入与有界容量；默认容量为可调经验值，非 ABI 契约 |
| `DebugDrawTypes.h` | `PackColorRgba8`、`DebugDrawOptions`、`DebugLineVertex`、`DebugDrawSnapshot` | 16 字节 `LineList` 顶点；`static_assert` 锁定 `is_trivially_copyable`、`sizeof == 16`、`offsetof`（0 / 12） |
| `DebugStatsTypes.h` | `DebugMetricKind`、`DebugMetricSample`、`DebugScopeSample`、`DebugFrameSample`、`DebugFrameStatsSummary`、`DebugStatsSnapshot` | 定长可见 ASCII 缓冲与归档统计快照 POD |
| `ScopedTimer.h` | `ScopedTimer`、`MJQ_DEBUG_SCOPE` | RAII 作用域计时；空指针为零开销空操作 |
| `DebugContext.h` | `DebugContext`（`Impl*`） | 显式调试宿主：生命周期、帧状态机、绘制、统计、快照与摘要 |
| `Debug.h` | — | `Debug` 模块全量聚合头 |

## 3. 帧生命周期状态机与快照有效期

- **状态**：`Uninitialized / MovedFrom`（`IsValid() == false`）、`Idle`、`InFrame`。
- **`frameIndex`**：`Create()` / `Reset()` 后为 `0`；首次 `BeginFrame()` 递增为 `1`。
- **`BeginFrame(dt)`**：将 `dt` 钳制到 `[0, maxDeltaSeconds]`（NaN / Inf / 负值钳为 `0.0`）；衰减定时线；清空单帧缓冲、指标、作用域与丢弃计数；`++frameIndex`；进入 `InFrame`。若已处于 `InFrame`，先等价调用一次 `EndFrame()` 归档上一帧。
- **`EndFrame()`**：统计残留未闭合作用域并清空栈，计算 FPS 与环形历史，覆写归档快照，回到 `Idle`。`Idle` 下为幂等空操作。
- **帧内写入窗口**：`Draw*`、`Record*`、`BeginScope` / `EndScope` 仅在 `InFrame` 且对应开关开启时生效。允许在 `ExtractDrawSnapshot()` 之后、`EndFrame()` 之前继续调用 `Record*` 与作用域，以匹配 `ADR-0004` 帧内第 5 阶段。
- **绘制快照**：`ExtractDrawSnapshot()` 将当前可见线段拷入冻结缓冲。`InFrame` 拷入定时线后再拷入单帧线；`Idle` 仅提取剩余定时线。指针有效至下次 `ExtractDrawSnapshot()`、`Reset()` 或销毁。`GetDrawSnapshot()` 返回上次冻结结果，未曾提取则为空。
- **统计快照**：`GetStatsSnapshot()` 由独立归档缓冲支撑，有效至下次 `EndFrame()`、`Reset()` 或销毁。
- **三级开关**：`SetEnabled` / `SetDrawEnabled` / `SetStatsEnabled` 及对应 getter 独立生效；关闭后对应热路径零写入。

| 方法 | `Uninitialized / MovedFrom` | `Idle` | `InFrame` |
|---|---|---|---|
| `BeginFrame(dt)` | 无操作 | 钳制 `dt`、衰减定时线、清空单帧状态、`++frameIndex`、进入 `InFrame` | 先归档上一帧，再按 `Idle` 路径开启新帧 |
| `EndFrame()` | 无操作 | 无操作（幂等） | 归档统计并回到 `Idle` |
| `Draw*` | 无操作 | 无操作 | `enabled && drawEnabled` 时展开并原子写入 |
| `Record*` / 作用域 | 无操作 | 无操作 | `enabled && statsEnabled` 时记录 |
| `ExtractDrawSnapshot()` | 返回空快照 | 返回当前定时线冻结快照 | 拷贝定时线 + 单帧线并返回（幂等） |
| `GetStatsSnapshot()` / 摘要 | 空快照 / 返回 `0` / 无操作 | 输出上次 `EndFrame()` 归档结果 | 输出上次 `EndFrame()` 归档结果 |

## 4. 调试几何：双深度桶、定时衰减与 9 类图元

- **顶点与拓扑**：`DebugLineVertex` 为 `{ Vec3 position; uint32_t colorRgba8; }`。`PackColorRgba8` 按小端内存序写入 `[R, G, B, A]`，与 `RHI::Format::Rgba8Unorm` 对齐。每 2 个连续顶点构成一条线段，顶点计数恒为偶数。1.0 固定 1.0px 线宽，由后续 `Renderer` 消费快照绘制。
- **双深度桶**：`depthTested`（`depthTest == true`）与 `overlay`（`depthTest == false`）互不串桶。每桶内部**分离单帧数组与定时数组**，共享该桶线段配额（`singleFrameCount + timedCount <= maxBucketLines`）。
- **先显示后衰减**：`durationSeconds > 0` 的图元立即写入定时数组并保留完整寿命，本帧完整参与快照；后续每次 `BeginFrame(dt)` 按钳制后的 `dt` 扣减剩余时间，仅移除 `remaining <= 0` 的项。`clampedDt == 0` 时不衰减、不过期。
- **稳定压实**：到期线段以整条线段（2 顶点）为单位单遍写指针前移压实，保持剩余线段的提交顺序。
- **原子整图元丢弃**：剩余配额不足以容纳完整图元时整体不写入，并按该图元所需线段数累加 `droppedLines`。
- **非法输入**：非有限坐标、非有限 `durationSeconds`、非法半径/长度、零向量方向或法线、无效 AABB、近零四元数，以及展开后出现非有限顶点的图元，均在写入前忽略，不计入丢弃。

| API | 参数与约束 | 线段数 | 非法输入处理 |
|---|---|---|---|
| `DrawLine` | `start`, `end` | `1` | 任一分量非有限则忽略 |
| `DrawRay` | `origin`, `direction`, `length` | `1` | 非有限、`length <= 0` 或方向长度 `< kEpsilon` 则忽略（内部归一化） |
| `DrawAabb` | `Core::Math::Aabb` | `12` | `!aabb.IsValid()` 或非有限则忽略 |
| `DrawBox`（中心 + 半长 + 旋转） | `center`, `halfExtents`, `rotation` | `12` | 非有限、任一半长 `< 0` 或四元数近零则忽略；非单位四元数先归一化 |
| `DrawBox`（矩阵） | `worldTransform`（单位立方体 `[-0.5, 0.5]^3`） | `12` | 任一元素非有限则忽略 |
| `DrawSphere` | `center`, `radius`, `segments`（钳制 `[8, 64]`，默认 `16`） | `3 × segments`（XY / XZ / YZ 三正交大圆） | 非有限或 `radius <= 0` 则忽略 |
| `DrawCircle` | `center`, `normal`, `radius`, `segments`（钳制 `[8, 64]`，默认 `24`） | `segments` | 非有限、`radius <= 0` 或法线零长则忽略 |
| `DrawAxes` | `transform`, `axisLength`（默认 `1.0`）, `durationSeconds`, `depthTest` | `3`（`+X` 红、`+Y` 绿、`+Z` 蓝） | 非有限或 `axisLength <= 0` 则忽略 |
| `DrawGrid` | `origin`, `cellSize`, `halfCellCount`（钳制 `[1, 128]`） | `2 × (2 × halfCellCount + 1)`（XZ 平面） | 非有限或 `cellSize <= 0` 则忽略 |
| `DrawFrustum` | `inverseViewProjection`, `depthMode` | `12`（近面 4 + 远面 4 + 侧棱 4） | 矩阵非有限或逆投影 `abs(w) < kEpsilon` 则忽略 |

`DrawFrustum` 的近/远裁剪空间 Z：`ZeroToOne` 为 `0.0 / 1.0`，`ReversedZeroToOne` 为 `1.0 / 0.0`，`MinusOneToOne` 为 `-1.0 / 1.0`。

## 5. 有界性能统计、作用域计时与字符串契约

- **`Create()` 校验**：`maxDeltaSeconds` 必须有限且 `> 0`；容量不得超过 `frameHistoryCapacity <= 4096`、`maxMetricsPerFrame` / `maxScopesPerFrame <= 65536`、`maxScopeDepth <= 256`、每桶线段 `<= 1048576`；全部字节乘积使用 `size_t` 溢出检查。失败返回 `InvalidConfig` 或 `OutOfMemory`，并按分配逆序回滚。
- **零容量退化**：`frameHistoryCapacity == 0` 时 `historyCount` 保持 `0`，avg / min / max 等于 `lastDeltaSeconds`；`maxScopesPerFrame == 0` 或 `maxScopeDepth == 0` 时禁用作用域计时且不分配；`maxMetricsPerFrame == 0` 时禁用指标；对应桶 `maxLines == 0` 时丢弃该桶全部线段。
- **作用域**：`BeginScope` 按前序写入 `name` / `depth` / `parentIndex` 并压栈；`EndScope` 弹出栈顶并填入 `durationMs`。深度或容量溢出时递增 `droppedScopes` 与 `ignoredScopeDepth`；对应 `EndScope` 在 `ignoredScopeDepth > 0` 时只递减该计数，保持父作用域栈平衡。帧内关闭 `enabled` / `statsEnabled` 时，若仍有未闭合作用域，后续 `BeginScope` 只递增 `ignoredScopeDepth`，`EndScope` 仍按配对弹栈或递减忽略计数。未闭合作用域在 `EndFrame()` 计入 `unclosedScopeCount` 并清空栈。
- **时钟回退**：作用域结束时间戳小于开始时间戳时，`durationMs` 钳制为 `0.0` 并递增 `clockRollbackCount`。
- **指标**：`RecordCounter` / `RecordGauge` / `RecordTimingMs` 对同名指标做 O(1) 追加，不查重、不聚合；超限递增 `droppedMetrics`。
- **可见 ASCII**：定长 `char[]` 仅保留 `[0x20, 0x7E]`，其余字节替换为 `'?'`；超长截断并保证 `'\0'` 结尾。空输入写成空串。
- **默认容量内存预算**：默认 `120 / 256 / 512 / 32 / 8192 / 4096` 下，预分配合计约 `1.29 MiB`，热路径零堆分配。

## 6. 摘要输出

- **`FormatSummary(char*, std::size_t)`**：将上次归档摘要写入调用方缓冲，返回写入字节数（不含 `'\0'`）。`outBuffer == nullptr` 或 `outCapacity == 0` 时返回 `0`。容量不足时按 `Core::FormatBuffer` 语义截断并追加 `"..."`。
- **`FormatSummary(Core::FormatBuffer<Capacity>&)`**：头文件内联重载，先 `Clear()`，再写入格式化结果。容量不足时由 `FormatBuffer` 截断并置 `IsTruncated()`。
- **`LogSummary`**：使用 `Core::FormatBuffer<1024U>` 格式化后调用 `Core::Logger::LogMessage`，用户名称不会被当作 `{}` 模板二次解析。未初始化或 `logger == nullptr` 时为空操作。默认级别 `Info`，默认分类 `"Debug"`。

摘要文本包含 `frame`、`dt`、`fps`、`avg` / `min` / `max`、`hist`、深度测试/覆盖线段数、丢弃计数、未闭合作用域与时钟回退计数，并追加已归档指标与作用域条目。

## 7. 最小使用示例

```cpp
#include <MJQ/Debug/Debug.h>

MJQ::Core::Result<void> RecordDebugFrame(MJQ::Core::Logger& logger) noexcept
{
    using namespace MJQ::Debug;

    auto created = DebugContext::Create({.logger = &logger});
    if (created.HasError())
    {
        return created.GetError();
    }
    DebugContext debugContext = std::move(created.Value());

    debugContext.BeginFrame(0.016);
    {
        MJQ_DEBUG_SCOPE(&debugContext, "Logic");
        debugContext.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
        debugContext.RecordGauge("Frame", "dt", 0.016);
    }
    const DebugDrawSnapshot snapshot = debugContext.ExtractDrawSnapshot();
    (void)snapshot;
    debugContext.EndFrame();
    debugContext.LogSummary();
    return {};
}
```

## 8. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-23 | 初版批准（随 REQ-0009 / PROP-0009 v2 / ADR-0008 验收通过生效）。 |

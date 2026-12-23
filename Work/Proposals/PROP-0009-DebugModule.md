---
ID: PROP-0009
Version: 2
Title: Debug 模块设计与实现方案
Summary: 为 MJQEngine Layer 2 Debug 模块提出基于显式 DebugContext（Impl*）、双深度桶 16 字节线段顶点冻结快照、有界预分配性能统计与结构化 Logger 摘要的纯 C++20 方案（已吸收交叉评审 R01-R16）
ReadWhen: 审批本方案时；实施对应任务时
Status: Approved
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Level: L
Related: REQ-0009, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ADR-0006, ADR-0007
---

# PROP-0009 Debug 模块设计与实现方案

> **陈述标注约定**：本文按 `AI/Roles/Researcher.md` 严格区分 **事实（Fact）**、**推断（Inference）** 与 **建议（Recommendation）**。

## 1. 问题

- **对应需求**：`REQ-0009`（版本 2，已通过关卡 1，`Status: Confirmed`）
- **要解决的问题**：为 Layer 2 模块 `MJQDebug` / `MJQ::Debug` 设计并冻结跨 `Scene`、`Renderer` 与 `Runtime` 共享的公共 API 与零 `C4251` 动态库 ABI，实现：
  1. 显式 `DebugContext`（零隐式全局可变单例，仅依赖 `Core`）；
  2. 帧性能统计汇总、轻量 CPU 作用域计时（内置 `std::chrono::steady_clock` + 可选测试时钟注入）与固定长度历史环形缓冲；
  3. 常见 3D 调试图元（Line、Ray、AABB、Box、Sphere、Circle、Axes、Grid、Frustum）在 `Debug` 内部统一展开为线段列表并提取只读快照供 `Renderer` 绘制；
  4. 结构化调试信息格式化输出（`Core::FormatBuffer` / ABI 安全字符缓冲及 `Core::Logger*`）。
- **决策点（请负责人拍板的具体问题）**：
  1. **整体架构与线程契约**：是否采用**方案 B**（统一显式 `DebugContext` + `Impl*` PIMPL + 内部 `Stats`/`Draw`/`Summary` 分离 + 1.0 明确非线程安全/逻辑线程独占契约 + 可无痛升级至 N 缓冲快照环）？
  2. **调试几何顶点布局、分桶、原子丢弃与定时衰减**：是否同意按 **“深度测试（`depthTested`）/ 覆盖叠加（`overlay`）”双桶** 存储，采用 16 字节 POD `DebugLineVertex { Core::Math::Vec3 position; std::uint32_t colorRgba8; }`（小端内存序 `[R, G, B, A]`、`LineList` 每 2 顶点一线段）、1.0px 固定线宽、单帧/定时数组分离并**稳定前移压实（禁用 swap-remove）**、先显示后衰减，以及**整个图元原子写入/丢弃**？
  3. **有界性能统计与作用域计时模型**：是否同意采用默认容量（帧历史 `120`、单帧命名指标 `256`、单帧 CPU 作用域 `512`、最大深度 `32`，均为可调配置项而非 ABI；不含 P95）、定长可见 ASCII 缓冲、`ignoredScopeDepth` 栈平衡、`maxDeltaSeconds` 上限钳制与 `steady_clock` + 可选 `DebugClockFn` 注入？
  4. **摘要输出与运行时开关**：是否同意提供 ABI 安全的 `FormatSummary(char*, std::size_t)`（返回写入字节数不含 `'\0'`，截断附加 `"..."`）、头文件内联 `Core::FormatBuffer` 重载、`LogSummary`（走 `Core::FormatBuffer<1024U>` + `Logger::LogMessage` 避开 `{}` 二次解析），以及 `enabled` / `drawEnabled` / `statsEnabled` getter/setter？
  5. **错误码、零第三方库与文档同步**：是否同意 `DebugError` 自 `1024` 起始（无 `Ok = 0`，对齐 `PlatformError`/`RhiError`）、1.0 零第三方库依赖，并一并批准同步修订 `Docs/Architecture/SystemArchitecture.md` 第 64 行（删除“文本收集缓冲”字样以对齐 `REQ-0009` v2）？

## 2. 现状分析

### 2.1 代码与架构事实（Fact）

1. **模块目录与 CMake 管理方式**：`Source/` 当前仅包含 `Core`、`Platform`、`RHI` 三个模块，尚无 `Source/Debug/`；`Docs/Architecture/Modules/` 下尚无 `Debug.md`。`Source/CMakeLists.txt` 以变量列表方式统一管理各模块头文件与源文件（无需在 `Source/Debug/` 下新增独立 `CMakeLists.txt`），动态模式下构建为 `OBJECT` 库聚合进 `MJQEngine.dll`，静态模式下构建为 `STATIC` 库并由 `MJQEngine` `INTERFACE` 目标聚合。
2. **错误码预留**：`Source/Core/Include/MJQ/Core/Error.h`（L44）已定义 `ErrorCode::DebugBase = 1024`（保留区间 `1024..1279`）；既有模块 `PlatformError`（`256` 起）与 `RhiError`（`512` 起）均**不含 `Ok = 0`** 枚举项，并统一提供 `ToErrorCode`、`*ErrorToString` 与 `Make*Error`。
3. **可复用 `Core` 设施**：
   - 数学库（`Source/Core/Include/MJQ/Core/Math/`）：`Vec3`、`Quat`、`Mat4`、`Aabb`、`Ray`、`ClipDepthMode`（注：`Geometry.h` **仅包含 `Aabb` 和 `Ray`，无 `Sphere` 或 `Frustum` 类型**）。
   - 内存分配（`Source/Core/Include/MJQ/Core/Memory.h`）：`Allocator`（对齐 2 的幂、无异常 `Allocate`/`Deallocate`）与 `SystemAllocator`。
   - 格式化与日志（`Source/Core/Include/MJQ/Core/Format.h`、`Log.h`）：零堆分配 `FormatBuffer<Capacity>`（基于 `std::to_chars`，溢出时截断并追加 `"..."` + `'\0'`）；线程安全显式注入 `Logger`，提供 `LogMessage(level, category, message, file, line)`（直接分发预格式化消息，**不二次解析 `{}`**）。
   - 错误返回（`Result.h`）：无异常 `Result<T>` / `Result<void>`。
4. **与 `RHI` 的契约衔接**：`Docs/Architecture/Modules/RHI.md`（`ADR-0007`）已提供 `LineList` 拓扑与 `ClipDepthMode` 支持。`Debug` 仅在 CPU 侧输出纯 POD 线段顶点数组，与 `RHI` 零直接依赖。
5. **待同步的既有架构文档**：`Docs/Architecture/SystemArchitecture.md` 第 64 行目前仍写 `Debug` 包含“调试线框/文本收集缓冲”，与 `REQ-0009` v2（去除屏幕/世界文本收集缓冲）存在措辞差异，须经负责人批准后在实施/验收阶段同步修订。

### 2.2 受影响模块与相关 ADR

- **新增模块**：`Source/Debug/`（公共头 `Source/Debug/Include/MJQ/Debug/`，实现 `Source/Debug/Src/`）。
- **受影响的构建与测试文件**：`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`、`Tests/CMakeLists.txt`、`Tests/Debug/**`、`Tests/ConsumerTest/**`。
- **受影响的文档**：`Docs/Decisions/ADR-0008-DebugModule.md`、`Docs/Architecture/Modules/Debug.md`、`Docs/Architecture/SystemArchitecture.md`（第 64 行文本缓冲措辞同步）、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md`。
- **相关已批准 ADR**：`ADR-0001`、`ADR-0002`、`ADR-0004`、`ADR-0005`、`ADR-0006`、`ADR-0007`。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| C++20 `std::chrono::steady_clock` 保证单调递增（不受系统墙钟调整影响），可在零 `<windows.h>` 泄漏下实现轻量 CPU 作用域计时。 | ISO/IEC 14882:2020 `[time.clock.steady]` | A |
| MSVC STL（Windows x64）中 `std::chrono::steady_clock` 底层直接封装 Win32 `QueryPerformanceCounter`/`QueryPerformanceFrequency`，具备亚微秒级分辨率。 | Microsoft Learn — MSVC `<chrono>` (`steady_clock`) | A |
| 在现代跨平台图形 API 中仅 `1.0px` 线段宽度具备普遍硬件保证：OpenGL 3.1+ Core Profile 前向兼容上下文已移除/不保证 `>1.0px` 宽线（仅 `1.0px` 必然受支持）；Vulkan 需显式启用 `wideLines` 设备特性；DirectX 12 `D3D_PRIMITIVE_TOPOLOGY_LINELIST` 仅支持 1.0px 线宽。 | Khronos OpenGL Core Profile Specification / Vulkan 1.3 Specification (`wideLines`) / Microsoft DirectX 12 Line Rasterization | A |
| 逻辑更新与渲染消费之间采用只读 POD 快照可隔离跨阶段读写，避免在公共头中暴露 STL ABI。 | `ADR-0004`（`SystemArchitecture.md` §7）与 `Scope.md` §2 | A |

### 3.2 成熟引擎对标分析

| 引擎（含版本） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Godot 4（4.3 / 4.4 官方文档）** | 全局 `Performance` 单例暴露内置指标与自定义监控（`add_custom_monitor("category/name", callable)`），按斜杠分类供调试监视器与脚本查询。 | 优点：分类清晰、支持代码侧只读查询。<br>缺点：依赖全局单例与动态 `Callable`/`Variant`，且官方注明负值会被钳制为 `0`；耦合编辑器监视器 UI。 | **借鉴**：`category` + `name` 分层命名分类与只读程序化查询。<br>**不照搬**：全局单例、`Callable`/`Variant` 动态回调、负值钳制及编辑器 UI。 | https://docs.godotengine.org/en/4.3/classes/class_performance.html （A） |
| **Wicked Engine（GitHub `master` C++20）** | `wi::profiler` 提供嵌套 CPU/GPU Range 计时与 `AddStat()`，并内置 `DrawData()` 屏幕绘制；`wi::renderer::DrawLine()`/`DrawBox()` 将调试几何作为单帧临时图元提交并每帧清空。 | 优点：API 轻量、CPU/GPU 统计与临时几何收集高效。<br>缺点：全局命名空间状态，调试收集耦合进 `renderer`，且 `profiler` 混合 GPU 查询与屏幕绘制。 | **借鉴**：轻量 CPU 作用域计时 + 自定义指标 + 收集侧展开线段并按帧清理。<br>**不照搬**：全局可变命名空间、将收集耦合进 `Renderer`、在 `Debug` 中做 GPU 查询或屏幕绘制。 | https://github.com/turanszkij/WickedEngine （`WickedEngine/wiProfiler.h`, `wiRenderer.h`）（B） |
| **Unreal Engine 5（5.4 / 5.5 官方文档）** | `DrawDebugHelpers.h` 转发至 `ULineBatchComponent`，底层 `FBatchedLine` 数组保存起点、终点、颜色、线宽、`RemainingLifeTime` 与 `DepthPriority`。 | 优点：深度优先级分桶清晰、支持有界寿命图元衰减、批处理提交。<br>缺点：强依赖 `UWorld`/`UPrimitiveComponent`/`FPrimitiveSceneProxy` 对象层级。 | **借鉴**：`depthTested` 与 `overlay` 双深度分桶、`durationSeconds` 生命周期衰减、连续批处理顶点数组及低开销开关。<br>**不照搬**：`UWorld`/组件代理体系、任意像素线宽与屏幕文本 `DrawDebugString`。 | https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/Components/ULineBatchComponent （A） |

## 4. 候选方案

### 方案 A：拆分多个独立无上下文工具（`FrameStats` + `DebugDrawBuffer`）

- **做法**：不设统一 `DebugContext`，分别导出 `FrameStats` 与 `DebugDrawBuffer` 两个独立类；`Scene`/`Renderer`/`Runtime` 按需传入对应指针。
- **优点**：单个类接口极短；只需单一能力时可不创建另一部分对象（但方案 B 通过将容量设为 0 也能接近此效果）。
- **缺点**：与 `ADR-0004` 已批准的“显式 `DebugContext`（仅注入 `Scene`/`Renderer`/`Runtime`）”契约不一致；上层接口需多传多个指针与独立的 `Logger`/`Allocator` 注入入口。

### 方案 B（推荐）：统一显式 `DebugContext` + 内部职责分离 + 有界预分配与冻结帧快照

- **做法**：
  - 对外暴露唯一宿主 `DebugContext`（仅含 `Impl* m_impl`，零 `C4251`），按 `ADR-0004` 注入 `Scene`/`Renderer`/`Runtime`；
  - 内部拆分为 `DebugStats.cpp`、`DebugDraw.cpp`、`DebugContext.cpp`、`DebugError.cpp` 四个实现单元，共享 `DebugConfig` 指定的 `Core::Allocator*`、`Core::Logger*` 与可选测试时钟 `DebugClockFn`；
  - 在 `DebugContext::Create()` 时一次性预分配有界容量（失败则按逆序完整释放回滚并返回 `OutOfMemory`）；热路径零堆分配；
  - 调试几何采用双深度桶（`depthTested` / `overlay`），每桶内部**分离单帧数组与定时数组**（共享该桶线段配额），16 字节 `DebugLineVertex`；定时线段采用**稳定前移压实**，图元采用**原子写入/丢弃**；
  - `ExtractDrawSnapshot()` 将当前有效线段（单帧 + 未过期定时）线性拷贝至内部冻结快照缓冲；`EndFrame()` 将当前帧统计、作用域与历史拷贝至内部归档快照缓冲，确保两个快照各自拥有清晰稳定的只读有效期；
  - 摘要输出提供 `FormatSummary(char*, std::size_t)`、`FormatSummary(Core::FormatBuffer<N>&)` 与 `LogSummary(Core::LogLevel, std::string_view)`（经 `Logger::LogMessage`）。
- **优点**：
  - 严格对齐 `ADR-0004` 与 `REQ-0009` v2 全部确认结论；
  - 预分配 + 冻结快照带来确定性内存上限（默认全量约 `1.29 MiB`，可配置裁剪）与热路径零堆分配；
  - `Impl*` PIMPL + 纯 POD 快照彻底规避 `C4251` 与 E1 异常/RTTI 风险；
  - 注入 `DebugClockFn` 实现无 `sleep` 的确定性单元测试。
- **缺点与权衡**：
  - 即使只使用绘图，也需实例化一个 `DebugContext`（可将统计容量设为 0 节省内存）；
  - 有界容量会在极端场景下整体丢弃超额图元/指标（通过 `dropped*` 计数器显式暴露）；
  - `ExtractDrawSnapshot()` 在默认满载下执行一次 `memcpy`（最坏 `12288 * 32 B = 384 KiB`，常规调试场景通常仅数 KiB，桌面端耗时 `< 0.05 ms`），换取了“任意调用时序下快照稳定可读、无需调用方同步归还槽位”的简单契约；若未来引入独立渲染线程，可按 §6.4 路径无痛升级为 N 缓冲快照环。

### 方案 C：互斥锁动态容器 + 延迟原始图元命令流

- **做法**：用 `std::mutex` 保护动态增长的 `std::vector`，记录原始图元命令枚举与参数，由 `Renderer` 负责展开为线段顶点。
- **优点**：提交端写入字节数更少；理论上无固定容量上限（但受系统内存约束）。
- **缺点**：**违背 `REQ-0009` v2 关卡 1 已确认结论**（由 `Debug` 内部展开为统一线段列表快照）；无界动态分配存在尖峰风险；将几何展开逻辑扩散到 `Renderer`，不利于多后端统一。

## 5. 方案对比

| 维度 | 方案 A（拆分无上下文） | 方案 B（推荐：统一 `DebugContext` + 有界快照） | 方案 C（锁 + 无界延迟命令流） |
|---|---|---|---|
| 性能 | 中～高（无锁，但生命周期分散） | **高**（预分配、热路径零堆分配；最坏拷贝 `384 KiB`） | 低～中（锁开销、动态分配、`Renderer` 端展开） |
| 开发成本 | 低 | **低～中**（7 个公共头 + 4 个 `.cpp`） | 中～高（跨模块命令协议与展开耦合） |
| 维护成本 | 中（两套生命周期与配置入口） | **低**（单一 `DebugContext` 边界，内部清晰拆分） | 高（双侧同步与无界内存治理） |
| 与现有架构的兼容性 | 中（偏离 `ADR-0004` `DebugContext` 约定） | **高**（完全匹配 `ADR-0004`/`ADR-0005`/`REQ-0009` v2） | 低（违背关卡 1 确认边界） |
| 多线程渲染演进 | 一般 | **好**（1.0 明确单线程契约，可无 ABI 破坏升级至 N 缓冲快照环） | 一般（锁竞争不利于高并发录制） |

## 6. 推荐方案

- **推荐**：**方案 B**。

### 6.1 公共头文件与内部实现布局

**公共头文件（`Source/Debug/Include/MJQ/Debug/`，100% 纯 ASCII、自包含、无第三方/平台头）**：

| 头文件 | 核心导出类型 / 函数 | 说明 |
|---|---|---|
| `DebugError.h` | `enum class DebugError : std::uint32_t`（`1024..1028`）、`ToErrorCode`、`DebugErrorToString`、`MakeDebugError` | 复用 `Core::ErrorCode::DebugBase = 1024`，零修改 `Source/Core/`，与 `PlatformError`/`RhiError` 风格完全一致 |
| `DebugTypes.h` | `DebugClockFn`、`DebugConfig` | 配置结构、默认容量（可调，非 ABI）、非拥有 `Allocator*`/`Logger*`/`DebugClockFn` |
| `DebugDrawTypes.h` | `PackColorRgba8`、`DebugDrawOptions`、`DebugLineVertex`（16B POD）、`DebugDrawSnapshot` | 小端 `[R, G, B, A]` 颜色打包与 `LineList` 冻结快照视图 |
| `DebugStatsTypes.h` | `DebugMetricKind`、`DebugMetricSample`、`DebugScopeSample`、`DebugFrameSample`、`DebugFrameStatsSummary`、`DebugStatsSnapshot` | 定长可见 ASCII 缓冲、完整汇总与归档快照视图（不含 P95） |
| `ScopedTimer.h` | `ScopedTimer`、`MJQ_DEBUG_SCOPE` | RAII 作用域计时器与宏（`nullptr` 上下文零开销空操作） |
| `DebugContext.h` | `DebugContext`（仅含 `Impl* m_impl`） | 完整显式宿主类（禁拷贝、可 `noexcept` 移动） |
| `Debug.h` | — | `Debug` 模块全量聚合头 |

**内部实现（`Source/Debug/Src/`）**：`DebugError.cpp`、`DebugContext.cpp`、`DebugStats.cpp`、`DebugDraw.cpp`。

### 6.2 错误码、配置、POD 数据结构与字符串契约

```cpp
// --- DebugError.h ---
// Occupies Core::ErrorCode::DebugBase range (1024..1279). Matches PlatformError/RhiError (no Ok = 0).
enum class DebugError : std::uint32_t
{
    InvalidConfig = 1024,
    InvalidArgument = 1025,
    InvalidState = 1026,
    OutOfMemory = 1027,
    NotInitialized = 1028
};
// Plus ToErrorCode(DebugError), DebugErrorToString(DebugError), MakeDebugError(DebugError[, literal]).

// --- DebugTypes.h ---
// Returns a monotonically increasing timestamp in nanoseconds.
using DebugClockFn = std::uint64_t (*)(void* userData) noexcept;

struct DebugConfig
{
    // Non-owning pointers. When non-null, they must outlive the DebugContext instance.
    Core::Allocator* allocator = nullptr; // nullptr -> internal Core::SystemAllocator
    Core::Logger* logger = nullptr;       // optional summary log target
    DebugClockFn clockFn = nullptr;       // nullptr -> std::chrono::steady_clock
    void* clockUserData = nullptr;

    // Clamping ceiling for frame deltaSeconds (rejects/clamps NaN, Inf, < 0, and > maxDeltaSeconds).
    double maxDeltaSeconds = 0.25;

    // Bounded capacities (tunable defaults, NOT part of ABI). Setting a capacity to 0 disables that buffer:
    // - frameHistoryCapacity == 0: historyCount stays 0; avg/min/max equal lastDeltaSeconds.
    // - maxScopesPerFrame == 0 or maxScopeDepth == 0: scope timing is safely disabled (no allocation).
    // - maxMetricsPerFrame == 0: metrics recording is safely disabled.
    // - maxDepthTestedLines == 0 / maxOverlayLines == 0: corresponding bucket drops all lines.
    std::uint32_t frameHistoryCapacity = 120U;
    std::uint32_t maxMetricsPerFrame = 256U;
    std::uint32_t maxScopesPerFrame = 512U;
    std::uint32_t maxScopeDepth = 32U;
    std::uint32_t maxDepthTestedLines = 8192U; // In line segments (2 vertices each).
    std::uint32_t maxOverlayLines = 4096U;     // In line segments (2 vertices each).

    bool enabled = true;
    bool drawEnabled = true;
    bool statsEnabled = true;
};

// Validation limits in DebugContext::Create():
// - maxDeltaSeconds must be finite and > 0.0 (else InvalidConfig).
// - All byte-size multiplications use checked arithmetic against std::size_t overflow (else InvalidConfig).
// - Suggested sanity upper bounds: frameHistory <= 4096, metrics/scopes <= 65536, scopeDepth <= 256,
//   lines per bucket <= 1048576 (else InvalidConfig).

// --- DebugDrawTypes.h ---
// Little-endian memory layout [R, G, B, A] matching RHI::Format::Rgba8Unorm.
[[nodiscard]] constexpr std::uint32_t PackColorRgba8(std::uint8_t r, std::uint8_t g, std::uint8_t b,
                                                     std::uint8_t a = 255U) noexcept
{
    return static_cast<std::uint32_t>(r) | (static_cast<std::uint32_t>(g) << 8U) |
           (static_cast<std::uint32_t>(b) << 16U) | (static_cast<std::uint32_t>(a) << 24U);
}

struct DebugDrawOptions
{
    std::uint32_t colorRgba8 = 0xFFFFFFFFU; // [R, G, B, A] in memory order
    float durationSeconds = 0.0F;           // <= 0: single-frame; > 0: timed (shown at least 1 frame)
    bool depthTest = true;                  // true -> depthTested bucket; false -> overlay bucket
};

struct DebugLineVertex
{
    Core::Math::Vec3 position{};
    std::uint32_t colorRgba8 = 0xFFFFFFFFU;
};
static_assert(std::is_trivially_copyable_v<DebugLineVertex>);
static_assert(sizeof(DebugLineVertex) == 16U);
static_assert(offsetof(DebugLineVertex, position) == 0U);
static_assert(offsetof(DebugLineVertex, colorRgba8) == 12U);

// Topology contract: LineList (every 2 consecutive vertices form 1 line segment; counts are always even).
// Pointer validity: valid until next ExtractDrawSnapshot(), Reset(), or DebugContext destruction.
struct DebugDrawSnapshot
{
    const DebugLineVertex* depthTestedVertices = nullptr;
    std::size_t depthTestedVertexCount = 0U;
    const DebugLineVertex* overlayVertices = nullptr;
    std::size_t overlayVertexCount = 0U;
    std::uint64_t frameIndex = 0U;
    std::uint32_t droppedLines = 0U; // In line segments (whole-primitive atomic drop).
};

// --- DebugStatsTypes.h ---
enum class DebugMetricKind : std::uint8_t
{
    Counter = 0,
    Gauge = 1,
    TimingMs = 2
};

// Fixed printable-ASCII sanitization contract:
// - nullptr or empty -> "".
// - Bytes outside [0x20, 0x7E] are replaced with '?'.
// - Truncated at buffer capacity - 1 with guaranteed trailing '\0'.
struct DebugMetricSample
{
    char category[32]{};
    char name[48]{};
    double value = 0.0;
    DebugMetricKind kind = DebugMetricKind::Gauge;
};

struct DebugScopeSample
{
    char name[48]{};
    double durationMs = 0.0;
    std::uint32_t depth = 0U;
    std::uint32_t parentIndex = 0xFFFFFFFFU; // Index into DebugStatsSnapshot::scopes (kInvalidIndex = ~0u).
};

struct DebugFrameSample
{
    std::uint64_t frameIndex = 0U;
    double deltaSeconds = 0.0;
    double fps = 0.0;
    std::uint32_t metricCount = 0U;
    std::uint32_t scopeCount = 0U;
    std::uint32_t depthTestedLineCount = 0U;
    std::uint32_t overlayLineCount = 0U;
    std::uint32_t droppedLines = 0U;
    std::uint32_t droppedMetrics = 0U;
    std::uint32_t droppedScopes = 0U;
    std::uint32_t unclosedScopeCount = 0U;
    std::uint32_t clockRollbackCount = 0U;
};

struct DebugFrameStatsSummary
{
    std::uint64_t frameIndex = 0U;
    double lastDeltaSeconds = 0.0;
    double averageDeltaSeconds = 0.0;
    double minDeltaSeconds = 0.0;
    double maxDeltaSeconds = 0.0;
    double fps = 0.0;
    std::uint32_t historyCount = 0U;
    std::uint32_t depthTestedLineCount = 0U;
    std::uint32_t overlayLineCount = 0U;
    std::uint32_t droppedLines = 0U;
    std::uint32_t droppedMetrics = 0U;
    std::uint32_t droppedScopes = 0U;
    std::uint32_t unclosedScopeCount = 0U;
    std::uint32_t clockRollbackCount = 0U;
};

// Pointer validity: backed by dedicated archived snapshot buffer updated only in EndFrame().
// Valid until next EndFrame(), Reset(), or DebugContext destruction.
struct DebugStatsSnapshot
{
    DebugFrameStatsSummary summary{};
    const DebugMetricSample* metrics = nullptr;
    std::size_t metricCount = 0U;
    const DebugScopeSample* scopes = nullptr;
    std::size_t scopeCount = 0U;
    const DebugFrameSample* history = nullptr; // Oldest-to-newest chronological order.
    std::size_t historyCount = 0U;
};
```

### 6.3 `DebugContext` 与 `ScopedTimer` 公共 API 声明草案

```cpp
// --- DebugContext.h ---
class MJQ_ENGINE_API DebugContext final
{
public:
    [[nodiscard]] static Core::Result<DebugContext> Create(const DebugConfig& config = {}) noexcept;

    DebugContext() noexcept = default; // Uninitialized state (IsValid() == false).
    ~DebugContext() noexcept;

    DebugContext(const DebugContext&) = delete;
    DebugContext& operator=(const DebugContext&) = delete;
    DebugContext(DebugContext&& other) noexcept;
    DebugContext& operator=(DebugContext&& other) noexcept; // Leaves moved-from object with IsValid() == false.

    [[nodiscard]] bool IsValid() const noexcept;

    // Runtime switches (no-op / returns false when uninitialized).
    void SetEnabled(bool enabled) noexcept;
    [[nodiscard]] bool IsEnabled() const noexcept;
    void SetDrawEnabled(bool enabled) noexcept;
    [[nodiscard]] bool IsDrawEnabled() const noexcept;
    void SetStatsEnabled(bool enabled) noexcept;
    [[nodiscard]] bool IsStatsEnabled() const noexcept;

    // Frame lifecycle.
    void BeginFrame(double deltaSeconds) noexcept;
    void EndFrame() noexcept;
    void Reset() noexcept; // Clears draw buffers, active frame, history, and archived snapshots.

    // Scoped CPU timing (no-op when disabled, uninitialized, or outside InFrame).
    void BeginScope(std::string_view name) noexcept;
    void EndScope() noexcept;

    // Named per-frame metrics (append-only in O(1); legal throughout BeginFrame..EndFrame).
    void RecordCounter(std::string_view category, std::string_view name, std::int64_t value) noexcept;
    void RecordGauge(std::string_view category, std::string_view name, double value) noexcept;
    void RecordTimingMs(std::string_view category, std::string_view name, double milliseconds) noexcept;

    // Debug geometry submission (expanded immediately into LineList segments; atomic whole-primitive drop).
    void DrawLine(const Core::Math::Vec3& start, const Core::Math::Vec3& end,
                  const DebugDrawOptions& options = {}) noexcept;
    void DrawRay(const Core::Math::Vec3& origin, const Core::Math::Vec3& direction, float length,
                 const DebugDrawOptions& options = {}) noexcept;
    void DrawAabb(const Core::Math::Aabb& aabb, const DebugDrawOptions& options = {}) noexcept;
    void DrawBox(const Core::Math::Vec3& center, const Core::Math::Vec3& halfExtents,
                 const Core::Math::Quat& rotation, const DebugDrawOptions& options = {}) noexcept;
    void DrawBox(const Core::Math::Mat4& worldTransform, const DebugDrawOptions& options = {}) noexcept;
    void DrawSphere(const Core::Math::Vec3& center, float radius, std::uint32_t segments = 16U,
                    const DebugDrawOptions& options = {}) noexcept;
    void DrawCircle(const Core::Math::Vec3& center, const Core::Math::Vec3& normal, float radius,
                    std::uint32_t segments = 24U, const DebugDrawOptions& options = {}) noexcept;
    void DrawAxes(const Core::Math::Mat4& transform, float axisLength = 1.0F,
                  float durationSeconds = 0.0F, bool depthTest = true) noexcept;
    void DrawGrid(const Core::Math::Vec3& origin, float cellSize, std::uint32_t halfCellCount,
                  const DebugDrawOptions& options = {}) noexcept;
    void DrawFrustum(const Core::Math::Mat4& inverseViewProjection, Core::Math::ClipDepthMode depthMode,
                     const DebugDrawOptions& options = {}) noexcept;
    void ClearDrawPrimitives(bool includeTimed = true) noexcept;

    // Snapshot extraction & read-only queries.
    [[nodiscard]] DebugDrawSnapshot ExtractDrawSnapshot() noexcept;
    [[nodiscard]] DebugDrawSnapshot GetDrawSnapshot() const noexcept;
    [[nodiscard]] DebugStatsSnapshot GetStatsSnapshot() const noexcept;

    // Structured summary output.
    // Returns bytes written excluding trailing '\0'. If outCapacity == 0 or outBuffer == nullptr, returns 0.
    // Uses Core::FormatBuffer semantics: on overflow, truncates safely with trailing "..." and '\0'.
    std::size_t FormatSummary(char* outBuffer, std::size_t outCapacity) const noexcept;

    template <std::size_t Capacity>
    std::size_t FormatSummary(Core::FormatBuffer<Capacity>& outBuffer) const noexcept
    {
        outBuffer.Clear();
        char temp[Capacity]{};
        const std::size_t written = FormatSummary(temp, Capacity);
        outBuffer.Append(std::string_view(temp, written));
        return outBuffer.Size();
    }

    // Formats into an internal Core::FormatBuffer<1024U> and emits via Core::Logger::LogMessage
    // (never re-parses user metric/scope names as '{}' format templates). No-op if logger == nullptr.
    void LogSummary(Core::LogLevel level = Core::LogLevel::Info,
                    std::string_view category = "Debug") const noexcept;

private:
    struct Impl;
    Impl* m_impl = nullptr;
};

// --- ScopedTimer.h ---
class MJQ_ENGINE_API ScopedTimer final
{
public:
    ScopedTimer(DebugContext* context, std::string_view name) noexcept;
    ~ScopedTimer() noexcept;

    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;
    ScopedTimer(ScopedTimer&&) = delete;
    ScopedTimer& operator=(ScopedTimer&&) = delete;

private:
    DebugContext* m_context = nullptr;
    bool m_active = false;
};

// Unique variable name via two-level __LINE__ concatenation (note: 1.0 API macro name fixed in ADR-0008).
#define MJQ_DEBUG_SCOPE_CONCAT_INNER(a, b) a##b
#define MJQ_DEBUG_SCOPE_CONCAT(a, b) MJQ_DEBUG_SCOPE_CONCAT_INNER(a, b)
#define MJQ_DEBUG_SCOPE(debugContextPtr, scopeName)                                                                    \
    ::MJQ::Debug::ScopedTimer MJQ_DEBUG_SCOPE_CONCAT(mjqDebugScopeTimer_, __LINE__)((debugContextPtr), (scopeName))
```

### 6.4 帧生命周期状态机、线程契约、定时衰减与内存预算

1. **1.0 线程契约与未来多线程升级路径**：
   - `DebugContext` 在 1.0 中**非线程安全**，规定仅由逻辑/主线程（1.0 渲染阶段同主线程）调用；
   - 未来启用独立渲染线程时，可通过在 `Impl` 内将单一冻结快照扩展为 N 缓冲快照环（或由 `Runtime` 在帧提取阶段拷贝进 `RenderSceneView`）实现跨线程安全，**无需破坏现有公共 API/ABI**。
2. **帧索引与状态转换表**：
   - 创建后 `frameIndex == 0`，状态为 `Idle`；**首次 `BeginFrame()` 将 `frameIndex` 递增为 `1`**。

| 方法 | `Uninitialized / MovedFrom` | `Idle` | `InFrame` |
|---|---|---|---|
| `BeginFrame(dt)` | 无操作 | 钳制 `dt`（`[0, maxDeltaSeconds]`）→ 定时线衰减 → 清空单帧缓冲/指标/作用域/丢弃计数 → `++frameIndex` → 进入 `InFrame` | 先等价调用一次 `EndFrame()` 归档上一帧（并复位未闭合作用域计数），再按 `Idle` 路径开启新帧 |
| `EndFrame()` | 无操作 | 无操作（幂等） | 统计残留未闭合作用域并清空栈 → 计算 FPS 与环形历史 → 覆写归档快照缓冲 → 进入 `Idle` |
| `Draw*` | 无操作 | 无操作 | 若 `enabled && drawEnabled`，展开并原子写入对应桶 |
| `Record*` | 无操作 | 无操作 | 若 `enabled && statsEnabled`，O(1) 追加至本帧指标列表（**允许在 `ExtractDrawSnapshot()` 之后、`EndFrame()` 之前调用**，匹配 `ADR-0004` 帧内第 5 阶段） |
| `BeginScope/EndScope` | 无操作 | 无操作 | 若 `enabled && statsEnabled`，记录作用域（溢出时递增 `ignoredScopeDepth` 保持栈平衡） |
| `ExtractDrawSnapshot()` | 返回空快照 | 返回当前定时线冻结快照（`frameIndex` 为当前值） | 将当前单帧 + 定时线稳定拷入冻结快照缓冲并返回（幂等，指针有效至下次 `ExtractDrawSnapshot()`、`Reset()` 或销毁） |
| `GetDrawSnapshot()` | 返回空快照 | 返回上次冻结快照（未曾 Extract 则为空） | 返回上次冻结快照 |
| `GetStatsSnapshot()` | 返回空快照 | 返回上次 `EndFrame()` 归档快照 | 返回上次 `EndFrame()` 归档快照（有效至下次 `EndFrame()`、`Reset()` 或销毁） |
| `FormatSummary`/`LogSummary` | 返回 `0` / 无操作 | 输出上次归档摘要 | 输出上次归档摘要 |

3. **定时图元存储与衰减规则**：
   - 每个深度桶内部**分离单帧数组与定时数组**，两者共享该桶的线段上限（`singleFrameCount + timedCount <= maxBucketLines`）；
   - **先显示后衰减**：当帧提交 `durationSeconds = d > 0` 的图元时立即写入定时数组并保留完整 `d`，本帧完整参与 `ExtractDrawSnapshot()`；后续每次 `BeginFrame(dt)` 将每条定时线 `remaining -= clampedDt`，仅移除 `remaining <= 0.0F` 的项；当 `clampedDt == 0.0` 时不衰减、不过期；
   - **稳定压实**：以**整条线段（2 顶点）**为单位使用单遍写指针前移压实（O(N)），**严禁 swap-remove**，保证成对完整性与确定性绘制顺序；
   - 冻结快照中先拷入定时线段，再拷入单帧线段。
4. **作用域与指标规则**：
   - `BeginScope` 先行分配 `DebugScopeSample` 槽位（前序顺序，写入 `name`/`depth`/`parentIndex`）并压栈；`EndScope` 弹出栈顶并填入 `durationMs`；
   - 发生深度或容量溢出时，`BeginScope` 递增 `droppedScopes` 与 `ignoredScopeDepth`；对应的 `EndScope` 见 `ignoredScopeDepth > 0` 时仅递减该计数器，绝不误弹合法父作用域；
   - 时钟回退（`endNs < beginNs`）时 `durationMs` 钳制为 `0.0` 并递增 `clockRollbackCount`；
   - `RecordCounter`/`RecordGauge`/`RecordTimingMs` 对同名指标采用 O(1) 追加（不查重、不聚合）。
5. **默认配置内存预算明细（`sizeof(DebugLineVertex) == 16` B）**：

| 缓冲项 | 计算式（默认容量） | 字节数 |
|---|---|---:|
| Depth-tested 单帧顶点 | `8192 × 2 × 16` | 262,144 B |
| Depth-tested 定时顶点 + 寿命 | `8192 × (2 × 16 + 4)` | 294,912 B |
| Depth-tested 冻结快照 | `8192 × 2 × 16` | 262,144 B |
| Overlay 单帧顶点 | `4096 × 2 × 16` | 131,072 B |
| Overlay 定时顶点 + 寿命 | `4096 × (2 × 16 + 4)` | 147,456 B |
| Overlay 冻结快照 | `4096 × 2 × 16` | 131,072 B |
| 帧历史环形缓冲（双份：写 + 归档） | `120 × ~48 × 2` | ~11,520 B |
| 指标缓冲（双份：写 + 归档） | `256 × ~96 × 2` | ~49,152 B |
| 作用域缓冲（双份：写 + 归档） | `512 × ~64 × 2` | ~65,536 B |
| 活跃作用域栈 | `32 × 16` | 512 B |
| **合计（估算）** | — | **~1,355,520 B (~1.29 MiB)** |

### 6.5 9 类几何体展开规格表

| API | 参数与约束 | 线段数（`lineCount`） | 非法输入处理 |
|---|---|---|---|
| `DrawLine` | `start`, `end` | `1` | 任一分量非有限则忽略 |
| `DrawRay` | `origin`, `direction`, `length` | `1` | 非有限、`length <= 0` 或方向长度 `< kEpsilon` 则忽略（内部归一化） |
| `DrawAabb` | `Core::Math::Aabb` | `12` | `!aabb.IsValid()` 或非有限则忽略 |
| `DrawBox` (中心+半长+旋转) | `center`, `halfExtents`, `rotation` | `12` | 非有限或任一半长 `< 0` 则忽略 |
| `DrawBox` (矩阵) | `worldTransform`（单位立方体 `[-0.5, 0.5]^3` 变换） | `12` | 任一元素非有限则忽略 |
| `DrawSphere` | `center`, `radius`, `segments`（钳制 `[8, 64]`，默认 `16`） | `3 × segments`（XY/XZ/YZ 三正交大圆） | 非有限或 `radius <= 0` 则忽略 |
| `DrawCircle` | `center`, `normal`, `radius`, `segments`（钳制 `[8, 64]`，默认 `24`） | `segments` | 非有限、`radius <= 0` 或法线零长则忽略 |
| `DrawAxes` | `transform`, `axisLength`（默认 `1.0`）, `durationSeconds`, `depthTest` | `3`（+X 红、`+Y` 绿、`+Z` 蓝） | 非有限或 `axisLength <= 0` 则忽略 |
| `DrawGrid` | `origin`, `cellSize`, `halfCellCount`（钳制 `[1, 128]`） | `2 × (2 × halfCellCount + 1)`（XZ 平面） | 非有限或 `cellSize <= 0` 则忽略 |
| `DrawFrustum` | `inverseViewProjection`, `depthMode` | `12`（近面 4 + 远面 4 + 侧棱 4） | 矩阵非有限或逆投影 `abs(w) < kEpsilon` 则忽略；`zNear` 为 `0.0`（`ZeroToOne`）、`1.0`（`ReversedZeroToOne`）或 `-1.0`（`MinusOneToOne`），`zFar` 对应 `1.0` / `0.0` / `1.0` |

## 7. 实施概要

- **涉及的模块和文件**：
  - 新增 `Source/Debug/Include/MJQ/Debug/`（7 个纯 ASCII 公共头）；
  - 新增 `Source/Debug/Src/`（`DebugError.cpp`、`DebugContext.cpp`、`DebugStats.cpp`、`DebugDraw.cpp`）；
  - 修改 `Source/CMakeLists.txt`（统一变量列表接入 `MJQDebug` / `MJQ::Debug`，`PUBLIC` 仅链接 `MJQCore`）；
  - 修改 `CMake/PackageConfig.cmake`（静态导出追加 `MJQDebug`，安装 `Source/Debug/Include/`）；
  - 修改 `Tests/CMakeLists.txt`，新增 `Tests/Debug/`（Catch2 单测）；
  - 按需补充 `Tests/ConsumerTest/` 对 `<MJQ/Debug/Debug.h>` 的最小消费验证；
  - 获批后新建 `Docs/Decisions/ADR-0008-DebugModule.md`；验收时交付 `Docs/Architecture/Modules/Debug.md`，并同步修订 `Docs/Architecture/SystemArchitecture.md` 第 64 行（去掉“文本收集缓冲”）、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md`。
- **对公共 API 的影响**：新增 Layer 2 模块 `MJQ::Debug`；不修改 `Core`、`Platform`、`RHI` 既有公共 API。
- **是否引入第三方库**：**否**（纯 C++20 + `MJQ::Core`）。
- **测试思路**：
  1. 生命周期、移动后对象安全、三级开关与自定义 `Core::Allocator` 零泄漏/失败注入回滚测试；
  2. 状态机与非法序列测试（未初始化、重复 `BeginFrame`、无 `BeginFrame` 的 `EndFrame`、帧外 `Draw`/`Record`、`ExtractDrawSnapshot` 后仍允许 `Record`）；
  3. 确定性性能统计测试（虚拟 `DebugClockFn`、时钟回退、嵌套作用域与溢出 `ignoredScopeDepth` 平衡、未闭合作用域复位、零容量配置、帧历史环形覆盖、`maxDeltaSeconds` 钳制）；
  4. 调试几何展开与快照测试（9 类图元线段数与关键顶点、`Frustum` 在 `ZeroToOne`/`ReversedZeroToOne`/`MinusOneToOne` 三模式角点、`PackColorRgba8` 小端字节序、双深度桶与定时线稳定压实/先显后衰、原子整图元丢弃、冻结快照不受后续帧写入污染）；
  5. 摘要输出测试（`FormatSummary` 返回值与截断、非 ASCII 与含 `{}` 名称在 `LogSummary` 中的安全输出）；
  6. 静态/动态双模式（`Debug`/`Release`/`RelWithDebInfo`）构建与 `ConsumerTest`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check`。
- **预计工作量**：实现与单测约 1～2 个会话轮次。

## 8. 交叉评审意见（L 级）

- **评审模型**：Claude Sonnet 5.5（独立只读交叉评审，`2026-12-23`）
- **总体结论**：**修改后批准**（整体架构方向、方案 B 与 DAG/ABI 路线合理，需在 v2 补齐公共 API 声明与帧/快照/衰减/溢出契约）。
- **对意见的处理（v2 已逐条闭环）**：

| 编号 | 级别 | 意见摘要 | v2 处理结果 |
|---|---|---|---|
| R01 | 必须修改 | 补全 `DebugContext`/`ScopedTimer` 公共 API 声明与开关 getter/setter | **采纳**：§6.2/§6.3 给出完整签名与字段 |
| R02 | 必须修改 | 帧状态机歧义、Stage 5 `Record*` 时窗、`GetStatsSnapshot` 有效期、`frameIndex` 起点 | **采纳**：§6.4 增补完整状态机表、`frameIndex` 自 1 起及归档快照有效期 |
| R03 | 必须修改 | 多线程预留论证过度，需明确 1.0 非线程安全契约与升级路径 | **采纳**：§4/§6.4 显式声明 1.0 非线程安全及 N 缓冲环升级路径 |
| R04 | 必须修改 | 定时图元剩余时间存储、禁用 swap-remove、先显示后衰减与共享容量 | **采纳**：§6.4 分离单帧/定时数组，规定稳定压实与先显后衰 |
| R05 | 必须修改 | 原子整图元丢弃、`droppedLines` 单位统一、完整内存预算明细 | **采纳**：§6.2/§6.4 明确线段单位、原子丢弃与 ~1.29 MiB 明细表 |
| R06 | 必须修改 | 几何展开线段数表、`Sphere`/`Frustum` 入参及 `ClipDepthMode`、颜色字节序、`offsetof` 断言 | **采纳**：§6.2/§6.5 补齐全部规格、小端 `[R,G,B,A]` 及 `static_assert` |
| R07 | 必须修改 | 统计 struct 缺丢弃/未闭合字段、P95 含糊、溢出作用域栈平衡 | **采纳**：§6.2/§6.4 补全字段、移除 P95、增加 `ignoredScopeDepth` 与 O(1) 追加规则 |
| R08 | 建议修改 | `DebugError` 去掉 `Ok=0`，对齐 `PlatformError`/`RhiError` | **采纳**：§6.2 `DebugError` 从 `1024` 起 |
| R09 | 建议修改 | 零容量组合、乘积溢出校验、`allocator`/`logger` 寿命说明 | **采纳**：§6.2 逐项写明 |
| R10 | 建议修改 | 固定 ASCII 缓冲对非 ASCII/`nullptr` 的处理 | **采纳**：§6.2 规定可见 ASCII 过滤与 `'?'` 替换 |
| R11 | 建议修改 | `LogSummary` 避开 `{}` 二次解析、`FormatSummary` 返回值语义 | **采纳**：§6.3 走 `Logger::LogMessage` 并明确返回值不含 `'\0'` |
| R12 | 建议修改 | `maxDeltaSeconds` 上限钳制、时钟回退防护 | **采纳**：§6.2/§6.4 默认 `0.25s` 钳制与 `clockRollbackCount` |
| R13 | 建议修改 | 方案对比去稻草人化、评估快照拷贝成本 | **采纳**：§4/§5 公平对比并量化最坏 `384 KiB` 拷贝 |
| R14 | 建议修改 | 精确引擎对标版本与 URL，修正 OpenGL 线宽表述 | **采纳**：§3.1/§3.2 已修订 |
| R15 | 建议修改 | 列入 `SystemArchitecture.md` L64 同步、说明沿用 `Source/CMakeLists.txt` 模式 | **采纳**：§1 决策点 5、§2、§7 已纳入 |
| R16 | 建议修改 | 增补状态机、原子丢弃、Frustum、字节序、移动安全、分配器失败注入测试 | **采纳**：§7 已全部增补 |
| N1–N4 | Note | `Scene` 注入方式、`MJQ_DEBUG_SCOPE` 宏、宽线扩展、默认容量非 ABI | **采纳/记录**：已标注在 §6.2/§6.3 |

## 9. 审批结论（负责人）

- **结论**：批准（2026-12-23，通过关卡 2）
- **意见**：批准全部 5 项决策点（含转写 `Docs/Decisions/ADR-0008-DebugModule.md` 与同步修订 `Docs/Architecture/SystemArchitecture.md` 第 64 行）。生成实施计划、任务列表、测试计划与编码提示词，由 Grok 执行编码实施。
- **授权**：授予 L2 开发权限，允许修改 `Work/Tasks/DebugModule/ImplementationPlan.md` 第 3 节列出的文件范围（不含 Git 提交与推送）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-23 | 初版 | 基于已确认的 `REQ-0009` v2，完成现状实查、3 个成熟引擎对标与方案对比，起草 L 级设计方案 |
| 2 | 2026-12-23 | 完整补齐公共 API/POD/错误码/状态机/定时衰减/几何展开/内存预算规格并逐条闭环交叉评审意见 R01–R16 | 吸收 Claude Sonnet 5.5 独立交叉评审意见 |

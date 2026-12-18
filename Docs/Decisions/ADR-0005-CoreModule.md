---
ID: ADR-0005
Title: Core 模块设计与核心契约
Summary: 确定 MJQEngine Layer 0 Core 模块的自研 Unity 风格左手列主序数学库（含 ClipDepthMode/Reversed-Z）、无异常 Result/Error ABI、自旋锁快照显式 Logger、轻量分配器家族、默认 64 位世代句柄及 BuildInfo 整合方案
ReadWhen: 设计或实现 Core 模块及任何依赖 Core 数学/错误/日志/内存/句柄/原生窗口句柄的上层运行时模块时
Status: Approved
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Related: PROP-0006, REQ-0006, ADR-0001, ADR-0002, ADR-0004
Supersedes:
SupersededBy:
---

# ADR-0005 Core 模块设计与核心契约

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成阶段 1 的工程底座（`ADR-0001`）、C++20 编码与 E1 无异常/RTTI 契约（`ADR-0002`）、CI 自动化门禁（`ADR-0003`）与 8 模块严格单向 DAG 总体架构（`ADR-0004` / `Docs/Architecture/SystemArchitecture.md`），现进入阶段 2（运行时核心）首个模块 `Core`（Layer 0）的设计与实现。

在关卡 1 需求确认中，项目负责人已明确：
- 任务级别为 **L 级**，**零第三方库引入**；
- 3D 数学库与日志系统采用**全自研轻量 C++20 方案**；
- 内存管理与容器采用**轻量版**（`Allocator` 家族 + 句柄/标志位/工具，不自研全套 STL 替代容器）；
- 现有占位 `EngineInfo.h` 在重构中整合/替换为正式构建信息接口；
- 3D 数学坐标系方向采纳**与 Unity 一致**的方案（经主流 3D 引擎对比后确认）。

## 2. 要解决的问题

确立 Layer 0 `Core` 模块的数学坐标系与多后端深度契约、无异常/无 `C4251` 风险的 `Result`/`Error`/日志/分配器/句柄/原生窗口句柄公共 API 与 ABI 边界，使上层 7 个模块拥有统一、稳定、零隐式全局可变状态的底层基础设施。

## 3. 候选方案

详细设计、主流引擎对比与来源见 `PROP-0006`（v4）第 3～4 节，4 个正交决策点候选如下：

1. **决策点 A（3D 数学坐标系、矩阵布局与裁剪空间深度）**：
   - **A1（Unity 风格左手系 + 列主序 `M * v` + 显式 `ClipDepthMode`）**：`+X` 右、`+Y` 上、`+Z` 前，列主序 `Vec4 columns[4]`，支持 `ZeroToOne`、`ReversedZeroToOne`、`MinusOneToOne`。
   - **A2（Godot/Filament 风格右手系 + 列主序 `M * v` + `ClipDepthMode`）**：`+X` 右、`+Y` 上、`-Z` 前。
   - **A3（Unreal 风格左手系 + 行主序 `v * M`）**：`+X` 前、`+Y` 右、`+Z` 上。
2. **决策点 B（错误处理与无异常 `Result<T>` ABI 模型）**：
   - **B1（`ErrorCode : uint32_t` 分模块码段 + 纯 POD 静态字面量 `Error` + Header-only `Result<T>`/`Result<void>`）**。
   - **B2（`Error` 内置固定 `char[128]` 缓冲）** vs **B3（`Error` 持有 `std::string`）**。
3. **决策点 C（自研显式注入日志器与零异常格式化）**：
   - **C1（`Logger` `Impl*` 导出类 + 无 `I` 前缀纯虚 `LogSink` + `std::atomic_flag` 自旋锁快照/锁外写 + 基于 `std::to_chars` 的 `{}` 栈缓冲格式化）**。
   - **C2（C++20 `<format>`）** vs **C3（`std::vsnprintf`）**。
4. **决策点 D（轻量分配器集合、无全局钩子断言与 `EngineInfo.h` 整合）**：
   - **D1（`Allocator` + `SystemAllocator` + `LinearAllocator` + `PoolAllocator` + 无运行期全局钩子断言 + `BuildInfo.h` 整合替换）**。
   - **D2（仅 `SystemAllocator` + 全局可变 `SetAssertHandler` 钩子）**。

## 4. 方案对比

| 决策点 | 对比结论 |
|---|---|
| 决策点 A（A1 vs A2 vs A3） | A1 与 Unity 习惯及 DX12 原生手性一致，`M * v` 列主序零转置对接 OpenGL/GLSL/Vulkan，支持 `[0, 1]` 与 Reversed-Z；代价是 `Resource` 导入 glTF 2.0 须做一次性手性转换且 RHI 显式映射 CW 正面绕序，运行时零额外开销。 |
| 决策点 B（B1 vs B2 vs B3） | B1 零堆分配、极小值拷贝、完全符合 E1 `noexcept` 与零 `C4251`；B2 体积膨胀，B3 违背 E1 与动态库 ABI。 |
| 决策点 C（C1 vs C2 vs C3） | C1 通过 `Impl*` 与 `std::atomic_flag` 快照隔离彻底规避 `C4251` 与 `bugprone-exception-escape`，类型安全且零堆分配；C2 会抛 `std::format_error`/`std::bad_alloc` 与 E1 冲突，C3 类型不安全。 |
| 决策点 D（D1 vs D2） | D1 一次性覆盖帧 Arena 与对象池核心场景、严守零隐式全局可变状态、清理阶段 1 占位命名，优于缺功能且有全局状态隐患的 D2。 |

## 5. 决策

- **采用**：**A1 + B1 + C1 + D1** 组合，核心契约如下（完整头文件表与公式系数见 `PROP-0006` v4 §6.1–§6.2）：
  1. **3D 数学契约（`MJQ::Core::Math`）**：
     - 采用与 Unity 一致的**左手坐标系**（`+X` 右、`+Y` 上、`+Z` 前，`Cross(+X, +Y) = +Z`；绕 `+Z` 正角将 `+X` 旋向 `+Y`，绕 `+Y` 将 `+Z` 旋向 `+X`，绕 `+X` 将 `+Y` 旋向 `+Z`）。
     - 矩阵列主序存储（`Vec4 columns[4]`）、`At(row, col) = columns[col][row]`、列向量右乘 `M * v`、TRS 组合 `T * R * S`；四元数 `Quat(x, y, z, w)` 遵循哈密顿乘法 `q1 * q2` 先 `q2` 后 `q1` 与最短路径 `Slerp`；欧拉角锁定 `FromEulerYxz`（`Ry * Rx * Rz`）。
     - 奇异矩阵使用 `TryInverse`（`|det| <= kEpsilon` 返回 `false` 且不写输出）；`LookAt` 返回 world-to-view 视图矩阵且保护平行 `worldUp` / `target == eye`；`Perspective` / `Orthographic` 通过 `ClipDepthMode`（`ZeroToOne`、`ReversedZeroToOne`、`MinusOneToOne`）输出对应左手列主序系数（`w_clip = +z_view`）。
     - `Core` 不承担资产手性转换与后端状态；glTF 2.0 手性转换归 `Resource`，OpenGL `glClipControl`/CW 绕序与 Vulkan 负视口高度归 `RHI`。
  2. **错误处理（`Error.h`、`Result.h`）**：
     - `ErrorCode : std::uint32_t` 按模块预留固定码段（`0=Ok`、`Core: 1–255`、其余模块各 256 区间、`App: >=4096`），避开 `None`/`Error`/`Success`。
     - `Error` 为纯 POD（`ErrorCode` + 静态存储期 `const char*`），`MakeError` 提供 `consteval` 字面量重载；`Result<T>` 约束 `T` 为 `nothrow_destructible`、`nothrow_move_constructible` 且非引用，显式生命周期存储，移动后源置为 `InvalidState`，错误态取值统一中止，全 `noexcept` 与 `[[nodiscard]]`。
  3. **显式注入日志（`Log.h`）**：
     - `Logger` 仅含 `Impl* m_impl`；`noexcept` 路径严禁 `std::mutex`/`std::lock_guard` 及 `<windows.h>` `SRWLOCK`，`.cpp` 内采用 `std::atomic_flag` 自旋锁仅保护 `LogSink*` 指针表快照并在锁外调用 `Write`；`LogSink*` 非拥有且销毁前须移除，禁止 `Write` 再入同一 `Logger`；`ConsoleLogSink` 零 STL 成员。
     - `FormatBuffer<N>` 基于 `std::to_chars` 实现零异常 `{}` 顺序替换、`{{`/`}}` 字面量与超长 `"..."` 截断，支持 ADL `FormatAppend` 扩展。
  4. **轻量内存、句柄、断言与 `BuildInfo`**：
     - `Allocator` 基类 + `SystemAllocator`（`std::nothrow` / `_aligned_malloc`）+ `LinearAllocator`（`Deallocate` 空操作、`Reset` 不析构）+ `PoolAllocator`（块 `>= sizeof(void*)`、对齐 `>= alignof(void*)` 且为 2 的幂）；明确成对释放、所有权与线程安全契约；不新增通用容器（只读视图用 `std::span`，固定缓冲用 `std::array`）。
     - `Handle<Tag, Storage = std::uint64_t>` 默认 64 位（低 32 位 `index` + 高 32 位 `generation`，`0` 为 `kInvalid`，世代 `0` 保留跳过）；`NativeWindowHandle` 纯 POD。
     - `Assert.h` 无运行期全局可变钩子，`MJQ_ASSERT` 支持 `std::is_constant_evaluated()`，单测通过编译期宏替换观察失败；`MJQ_UNREACHABLE` Release 映射 `__assume(0)`/`__builtin_unreachable()`。
     - `BuildInfo.h` 整合替换占位 `EngineInfo.h`，保留现有 5 个 `BuildInfo` 字段与 `GetEngineName()`；从 `MJQCore` 卸下 `MJQPlatformOptions`（后续迁至 `Platform`/`RHI`）。
- **理由**：在严守 `ADR-0001`/`ADR-0002`/`ADR-0004` 全部硬性约束的同时，为阶段 2 上层 7 个模块提供契约完备、跨 DLL 零 `C4251`、E1 零异常逃逸的 Layer 0 基础设施。

## 6. 后果

- **带来的约束**：后续 `Source/Core/` 实现、所有上层模块对数学/错误/日志/内存/句柄的使用、以及 `RHI`（绕序/`glClipControl`/Vulkan 负视口）和 `Resource`（glTF 2.0 X 镜像手性转换）均须严格遵守本 ADR 约定。
- **风险**：
  1. 阶段 2 `Resource` 须按统一手性转换规则处理 glTF 2.0 右手资产并配专项测试；
  2. `Logger` 自旋锁仅适合短临界区，已通过“锁内仅拷贝快照、锁外执行 I/O”规避持锁阻塞风险。
- **以后可能需要重新评估的条件**：
  1. 若未来出现复杂本地化日志格式化需求，可在不破坏 `Log.h` ABI 前提下扩展 `FormatBuffer` 格式说明符子集；
  2. 若未来引入非 `std::span`/`std::array` 可覆盖的固定容量高性能容器需求，可单独新增需求评估。

## 7. 交叉评审意见摘要

- **外部独立只读审查**：Grok 4.7（结论：**修改后通过**，R01–R09），已于 `PROP-0006` v4 中全部采纳修订，包括：补充左手列主序投影/正交矩阵精确系数与数字验收点、`TryInverse`、旋转锚点（R01）；明确 `Core` 不做资产手性转换及三后端 `ClipDepthMode`/CW 绑定表（R02）；约束 `Result<T>` 特殊成员/状态机与 `ErrorCode` 码段表（R03）；禁用 `std::mutex` 改用 `std::atomic_flag` 自旋锁快照与 `LogSink` 生命周期契约（R04）；补齐 `Allocator` 无异常分配/对齐/成对释放/所有权契约（R05）；冻结 `Handle` 默认 64 位布局与单测范围（R06）；预列枚举项避开宏冲突、`constexpr` 断言与特殊成员（R07）；锁定 `FormatBuffer` `{}` 语法子集与 ADL 扩展（R08）；修正 DirectXMath 来源、保留 `BuildInfo` 5 字段、不新增容器、卸下 `MJQPlatformOptions` 与更新文档清单（R09）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-18
- **取代的 ADR**：无

---
Title: Core 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 0 Core 模块的公共头文件布局、Unity 风格左手列主序数学约定、Result/Error ABI、自旋锁快照 Logger、轻量分配器、世代句柄与原生窗口句柄
ReadWhen: 使用 Core 基础设施或设计依赖 Core 的上层运行时模块时
Status: Approved
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Related: ADR-0005, ADR-0004, ADR-0002, ../SystemArchitecture.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md
---

# Core 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0005`（REQ-0006 / PROP-0006 v4）编写，已于 2026-12-18 随 `REQ-0006` 关卡 4 验收通过正式生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 0，`MJQCore` / `MJQ::Core`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：**零其他引擎模块依赖**、零第三方库依赖；公共头文件（`Source/Core/Include/MJQ/Core/**`）保持 100% 纯 ASCII、自包含，不包含 `<windows.h>` 等平台原生头或第三方头。
- **ABI 与异常契约**：严格遵守 `ADR-0002` E1（禁用异常与 RTTI，公共 API 全 `noexcept`）与 `ADR-0004` 零 `C4251` 边界（含任一 `MJQ_ENGINE_API` 函数的类型不包含任何 STL 数据成员）；无隐式全局可变单例。

## 2. 公共头文件布局

聚合入口为 `<MJQ/Core/Core.h>`，包含以下 17 个公共头文件（命名空间 `MJQ::Core`，数学子集 `MJQ::Core::Math`）：

| 头文件 | 核心导出类型 / 模板 / 函数 | 说明 |
|---|---|---|
| `BuildInfo.h` | `BuildInfo`、`GetBuildInfo()`、`GetEngineName()`、`GetEngineVersionString()` | 构建与版本元数据（替换阶段 1 占位 `EngineInfo.h`） |
| `Types.h` | `NonCopyable`、`NonMovable`、`IsPowerOfTwo`、`AlignUp`/`AlignDown`、`HashCombine`/`HashStringFnv1a`、`EnableBitmaskOperators`、`MJQ_ENABLE_BITMASK_OPERATORS` | 基础语义工具、对齐/哈希与强类型位掩码枚举操作符；通用视图/定长数组直接使用 `std::span`/`std::array` |
| `Error.h` | `enum class ErrorCode : std::uint32_t`、`struct Error`、`ErrorCodeToString`、`MakeError`、`MakeStaticError` | 256 步进分模块错误码段（`0=Ok`、`Core: 1–255`）与纯 POD 静态字面量错误载体 |
| `Result.h` | `ResultValue` concept、`Result<T>`、`Result<void>` | 零异常返回值容器，约束 `T` 为 `nothrow` 可析构/可移动且非引用；移动后源置为 `InvalidState`；错误态取值统一 `std::abort()` |
| `Assert.h` | `AssertLevel`、`ReportAssertionFailure`、`MJQ_ASSERT`、`MJQ_VERIFY`、`MJQ_UNREACHABLE` | 无运行期全局可变钩子；支持 `std::is_constant_evaluated()`；单测通过编译期 `MJQ_ASSERT_REPORT_HOOK` 拦截 |
| `Format.h` | `FormatBuffer<Capacity>`、`FormatTo`、`FormatAppend` | 零堆分配、零异常 `{}` 栈缓冲格式化（基于 `std::to_chars`，`{{`/`}}` 转义，溢出截断 `"..."` + `\0`）与 ADL 扩展点 |
| `Log.h` | `LogLevel`、`LogRecord`（含 `sequence` 单调序号）、`LogSink`、`ConsoleLogSink`、`Logger`、`MJQ_LOG_*` | 显式注入线程安全日志器；`Logger` 仅含 `Impl*` 成员，`.cpp` 内用 `std::atomic_flag` 自旋锁保护 `LogSink*` 快照并在锁外执行 `Write`/`Flush` |
| `Memory.h` | `Allocator`、`SystemAllocator`、`LinearAllocator`、`PoolAllocator` | 对齐 2 的幂与无异常分配（`std::nothrow`）、`LinearAllocator::Deallocate` 空操作、`PoolAllocator` 固定块侵入式空闲链表 |
| `Handle.h` | `Handle<Tag, Storage = std::uint64_t>` | 默认 64 位（低 32 位 `index` + 高 32 位 `generation`，`0` 为 `Invalid()`，世代 `0` 保留跳过）；可选 32 位 `20+12` |
| `NativeWindowHandle.h` | `NativeWindowSystem`、`NativeWindowHandle` | 纯 POD 原生窗口句柄，解耦 `Platform` 与 `RHI` |
| `Math/MathCommon.h` | `kPi`、`kTwoPi`、`kHalfPi`、`kEpsilon`、`ClipDepthMode`、`Radians`/`Degrees`、`Clamp`/`Lerp`/`NearlyEqual` | 常量与标量辅助 |
| `Math/Vector.h` | `Vec2`、`Vec3`、`Vec4`、`Int2`、`UInt2`、`Dot`/`Cross`/`Length`/`Normalize` | 左手向量运算 |
| `Math/Quaternion.h` | `Quat`、`FromAxisAngle`、`FromEulerYxz`、`RotateVector`、`Slerp` | 哈密顿四元数与最短路径球面插值 |
| `Math/Matrix.h` | `Mat3`、`Mat4`、`At(row, col)`、`TryInverse`、`ComposeTrs`、`LookAt`、`Perspective`、`Orthographic` | 列主序矩阵、`M * v`、`T * R * S`、三种 `ClipDepthMode` |
| `Math/Geometry.h` | `Aabb`、`Ray` | 轴对齐包围盒变换/合并/相交与射线 Slab 检测 |
| `Math/Math.h` | — | 数学子集聚合头 |
| `Core.h` | — | `Core` 模块全量聚合头 |

## 3. 3D 数学约定与多后端深度对照

- **坐标系与旋转锚点**：与 Unity 一致的**左手坐标系**（`+X` 右、`+Y` 上、`+Z` 前，`Cross(+X, +Y) = +Z`）。正角度左手法则锚点：绕 `+Z` 将 `+X` 旋向 `+Y`、绕 `+Y` 将 `+Z` 旋向 `+X`、绕 `+X` 将 `+Y` 旋向 `+Z`。
- **矩阵与变换**：列主序存储（`Vec4 columns[4]`）、`At(row, col) = columns[col][row]`、列向量右乘 `M * v`、TRS 组合 `T * R * S`、欧拉角 `FromEulerYxz`（`Ry * Rx * Rz`）。
- **多后端深度与绕序契约**（`Core::Math` 保持零 API 耦合，由 `RHI`/`Renderer`/`Resource` 按下表对接）：

| `ClipDepthMode` | 适用图形后端 | OpenGL 4.5+ 裁剪控制 | 深度比较 / 清除值 | Y 翻转与正面绕序 |
|---|---|---|---|---|
| `ZeroToOne` | Vulkan / DX12 / OpenGL 4.5+ | `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` | `LEQUAL` / `1.0` | 仅 Vulkan 负视口高度翻一次；屏幕正面 CW |
| `ReversedZeroToOne` | Vulkan / DX12 / OpenGL 4.5+ | `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` | `GEQUAL` 或 `GREATER` / `0.0` | 仅 Vulkan 负视口高度翻一次；屏幕正面 CW |
| `MinusOneToOne` | 传统 OpenGL | 默认 `GL_NEGATIVE_ONE_TO_ONE` | `LEQUAL` / `1.0` | 无 Y 翻转；屏幕正面 CW |

## 4. 最小使用示例

```cpp
#include <MJQ/Core/Core.h>

MJQ::Core::Result<MJQ::Core::Math::Mat4> BuildViewProjection(MJQ::Core::Logger& logger) noexcept
{
    using namespace MJQ::Core;
    using namespace MJQ::Core::Math;

    const Mat4 view = Mat4::LookAt(Vec3{0.0F, 1.0F, -5.0F}, Vec3::Zero());
    const Mat4 proj = Mat4::Perspective(kHalfPi, 16.0F / 9.0F, 0.1F, 100.0F, ClipDepthMode::ReversedZeroToOne);
    MJQ_LOG_INFO(&logger, "Core", "Built view-projection matrix");
    return proj * view;
}
```

## 5. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-18 | 初版批准（随 REQ-0006 / PROP-0006 v4 / ADR-0005 验收通过生效）。 |

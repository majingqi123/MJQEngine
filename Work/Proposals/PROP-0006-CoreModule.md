---
ID: PROP-0006
Version: 4
Title: Core 模块设计方案
Summary: 确定 MJQEngine Layer 0 Core 模块的自研 3D 数学约定、无异常 Result/Error ABI、零依赖显式注入日志器、轻量分配器与句柄/工具设计，推荐方案 A1/B1/C1/D1 组合
ReadWhen: 审批本方案时；实施 REQ-0006 编码与转写 ADR 时
Status: Approved
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Level: L
Related: REQ-0006, ADR-0001, ADR-0002, ADR-0004, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md
---

# PROP-0006 Core 模块设计方案

## 1. 问题

- **对应需求**：`REQ-0006`（版本 2，已通过关卡 1，`Status: Confirmed`）
- **要解决的问题**：为 MJQEngine 的 Layer 0 `Core` 模块确立完整、清晰、符合 C++20 规范与单聚合动态库 ABI 约束的详细架构与公共接口设计，支撑后续 `Platform`、`RHI`、`Resource`、`Debug`、`Scene`、`Renderer`、`Runtime` 7 个上层模块的研发。
- **已确认范围边界**：关卡 1 已明确：① 任务级别为 **L 级**；② **全自研轻量 C++20 数学库**；③ **全自研轻量可注入日志系统**；④ **轻量版内存管理与容器/工具**（不自研全套 STL 替代容器）；⑤ **零第三方库引入**；⑥ 现有占位 `EngineInfo.h` 在重构中整合/替换。
- **决策点**：本方案需要负责人最终拍板以下 4 个正交技术决策点：
  1. **决策点 A（3D 数学坐标系、矩阵布局与裁剪空间深度约定）**：采用与 Unity 一致的左手坐标系（`+X` 右、`+Y` 上、`+Z` 向前）+ 列主序 `M * v` + 可配置 `ClipDepthMode`（支持 `ZeroToOne`、`ReversedZeroToOne` 与 `MinusOneToOne`）+ 显式 TRS/四元数/欧拉角约定，还是采用 Godot/Filament 右手系或 Unreal 左手行主序？
  2. **决策点 B（错误处理与无异常 `Result<T>` ABI 模型）**：`Error` 载体采用错误码 + 静态字面量描述（纯 POD），还是固定字符缓冲或 `std::string`？
  3. **决策点 C（自研显式注入日志器与零异常格式化机制）**：采用 Pimpl `Impl*` 导出 `Logger` + 纯虚 `LogSink` + 基于 `std::to_chars` 的零异常 `{}` 栈缓冲格式化，还是 `<format>` 或 `vsnprintf`？
  4. **决策点 D（轻量分配器集合、无全局可变状态断言与 `EngineInfo.h` 整合策略）**：提供 `Allocator` + `SystemAllocator` + `LinearAllocator` + `PoolAllocator` + 无全局可变钩子断言 + `BuildInfo.h` 整合替换，还是仅保留基础系统分配器与全局断言钩子？

## 2. 现状分析

- **现有代码现状**：
  - 仓库目前仅在 `Source/Core/` 下有最小占位实现：`Source/Core/Include/MJQ/Core/EngineInfo.h`（定义 `EngineBuildInfo`、`GetEngineBuildInfo()`、`GetEngineName()`）与 `Source/Core/Src/EngineInfo.cpp`。
  - `Source/CMakeLists.txt` 构建 `MJQCore`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`），导出宏 `MJQ_ENGINE_API` 由 `GenerateExportHeader` 生成于 `<MJQ/EngineExport.h>`。
  - `Tests/SmokeTests.cpp`、`Tests/ConsumerTest/Main.cpp` 与 `Examples/MinimalApp/Main.cpp` 当前直接 `#include <MJQ/Core/EngineInfo.h>` 并调用上述占位 API。
- **架构与规范硬约束**：
  - `SystemArchitecture.md` / `ADR-0004`：
    - `Core` 位于 Layer 0，零其他引擎模块依赖，严禁包含任何窗口、图形 API、文件 I/O、业务资产或隐式全局可变单例。
    - `Core` 必须定义纯 POD `NativeWindowHandle`（仅含 `void*` / `std::uintptr_t` 原生句柄），用于解耦 `Platform`（`GLFW_NO_API`）与 `RHI`（WGL/后端上下文）。
    - **MSVC `C4251` 零警告边界**：凡类型带有任一 `MJQ_ENGINE_API` 函数（无论标在类还是成员方法上），其数据成员**只能**是 POD、原始不透明指针（`Impl*`）或强类型句柄，严禁包含任何 STL 成员（含 `std::vector`、`std::unique_ptr`、`std::span`、`std::string_view`）。
    - `std::span` 与 `std::string_view` 仅作函数参数使用，生命周期限同步调用期；公共类与纯虚接口不使用 `C`/`F`/`I` 前缀；跨 ABI `enum class` 显式指定底层类型并避开平台宏冲突词（如 `None`、`Error`、`Success`、`Status` 等）。
  - `ADR-0002` / `CodingStandards.md` / `NamingConventions.md` / `.clang-tidy`：
    - E1 策略：`Source/` 禁用 `throw`、`try`、`catch`、`dynamic_cast`、`typeid`；公共 API 一律 `noexcept`；`clang-tidy` 启用 `bugprone-exception-escape` 且 `WarningsAsErrors: '*'`。
    - 命名与排版：命名空间 `MJQ::Core`（及 `MJQ::Core::Math`）内部零缩进、Allman 大括号、公共头文件限纯 ASCII、函数与类型 `PascalCase`、常量 `kPascalCase`、私有成员 `m_camelCase`、公共 API 须配完整英文 Doxygen 注释（`-Wdocumentation`）。
    - `CodingStandards.md` §5.5 明确标志位枚举的位运算辅助模板由 `Core` 统一提供。
  - `ADR-0001`：`MJQCore` 当前临时链接了 `MJQPlatformOptions`（`NOMINMAX`、`WIN32_LEAN_AND_MEAN`），后续阶段 2 引入 `Platform`/`RHI` 时需迁出；`Core` 公共头文件保持自包含、不引入 `<windows.h>` 等原生头。

## 3. 调研

| 结论 | 来源 | 可信度 |
|---|---|---|
| OpenGL / GLSL 惯例为右手坐标系、列主序矩阵与列向量右乘（`M * v`），标准 NDC Z 范围为 `[-1, 1]`；`glUniformMatrix4fv` 默认 `transpose=GL_FALSE` 期望列主序数据 | Khronos OpenGL 4.6 Core Profile Specification & GLSL 4.60 Specification（Matrix Constructors & `glUniformMatrix*`，https://registry.khronos.org/OpenGL/specs/gl/glspec46.core.pdf ） | A |
| glTF 2.0 通用 3D 资产标准采用右手坐标系（`+Y` 向上、`+X` 向右、`+Z` 为资产正面/局部前向，视角空间面向 `-Z`），是阶段 2 `Resource` 模型导入的天然对齐基准 | Khronos glTF 2.0 Specification（Section 3.4 Coordinate System and Units，https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html ） | A |
| Vulkan 1.3 与 Direct3D 12 的 NDC 深度范围均为 `[0, 1]`（区别于 OpenGL 的 `[-1, 1]`），且 Vulkan 裁剪空间 `+Y` 向下；若数学库投影矩阵把深度区间写死为 `[-1, 1]`，后续接入 Vulkan/DX12 将导致深度精度浪费或裁剪错误 | Khronos Vulkan 1.3 Specification（Chapter 26 Coordinate Systems，https://registry.khronos.org/vulkan/specs/1.3/html/chap26.html ）；Microsoft DirectXMath Internals & Coordinate Systems（`XMMatrixPerspectiveFovLH` / `XMMatrixOrthographicLH`，https://learn.microsoft.com/en-us/windows/win32/dxmath/ovw-xnamath-internals ） | A |
| C++20 `<format>`（`std::format_to` / `std::vformat_to`）可能抛出 `std::format_error` 或 `std::bad_alloc`，与 E1 禁异常契约及 `clang-tidy` `bugprone-exception-escape` 冲突；而 C++17/20 `<charconv>`（`std::to_chars`）在标准库层面承诺不抛出异常、不进行堆分配、不依赖全局 `locale` | ISO/IEC 14882:2020（`[charconv]` / `[format]`）；cppreference `std::to_chars`（https://en.cppreference.com/w/cpp/utility/to_chars ） | A |
| 带有任何 `dllexport`（`MJQ_ENGINE_API`）函数的类若含 STL 成员，MSVC `/W4 /WX` 必报 `C4251`；同时 `std::mutex` 等同步原语在导出类头文件中也需通过 `Impl*` 隐藏，以兼顾无 `C4251` 与 `noexcept` 实现隔离 | Microsoft C++ Compiler Warning C4251（https://learn.microsoft.com/en-us/cpp/error-messages/compiler-warnings/compiler-warning-level-1-c4251 ）；`ADR-0004` §5.3 | A |
| 带世代号（Generation）的强类型压缩句柄（32 位或 64 位 Index+Generation）可 O(1) 检测悬空/已卸载句柄并保持纯 POD ABI；Linear（Arena）与固定块 Pool 分配器可覆盖引擎帧内临时分配与高频固定对象分配的核心需求 | 行业通用游戏引擎核心层实践（《Game Engine Architecture》3rd Ed. Chapter 6 Memory Management & Handle Systems） | B |
| OpenGL 4.5+（`GL_ARB_clip_control`）提供 `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)`，可将 OpenGL NDC Z 范围从默认 `[-1, 1]` 切换为与 Vulkan/DX12 一致的 `[0, 1]`，从而支持全后端统一的 Reversed-Z（近平面 `1.0`、远平面 `0.0`、`GL_GREATER`/`GL_GEQUAL`），避免 32 位浮点深度精度浪费 | Khronos OpenGL 4.5 Core Profile Specification（Section 13.5 / `glClipControl`，https://registry.khronos.org/OpenGL/specs/gl/glspec45.core.pdf ） | A |

### 3.1 主流 3D 引擎数学与深度约定横向对比

| 引擎 | 手性与坐标轴 | 矩阵存储与乘法 | 裁剪深度与 Reversed-Z | 多后端适配做法 | 来源与可信度 |
|---|---|---|---|---|---|
| **Godot 4.3+** | 右手系：`+X` 右、`+Y` 上、`-Z` 前 | 列主序（`Projection` / `Basis`），`M * v` | 默认全 3D 启用 **Reversed-Z**（近 `1.0`、远 `0.0`、`[0, 1]`） | `Projection` 统一生成 Reversed-Z 矩阵，OpenGL/Vulkan 后端分别处理裁剪控制与 Y 翻转 | Godot Docs（3D Coordinate Systems / Reverse-Z），A |
| **Google Filament** | 右手系：`+X` 右、`+Y` 上、`-Z` 前 | 列主序（`mat4f`），`M * v` | 全后端统一 **Reversed-Z**（近 `1.0`、远 `0.0`、`[0, 1]`） | Vulkan/Metal 原生 `[0, 1]`；OpenGL 后端通过 `glClipControl(GL_ZERO_TO_ONE)` 统一深度区间 | Google Filament Docs，A |
| **Unity** | 左手系：`+X` 右、`+Y` 上、`+Z` 前 | 列主序（`Matrix4x4`），`M * v` | 现代 API（DX11/12、Vulkan、Metal）默认 **Reversed-Z**（`[1, 0]`）；传统 OpenGL 走 `[-1, 1]` | 引擎内部用 `GL.GetGPUProjectionMatrix` 按当前图形 API 自动重映射投影矩阵 | Unity Manual（Reversed Z / `Matrix4x4`），A |
| **Unreal Engine 5** | 左手系：`+X` 前、`+Y` 右、`+Z` 上 | 行主序（`FMatrix`），`v * M` | 默认 **Reversed-Z**（近 `1.0`、远 `0.0`、`[0, 1]`） | 以 DX12/Vulkan `[0, 1]` 为基准设计，着色器与 RHI 统一按 Reversed-Z 比较 | Unreal Engine 5 Docs（Coordinate System / Depth），A |

**调研小结**：
1. 现代主流 3D 引擎（Godot 4.3+、Filament、Unity、UE5）已全面将 **Reversed-Z（近平面 `1.0`、远平面 `0.0`、`[0, 1]`）** 作为现代渲染的事实标准，以利用 IEEE 754 浮点在 `0.0` 附近的对数级精度分布消除远距离 Z-fighting；配合 OpenGL 4.5 `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)`，OpenGL、Vulkan、DX12 三端均可统一使用 `[0, 1]` 与 Reversed-Z。
2. Unity 采用**左手坐标系（`+X` 右、`+Y` 上、`+Z` 前）+ 列主序 `M * v`**，与 DX12 原生同手性、与 OpenGL/GLSL 同为列主序（零转置上传）；相较右手系，其唯一额外成本是 glTF 2.0 资产导入时的一次性手性转换与 RHI 光栅化正面绕序（CW）显式配置，运行时零额外开销。

## 4. 候选方案

### 4.1 决策点 A：3D 数学坐标系、矩阵布局与裁剪空间深度约定

#### 方案 A1（推荐，与 Unity 一致）：左手坐标系（`+X` 右、`+Y` 上、`+Z` 前）+ 列主序 `M * v` + 显式 `ClipDepthMode`（含 Reversed-Z）
- **做法**：
  - **坐标系与矩阵布局**：世界/观察空间采用与 Unity 一致的**左手坐标系**（`+X` 向右、`+Y` 向上、`+Z` 向前，`Cross(+X, +Y) = +Z`）；绕轴正旋转用向量锚点锁定为：绕 `+Z` 正角度把 `+X` 旋向 `+Y`，绕 `+Y` 正角度把 `+Z` 旋向 `+X`，绕 `+X` 正角度把 `+Y` 旋向 `+Z`。矩阵采用**列主序存储**（`Vec4 columns[4]` 连续存放）与**列向量右乘**（`M * v`），平移分量位于 `columns[3]`，与 Unity `Matrix4x4` 及 GLSL 默认布局零转换匹配；定义 `At(row, col) = columns[col][row]`。
  - **变换、旋转与奇异处理**：TRS 组合顺序锁定为 `T * R * S`；四元数 `Quat(x, y, z, w)` 采用标准哈密顿约定，`q1 * q2` 先施加 `q2` 再施加 `q1`（与 `M1 * M2 * v` 一致），`Slerp` 点积为负时取反，接近平行退化为 `Nlerp`，反平行取稳定正交轴；欧拉角统一采用 `FromEulerYxz`（等价于 `Ry * Rx * Rz`，与 Unity `Quaternion.Euler` 应用顺序 `Z → X → Y` 一致）。矩阵求逆在 `noexcept` 下采用 `bool TryInverse(Mat3& out) const noexcept` / `bool TryInverse(Mat4& out) const noexcept`（`|det| <= kEpsilon` 返回 `false` 且不写 `out`，禁止 `1 / det`）。
  - **观察与投影矩阵**：`LookAt(eye, target, worldUp)` 返回 **world-to-view 视图矩阵**（`forward = Normalize(target - eye)`，`right = Normalize(Cross(worldUp, forward))`，`up = Cross(forward, right)`，平移在第 4 列）；`target == eye` 返回单位阵，`forward` 与 `worldUp` 平行时自动切换备用正交轴，禁止对零向量归一化。`Perspective`、`Orthographic` 均为左手列主序（`w_clip = +z_view`，`columns[2][3] = 1`），接受 `enum class ClipDepthMode : std::uint8_t { ZeroToOne, ReversedZeroToOne, MinusOneToOne }`（具体系数与数字验收点见 §6.2）。
  - **层级解耦**：`Core::Math` 零图形 API 状态与资产手性耦合；`Core` 不承担任何资产手性转换。`RHI`/`Renderer` 的 `ClipDepthMode`、OpenGL 4.5 `glClipControl`、CW 正面绕序与 Vulkan 负视口高度映射，以及 `Resource` 对 glTF 2.0（右手系）的导入手性转换配方与专项测试均由对应上层模块负责（见 §6.2）。
- **优点**：与 Unity 习惯及 DX12 原生手性完全一致，`+Z` 向前符合直觉；列主序 `M * v` 零转置对接 OpenGL/GLSL/Vulkan；规范性矩阵系数与退化/奇异契约完备，原生支持 `[0, 1]` 与 Reversed-Z。
- **缺点**：阶段 2 `Resource` 导入 glTF 2.0 时须承担一次性右手→左手手性转换（如 X 镜像以保持 `+Z` 正面一致，涵盖顶点/法线/切线、索引、四元数、节点矩阵、逆绑定矩阵与动画关键帧）与专项单测；OpenGL 后端须由 RHI 显式配置正面绕序（CW）。

#### 方案 A2（Godot/Filament 风格）：右手坐标系（`+X` 右、`+Y` 上、`-Z` 前）+ 列主序 `M * v` + 显式 `ClipDepthMode`
- **做法**：采用与 Godot 4 / Google Filament 一致的右手坐标系（`+X` 右、`+Y` 上、`-Z` 前）、列主序 `M * v` 及 `ClipDepthMode`。
- **优点**：与 glTF 2.0 资产零手性转换，与传统 OpenGL 相机惯例一致。
- **缺点**：`+Z` 朝向屏幕外不如 `+Z` 向前符合 Unity 开发者直觉；DX12 侧需保持右手投影与绕序约定。

#### 方案 A3（Unreal 风格）：左手坐标系（`+X` 前、`+Y` 右、`+Z` 上）+ 行主序 `v * M`
- **做法**：采用与 Unreal Engine 5 一致的 `+Z` 向上左手坐标系、行主序存储与行向量左乘 `v * M`。
- **优点**：左到右矩阵串联书写直观。
- **缺点**：与 1.0 OpenGL/GLSL 默认列主序 `M * v` 存在转置或着色器乘法顺序转换负担，且 `+Z` 向上与常见 Y-Up 资产差异更大。

### 4.2 决策点 B：错误处理与无异常 `Result<T>` ABI 模型

#### 方案 B1：`ErrorCode`（`uint32_t`）+ 纯 POD `Error`（静态字面量描述）+ Header-only `Result<T>` / `Result<void>`（推荐）
- **做法**：
  - 定义 `enum class ErrorCode : std::uint32_t`（规避 `None`/`Error`/`Success` 宏冲突词，包含 `Ok`、`Unknown`、`InvalidArgument`、`InvalidState`、`OutOfMemory`、`NotFound`、`NotInitialized`、`AlreadyInitialized`、`Unsupported`、`IoFailure`、`InternalFailure` 等），并按模块划分固定码段（`0 = Ok`、`Core: 1–255`、`Platform: 256–511`、`RHI: 512–767`、`Resource: 768–1023`、`Debug: 1024–1279`、`Scene: 1280–1535`、`Renderer: 1536–1791`、`Runtime: 1792–2047`、`App: >= 4096`）。
  - `struct Error` 为纯 POD：`ErrorCode code` + `const char* message`（要求指向静态存储期字符串字面量，在 Doxygen 注明前置条件；提供 `consteval` 字面量重载 `MakeError(ErrorCode, const char (&)[N])` 拦截栈上临时指针，零堆分配、可安全跨 DLL 值传递）。
  - `template<typename T> class Result` 与特化 `Result<void>` 为 Header-only 值类型（非 `MJQ_ENGINE_API` 导出类），使用 C++20 `concept` / `static_assert` 约束 `T` 必须满足 `std::is_nothrow_destructible_v<T>`、`std::is_nothrow_move_constructible_v<T>` 且非引用；拷贝构造/赋值仅在 `std::is_nothrow_copy_constructible_v<T>`（且可 `noexcept` 拷贝赋值）时通过 `requires` 启用。内部采用 `alignas(T)` 显式生命周期缓冲 + `Error` + `bool m_hasValue`（移动后源对象置为确定错误态 `ErrorCode::InvalidState`；错误态下调用取值函数在 Debug 与 Release 均中止，不返回伪造 `T`）；`Result<void>` 仅存储 `Error`。全部成员标记 `noexcept` 并加 `[[nodiscard]]`。
- **优点**：零堆分配、零异常开销、完全兼容 `MJQEngine.dll` ABI（纯 POD `Error` 与模板值类型不触发 `C4251`），接口清晰且 AI 极易正确使用。
- **缺点**：`Error::message` 仅支持静态常量字符串，不能直接携带动态拼接的文件路径或变量值（动态上下文需配合日志系统输出，符合引擎“错误码返回 + 日志记录详情”的职责分离）。

#### 方案 B2：`Error` 内置固定大小字符缓冲（如 `char message[128]`）
- **做法**：`Error` 为纯 POD，但内部固定携带 `char message[128]` 以容纳动态错误文本。
- **优点**：无需堆分配即可携带少量动态文本。
- **缺点**：每个 `Result<T>` 体积至少膨胀至 136+ 字节，高频返回小结果（如 `Result<Handle>` 或 `Result<int>`）时栈拷贝成本高，且 128 字节仍可能截断长路径。

#### 方案 B3：`Error` 持有 `std::string`
- **做法**：`Error` 内部保存 `std::string` 动态错误消息。
- **优点**：可携带任意长度动态错误文本。
- **缺点**：触发堆分配（可能抛出 `std::bad_alloc`，与 `noexcept` 冲突），且带有 `std::string` 的类型一旦用于导出类成员或跨运行时边界传递，极易触发 `C4251` 或释放归属问题。

### 4.3 决策点 C：自研显式注入日志器与零异常格式化机制

#### 方案 C1：`Logger` Pimpl 导出类 + 纯虚 `LogSink` + 基于 `std::to_chars` 的零异常 `{}` 格式化（推荐）
- **做法**：
  - `enum class LogLevel : std::uint8_t { Trace, Debug, Info, Warning, Critical, Fatal, Off }`（避开 `Error`/`None` 等宏冲突词）；`LogSink` 为无 `I` 前缀纯虚接口（含虚析构，显式处理特殊成员）；`ConsoleLogSink` 为 `MJQ_ENGINE_API` 导出类，不含 STL 成员（若需内部状态同样使用 `Impl*`）。
  - `Logger` 为 `MJQ_ENGINE_API` 导出类，显式删除拷贝、按需定义移动并仅含单一私有成员 `Impl* m_impl`（零 `C4251`）。`Logger` 的 `noexcept` 路径**禁止使用 `std::mutex` / `std::lock_guard`**（其 `lock()` 可能抛出 `std::system_error` 导致 `bugprone-exception-escape` 失败），亦不引入 `<windows.h>` `SRWLOCK`；`.cpp` 内部采用纯标准库 `std::atomic_flag` 自旋锁，**仅保护级别与 `LogSink*` 指针表快照，释放锁后再在锁外调用 `sink->Write`**。
  - **生命周期与所有权契约**：`LogSink*` 非拥有；销毁任何 `LogSink` 前必须先调用 `RemoveSink` 且不得与进行中的 `Write` 重叠；`Logger` 析构不得与任何方法并发；`LogSink::Write` 不得再入同一个 `Logger`。
  - `LogRecord` 使用纯 POD 字段（`LogLevel level`、`const char* category`、`const char* message`、`std::size_t messageLength`、`std::uint64_t timestampNs`），指针仅在同步 `Write` 返回前有效，异步保存须自行拷贝。
  - **格式化引擎**：自研 `FormatBuffer<N>`（栈缓冲，默认 512 字节），基于 C++20 `<charconv>` `std::to_chars`（全程 `noexcept`、零堆分配、零 `locale`），语法子集锁定为：`{}` 顺序替换、`{{`/`}}` 字面量大括号、占位符多于参数时停止替换并保留剩余原文（不读不存在参数）、多余参数忽略、`std::string_view` 按 `size()` 拷贝、`std::to_chars` 返回溢出或缓冲不足时安全截断并保证末尾保留 `"..."` 与 `\0` 终止符；通过 ADL `FormatAppend(FormatBuffer&, const T&)` 支持自定义类型，避免 `Format.h` 依赖 `Math/`。
  - 提供日志宏（`MJQ_LOG_INFO(logger, category, fmt, ...)` 等），先检查 `logger != nullptr && logger->IsEnabled(level)`，未启用时零参数求值与零格式化开销。
- **优点**：100% 遵守 E1 无异常契约与 `C4251` 隔离；完全显式注入，无隐式全局单例；线程安全可测；`{}` 语法现代直观且编译期/运行期轻量。
- **缺点**：自研极简 `{}` 格式化器功能故意保持精简（仅支持常用基础类型与 `{}` 顺序替换，不支持复杂对齐/宽度格式说明符），若后续需要复杂格式化需按需扩充。

#### 方案 C2：基于 C++20 `<format>`（`std::vformat_to`）
- **做法**：在日志实现中直接调用标准库 `<format>`。
- **优点**：格式说明符功能完备，无需自研格式化解析。
- **缺点**：`<format>` 内部会抛出 `std::format_error` 和 `std::bad_alloc`，不仅在 E1 禁异常环境下难以在 `noexcept` API 中无警告通过 `bugprone-exception-escape`，且会引入较大的模板实例化编译膨胀。

#### 方案 C3：基于 `std::vsnprintf`（C 风格 `%d`/`%s` 格式化）
- **做法**：使用变参 `va_list` 与 `std::vsnprintf`。
- **优点**：实现极简单、无异常。
- **缺点**：类型不安全（无法直接安全打印 `std::string_view` 或自定义 `ErrorCode`），格式串与参数不匹配易导致未定义行为，不符合 C++20 现代化与面向 AI 安全使用的目标。

### 4.4 决策点 D：轻量分配器集合、无全局可变状态断言与 `EngineInfo.h` 整合策略

#### 方案 D1：`Allocator` + `SystemAllocator` + `LinearAllocator` + `PoolAllocator` + 无全局可变状态断言 + `BuildInfo.h` 整合替换（推荐）
- **做法**：
  - **内存管理**：定义纯虚 `Allocator` 基类（`Allocate(size, alignment)`、`Deallocate(ptr, size, alignment)`，`noexcept`），提供 3 个轻量实现（导出类成员仅限原始指针、整数与布尔标志，零 STL 成员；`SystemAllocator` 线程安全，`LinearAllocator` / `PoolAllocator` 非线程安全，显式删除拷贝、按需定义移动）：
    1. `SystemAllocator`：底层仅使用 `std::nothrow` 对齐分配或 `_aligned_malloc`/`_aligned_free`，绝不调用会抛 `std::bad_alloc` 的普通 `operator new`；
    2. `LinearAllocator`：支持外部缓冲或父 `Allocator` 分配（明确所有权、外部缓冲对齐前置条件、析构整块归还父分配器且父分配器须后销毁），`Deallocate` 为空操作，`Reset()` 仅回绕偏移不析构对象；
    3. `PoolAllocator`：要求块大小 `>= sizeof(void*)`、对齐 `>= alignof(void*)` 且为 2 的幂，不匹配 `Allocate` 返回 `nullptr`。
    - **统一契约**：`alignment` 非 2 的幂或内存不足时 `Allocate` 返回 `nullptr`；`Deallocate` 允许传入 `nullptr`（空操作），非空须与同一实例 `Allocate` 的 `size`/`alignment` 严格成对，严禁跨 DLL 或对返回指针混用 `free`/`delete`。
  - **断言系统**：`enum class AssertLevel : std::uint8_t { DebugAssert, Verify, Unreachable }`，提供 `MJQ_ASSERT`（调试启用，在 `std::is_constant_evaluated()` 为真时不调用运行期报告函数，支持 `constexpr` 数学路径）、`MJQ_VERIFY`（全构型求值）、`MJQ_UNREACHABLE`（Debug 断言，Release 映射 `__assume(0)` / `__builtin_unreachable()`）。默认输出诊断到 `stderr` 并中止，**无运行期可变全局函数指针**；单测观察断言失败通过编译期测试宏替换实现。
  - **容器、视图与 `BuildInfo.h`**：明确**不新增通用容器类型**，只读视图直接使用 `std::span`，固定缓冲直接使用 `std::array`。将占位 `EngineInfo.h` 整合替换为 `BuildInfo.h`（`BuildInfo` 保留 `majorVersion`、`minorVersion`、`patchVersion`、`cppStandard`、`isSharedBuild` 字段，`GetEngineName()` 仍返回 `"MJQEngine"`），同步更新 `Tests/` 与 `Examples/`。
- **优点**：覆盖上层模块（尤其是 `Renderer` 帧临时内存、`Resource`/`Scene` 对象池）最核心的分配需求而不过度工程化；严格遵守零隐式全局可变状态约束；清理阶段 1 占位命名，使 `Core` API 风格统一。
- **缺点**：移除 `EngineInfo.h` 需要同步更新现有的 `Tests/SmokeTests.cpp`、`Tests/ConsumerTest/Main.cpp` 和 `Examples/MinimalApp/Main.cpp`（已在本次任务范围内，改动极小）。

#### 方案 D2：仅 `SystemAllocator` + 允许全局可变 `SetAssertHandler` 钩子
- **做法**：只实现系统分配器，断言采用全局静态函数指针 `SetAssertHandler`。
- **缺点**：`LinearAllocator` 与 `PoolAllocator` 缺失会导致阶段 2 `Scene`/`Renderer` 仍需回头补写；全局可变 `SetAssertHandler` 在多线程单测隔离与 `SystemArchitecture.md` 零全局可变状态约定上存在摩擦。

## 5. 方案对比

### 决策点 A（3D 数学约定）

| 维度 | 方案 A1（Unity 风格：左手 `+Y` 上/`+Z` 前 + 列主序 + `ClipDepthMode`） | 方案 A2（Godot/Filament 风格：右手 + 列主序 + `ClipDepthMode`） | 方案 A3（Unreal 风格：左手 `+Z` 上 + 行主序） |
|---|---|---|---|
| 性能 | **优**（列主序直传 GLSL，运行时零开销） | **优**（列主序直传 GLSL，运行时零开销） | 中（OpenGL 上传需转置或改写着色器乘法） |
| 开发成本 | 低～中（需在 `Resource` 做 glTF 手性转换与 RHI CW 映射） | **低**（glTF 原生同手性） | 中（行主序与 glTF/OpenGL 均需转换） |
| 维护成本 | 低（`At(row,col)`、`YXZ`、`T*R*S` 约定唯一） | 低 | 中 |
| 与主流引擎及 DX/GL/VK 兼容性 | **极佳**（对齐 Unity 与 DX12 原生手性，三端统一 `[0, 1]`/Reversed-Z） | **极佳**（对齐 Godot 4 / Filament / glTF 2.0） | 良（偏向 DX 生态） |
| 对后续扩展影响 | **极佳**（原生支持 Vulkan/DX12 `[0, 1]` 与 Reversed-Z） | **极佳** | 良 |

### 决策点 B（错误处理与 `Result<T>`）

| 维度 | 方案 B1（`ErrorCode` + 静态字面量 POD `Error` + `Result<T>`） | 方案 B2（固定 `char[128]` 缓冲） | 方案 B3（`std::string`） |
|---|---|---|---|
| 性能 | **极佳**（零堆分配、极小值拷贝） | 中（每次返回拷贝 128+ 字节） | 差（堆分配） |
| 开发成本 | 低 | 低 | 低 |
| 维护成本 | 低 | 低 | 高（ABI 边界易出错） |
| 与现有架构兼容性 | **完全兼容**（E1 `noexcept` + 零 `C4251`） | 兼容 | **不兼容**（违背 E1 与 `C4251`） |
| 对后续扩展影响 | 优（线程安全、可跨模块/DLL 值传递） | 良 | 差 |

### 决策点 C（自研日志与格式化）

| 维度 | 方案 C1（Pimpl `Logger` + `std::to_chars` 零异常格式化） | 方案 C2（C++20 `<format>`） | 方案 C3（`std::vsnprintf`） |
|---|---|---|---|
| 性能 | **极佳**（栈缓冲、无 `locale`、无异常） | 中（模板开销与内部缓冲分配） | 良（受 `locale` 影响） |
| 开发成本 | 中（需编写极简 `{}` 解析与 `to_chars` 封装） | 低 | 最低 |
| 维护成本 | 低 | 中（异常逃逸规避成本高） | 中（类型不安全隐患） |
| 与现有架构兼容性 | **完全兼容**（无 `C4251`、无 `bugprone-exception-escape`） | **不兼容**（E1 与 `clang-tidy` 冲突） | 兼容但安全性不足 |
| 对后续扩展影响 | 优（多线程安全且支持多 `LogSink` 扩展） | 差 | 中 |

### 决策点 D（内存分配器、断言与 `BuildInfo`）

| 维度 | 方案 D1（`System`+`Linear`+`Pool` + 无全局钩子断言 + `BuildInfo.h`） | 方案 D2（仅 `SystemAllocator` + 全局钩子） |
|---|---|---|
| 性能 | **优**（覆盖帧 Arena 与池分配场景） | 中 |
| 开发成本 | 中（约 300～400 行额外实现与单测） | 低 |
| 维护成本 | 低 | 低 |
| 与现有架构兼容性 | **完全兼容**（严守零隐式全局可变状态） | 存在全局可变状态争议 |
| 对后续扩展影响 | 优（直接支撑 `Scene`/`Renderer` 阶段 2 开发） | 差（后续仍需补充） |

## 6. 推荐方案

- **推荐**：**A1 + B1 + C1 + D1** 组合。
- **理由**：
  1. 严格满足 `ADR-0001`/`ADR-0002`/`ADR-0004` 的全部硬性约束：零第三方依赖、E1 全 `noexcept` 无异常/RTTI、MSVC 零 `C4251` 警告、公共头文件纯 ASCII 且无平台原生头污染、零隐式全局可变单例。
  2. 在保持轻量定位的前提下，一次性为阶段 2 后续 7 个模块提供开箱即用的数学（含 `ZeroToOne` 扩展预留）、`Result<T>`、显式 `Logger`、`Linear`/`Pool` 分配器、世代句柄、标志位模板与 `NativeWindowHandle`。
- **风险及应对**：
  1. **`.cpp` 内部线程同步与 `bugprone-exception-escape`**：`std::mutex` / `std::lock_guard` 在 `noexcept` 接口中会触发 `clang-tidy` `bugprone-exception-escape`。**应对**：`Logger` 全程禁用 `std::mutex` 且不引入 `<windows.h>` `SRWLOCK`，`.cpp` 内改用标准库 `std::atomic_flag` 自旋锁仅保护 `LogSink*` 指针表快照，I/O 在锁外执行。
  2. **栈格式化缓冲截断**：`FormatBuffer<512>` 遇到超长日志或 `std::to_chars` 溢出时会被截断。**应对**：固定保留末尾 `"..."` 截断标记与 `\0` 终止符，占位符/参数错配安全降级，绝不越界或回退堆分配。
  3. **跨后端与资产手性对齐（Vulkan Y 翻转、OpenGL 正面绕序与 glTF 导入）**：`Core::Math` 锁定与 Unity 一致的左手系（`+Y` 上/`+Z` 前）、列主序 `M * v` 及 `ClipDepthMode`（`ZeroToOne` / `ReversedZeroToOne` / `MinusOneToOne`）。`Core` 不承担资产手性转换与 API 状态；`RHI` 与 `Resource` 的规范性对接契约见 §6.2。

### 6.1 推荐公共头文件布局与关键接口契约

所有公共头文件位于 `Source/Core/Include/MJQ/Core/`（限纯 ASCII，自包含），内部零缩进命名空间 `MJQ::Core`（数学部分为 `MJQ::Core::Math`）：

| 头文件 | 核心导出类型 / 模板 / 函数 | ABI 与规范要点 |
|---|---|---|
| `BuildInfo.h` | `BuildInfo`（保留现有 5 个字段）、`GetBuildInfo()`、`GetEngineName()`、`GetEngineVersionString()` | 整合替换原 `EngineInfo.h`；纯 POD 返回值，全 `noexcept` |
| `Types.h` | 语义工具 `NonCopyable`、`NonMovable`；对齐/字节工具 `AlignUp`、`AlignDown`、`IsPowerOfTwo`、`HashCombine`；标志位枚举位运算模板 | 模板与 `constexpr` 纯头文件实现；不新增通用容器（只读视图用 `std::span`，固定缓冲用 `std::array`）；规避 `misc-definitions-in-headers` |
| `Error.h` | `enum class ErrorCode : std::uint32_t`（分模块码段）、`struct Error`、`ErrorCodeToString(ErrorCode)` | `0=Ok`，避开 `None`/`Error`/`Success`；`Error` 仅含 `ErrorCode` + `const char*` 静态字面量 |
| `Result.h` | `template<typename T> class Result`、`Result<void>`、`MakeError`（含 `consteval` 字面量重载） | `T` 须满足 `nothrow_destructible`/`nothrow_move_constructible` 且非引用；显式生命周期存储；全 `noexcept` / `[[nodiscard]]` |
| `Assert.h` | `enum class AssertLevel : std::uint8_t { DebugAssert, Verify, Unreachable }`、`ReportAssertionFailure(...)`、`MJQ_ASSERT`、`MJQ_VERIFY`、`MJQ_UNREACHABLE` | 无运行期可变全局钩子；`std::is_constant_evaluated()` 分支支持 `constexpr`；测试出口仅用编译期宏替换 |
| `Log.h` | `enum class LogLevel : std::uint8_t`、`struct LogRecord`、`class LogSink`、`class ConsoleLogSink`、`class Logger`、`FormatBuffer<N>`、ADL `FormatAppend`、`MJQ_LOG_*` | `Logger` 仅含 `Impl* m_impl`；`.cpp` 用 `std::atomic_flag` 自旋锁快照 + 锁外写；`ConsoleLogSink` 零 STL 成员；`std::to_chars` 零异常格式化 |
| `Memory.h` | `class Allocator`、`class SystemAllocator`、`class LinearAllocator`、`class PoolAllocator` | 无 `I` 前缀；导出类仅含指针/整数/标志；明确对齐 2 的幂、成对释放、所有权与线程安全契约 |
| `Handle.h` | `template<typename Tag, typename Storage = std::uint64_t> struct Handle` | 默认 `std::uint64_t`（低 32 位 `index` + 高 32 位 `generation`，`0` 为 `kInvalid`，世代 `0` 跳过）；32 位 20+12 仅作显式可选策略 |
| `NativeWindowHandle.h` | `enum class NativeWindowSystem : std::uint8_t { Unknown, Win32, Cocoa, Xlib, Wayland }`、`struct NativeWindowHandle` | 纯 POD（`void* window`、`void* display`、`std::uintptr_t extra`），零平台原生头 |
| `Math/MathCommon.h` | 常量 `kPi`、`kTwoPi`、`kHalfPi`、`kEpsilon`；`Radians`、`Degrees`、`Lerp`、`Clamp`、`NearlyEqual`、`enum class ClipDepthMode : std::uint8_t` | 全 `constexpr` / `noexcept`，常量严格使用 `k` + `PascalCase` |
| `Math/Vector.h` | `Vec2`、`Vec3`、`Vec4`（`float` 分量 `x/y/z/w`）、`Int2`、`UInt2` 等 | 纯 POD、`constexpr` 运算（`Dot`、`Cross`、`Length`、`Normalize`、`Distance`） |
| `Math/Matrix.h` | `Mat3`、`Mat4`（左手系 `+Y` 上/`+Z` 前，列主序 `Vec4 columns[4]`） | `At(row, col)`、`Identity`、`Transpose`、`TryInverse`、`ComposeTrs`、`Translate`、`Rotate`、`Scale`、`LookAt`（视图矩阵）、`Perspective`、`Orthographic` |
| `Math/Quaternion.h` | `Quat`（哈密顿 `x/y/z/w`，左手法则正旋转） | `FromAxisAngle`、`FromEulerYxz`（对应 Unity `Z→X→Y`）、`ToMat3`、`ToMat4`、`Slerp`（最短路径）、`Normalize`、`RotateVector` |
| `Math/Geometry.h` | `Aabb`、`Ray` | `Contains`、`Intersects`、`Merge`、`Transform` 等基础几何工具 |

### 6.2 数学规范性契约与多后端对照

1. **左手列主序投影矩阵规范系数**（设 `f = 1 / tan(fovY / 2)`、`a = aspect`、`n = near > 0`、`f_far = far > n`，`w_clip = +z_view` 即 `columns[2][3] = 1`）：
   - `Perspective` 非零项：`At(0,0) = f / a`、`At(1,1) = f`、`At(3,2) = 1`（`columns[2][3] = 1`），`At(2,2)` 与 `At(2,3)` 按 `ClipDepthMode` 区分：
     - `ZeroToOne`：`At(2,2) = f_far / (f_far - n)`，`At(2,3) = -(n * f_far) / (f_far - n)`；
     - `ReversedZeroToOne`（有限远平面）：`At(2,2) = -n / (f_far - n)`，`At(2,3) = (n * f_far) / (f_far - n)`；
     - `MinusOneToOne`：`At(2,2) = (f_far + n) / (f_far - n)`，`At(2,3) = -(2 * n * f_far) / (f_far - n)`。
   - `Orthographic(left, right, bottom, top, n, f_far, mode)`：`At(0,0) = 2 / (right - left)`、`At(1,1) = 2 / (top - bottom)`、`At(0,3) = -(right + left) / (right - left)`、`At(1,3) = -(top + bottom) / (top - bottom)`、`At(3,3) = 1`，`At(2,2)` 与 `At(2,3)` 为：
     - `ZeroToOne`：`At(2,2) = 1 / (f_far - n)`，`At(2,3) = -n / (f_far - n)`；
     - `ReversedZeroToOne`：`At(2,2) = -1 / (f_far - n)`，`At(2,3) = f_far / (f_far - n)`；
     - `MinusOneToOne`：`At(2,2) = 2 / (f_far - n)`，`At(2,3) = -(f_far + n) / (f_far - n)`。
   - **数字验收点**（`fovY = 90°`、`aspect = 1`、`near = 1`、`far = 100`）：视空间点 `(0, 0, 1)` 与 `(0, 0, 100)` 经透视除法后的 NDC `z` 在 `ZeroToOne` / `ReversedZeroToOne` / `MinusOneToOne` 下分别为 `(0.0, 1.0)` / `(1.0, 0.0)` / `(-1.0, 1.0)`。

2. **多后端深度与绕序绑定表（供阶段 2 `RHI`/`Renderer`/`Resource` 对接）**：

| 模式 | OpenGL 4.5+ 裁剪控制 | 深度比较函数 | 深度清除值 | Y 翻转归属 | 屏幕正面绕序 |
|---|---|---|---|---|---|
| `ZeroToOne` | `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` | `LEQUAL` | `1.0` | 仅 Vulkan 负视口高度翻一次；DX12 与 OpenGL 不翻 | CW |
| `ReversedZeroToOne` | `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` | `GEQUAL` / `GREATER` | `0.0` | 仅 Vulkan 负视口高度翻一次；DX12 与 OpenGL 不翻 | CW |
| `MinusOneToOne` | 默认裁剪（`GL_NEGATIVE_ONE_TO_ONE`） | `LEQUAL` | `1.0` | 仅 OpenGL 使用 | CW |

- **资产手性边界**：`Core` 不承担任何资产手性转换；glTF 2.0 右手→左手转换配方（如现行 Unity glTFast 的 X 镜像以保持 `+Z` 正面一致，涵盖顶点/法线/切线、索引、四元数、节点矩阵、逆绑定矩阵与动画关键帧）及专项测试归阶段 2 `Resource` 模块方案设计。

## 7. 实施概要

- **涉及的模块和文件**：
  - `Source/Core/Include/MJQ/Core/**`（含 `Math/` 子目录）
  - `Source/Core/Src/**`（实现文件及内部格式化辅助）
  - `Source/CMakeLists.txt`（更新 `Core` 头文件与源文件列表，并从 `MJQCore` 卸下 `MJQPlatformOptions`，后续留待 `Platform`/`RHI` 挂载）
  - `Tests/CMakeLists.txt`、`Tests/SmokeTests.cpp`（原地更新）、`Tests/Core/**`（分模块 Catch2 单元测试）、`Tests/ConsumerTest/Main.cpp`
  - `Examples/MinimalApp/Main.cpp`（同步更新为 `<MJQ/Core/BuildInfo.h>`）
  - `Docs/Architecture/Modules/Core.md`、`Docs/Decisions/ADR-0005-CoreModule.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Standards/CodingStandards.md`（仅申请同步更新 §6 的 `GetEngineBuildInfo` 示例）、`AGENTS.md`
- **对公共 API 的影响**：确立 `MJQ::Core` 全套正式公共 API；移除阶段 1 占位 `EngineInfo.h` 并以 `BuildInfo.h` 替代，同步更新仓库内测试与最小示例。
- **是否引入第三方库**：**否**（零第三方库引入，无需 `ThirdPartyEvaluation` 附件）。
- **测试思路**：
  - 构建并运行 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合 `MJQEngine.dll`）的 Debug/Release；
  - 新增覆盖 `Math`（向量/矩阵/四元数/投影数字验收点/`TryInverse`/AABB）、`Error`/`Result<T>`、`Assert`（编译期测试出口 + `constexpr`）、`Logger`（含多线程并发写同一 `Logger` 竞态安全与 `FormatBuffer` 边界）、`Allocator`（`System`/`Linear`/`Pool` 对齐与边界）、`Handle`（打包/拆包/比较/`kInvalid`；槽表失效检测归上层模块）、`Flags` 与 `NativeWindowHandle` 的 Catch2 单元测试；
  - 安装 SDK 并运行 `ConsumerTest` 验证动态导出符号与头文件自包含；
  - 运行 `.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug`、`CheckDocs.py` 与 `GenerateDocIndex.py --check`。
- **预计工作量**：按实施阶段拆分为 6 个独立可验证任务（基础类型/Error/Result → 数学库 → 内存分配器 → 日志与断言 → 替换 `BuildInfo` 与单元测试 → 文档/ADR/台账收尾）。

## 8. 交叉评审意见（L 级）

- **评审模型**：Grok 4.7（外部独立非同源模型只读审查）
- **总结论**：**修改后通过**（R01–R06 必须修改，R07–R09 建议修改）
- **评审意见摘要**：
  - **R01（必须修改）**：补充左手列主序 `Perspective`/`Orthographic` 精确系数（`w_clip = +z_view`）、`LookAt` 视图矩阵与零轴退化处理、`TryInverse` 奇异契约、旋转向量锚点、数字验收点及 `Slerp` 退化分支。
  - **R02（必须修改）**：消除 glTF Z 取反与 `+Z` 正面的矛盾表述，明确 `Core` 不做资产手性转换并将转换归入 `Resource`；补充 `ZeroToOne`/`ReversedZeroToOne`/`MinusOneToOne` 与 OpenGL `glClipControl`/深度比较/清除值/Vulkan 负视口高度/CW 绕序绑定表。
  - **R03（必须修改）**：用 concept/`static_assert` 约束 `Result<T>` 的 `T` 为 `nothrow_destructible`/`nothrow_move_constructible` 且非引用，明确显式生命周期存储与移动后状态、错误态中止契约、`consteval` 字面量重载与 `ErrorCode` 模块码段表。
  - **R04（必须修改）**：明确 `Logger` 的 `noexcept` 路径禁止 `std::mutex`/`std::lock_guard` 及 `<windows.h>` `SRWLOCK`，`.cpp` 内改用 `std::atomic_flag` 自旋锁仅保护表快照并锁外写 I/O；补齐 `LogSink` 非拥有/移除与禁用重入契约及 `ConsoleLogSink` 零 STL 约束。
  - **R05（必须修改）**：补齐 `SystemAllocator` 无异常分配实现（`std::nothrow` / `_aligned_malloc`）、对齐 2 的幂与成对释放、`LinearAllocator::Deallocate` 空操作与所有权、`PoolAllocator` 最小块/对齐下限及线程安全归属。
  - **R06（必须修改）**：冻结 `Handle<Tag>` 默认布局为 `std::uint64_t`（低 32 位 `index` + 高 32 位 `generation`，`0` 为 `kInvalid`，世代 `0` 跳过），并将槽表失效测试移出 `Core` 单测范围。
  - **R07（建议修改）**：预列 `LogLevel`/`NativeWindowSystem`/`AssertLevel` 枚举项避开宏冲突词；`MJQ_ASSERT` 支持 `std::is_constant_evaluated()`；测试出口采用编译期宏替换；`MJQ_UNREACHABLE` Release 映射 `__assume(0)`；`Logger`/`LinearAllocator`/`PoolAllocator` 显式处理特殊成员。
  - **R08（建议修改）**：写死 `FormatBuffer` `{}` 语法子集（多余占位符/参数、`{{`/`}}`、`string_view` 长度拷贝、`to_chars` 溢出截断）及 ADL `FormatAppend` 扩展点。
  - **R09（建议修改）**：修正 D3D12 来源为 DirectXMath 文档；明确原地更新 `Tests/SmokeTests.cpp`、卸下 `MJQPlatformOptions`、保留 `BuildInfo` 5 个字段、不新增通用容器（视图用 `std::span`/数组用 `std::array`）、同步 `Glossary.md` 与 `CodingStandards.md` 示例。
- **对意见的处理**：**R01–R09 全部采纳**，已完整修订并落实至本方案 Version 4（见 §3、§4、§6.1、§6.2 与 §7）。

## 9. 审批结论（负责人）

- **结论**：批准（2026-12-18）
- **意见**：方案批准（采用推荐组合 A1 + B1 + C1 + D1），允许后续实施阶段同步更新 `Docs/Standards/CodingStandards.md` §6 中的 `GetEngineBuildInfo` 示例注释。
- **授权**：待关卡 3 确认 `Work/Tasks/CoreModule/` 实施计划与允许修改文件边界后授予 L2 权限。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-18 | 初版 | 根据 REQ-0006 v2 关卡 1 确认结果起草 Core 模块设计方案 |
| 2 | 2026-12-18 | 补充 Godot 4.3+/UE5/Unity/Filament 主流 3D 引擎坐标系、Reversed-Z 深度与矩阵约定调研对比，升级 `ClipDepthMode` 与矩阵/四元数/欧拉角规范 | 响应负责人意见，完善数学部分业界对标 |
| 3 | 2026-12-18 | 根据负责人方向确认，将决策点 A 推荐方案调整为与 Unity 一致的左手坐标系（`+Y` 上/`+Z` 前）+ 列主序 `M * v` + `ClipDepthMode`（含 Reversed-Z），并补充 RHI 绕序与 glTF 导入手性转换约定 | 确认数学坐标系方向，准备发起外部交叉评审 |
| 4 | 2026-12-18 | 完整吸收外部交叉评审（Grok 4.7，R01–R09）意见：补充矩阵规范系数与多后端表、锁定 `Result<T>` 约束与码段、`Logger` 自旋锁快照与生命周期、`Allocator` 契约、`Handle` 默认 64 位、枚举项与格式化子集、修正来源及实施清单 | 完成外部交叉评审修订，提交关卡 2 审批 |

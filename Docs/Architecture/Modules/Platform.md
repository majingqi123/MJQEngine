---
Title: Platform 模块架构与 API 说明
Summary: 定义 MJQEngine Layer 1 Platform 模块的 GLFW 3.5.1 隔离接入、公共头文件布局、GLFW_NO_API Window 与 GWLP_HINSTANCE 句柄、121 项冻结 KeyCode 输入状态机、独立单调时钟及无异常 UTF-8 文件系统 ABI
ReadWhen: 使用 Platform 模块或设计依赖 Platform 窗口句柄、输入、时间或文件系统的上层运行时模块时
Status: Approved
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: ADR-0006, ADR-0005, ADR-0004, ADR-0002, ADR-0001, ../SystemArchitecture.md, Core.md, ../../Project/FeatureCapabilities.md, ../../Standards/CodingStandards.md
---

# Platform 模块架构与 API 说明

> **状态声明**：本文档依据 `ADR-0006`（`REQ-0007` v2 / `PROP-0007` v5）编写，已于 2026-12-22 随 `REQ-0007` 关卡 4 验收通过正式生效。

## 1. 模块定位与依赖边界

- **层级与 CMake 目标**：Layer 1，`MJQPlatform` / `MJQ::Platform`（静态模式下为 `STATIC` 库，动态模式下为 `OBJECT` 库并合入单一 `MJQEngine.dll`）。
- **依赖方向**：仅 `PUBLIC` 依赖 Layer 0 `MJQ::Core`；零其他引擎模块依赖。
- **第三方隔离（GLFW `3.5.1`）**：精简源码位于 `ThirdParty/GLFW/`（84 文件，`1,998,826` B，详见 `ThirdParty/GLFW/Upstream.md`），通过 `CMake/Dependencies.cmake` 的 `block(SCOPE_FOR VARIABLES)` + `CACHE ... FORCE` + `GLFW_LIBRARY_TYPE=OBJECT` + `SYSTEM` 隔离编译；`MJQPlatform` 仅 `SYSTEM PRIVATE` 引用其头文件。
  - 公共头文件（`Source/Platform/Include/MJQ/Platform/**`）保持 100% 纯 ASCII、自包含，不包含 `<GLFW/...>` 或 `<windows.h>`。
  - 安装树（`out/i/`）零 `glfw` 命名文件；动态库 `MJQEngine[d].dll` 导出表零 `glfw*` 符号。
- **ABI 与异常契约**：严格遵守 `ADR-0002` E1（禁用异常与 RTTI，公共 API 全 `noexcept`）与 `ADR-0004` 零 `C4251` 边界（含 `MJQ_ENGINE_API` 的类型不包含任何 STL 数据成员，不使用 `std::string_view`/`std::span` 作为结构体成员或导出返回值）。

## 2. 公共头文件布局

聚合入口为 `<MJQ/Platform/Platform.h>`，包含以下 8 个公共头文件（命名空间 `MJQ::Platform`，文件系统子集 `MJQ::Platform::FileSystem`）：

| 头文件 | 核心导出类型 / 枚举 / 函数 | 说明 |
|---|---|---|
| `PlatformError.h` | `enum class PlatformError : std::uint32_t`、`MakePlatformError`、`ToErrorCode` | 映射到 `Core::ErrorCode::PlatformBase`（256 起）的 8 项平台错误码，零修改 `Source/Core/` |
| `Time.h` | `Clock`、`FrameTimer`、`FrameTimerDesc` | 独立于 `glfwInit()` 的单调高精度时钟与确定性帧计时器（均标注 `MJQ_ENGINE_API`） |
| `FileSystem.h` | `ByteBuffer`、`Utf8String`、`FileStat`、`FileSystem::*` | 自持 `Core::Allocator*` 四成员 ABI 缓冲区、元数据查询、二进制/UTF-8 文本读写、删文件、递归建目录与纯词法路径规范化 |
| `InputTypes.h` | `MouseButton`、`KeyModifiers`、`KeyCode`（121 项冻结映射）、`CursorMode` | 引擎自有强类型输入枚举（避开 Windows/X11 高危宏冲突） |
| `InputState.h` | `InputState` | 定长 POD 帧级双态输入快照，支持边沿锁存、OS Repeat 过滤、失焦释放与光标位移锚点重置 |
| `PlatformSystem.h` | `PlatformBackend`、`PlatformConfig`、`PlatformSystem` | 显式单实例平台子系统宿主、CAS 防重复初始化、16 字节对齐 `GLFWallocator` 桥接与 `PollEvents()` |
| `Window.h` | `kWindowPosDefault`、`WindowDesc`、`Window` | 强制 `GLFW_NO_API` 的独占移动窗口，导出 `Core::NativeWindowHandle` 与稳定地址的 `InputState&` |
| `Platform.h` | — | `Platform` 模块全量聚合头 |

## 3. 窗口生命周期、`NativeWindowHandle` 与 `RHI` 对接契约

- **显式初始化与逆序回滚**：`PlatformSystem::Create(const PlatformConfig&)` 按固定顺序执行：后端支持检查 → `std::atomic<bool>` CAS 单实例守卫 → 分配 `Impl` → 注册错误回调 → 设置 `GLFW_PLATFORM` → 桥接 `GLFWallocator`（16 字节对齐头 `AllocationHeader`）→ 调用 `glfwInit()`。任一步失败立即逆序回滚并释放原子状态。
- **销毁顺序**：`~PlatformSystem()` 在调用 `glfwTerminate()` 前通过 `MJQ_ASSERT(m_impl->activeWindowCount == 0U)` 严格校验全部 `Window` 已先行销毁。
- **主循环事件泵**：每帧主循环仅调用一次 `PlatformSystem::PollEvents()`，其在调用 `glfwPollEvents()` 前清空全部窗口的 `framebufferResized` 标记并调用 `InputState::BeginFrame()`。
- **Win32 句柄与 DLL 安全**：`Window` 强制设置 `GLFW_CLIENT_API = GLFW_NO_API`。Win32 下 `Window::GetNativeHandle()` 通过 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)` 填装 `handle.display`（避免 `MJQ_BUILD_SHARED=ON` 时 `GetModuleHandleW(nullptr)` 返回宿主 `.exe` 而非 `MJQEngine.dll` 的模块句柄）。`PlatformBackend::Null` 返回无效句柄（`IsValid() == false`）。
- **与 `RHI` 的前置约定**：
  1. 下游 `RHI` 后端独占负责对每个 `HWND` 调用一次 `SetPixelFormat` 与创建交换链表面；
  2. 窗口最小化时 `GetFramebufferSize()` 返回 `{0, 0}`，`RHI` 应跳过交换链重建与渲染提交；
  3. `RHI` 表面/上下文必须在对应 `Window` 销毁之前释放。

## 4. 输入快照与光标模式契约

- **冻结枚举**：`KeyCode` 包含 121 项引擎自有键码（`Unknown`、`Count` 边界明确，避免 `Delete`/`None` 等平台宏冲突）；`MouseButton` 覆盖 8 键；`KeyModifiers` 使用 `Core::MJQ_ENABLE_BITMASK_OPERATORS` 强类型位掩码。
- **状态机语义**：`InputState` 以定长单字节位掩码数组实现 O(1) 零堆分配查询，区分 `Down`（持续态）与 `Pressed`/`Released`（单帧边沿态）：
  - `Unknown` 或越界枚举值在注入时安全忽略，查询恒返 `false`；
  - `GLFW_REPEAT` 保持 `Down` 但不重复置位 `Pressed`；
  - `OnFocusLost()` 对所有按住键/按键合成 `Released` 边沿、清空修饰键并重置光标锚点，抑制失焦/切回瞬间的视角跳变；
  - `CursorMode::Locked` 在平台支持时同步启用 `GLFW_RAW_MOUSE_MOTION` 并重置光标位移锚点。

## 5. 独立高精度时钟与 UTF-8 文件系统契约

- **`Clock` 与 `FrameTimer`**：
  - `Clock` 不依赖 `glfwInit()`，Win32 下基于 `QueryPerformanceCounter`/`QueryPerformanceFrequency` 采用商余拆分；对 `> 10 GHz` 频率使用 128 位整数乘除（MSVC x64 `_umul128`/`_udiv128`、Clang/GCC `__int128`）防溢出。
  - `FrameTimer` 支持自定义 `maxDeltaSeconds` 上限钳制（首帧 `deltaSeconds == 0`），跟踪未钳制 `rawDeltaSeconds`、累计时间与单调帧序号。
- **`ByteBuffer` / `Utf8String` 与 `FileSystem`**：
  - 两者均采用四成员 ABI（`m_data`/`m_size`/`m_capacity`/`m_allocator`），禁拷贝、可 `noexcept` 移动，空缓冲零堆分配，非空时末尾固定保留 `'\0'` 哨兵。
  - `ReadFileBytes` 使用只读共享模式 `FILE_SHARE_READ`；`ReadFileText` 校验 UTF-8 合法性并剥离可选 3 字节 BOM；`WriteFileBytes`/`WriteFileText` 经同目录临时文件与 `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` 执行原子风格覆盖写。
  - `NormalizePath`、`JoinPath`、`GetParentPath`、`GetFilename`、`GetExtension` 为纯词法操作（不访问磁盘），`GetParentPath`/`GetFilename` 对 POSIX `/`、盘符根 `C:/` 与 UNC 共享根 `//server/share/` 保留语义边界。
  - Win32 实现对 `>= 248` 宽字符路径经 `GetFullPathNameW` 自动添加 `\\?\` / `\\?\UNC\` 长路径前缀；`CreateDirectories` 显式跳过盘符根、扩展盘符根、普通 UNC 及长路径 UNC 的服务器/共享名边界。

## 6. 最小使用示例

```cpp
#include <MJQ/Platform/Platform.h>

MJQ::Core::Result<void> RunPlatformLoop() noexcept
{
    using namespace MJQ::Platform;

    auto sysResult = PlatformSystem::Create({.backend = PlatformBackend::Auto});
    if (sysResult.HasError())
    {
        return sysResult.GetError();
    }
    PlatformSystem system = std::move(sysResult.Value());

    auto winResult = Window::Create(system, {.title = "MJQEngine", .width = 1280U, .height = 720U});
    if (winResult.HasError())
    {
        return winResult.GetError();
    }
    Window window = std::move(winResult.Value());

    FrameTimer timer({.maxDeltaSeconds = 0.1});
    while (!window.ShouldClose())
    {
        system.PollEvents();
        timer.Tick();
        if (window.GetInput().WasKeyPressed(KeyCode::Escape))
        {
            window.RequestClose();
        }
    }
    return {};
}
```

## 7. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-22 | 初版批准（随 REQ-0007 / PROP-0007 v5 / ADR-0006 验收通过生效）。 |

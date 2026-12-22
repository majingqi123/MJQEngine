---
ID: PROP-0007
Version: 5
Title: Platform 模块设计方案
Summary: 确定 MJQEngine Layer 1 Platform 模块的 GLFW 3.5.1 OBJECT 归并双模式 CMake 契约、GWLP_HINSTANCE 窗口句柄、显式 PlatformSystem/Window/InputState/Time/FileSystem 冻结 ABI（A1/B1/C1/D1）
ReadWhen: 审批本方案时；实施 REQ-0007 编码与转写 ADR 时
Status: Approved
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-21
Level: L
Related: REQ-0007, PROP-0007-ThirdParty-GLFW.md, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md, ../../Docs/Standards/ThirdPartyPolicy.md
---

# PROP-0007 Platform 模块设计方案

## 1. 问题与决策点

- **对应需求**：`REQ-0007`（v2，`Status: Confirmed`）
- **目标**：为 Layer 1 `Platform` 模块确立无图形 API 耦合、严格遵守 `ADR-0002` E1（无异常/RTTI、`noexcept`）与 `ADR-0004` 零 `C4251` ABI 约束的完整设计及冻结公共接口，支撑后续 `RHI`、`Resource`、`Runtime` 与应用层。
- **已确认范围**：L 级；评估 GLFW 官方预编译包；输入仅聚焦**鼠标 + 键盘**（含 `Locked` 与 Raw Motion，不含手柄与 IME）；文件系统包含**查询、读取、覆写、删除与递归建目录**；对象化 `Window` 实例（1.0 聚焦单主窗口）；认可无界面/CI 隐藏或 `Null` 后端测试策略。
- **4 个正交决策点（负责人已初审确认推荐组合 A1 + B1 + C1 + D1）**：
  1. **决策点 A（GLFW 接入形态）**：A1 精简源码入库 + `GLFW_LIBRARY_TYPE=OBJECT` 归并（推荐）vs A2 官方预编译动态库 `glfw3dll.lib` + `glfw3.dll`（备选）vs A3 官方预编译静态库 `glfw3.lib`（否决）。
  2. **决策点 B（生命周期与窗口）**：B1 显式 RAII `PlatformSystem` + `Impl*` 导出 `Window` + `PlatformBackend` 含 `Null`（推荐）vs B2 隐式全局单例 vs B3 纯虚 `Window*` 工厂。
  3. **决策点 C（键鼠输入模型）**：C1 帧级双缓冲确定性 `InputState`（推荐）vs C2 即时轮询透传 vs C3 动态事件队列。
  4. **决策点 D（时间与文件系统 ABI）**：D1 独立 QPC/`steady_clock` + `FrameTimer` + Win32 无异常 UTF-8 I/O 与自有零 `C4251` `ByteBuffer`/`Utf8String`（推荐）vs D2 `glfwGetTime()` + `std::filesystem` vs D3 跨 DLL 返回 STL 容器。

## 2. 现状分析（Fact / Inference / Recommendation）

- **已实查事实（Fact）**：
  1. `Source/CMakeLists.txt` 当前仅定义 `MJQCore` 与 `MJQEngine`（静态 `INTERFACE` 仅链 `MJQCore`，动态 `SHARED` 仅消费 `MJQCore` 对象且 PUBLIC include 仅 `Core/Include`）；`CMake/PackageConfig.cmake` 仅安装 `Source/Core/Include/` 且仅导出 `MJQCore`；`CMake/CompilerOptions.cmake` 已预置 `MJQPlatformOptions`（`NOMINMAX`、`WIN32_LEAN_AND_MEAN`、`UNICODE`、`_UNICODE`），待 `PRIVATE` 挂载至 `MJQPlatform`。
  2. `Core`（`ADR-0005`）已提供 `ErrorCode::PlatformBase = 256`、`Result<T>`、`Logger`、无状态线程安全 `SystemAllocator`（零数据成员）、`NativeWindowHandle` 与 `Vec2`/`Int2`/`UInt2`，**零需修改 `Source/Core/`**。
  3. 上游 GLFW `3.5.1`（`2026-07-31`，Peeled Commit `d9d6f0f1f967807ffade6598ea9a631ebaf37a56`）实查：官方 Win64 预编译包 `lib-vc2022/` 仅含 Release 产物（无 Debug `/MDd` 静态库与 `.pdb`，`glfw3.lib` 含 `/DEFAULTLIB:MSVCRT`）；上游 `CMakeLists.txt` 最低 `3.16...3.28`，`GLFW_BUILD_DOCS`/`GLFW_INSTALL`/`GLFW_BUILD_TESTS`/`GLFW_BUILD_EXAMPLES` 均为 `option()` 缓存变量（前两者默认 `ON`）；`src/CMakeLists.txt` 链接 `PRIVATE Threads::Threads`，Linux Wayland 依赖 `deps/wayland/*.xml`；`src/win32_init.c` 用 `GetModuleHandleExW(FROM_ADDRESS, &_glfw, ...)` 取得**当前模块** `HINSTANCE`（动态 DLL 模式下为 `MJQEngine.dll` 而非 EXE）；`src/win32_window.c` 在 `GLFW_NO_API` 下不初始化 WGL 且不调用 `SetPixelFormat`。
  4. 精简裁剪清单（`include/`、`src/`、`CMake/`、`deps/wayland/`、`CMakeLists.txt`、`LICENSE.md`）实测 **`84` 个文件、`1,998,826` 字节（约 `1.91 MB`）**。
- **工程推断（Inference）**：在 CMake 3.27+ `Ninja Multi-Config` 下按 §5.5 聚合 `$<TARGET_OBJECTS:glfw>` 并使用 `CACHE ... FORCE` 覆盖缓存开关，可同时满足单聚合 `MJQEngine.dll` 与纯静态 SDK 导出闭环（阶段 3 任务 1 通过 `cmake --install` + `ConsumerTest` + `dumpbin /EXPORTS` 实测验证）。
- **设计建议（Recommendation）**：采用 **A1 + B1 + C1 + D1**。

## 3. 调研与来源

| 结论 | 来源 | 可信度 |
|---|---|---|
| GLFW `3.5.1` 支持 `GLFW_LIBRARY_TYPE=OBJECT`、`glfwInitAllocator`、`GLFW_PLATFORM_NULL`、`GLFW_NO_API`；`GLFWallocatefun` 须支持从“调用 GLFW 函数的任意线程”安全调用 | 上游 `glfw-3.5.1` 源码实查与官方文档（`compile.html`、`releasenotes.html`、`init_guide.html`） | A |
| 官方 `glfw-3.5.1.bin.WIN64.zip` 仅提供 Release 产物（`lib-vc2022/` 四文件字节数与 SHA-256 见 [PROP-0007-ThirdParty-GLFW.md](PROP-0007-ThirdParty-GLFW.md)），无 Debug `/MDd` 静态库与 `.pdb` | 官方下载页实核与 `dumpbin /DIRECTIVES glfw3.lib` | A |
| MSVC Debug `/MDd` 链接 Release `/MD` 静态库触发 **`LNK4098`**；Win32 长路径默认受 `MAX_PATH` 限制，须规范化并加 `\\?\` / `\\?\UNC\` 前缀 | Microsoft Learn `LNK4098` & Maximum Path Length Limitation | A |
| `std::filesystem::path` 在 Windows 内部含 `std::wstring` 堆分配（非 `noexcept`）；Win32 `MultiByteToWideChar(MB_ERR_INVALID_CHARS)` + `CreateFileW` 与 QPC 为纯 C 无异常 API | ISO C++20 `[fs.class.path]`；Microsoft Learn Win32 File I/O / QPC | A |
| 帧计时应钳制异常大 `deltaTime`（如 `0.25s`），输入宜采用双缓冲快照（锁存轻点、失焦清零、锁定光标锚点抑制） | 《Game Engine Architecture》3rd Ed. Ch. 8 & Ch. 9 | B |

## 4. 候选方案与对比

| 决策点 | 推荐方案 | 对比候选与主要缺点 |
|---|---|---|
| **A（GLFW 接入）** | **A1 精简源码 + `OBJECT` 归并**：零 `LNK4098`、单 DLL/纯静态、F5 可步入源码、裁剪后 `1.91 MB`、保留 `deps/wayland/` 无缝扩 Linux（代价：冷编约 `1～2s`） | **A2 预编译 `glfw3dll.lib`+`glfw3.dll`**：零编译且无 `LNK4098`，但打破单 DLL/纯静态（双模式均须部署 DLL）、无 `.pdb`、扩 Linux 须切回源码；**A3 预编译 `glfw3.lib`**：Debug `/MDd` 必报 `LNK4098`（否决） |
| **B（生命周期与窗口）** | **B1 显式 `PlatformSystem` + `Impl*` `Window` + `PlatformBackend`**：零全局单例、零 `C4251`、支持 `Null` 无头测试（代价：调用方须逆序析构） | **B2 隐式全局单例**：违反 `ADR-0004` 与单测隔离；**B3 纯虚 `Window*` 工厂**：增加虚调用与手工销毁样板 |
| **C（输入模型）** | **C1 双缓冲 `InputState`**：O(1) 零堆分配、定长 POD、可脱离窗口 100% 确定性单测（代价：每帧 `PollEvents()` 调一次 `BeginFrame()`） | **C2 即时轮询**：无边沿检测与轻点锁存、难单测；**C3 动态事件队列**：超出 1.0 无 UI/IME 范围 |
| **D（时间与 FS）** | **D1 独立 QPC/`steady_clock` + Win32 无异常 UTF-8 I/O + `ByteBuffer`/`Utf8String`**：全 `noexcept`、零 `C4251`、线程安全（代价：约 250～350 行 Win32 实现） | **D2 `glfwGetTime`+`std::filesystem`**：强耦合 `glfwInit()` 且有异常逃逸风险；**D3 跨 DLL 返回 STL 容器**：违反 `ADR-0004` §4.2 |

## 5. 推荐方案与精确公共契约（可直转 `ADR-0006`）

所有公共头文件位于 `Source/Platform/Include/MJQ/Platform/`（纯 ASCII、自包含、零 `<GLFW/...>` 与 `<windows.h>`），命名空间 `MJQ::Platform`（聚合头 `Platform.h`）。

### 5.1 错误码与映射表（`PlatformError.h`）

`enum class PlatformError : std::uint32_t` 复用 `Core::ErrorCode::PlatformBase = 256`（`ToErrorCode` 为固定底层类型转换；若触发 `clang-analyzer-optin.core.EnumCastOutOfRange` 附精确理由 `// NOLINT`；`PlatformErrorToString` 与 `MakePlatformError` 均 `MJQ_ENGINE_API noexcept`）：
- `BackendUnavailable = 256`、`WindowCreationFailed = 257`、`InvalidUtf8Path = 258`、`AccessDenied = 259`、`IsDirectory = 260`、`NotADirectory = 261`、`FileTooLarge = 262`、`DirectoryCreationFailed = 263`。

| 底层条件 | 映射错误码 |
|---|---|
| 空路径 / `width == 0 \|\| height == 0` | `Core::ErrorCode::InvalidArgument` |
| 含嵌入 `\0` / `MultiByteToWideChar(MB_ERR_INVALID_CHARS)` 失败 / `ReadFileText` 非法 UTF-8 | `PlatformError::InvalidUtf8Path` (`258`) |
| `ERROR_FILE_NOT_FOUND` / `ERROR_PATH_NOT_FOUND` | `Core::ErrorCode::NotFound` |
| `ERROR_ACCESS_DENIED` / `ERROR_SHARING_VIOLATION` / `ERROR_LOCK_VIOLATION` | `PlatformError::AccessDenied` (`259`) |
| 对目录调用 `ReadFile*`/`WriteFile*`/`RemoveFile` | `PlatformError::IsDirectory` (`260`) |
| `CreateDirectories` 遇到同名普通文件 | `PlatformError::NotADirectory` (`261`) |
| 文件大小 `> SIZE_MAX - 1` | `PlatformError::FileTooLarge` (`262`) |
| 内存分配返回 `nullptr` | `Core::ErrorCode::OutOfMemory` |
| 进程内并发创建第二个 `PlatformSystem` | `Core::ErrorCode::AlreadyInitialized` |
| 请求预留后端 `Wayland`/`X11`（1.0 Windows 未启用）或 `glfwInit` 不可用 | `PlatformError::BackendUnavailable` (`256`) |
| `glfwCreateWindow` 返回 `nullptr` | `PlatformError::WindowCreationFailed` (`257`) |
| `CreateDirectoryW` 其他失败 / 其他 I/O 错误 | `DirectoryCreationFailed` (`263`) / `Core::ErrorCode::IoFailure` |

### 5.2 平台生命周期、窗口与 `RHI` 表面契约（`PlatformSystem.h`、`Window.h`）

```cpp
enum class PlatformBackend : std::uint8_t { Auto = 0, Win32 = 1, Wayland = 2, X11 = 3, Null = 4 };
struct PlatformConfig { PlatformBackend backend = PlatformBackend::Auto; Core::Logger* logger = nullptr; Core::Allocator* allocator = nullptr; };

class MJQ_ENGINE_API PlatformSystem // 仅含 Impl* m_impl; 禁拷贝, 可 noexcept 移动
{
public:
    static Core::Result<PlatformSystem> Create(const PlatformConfig& config = {}) noexcept;
    static bool IsBackendSupported(PlatformBackend backend) noexcept;
    PlatformSystem() noexcept = default; ~PlatformSystem() noexcept;
    PlatformSystem(const PlatformSystem&) = delete; PlatformSystem& operator=(const PlatformSystem&) = delete;
    PlatformSystem(PlatformSystem&& other) noexcept; PlatformSystem& operator=(PlatformSystem&& other) noexcept;
    bool IsValid() const noexcept; PlatformBackend GetActiveBackend() const noexcept; void PollEvents() noexcept;
};
```
- **生命周期与分配器契约**：进程内 `std::atomic<bool>` 使用 **`compare_exchange_strong`** 防并发双实例。1.0 Windows 仅保证 `Auto`/`Win32`/`Null`（`Wayland`/`X11` 为预留枚举，`IsBackendSupported` 返回 `false`，`Create` 返回 `BackendUnavailable`）。初始化顺序固定为：**校验 `backend` → `glfwSetErrorCallback` → `glfwInitHint(GLFW_PLATFORM, ...)` → `glfwInitAllocator` → `glfwInit`**；任一步失败按逆序执行 `glfwInitAllocator(nullptr)`、`glfwSetErrorCallback(nullptr)` 并释放 CAS 守卫。`~PlatformSystem()` **先于 `glfwTerminate()` 之前**执行 `MJQ_ASSERT(activeWindowCount == 0U)`，再 `glfwTerminate()`，最后置空回调/分配器并释放 CAS 守卫；非拥有 `logger`/`allocator` 须覆盖 `glfwTerminate()` 全程。因 GLFW 文档规定 `GLFWallocatefun` 必须支持从调用 GLFW 函数的任意线程安全调用，非空 `allocator` 须为线程安全通用变长分配器（如 `Core::SystemAllocator`，禁传 `Linear`/`Pool`）；桥接层前置 16 字节对齐头保存总字节数（含溢出检查与 `realloc` 失败保留原块语义）并严格按 `(raw, totalBytes, 16)` 成对释放。

```cpp
inline constexpr std::int32_t kWindowPosDefault = static_cast<std::int32_t>(0x80000000U);
struct WindowDesc
{
    const char* title = "MJQEngine"; std::uint32_t width = 1280U; std::uint32_t height = 720U;
    std::int32_t posX = kWindowPosDefault; std::int32_t posY = kWindowPosDefault;
    bool resizable = true; bool decorated = true; bool visible = true; bool maximized = false; bool focused = true;
};

class MJQ_ENGINE_API Window // 仅含 Impl* m_impl; 禁拷贝, 可 noexcept 移动 (glfwSetWindowUserPointer 绑定稳定 Impl*)
{
public:
    static Core::Result<Window> Create(PlatformSystem& system, const WindowDesc& desc = {}) noexcept;
    Window() noexcept = default; ~Window() noexcept;
    Window(const Window&) = delete; Window& operator=(const Window&) = delete;
    Window(Window&& other) noexcept; Window& operator=(Window&& other) noexcept;
    bool IsValid() const noexcept; Core::NativeWindowHandle GetNativeHandle() const noexcept;
    Core::Math::UInt2 GetWindowSize() const noexcept; Core::Math::UInt2 GetFramebufferSize() const noexcept;
    Core::Math::Vec2 GetContentScale() const noexcept; bool IsMinimized() const noexcept;
    bool ConsumeFramebufferResize(Core::Math::UInt2& outSize) noexcept;
    bool ShouldClose() const noexcept; void RequestClose() noexcept;
    Core::Result<void> SetTitle(std::string_view title) noexcept; void SetSize(std::uint32_t width, std::uint32_t height) noexcept;
    void Show() noexcept; void Hide() noexcept; void SetCursorMode(CursorMode mode) noexcept;
    const InputState& GetInput() const noexcept; InputState& GetInput() noexcept;
};
```
- **Win32 句柄与下游 `RHI` 契约**：`WindowDesc::title` 为同步调用期有效的 `\0` 结尾 UTF-8 字符串指针（`nullptr` 视为空串 `""`，非法 UTF-8 返回 `InvalidUtf8Path`），`Window::Create` 返回前完成设置/拷贝而不保留外部指针；全模块所有结构体/类成员与 `MJQ_ENGINE_API` 返回类型均**零 `std::string_view` / `std::span`**（仅作同步调用期函数参数）。强制 `GLFW_NO_API`。Win32 下填充 `system = Win32`、`window = hwnd`、**`display = reinterpret_cast<void*>(GetWindowLongPtrW(hwnd, GWLP_HINSTANCE))`**（直接取创建 `HWND` 的真实模块句柄，确保 `MJQ_BUILD_SHARED=ON` 时与 `MJQEngine.dll` 一致；**严禁**写死 `GetModuleHandleW(nullptr)`）、`extra = 0`；`Null` 后端返回默认无效句柄。`NativeWindowHandle` 与 `GetInput()` 引用在所属 `Window` 析构前有效（跨 `Window` 移动保持有效）；`GLFW_NO_API` 不设置 Win32 像素格式，`RHI` OpenGL 后端须在同一 `Window` 存活期内独占调用一次 `SetPixelFormat` 且须先于 `Window` 销毁表面/上下文；最小化或 `GetFramebufferSize() == {0, 0}` 时由 `RHI::SwapChain` 跳过重建。`PollEvents()` **每帧仅调用一次**（先遍历活动窗口列表重置单帧 `framebufferResized` 并调 `input.BeginFrame()`，再调 `glfwPollEvents()`）。

### 5.3 冻结键鼠枚举与输入状态机（`InputTypes.h`、`InputState.h`）

- `enum class CursorMode : std::uint8_t { Normal = 0, Hidden = 1, Locked = 2 }`（`Locked` 在支持时自动开启 `GLFW_RAW_MOUSE_MOTION`）。
- `enum class MouseButton : std::uint8_t { Left = 0, Right = 1, Middle = 2, Button4 = 3, Button5 = 4, Button6 = 5, Button7 = 6, Button8 = 7, Count = 8 }`（一一对应 `GLFW_MOUSE_BUTTON_1..8`）。
- `enum class KeyModifiers : std::uint8_t { Empty = 0, Shift = 1<<0, Control = 1<<1, Alt = 1<<2, Super = 1<<3, CapsLock = 1<<4, NumLock = 1<<5 }`（挂载 `MJQ_ENABLE_BITMASK_OPERATORS`）。
- **冻结 `KeyCode : std::uint16_t` 全表（`Count = 121`，括号内为 GLFW `GLFW_KEY_*` 值）**：
  - `Unknown = 0` (`-1`)；`A..Z = 1..26` (`65..90`)；`Digit0..Digit9 = 27..36` (`48..57`)；
  - 标点/国际：`Space = 37` (`32`)、`Apostrophe = 38` (`39`)、`Comma = 39` (`44`)、`Minus = 40` (`45`)、`Period = 41` (`46`)、`Slash = 42` (`47`)、`Semicolon = 43` (`59`)、`Equal = 44` (`61`)、`LeftBracket = 45` (`91`)、`Backslash = 46` (`92`)、`RightBracket = 47` (`93`)、`GraveAccent = 48` (`96`)、`World1 = 49` (`161`)、`World2 = 50` (`162`)；
  - 编辑/导航：`Escape = 51` (`256`)、`Enter = 52` (`257`)、`Tab = 53` (`258`)、`Backspace = 54` (`259`)、`Insert = 55` (`260`)、`DeleteKey = 56` (`261`，避 `Delete` 宏)、`Right = 57` (`262`)、`Left = 58` (`263`)、`Down = 59` (`264`)、`Up = 60` (`265`)、`PageUp = 61` (`266`)、`PageDown = 62` (`267`)、`Home = 63` (`268`)、`End = 64` (`269`)、`CapsLock = 65` (`280`)、`ScrollLock = 66` (`281`)、`NumLock = 67` (`282`)、`PrintScreen = 68` (`283`)、`Pause = 69` (`284`)；
  - 功能键：`F1..F25 = 70..94` (`290..314`)；
  - 小键盘：`Keypad0..Keypad9 = 95..104` (`320..329`)、`KeypadDecimal = 105` (`330`)、`KeypadDivide = 106` (`331`)、`KeypadMultiply = 107` (`332`)、`KeypadSubtract = 108` (`333`)、`KeypadAdd = 109` (`334`)、`KeypadEnter = 110` (`335`)、`KeypadEqual = 111` (`336`)；
  - 修饰/菜单：`LeftShift = 112` (`340`)、`LeftControl = 113` (`341`)、`LeftAlt = 114` (`342`)、`LeftSuper = 115` (`343`)、`RightShift = 116` (`344`)、`RightControl = 117` (`345`)、`RightAlt = 118` (`346`)、`RightSuper = 119` (`347`)、`Menu = 120` (`348`)。
- **`class MJQ_ENGINE_API InputState`**（所有公共方法 `MJQ_ENGINE_API noexcept` 导出；定长 POD 成员零 `C4251`：`kKeySlotCount = 128`、`kMouseButtonSlotCount = 8`，每槽 3 比特 `Down`/`PressedThisFrame`/`ReleasedThisFrame`）：`BeginFrame()`、`ResetAll()`、`OnKeyAction(KeyCode, bool isPressed, bool isRepeat, KeyModifiers)`、`OnMouseButtonAction(MouseButton, bool isPressed, KeyModifiers)`、`OnCursorMoved(double x, double y)`、`OnScroll(double xOffset, double yOffset)`、`OnFocusLost()`、`ResetCursorDeltaAnchor()`；查询：`IsKeyDown`/`WasKeyPressed`/`WasKeyReleased`、`IsMouseButtonDown`/`WasMouseButtonPressed`/`WasMouseButtonReleased`、`GetModifiers()`、`GetMousePosition()`、`GetMouseDelta()`、`GetScrollDelta()`。**边界收敛与越界防护**：传入 `KeyCode::Unknown`（`0`）、`key >= KeyCode::Count`（`121`）或 `button >= MouseButton::Count`（`8`）时，注入接口对槽位为空操作（不越界写），查询接口恒返回 `false`；`GLFW_REPEAT` 不置 `PressedThisFrame`；同帧 `Press → Release → Press` 收敛为 `Down=true, PressedThisFrame=true, ReleasedThisFrame=true`；失焦触发 `OnFocusLost()`（对所有 `Down` 键鼠置 `ReleasedThisFrame` 并清零 `Down` 与 `KeyModifiers`，重置锚点），**重新获焦亦调用 `ResetCursorDeltaAnchor()`** 防止切回 `Locked` 窗口首帧跳变；`OnCursorMoved` 同帧多次回调使用 `+=` 累加。

### 5.4 时间与文件系统精确 ABI（`Time.h`、`FileSystem.h`）

- **`class MJQ_ENGINE_API Clock`**：`GetTicks()`、`GetFrequency()`、`GetMonotonicNanoseconds()`、`GetMonotonicSeconds()`（所有公共静态方法均 `MJQ_ENGINE_API noexcept` 导出，不依赖 `glfwInit()`；`freq > 0` 校验，纳秒换算在 `freq <= 10'000'000'000ULL` 时走商余拆分，更高频率使用 MSVC `_umul128`/`_udiv128` 或 128 位中间量，彻底防溢出）。
- **`class MJQ_ENGINE_API FrameTimer`**（所有公共方法 `MJQ_ENGINE_API noexcept` 导出；纯 POD 成员零 `C4251`）：`kDefaultMaxDeltaSeconds = 0.25`；方法：`Reset()`、`ResetWithTimestampNs(uint64_t)`、`Tick()`、`TickWithTimestampNs(uint64_t)`、`GetDeltaSeconds()`（`float`）、`GetDeltaSecondsDouble()`、`GetUnclampedDeltaSeconds()`、`GetElapsedSeconds()`、`GetFrameCount()`、`GetMaxDeltaSeconds()`、`SetMaxDeltaSeconds(double)`。
- **`FileSystem` 分配器契约**：实查 `Core::SystemAllocator` 零数据成员且线程安全。`.cpp` 内提供进程级**无状态**默认 `Core::SystemAllocator` 实例；所有分配型 API 接受 `Core::Allocator* allocator = nullptr`（传入 `nullptr` 时绑定该默认实例；非空时 `*allocator` 须晚于返回缓冲销毁）。
- **`ByteBuffer` / `Utf8String`**（`MJQ_ENGINE_API`，均含 4 个纯 POD 成员：`m_data`、`m_size`、`m_capacity`、`m_allocator`，对齐 `kAlignment = alignof(std::max_align_t)`；**禁拷贝、可 `noexcept` 移动与析构**，满足 `Core::ResultValue<T>`；非空时 `m_capacity = m_size + 1` 并末尾补 `\0`，空对象 `m_data = nullptr, m_size = 0, m_capacity = 0, m_allocator = nullptr` 且 `AsCString()`/`CStr()`/`Data()` 均返回静态字面量 `""`；`m_size` 不含末尾 `\0`；`0` 字节空文件返回空缓冲且零堆分配；`Utf8String` 另提供 `Clone(Core::Allocator* = nullptr)`）。
- **`FileStat`**：`bool exists`、`bool isDirectory`、`std::uint64_t sizeBytes`、`std::uint64_t modifiedTimeNs`（UNIX 纪元纳秒，失败填 `0`）。
- **`namespace MJQ::Platform::FileSystem` 全部函数**（`std::string_view`/`std::span` 仅作同步入参，零作返回值；均 `MJQ_ENGINE_API noexcept`）：
  - 查询：`QueryFileStat(path)` → `Result<FileStat>`；`Exists`/`IsFile`/`IsDirectory(path)` → `bool`（非法 UTF-8、`NotFound`、`AccessDenied` 等任何失败均返回 `false`，需要精确错误码时调用 `QueryFileStat`）；
  - 读写删与建目录：`ReadFileBytes(path, allocator=nullptr)` → `Result<ByteBuffer>`；`ReadFileText(path, allocator=nullptr)` → `Result<Utf8String>`（校验 UTF-8 并剥离可选开头 3 字节 BOM）；`WriteFileBytes(path, std::span<const std::byte>)` → `Result<void>`；`WriteFileText(path, std::string_view)` → `Result<void>`（`WriteFile*` 不隐式建父目录）；`CreateDirectories(path)` → `Result<void>`（幂等）；`RemoveFile(path)` → `Result<void>`；
  - 路径与环境：`NormalizePath(path, allocator=nullptr)` → `Result<Utf8String>`；`JoinPath(lhs, rhs, allocator=nullptr)` → `Result<Utf8String>`；`GetParentPath(path, allocator=nullptr)` / `GetFilename(path, allocator=nullptr)` / `GetExtension(path, allocator=nullptr)` → `Result<Utf8String>`；`IsAbsolutePath(path)` → `bool`；`GetCurrentWorkingDirectory(allocator=nullptr)` / `GetExecutableDirectory(allocator=nullptr)` → `Result<Utf8String>`。
- **Win32 长路径策略**：UTF-16 长度 `< 248` 走 `wchar_t[260]` 栈快路径；`>= 248`（且未带 `\\?\`/`\\.\`）经 `GetFullPathNameW` 与 `std::nothrow` 堆缓冲规范化并自动冠以 `\\?\` 或 `\\?\UNC\` 前缀，原生支持超 `MAX_PATH` 资产路径。

### 5.5 可执行 CMake 双模式聚合、安装导出与线程安全契约

1. **`CMake/Dependencies.cmake`**：在 `if(NOT TARGET glfw)` + `block(SCOPE_FOR VARIABLES)` 内强制 `CACHE ... FORCE`：`GLFW_LIBRARY_TYPE="OBJECT"`、`GLFW_BUILD_DOCS=OFF`、`GLFW_BUILD_TESTS=OFF`、`GLFW_BUILD_EXAMPLES=OFF`、`GLFW_INSTALL=OFF`、`USE_MSVC_RUNTIME_LIBRARY_DLL=ON`，局部 `BUILD_SHARED_LIBS=OFF`、`CMAKE_COMPILE_WARNING_AS_ERROR=OFF`，`add_subdirectory(... SYSTEM)`。
2. **`Source/CMakeLists.txt`**：
   - **动态模式（`MJQ_BUILD_SHARED=ON`）**：`MJQPlatform` 为 `OBJECT`（`PIC`、`hidden`、`MJQ_ENGINE_EXPORTS`、`PUBLIC MJQCore`、`PUBLIC Platform/Include`、`SYSTEM PRIVATE "$<TARGET_PROPERTY:glfw,INTERFACE_INCLUDE_DIRECTORIES>"`、`PRIVATE MJQBuildOptions`/`MJQPlatformOptions`）；`MJQEngine`（`SHARED`）**保留现有 `MJQCore` 对象合入及 `Core/Include`、`GeneratedInclude` 的 `PUBLIC` include**，并**追加**合入 `$<TARGET_OBJECTS:MJQPlatform>` 与 `$<TARGET_OBJECTS:glfw>`，`PUBLIC` 追加暴露 `Platform/Include`，`PRIVATE` 追加链接 `Threads::Threads` 及 Windows `user32;gdi32;shell32`。定义 `MJQ::Platform` 别名。
   - **静态模式（`MJQ_BUILD_SHARED=OFF`）**：`MJQPlatform` 为 `STATIC`（`EXPORT_NAME Platform`，含 `$<TARGET_OBJECTS:glfw>`，`PUBLIC MJQCore`、`PUBLIC Platform/Include`、`SYSTEM PRIVATE "$<TARGET_PROPERTY:glfw,INTERFACE_INCLUDE_DIRECTORIES>"`、`PRIVATE MJQBuildOptions`/`MJQPlatformOptions`/`Threads::Threads`/`user32;gdi32;shell32`）；`MJQEngine`（`INTERFACE`）链接 `MJQCore MJQPlatform`。定义 `MJQ::Platform` 别名。
3. **`CMake/PackageConfig.cmake` & `MJQEngineConfig.cmake.in`**：安装 `Source/Platform/Include/`；静态模式 `_mjq_export_targets` 设 `MJQEngine MJQCore MJQPlatform`；`MJQEngineConfig.cmake.in` 新增 `include(CMakeFindDependencyMacro)` + `find_dependency(Threads)`。
4. **回退路径**：若 `OBJECT` 受限则回退 `GLFW_LIBRARY_TYPE=STATIC`，静态模式下 `glfw` 仅作 `MJQPlatform` 的 `$<LINK_ONLY:...>` 内部导出依赖，严禁安装 `GLFW/` 头文件或 `glfw3Config.cmake`，消费者仍仅用 `find_package(MJQEngine REQUIRED)` + `MJQ::Engine`。
5. **线程安全**：`PlatformSystem`、`Window`、`InputState` 仅限**主线程**；`Clock`、`FileSystem` 无全局可变状态，可在工作线程并发调用（只读用 `FILE_SHARE_READ`）。

## 6. 实施概要与验证门槛

- **涉及文件**：`ThirdParty/GLFW/**`（双提交留痕 + `Upstream.md`）、`CMake/{Dependencies,PackageConfig,MJQEngineConfig.cmake.in}`、`Source/CMakeLists.txt`、`Source/Platform/{Include/MJQ/Platform/**,Src/**}`、`Tests/CMakeLists.txt`、`Tests/Platform/{TimeTests,FileSystemTests,InputTests,WindowTests}.cpp`、`Tests/ConsumerTest/Main.cpp`、`Docs/Architecture/Modules/Platform.md`、`Docs/Decisions/ADR-0006-PlatformModule.md`、`Docs/Project/{FeatureCapabilities,Glossary}.md`、`AGENTS.md`。
- **测试要求**：
  - `WindowTests`：`Null` 后端测试在所有环境必跑；Windows `Win32` 隐藏 `GLFW_NO_API` 窗口测试在静态与 `windows-msvc-shared` 下均断言 `handle.display == GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)`（无桌面返回 `BackendUnavailable` 时断言该错误码并跳过桌面断言）。
  - `ConsumerTest`：仅 `find_package(MJQEngine REQUIRED)` 实调 `Clock::GetMonotonicNanoseconds()`、`FileSystem::NormalizePath()`、`PlatformSystem::Create({Null})` 与 `Window::Create()`；动态模式用 `dumpbin /EXPORTS` 核验 `MJQEngine[d].dll` **零 `glfw*` 导出符号**。
  - 全量门禁：Static/Shared × Debug/Release/RelWithDebInfo 构建与 `ctest`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check`。

## 7. 交叉评审意见（L 级）

- **第 1 轮评审模型**：Grok 4.7（独立只读审查，中转文件：`Work/Proposals/.CrossReview-PROP-0007.md`）
- **第 1 轮总结论**：**不通过**（R01–R04 必须修改，R05–R09 建议修改，R10–R12 仅供参考；确认 GLFW 3.5.1 一手哈希/体积/预编译包/`GLFW_NO_API` 事实均属实）
- **对第 1 轮意见的处理（全部采纳至 Version 3）**：
  - **R01（必须修改）**：Win32 `NativeWindowHandle.display` 改为 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)`，禁写 `GetModuleHandleW(nullptr)`，双模式单测断言（§5.2、§6）。
  - **R02（必须修改）**：补齐 `CACHE ... FORCE`、双模式 `MJQEngine`/`MJQPlatform` 聚合、`PackageConfig.cmake` 导出 `MJQCore+MJQPlatform` 及安装 `Platform/Include`、`find_dependency(Threads)` 与 `ConsumerTest` 强门槛（§5.5、§6）。
  - **R03（必须修改）**：冻结无状态默认 `Core::SystemAllocator`、`allocator == nullptr` 绑定契约、`ByteBuffer`/`Utf8String` 4 成员 ABI（`m_capacity = m_size + 1`、禁拷贝可移动、空文件零分配）（§5.4）。
  - **R04（必须修改）**：补齐全部公共签名、`WindowDesc`/`PlatformConfig` 字段、完整 121 项冻结 `KeyCode` 枚举与 GLFW 映射、特殊成员、句柄寿命及统一错误码映射表（§5.1–§5.4）。
  - **R05–R09（建议修改）**：CAS 守卫与严格初始化/`glfwTerminate` 前断言顺序（R05）；`Press→Release→Press` 收敛、重获焦锚点重置、`PollEvents` 单次约束及无桌面跳过策略（R06）；Win32 `\\?\` / `\\?\UNC\` 长路径策略（R07）；对 `RHI` 的 `SetPixelFormat` 与 `(0,0)` 帧缓冲契约（R08）；静态回退 `LINK_ONLY` 隔离与 `dumpbin /EXPORTS` 零 `glfw*` 校验（R09）。
  - **R10–R12（仅供参考）**：修正 `GLFWallocatefun` 官方线程安全条文（R10）；补大频率 128 位防溢出说明（R11）；明确 `Wayland`/`X11` 1.0 预留语义（R12）。
- **第 2 轮复审（Grok 4.7）**：**不通过** — 确认第 1 轮 **R01–R12 全部已关闭**（含独立对照 `glfw3.h` 复核 121 项 `KeyCode` 与 `MouseButton` 一一对应）；本轮新增 1 项必须修改（**R13**：`WindowDesc::title` 误用 `std::string_view` 成员违反 `ADR-0004`）、2 项建议修改（**R14**：§5.5 明确动态模式保留 `MJQCore` 与静态 `SYSTEM PRIVATE` GLFW include；**R15**：`InputState`/`FrameTimer` 明确 `MJQ_ENGINE_API` 导出与越界/`Unknown` 防护）与 1 项仅供参考（**R16**：`Exists`/`IsFile`/`IsDirectory` 失败返 `false`）。
- **对第 2 轮意见的处理（全部采纳至 Version 4）**：
  - **R13（必须修改）**：`WindowDesc::title` 改为 `const char* title = "MJQEngine"`（同步调用期有效，不留外部指针）；并自查将 `GetParentPath`/`GetFilename`/`GetExtension` 同步改为返回 `Result<Utf8String>`，确保全模块成员与导出返回值零 `std::string_view` / `std::span`。
  - **R14（建议修改）**：§5.5 明确动态模式保留现有 `MJQCore` 对象与 `Core/Include`/`GeneratedInclude`，静态模式 `MJQPlatform` 显式 `SYSTEM PRIVATE` 引入 GLFW 头路径。
  - **R15（建议修改）**：`InputState` 与 `FrameTimer` 类整体标注 `MJQ_ENGINE_API`，越界与 `Unknown` 键鼠注入为空操作、查询恒返 `false`。
  - **R16（仅供参考）**：§5.4 明确 `Exists`/`IsFile`/`IsDirectory` 失败均返回 `false`，需要精确错误码走 `QueryFileStat`。
- **第 3 轮终审核销（Grok 4.7）**：**修改后通过** — 确认第 2 轮 **R13–R16 全部关闭**、第 1 轮 **R01–R04 保持关闭**，当轮零新增“必须修改”项；附带 2 条非阻断细节建议（**R17**：`Clock` 显式标注 `MJQ_ENGINE_API` 导出；**R18**：同步第三方评估附件 §6.2 动态模式聚合表述与主方案 §5.5 一致），**已于 Version 5 全数采纳落实**。临时中转文件 `.CrossReview-PROP-0007.md` 已按 `AI/Workflow.md` 第 8 节删除。

## 8. 审批结论（负责人）

- **结论**：批准（2026-12-21，通过关卡 2）
- **意见**：批准方案（采用推荐组合 A1 + B1 + C1 + D1），生成 `ADR-0006` 和实施规划文件。
- **授权**：授权转写 `Docs/Decisions/ADR-0006-PlatformModule.md`（同步更新 `AGENTS.md` 索引与当前任务进度）并生成 `Work/Tasks/PlatformModule/` 规划文件；待关卡 3 确认实施计划与修改范围后授予阶段 3 L2 开发权限。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-21 | 初版 | 根据 `REQ-0007` v2 起草 `Platform` 方案与 GLFW 评估 |
| 2 | 2026-12-21 | 补充 GLFW `3.5.1` 一手实核数据与 `deps/wayland/`，区分 `Fact/Inference/Recommendation`，细化边界与回退 | 对齐新工作流准备送外部交叉评审 |
| 3 | 2026-12-21 | 完整吸收 Grok 4.7 第 1 轮交叉评审 R01–R12：改用 `GWLP_HINSTANCE`、补齐双模式 CMake 与 `CACHE FORCE`、冻结 `FileSystem` 分配契约与全部公共 API/121 项 `KeyCode`/错误码映射、补充长路径与 `RHI` 前置契约及 `dumpbin` 校验 | 关闭第 1 轮全部必须修改与建议修改项，提交第 2 轮复审 |
| 4 | 2026-12-21 | 吸收 Grok 4.7 第 2 轮复审 R13–R16：`WindowDesc::title` 改 `const char*` 且 `GetParentPath`/`GetFilename`/`GetExtension` 改返 `Result<Utf8String>`、修正 §2 节号引用、明确动态模式保留 `MJQCore` 与静态 `SYSTEM PRIVATE` GLFW 头路径、冻结 `InputState`/`FrameTimer` `MJQ_ENGINE_API` 与越界行为、补充 `bool` 谓词失败语义 | 关闭第 2 轮全部意见，提交第 3 轮快速终审 |
| 5 | 2026-12-21 | 吸收 Grok 4.7 第 3 轮终审（结论：修改后通过）细节建议 R17–R18：`Clock` 显式标注 `MJQ_ENGINE_API` 导出并同步第三方评估附件 CMake 表述 | 完成三轮外部交叉评审闭环，正式提交关卡 2（设计关卡）审批 |

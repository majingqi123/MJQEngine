---
ID: ADR-0006
Title: Platform 模块设计与 GLFW 隔离接入
Summary: 确定引入 GLFW 3.5.1（精简源码 OBJECT 归并）、显式 PlatformSystem 与 GLFW_NO_API Window（GWLP_HINSTANCE 句柄）、121 项冻结 KeyCode 帧级 InputState、独立单调 Clock/FrameTimer 及 Win32 长路径无异常 UTF-8 FileSystem ABI
ReadWhen: 设计或实现 Platform 模块、升级 GLFW、以及上层模块（RHI/Resource/Runtime/应用层）对接窗口句柄、输入、时间或文件系统时
Status: Approved
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-21
Related: PROP-0007, REQ-0007, ADR-0001, ADR-0002, ADR-0004, ADR-0005, ../../Work/Proposals/PROP-0007-ThirdParty-GLFW.md
Supersedes:
SupersededBy:
---

# ADR-0006 Platform 模块设计与 GLFW 隔离接入

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 已完成阶段 2 首个运行时模块 `Core`（Layer 0，`ADR-0005`），现进入第二个模块 `Platform`（Layer 1）的设计与实现，为后续 `RHI`（消费 `Core::NativeWindowHandle` 创建交换链表面）、`Resource`（读取 UTF-8 路径资产）与 `Runtime`/应用层（消费窗口、键鼠输入与帧计时）提供与图形 API 完全解耦的操作系统抽象。

在关卡 1 需求确认（`REQ-0007` v2）中，项目负责人已明确：
- 任务级别为 **L 级**（完整四道关卡 + GLFW 第三方评估 + 外部异源模型交叉评审 + 本 ADR）；
- 阶段 2 专项评估 GLFW 官方预编译包并与精简源码入库客观对比；
- 输入仅聚焦**鼠标 + 键盘**（含 3D 相机漫游所需的锁定捕获与 Raw Motion，不含手柄与 IME）；
- 文件系统同时提供**只读/元数据查询**与**基础覆写、删除及递归建目录**；
- 对象化 `Window` 实例、1.0 聚焦**单主窗口**；
- 认可无界面/CI 环境下的纯逻辑单测 + 无头/隐藏窗口烟雾测试策略。

## 2. 要解决的问题

1. 确定 GLFW `3.5.1` 的隔离接入形态（预编译包 vs 精简源码）与静态/动态双模式 SDK 导出闭环（零 `LNK4098`、零 `glfw*` 导出符号泄漏）。
2. 确定无隐式全局可变单例的平台生命周期、`GLFW_NO_API` 窗口抽象及 Win32 `NativeWindowHandle` 句柄契约。
3. 确定可脱离桌面窗口 100% 确定性单测的键盘/鼠标输入状态机与冻结键值枚举。
4. 确定独立于 GLFW 初始化态的单调时钟/帧计时器，以及严守 `ADR-0002` E1（无异常/RTTI、`noexcept`）与 `ADR-0004` 零 `C4251` ABI 的 UTF-8 文件系统模型。

## 3. 候选方案

详细设计与一手实核证据见 [PROP-0007](../../Work/Proposals/PROP-0007-PlatformModule.md)（Version 5）及附件 [PROP-0007-ThirdParty-GLFW.md](../../Work/Proposals/PROP-0007-ThirdParty-GLFW.md)：

- **决策点 A（GLFW `3.5.1` 接入形态）**：A1 精简源码入库 + `GLFW_LIBRARY_TYPE=OBJECT` 归并编译；A2 官方预编译动态库 `glfw3dll.lib` + `glfw3.dll`（`SHARED IMPORTED`）；A3 官方预编译静态库 `glfw3.lib`（`STATIC IMPORTED`）。
- **决策点 B（平台生命周期与窗口）**：B1 显式 RAII `PlatformSystem` + `Impl*` 导出 `Window` + 运行期 `PlatformBackend`（含 `Null`）；B2 隐式全局静态单例；B3 纯虚 `Window*` 工厂接口。
- **决策点 C（键鼠输入模型）**：C1 帧级双缓冲快照确定性 `InputState`；C2 直接透传 `glfwGetKey` 即时轮询；C3 全量动态输入事件队列。
- **决策点 D（时间与文件系统 ABI）**：D1 独立 QPC/`steady_clock` 时钟 + `FrameTimer` + Win32 宽字符无异常 UTF-8 I/O 与自有零 `C4251` `ByteBuffer`/`Utf8String`；D2 依赖 `glfwGetTime()` + `std::filesystem`/`std::ifstream`；D3 跨 DLL 直接返回 `std::vector<std::byte>`/`std::string`。

## 4. 方案对比

| 决策点 | 对比结论 |
|---|---|
| 决策点 A（A1 vs A2 vs A3） | A1 裁剪后仅 `84` 文件/`1.91 MB`（保留 `deps/wayland/`），冷编译约 `1～2s`，零 `LNK4098`、保持单聚合 `MJQEngine.dll` 与纯静态 SDK、支持 F5 步入源码调试且未来 Linux 无缝扩展；A2 打破单 DLL/纯静态且无 `.pdb`；A3 官方静态库仅 Release `/MD` 且含 `/DEFAULTLIB:MSVCRT`，Debug `/MDd` 必报 `LNK4098`（否决）。 |
| 决策点 B（B1 vs B2 vs B3） | B1 零全局可变单例、零 `C4251`、支持 `Null` 无头测试与自定义分配器；B2 违反 `ADR-0004`；B3 增加虚调用与手工销毁样板。 |
| 决策点 C（C1 vs C2 vs C3） | C1 定长 POD 零堆分配、O(1) 查询、可脱离窗口确定性单测；C2 无边沿检测与轻点锁存；C3 超出 1.0 无 UI/IME 范围。 |
| 决策点 D（D1 vs D2 vs D3） | D1 全 `noexcept`、零 `C4251`、线程安全且支持超 `MAX_PATH` 资产路径；D2 强耦合 `glfwInit()` 且有异常逃逸风险；D3 违反 `ADR-0004` §4.2 动态 ABI 约束。 |

## 5. 决策

- **采用**：**A1 + B1 + C1 + D1** 组合，核心冻结契约如下（完整签名、121 项 `KeyCode` 映射与错误码映射表见 `PROP-0007` v5 §5.1–§5.5）：
  1. **GLFW `3.5.1` 隔离接入与双模式 CMake 契约**：
     - 上游 Tag `3.5.1`（`2026-07-31`，Peeled Commit `d9d6f0f1f967807ffade6598ea9a631ebaf37a56`，`Zlib` License）；裁剪保留 `include/`、`src/`、`CMake/`、`deps/wayland/`、`CMakeLists.txt`、`LICENSE.md`（`84` 个文件、`1,998,826` 字节），严禁任何 `<GLFW/...>` 或 `<windows.h>` 进入 `Source/Platform/Include/`。
     - `CMake/Dependencies.cmake` 在 `if(NOT TARGET glfw)` + `block(SCOPE_FOR VARIABLES)` 内对 `GLFW_LIBRARY_TYPE="OBJECT"`、`GLFW_BUILD_DOCS=OFF`、`GLFW_BUILD_TESTS=OFF`、`GLFW_BUILD_EXAMPLES=OFF`、`GLFW_INSTALL=OFF`、`USE_MSVC_RUNTIME_LIBRARY_DLL=ON` 一律使用 **`CACHE ... FORCE`**，局部设 `BUILD_SHARED_LIBS=OFF` 与 `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` 后 `add_subdirectory(... SYSTEM)`。
     - 动态模式（`MJQ_BUILD_SHARED=ON`）：`MJQPlatform` 为 `OBJECT` 库（`SYSTEM PRIVATE` 引入 GLFW 头路径）；`MJQEngine` 保留现有 `MJQCore` 对象合入及 `Core/Include`、`GeneratedInclude` 的 `PUBLIC` include，追加合入 `$<TARGET_OBJECTS:MJQPlatform>` 与 `$<TARGET_OBJECTS:glfw>`、追加 `PUBLIC Platform/Include`、追加 `PRIVATE Threads::Threads` 及 Windows `user32;gdi32;shell32`，且 `MJQEngine[d].dll` 导出表须核验**零 `glfw*` 导出符号**。
     - 静态模式（`MJQ_BUILD_SHARED=OFF`）：`MJQPlatform` 为 `STATIC` 库（合入 `$<TARGET_OBJECTS:glfw>`，`SYSTEM PRIVATE` 引入 GLFW 头路径，链接 `Threads::Threads` 及 Windows `user32;gdi32;shell32`）；`MJQEngine` 链接 `MJQCore MJQPlatform`；`PackageConfig.cmake` 安装 `Source/Platform/Include/` 并导出 `MJQEngine + MJQCore + MJQPlatform`；`MJQEngineConfig.cmake.in` 调用 `find_dependency(Threads)`。
     - 静态回退路径：若 `OBJECT` 在实测中受限，则在不改动任何 C++ API/ABI 的前提下回退 `GLFW_LIBRARY_TYPE=STATIC`，静态模式下 `glfw` 仅作 `MJQPlatform` 的 `$<LINK_ONLY:...>` 内部导出依赖，禁装 GLFW 头文件或 `glfw3Config.cmake`。
  2. **错误码（`PlatformError.h`）**：`PlatformError : std::uint32_t`（`256..263`：`BackendUnavailable`、`WindowCreationFailed`、`InvalidUtf8Path`、`AccessDenied`、`IsDirectory`、`NotADirectory`、`FileTooLarge`、`DirectoryCreationFailed`）严格复用 `Core::ErrorCode::PlatformBase = 256`，**零修改 `Source/Core/`**。
  3. **平台生命周期与 `GLFW_NO_API` 窗口（`PlatformSystem.h`、`Window.h`）**：
     - `PlatformSystem` 以 `std::atomic<bool>` `compare_exchange_strong` 守卫并发单实例；1.0 Windows 保证 `Auto`/`Win32`/`Null`（`Wayland`/`X11` 预留并返回 `BackendUnavailable`）。
     - 固定初始化顺序：`backend` 校验 → `glfwSetErrorCallback` → `glfwInitHint(GLFW_PLATFORM, ...)` → `glfwInitAllocator` → `glfwInit`（失败逆序重置并释放 CAS）；`~PlatformSystem()` 在 `glfwTerminate()` **之前**断言活动窗口数为 `0`。
     - 非空 `allocator` 须支持从调用 GLFW 函数的任意线程安全调用（如 `Core::SystemAllocator`，禁传 `Linear`/`Pool`），桥接层前置 16 字节对齐头保存总字节数（含溢出检查与 `realloc` 失败保留原块语义）并成对释放；`logger`/`allocator` 须覆盖 `glfwTerminate()` 全程。
     - `WindowDesc::title` 使用 `const char*`（同步调用期有效，`nullptr` 视为空串）；全模块所有结构体/类成员与 `MJQ_ENGINE_API` 导出返回类型均**零 `std::string_view` / `std::span`**。
     - 强制 `GLFW_NO_API`；Win32 `NativeWindowHandle.display` 必须取 **`reinterpret_cast<void*>(GetWindowLongPtrW(hwnd, GWLP_HINSTANCE))`**（严禁 `GetModuleHandleW(nullptr)`，确保动态 DLL 下与窗口所属模块一致）；`Null` 后端返回无效句柄。`RHI` OpenGL 后端独占单次 `SetPixelFormat` 且须先于 `Window` 销毁表面/上下文，帧缓冲 `(0, 0)` 或最小化时跳过交换链重建。`PollEvents()` 每帧仅调用一次。
  4. **键鼠枚举与输入状态机（`InputTypes.h`、`InputState.h`）**：
     - 冻结 `KeyCode : std::uint16_t`（`0..120`, `Count = 121`，使用 `Unknown`/`DeleteKey` 规避宏冲突）、`MouseButton`（`0..7`, `Count = 8`）、`KeyModifiers`、`CursorMode`（`Locked` 在支持时开启 `GLFW_RAW_MOUSE_MOTION`）。
     - `class MJQ_ENGINE_API InputState` 定长 POD（`128`/`8` 槽，3 比特 `Down`/`PressedThisFrame`/`ReleasedThisFrame`）；`Unknown` 或越界键鼠注入为空操作、查询恒返 `false`；过滤 `GLFW_REPEAT`，同帧多边沿收敛保留，失焦清零并置释放边沿，失焦/重获焦/切换 `Locked` 均重置光标锚点。
  5. **独立单调时间与零异常 UTF-8 文件系统（`Time.h`、`FileSystem.h`）**：
     - `class MJQ_ENGINE_API Clock` 独立于 `glfwInit()`（商余拆分 + `freq > 10'000'000'000ULL` 走 128 位中间量防溢出）；`class MJQ_ENGINE_API FrameTimer` 默认 `0.25s` 钳制。
     - `FileSystem` 使用进程级无状态默认 `Core::SystemAllocator`（`allocator == nullptr` 时绑定），`ByteBuffer`/`Utf8String` 4 成员 ABI（`m_capacity = m_size + 1`、禁拷贝、可 `noexcept` 移动、空文件零分配）；`ReadFileText` 校验 UTF-8 并剥离可选 3 字节 BOM；`WriteFile*` 不隐式建父目录；`Exists`/`IsFile`/`IsDirectory` 失败返 `false`；Win32 `>= 248` UTF-16 码元经 `GetFullPathNameW` 自动加 `\\?\` / `\\?\UNC\` 长路径前缀。
- **理由**：在满足离线归档与零 `LNK4098` 的前提下，完全兼容 `ADR-0001`/`ADR-0002`/`ADR-0004`/`ADR-0005` 全部硬性约束，并为阶段 2 后续 `RHI`/`Resource`/`Runtime` 冻结稳定、可确定性测试的 Layer 1 ABI。

## 6. 后果

- **带来的约束**：`Source/Platform/` 实现须严格遵守上述头文件布局、错误码、枚举与 CMake 契约；下游 `RHI`（`GWLP_HINSTANCE`、单次 `SetPixelFormat`、`(0, 0)` 跳过重建）、`Resource`（无全局状态并发读取 `FileSystem`）与 `Runtime`（每帧单次 `PollEvents()`、逆序销毁）须按本 ADR 对接。
- **风险**：
  1. `GLFW_LIBRARY_TYPE=OBJECT` 在静态/动态安装导出下的行为须在阶段 3 任务 1 通过 `cmake --install`、`ConsumerTest` 与 `dumpbin /EXPORTS` 实测闭环；
  2. 1.0 仅在 Windows 验证（`Wayland`/`X11` 仅作枚举预留）。
- **以后可能需要重新评估的条件**：
  1. 若 `OBJECT` 导出受限触发静态回退，则按第 5.1 节回退路径执行；
  2. 若未来 1.0 之后需要接入 Linux（Wayland/X11）、游戏手柄或 IME 文本输入流时，通过新需求与新 ADR 扩展。

## 7. 交叉评审意见摘要

- **评审模型**：Grok 4.7（三轮独立只读交叉评审，最终结论：**修改后通过**）。
- **关键意见及采纳结果（R01–R18 全部采纳关闭）**：
  - 第 1 轮（R01–R12）：改用 `GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)`（R01）；补齐 `CACHE ... FORCE`、双模式聚合、导出 `MJQCore+MJQPlatform` 与 `find_dependency(Threads)`（R02）；冻结 `FileSystem` 无状态默认 `SystemAllocator` 与四成员 ABI（R03）；冻结全部签名、121 项 `KeyCode` 映射与错误码表（R04）；补 CAS 与 `glfwTerminate` 前断言顺序（R05）、同帧状态收敛与重获焦锚点（R06）、Win32 长路径前缀（R07）、`RHI` `SetPixelFormat` 契约（R08）、`LINK_ONLY` 回退与 `dumpbin /EXPORTS` 校验（R09）、官方线程安全条文（R10）、大频率 128 位防溢出（R11）及 Linux 后端预留语义（R12）。
  - 第 2 轮（R13–R16）：`WindowDesc::title` 改 `const char*` 且 `GetParentPath`/`GetFilename`/`GetExtension` 改返 `Result<Utf8String>`（R13）；明确动态模式保留 `MJQCore` 与静态 `SYSTEM PRIVATE` GLFW 头路径（R14）；`InputState`/`FrameTimer` 明确 `MJQ_ENGINE_API` 与越界/`Unknown` 防护（R15）；明确 `bool` 谓词失败返 `false`（R16）。
  - 第 3 轮（R17–R18）：`Clock` 显式标注 `MJQ_ENGINE_API`（R17）；同步第三方评估附件动态聚合表述与主方案一致（R18）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-21
- **取代的 ADR**：无

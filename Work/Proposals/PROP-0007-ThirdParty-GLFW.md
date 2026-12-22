---
Title: GLFW 第三方库评估
Summary: 基于官方一手实核数据评估引入 GLFW 3.5.1 作为 MJQEngine Layer 1 Platform 后端的可行性、许可证、替代品对比及预编译包与精简源码 OBJECT 归并接入对比
ReadWhen: 审批 PROP-0007 引入 GLFW 时；后续升级或替换窗口与输入后端库时
Status: Final
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-21
Related: REQ-0007, PROP-0007, ADR-0001, ADR-0004, ../../Docs/Standards/ThirdPartyPolicy.md
---

# GLFW 第三方库评估

> 本评估作为 [PROP-0007](PROP-0007-PlatformModule.md) 的附件，随方案一起审批；存放于 `Work/Proposals/PROP-0007-ThirdParty-GLFW.md`，接入要求详见 `Docs/Standards/ThirdPartyPolicy.md`。

## 1. 用途

为 MJQEngine Layer 1 `Platform` 模块提供跨平台的纯 OS 窗口管理（强制 `GLFW_NO_API`，不创建 OpenGL 上下文）、原生窗口句柄提取（`glfwGetWin32Window` 导出至 `Core::NativeWindowHandle`）、键盘/鼠标/滚轮输入与原始鼠标位移捕获（`GLFW_RAW_MOUSE_MOTION`），以及运行期平台后端选择（含用于无头自动化测试的 `GLFW_PLATFORM_NULL` 后端）。

**为什么不自研**：虽然 MJQEngine 1.0 以 Windows 为首个平台，但直接在 Win32 上自研窗口与输入层需要长期维护高 DPI 缩放（`WM_DPICHANGED`）、标题栏拖拽模态消息循环、鼠标锁定与 Raw Input（`WM_INPUT`）重入边界、国际键盘物理扫描码映射、Alt+Tab 失焦按键粘连防护，以及未来扩展 Linux（Wayland / X11）时的整套后端重写。同时 `ProjectOverview.md` 第 6 节已明确窗口与输入方向采用 **GLFW**，自研原生层违背“鼓励使用成熟开源库、不重复造轮子”的原则。

## 2. 基本信息

以下版本、Tag、Commit SHA、归档大小与 SHA-256 均为 2026-12-21 通过 `git ls-remote` 与下载官方归档实核的**事实（Fact）**：

| 项目 | 内容 |
|---|---|
| 名称与仓库地址 | GLFW（`https://github.com/glfw/glfw`，官网 `https://www.glfw.org/`） |
| 建议版本（官方实核 Tag / Commit SHA / 归档 SHA-256） | Tag **`3.5.1`**（发布于 `2026-07-31`；Tag 对象 SHA `70a9bb3881fe80fd483236e2b203cb451c6ecf40`；Peeled Commit SHA **`d9d6f0f1f967807ffade6598ea9a631ebaf37a56`**）。<br>- 官方 Release 源码包 `glfw-3.5.1.zip`：`1,620,474` 字节（约 `1.55 MB`），SHA-256：`EA79BC5FEFFC254C87291980C2D0BCE9ACEBB68C4983B79F961DCD2CB8A611A0`<br>- 官方 GitHub Tag 源码包 `3.5.1.zip`：`1,023,262` 字节（约 `0.98 MB`），SHA-256：`E9A80355E8A0C59B15AE8576C2C3AEAE792C2B1082EC426DC93BDE70D5017FDA`<br>- 对照评估的官方 Win64 预编译包 `glfw-3.5.1.bin.WIN64.zip`：`2,968,293` 字节（约 `2.83 MB`），SHA-256：`34C6766043E09AD9C6E88B5636A5F34D1F2857AAE828768C5BF2016DC8821A93` |
| 许可证 | `Zlib` License（OSI 批准的宽松开源许可证，见上游 `LICENSE.md`） |
| 语言与标准 | 纯 C99（MSVC 2013+ C99 子集；`src/CMakeLists.txt` 显式设置 `C_STANDARD 99`、`C_EXTENSIONS OFF`、`POSITION_INDEPENDENT_CODE ON`）；纯 C ABI，零 C++ 异常与 RTTI |
| 体积 | **未裁剪完整源码解压**：`353` 个文件、`7,777,650` 字节（约 `7.42 MB`）。<br>**按实查 `CMakeLists.txt` / `src/CMakeLists.txt` 裁剪后**：保留 `include/`、`src/`、`CMake/`、`deps/wayland/`（Linux Wayland 协议生成必需，9 个 `.xml` 文件共 `260,339` 字节）、`CMakeLists.txt`、`LICENSE.md`，共计 **`84` 个文件、`1,998,826` 字节（约 `1.91 MB`）**（低于 `ThirdParty/Catch2` 的 `2.21 MB`，远低于 `ADR-0001` 单库 `15 MB` 门槛）。 |
| 依赖 | **零第三方开源传递依赖**；`src/CMakeLists.txt` 链接 `PRIVATE Threads::Threads`；Windows 下仅依赖操作系统自带系统库（`user32`、`gdi32`、`shell32`；OpenGL/Vulkan DLL 仅在创建对应上下文时动态加载，`GLFW_NO_API` 下完全不加载图形驱动） |
| 维护状况 | 成熟且持续维护（3.4 发布于 `2024-02-23`，3.5.1 发布于 `2026-07-31`；上游因 Git Tag 误操作跳过 `3.5`，直接以 `3.5.1` 作为 3.5 系列首个稳定版） |
| 平台支持 | Windows（Win32）、Linux（Wayland / X11）、macOS（Cocoa）及全平台 `Null` 无头后端 |

> **裁剪与试配置实核说明（Fact）**：
> - 剔除目录/文件：`docs/`、`examples/`、`tests/`、`CONTRIBUTORS.md`、`README.md`，以及仅供示例/测试使用的 `deps/glad/`（`743,747` B）、`deps/nuklear.h`（`990,828` B）、`deps/nuklear_glfw_gl2.h`（`14,081` B）、`deps/stb_image_write.h`（`71,221` B）、`deps/getopt.*`、`deps/tinycthread.*`、`deps/linmath.h`。
> - 保留 **`deps/wayland/`**（`260,339` B）：实查 `src/CMakeLists.txt` 确认 `GLFW_BUILD_WAYLAND=ON` 直接引用 `${GLFW_SOURCE_DIR}/deps/wayland/*.xml` 生成客户端协议代码，保留后可完整支撑未来 Linux 构建。
> - 阶段 3 实际入库时，仍须按 `ThirdPartyPolicy.md` §2.1 先用未裁剪上游 `CMakeLists.txt` 试配置确认，再裁剪复验并写入 `ThirdParty/GLFW/Upstream.md`。

## 3. 许可证检查

- **是否允许以 SDK 形式分发**：**是**。`Zlib` License 允许商业闭源、静态链接、动态链接及作为引擎 SDK 一部分再分发。
- **分发时的义务**：
  - 分发源码形式时必须保留原始版权声明与 `LICENSE.md`（不得歪曲来源，修改版需显著标注改动）；
  - 纯二进制 SDK 分发不强制附加完整许可证文本，但阶段 3 打包时将统一汇总收录至 SDK `ThirdPartyNotices`。
- **是否为 GPL 类许可证**：**否**（完全无传染性）。

## 4. 替代品对比

| 库 | 许可证 | 优点 | 缺点 |
|---|---|---|---|
| **GLFW `3.5.1`**（推荐） | `Zlib` | 极致轻量（裁剪后 `1.91 MB`）、纯 C99 零第三方依赖；原生支持 `GLFW_NO_API`、`glfwInitAllocator`、`GLFW_PLATFORM_NULL` 无头后端、`GLFW_RAW_MOUSE_MOTION` 与 `GLFW_LIBRARY_TYPE=OBJECT`；与 `ProjectOverview.md` §6 一致 | 不提供音频、高级手柄抽象、系统文件弹窗与内置 IME 富文本框架（均不在 1.0 范围内） |
| **SDL3**（`release-3.4.22`） | `Zlib` | 功能覆盖极广（窗口、输入、音频、手柄、剪贴板、文件对话框、跨平台渲染后端），工业级成熟 | 源码与编译体量数倍于 GLFW，包含大量超出 MJQEngine 1.0 范围的多媒体子系统，不符合“轻量纯运行时、按需引入”原则 |
| **自研原生 Win32 / X11 / Wayland** | 项目自有 | 零外部依赖，可极致定制消息循环 | 开发与维护成本极高（DPI、Raw Input、失焦按键、国际化扫描码、跨平台多后端），且违背 `ProjectOverview.md` §6 既定方向 |

## 5. 集成方式专项评估（官方预编译包 vs 精简源码入库）

响应 `REQ-0007` 关卡 1 问题 2，本节基于已下载实核的官方 `glfw-3.5.1.bin.WIN64.zip`、GLFW 官方编译文档（A 级）与 Microsoft Learn `LNK4098` 规范（A 级）进行客观对比。

### 5.1 官方 Windows 预编译包（`glfw-3.5.1.bin.WIN64.zip`）实查构成

压缩包顶层目录包含：`docs/`、`include/`、`lib-mingw-w64/`、`lib-static-ucrt/`、`lib-vc2017/`、`lib-vc2019/`、`lib-vc2022/`、`lib-vc2026/`、`LICENSE.md`、`README.md`。其中 `lib-vc2022/` 仅包含以下 4 个文件（**实测精确字节数，全包均无 Debug `/MDd` 静态库与 `.pdb` 调试符号**）：

| 文件名 | 大小（字节） | 类型 | 编译模式与 CRT | 备注 |
|---|---|---|---|---|
| `glfw3.lib` | `734,518` | 静态库 | **仅 Release**（`/MD`） | 内嵌 `/DEFAULTLIB:MSVCRT`；**无 Debug `/MDd` 版本（无 `glfw3d.lib`）与 `.pdb`** |
| `glfw3_mt.lib` | `734,248` | 静态库 | **仅 Release**（`/MT`） | 与本项目 `ADR-0001` 要求的 `/MD[d]` 冲突 |
| `glfw3dll.lib` | `31,582` | 动态库导入库 | **仅 Release** | 纯 C ABI 导入库，不含 `/DEFAULTLIB:MSVCRT` |
| `glfw3.dll` | `234,496` | 动态库 | **仅 Release** | 运行期须随可执行文件/SDK 分发；**无 `.pdb`** |

> **关键发现（Fact）**：官方下载页明确说明预编译包仅提供 release-mode 静态库与动态库（`https://www.glfw.org/download.html`，A 级），如需 Debug 构型或调试符号须使用源码包通过 CMake 编译。这与 `ADR-0001` §5.1.1 预编译特例准入条件（“官方同时提供可用的 `Debug` + `Release` 预编译包”）不符。

### 5.2 三种接入形态客观对比

| 对比维度 | 形态 I1：精简源码入库 + `GLFW_LIBRARY_TYPE=OBJECT`（推荐） | 形态 I2：官方预编译动态库 `glfw3dll.lib` + `glfw3.dll`（备选） | 形态 I3：官方预编译静态库 `glfw3.lib`（否决） |
|---|---|---|---|
| **是否符合 `ADR-0001` §5.1.1** | **完全符合**（默认源码入库，完全离线） | 有条件偏差（官方仅提供 Release，缺 Debug `.pdb`） | **不符合**（缺 Debug `/MDd` 静态库） |
| **MSVC Debug `/MDd` 零警告（`LNK4098`）** | **零警告**（随引擎构型同编 `/MD` 或 `/MDd`） | 零警告（`glfw3dll.lib` 为纯导入库，不拉入冲突 CRT） | **失败**：`MSVCRT` 与 `MSVCRTD` 冲突，触发 `LNK4098`；`/NODEFAULTLIB` 违背零警告与安全规范 |
| **编译耗时** | 约 15 个纯 C 文件，冷编译约 `1～2s`（推断；CI 有 `sccache + /Z7` 缓存） | 零编译（最快） | 零编译 |
| **单聚合 `MJQEngine.dll` 与纯静态 SDK** | **完全保持**：静态模式直接合入 `MJQPlatform[d].lib`，动态模式直接合入单一 `MJQEngine[d].dll`，零额外 DLL | **被打破**：静态与动态模式均须额外携带并部署 `glfw3.dll` 至 `bin/$<CONFIG>`、SDK `bin/` 及 `ConsumerTest` 运行目录 | 不适用 |
| **F5 步入 GLFW 源码调试** | **原生支持**（直接步入 Win32 消息/输入实现排查问题） | 不支持（无 `.pdb` 与源码） | 不支持 |
| **安装树纯洁性** | **零泄漏**：不导出 `glfw` 目标，不安装 `GLFW/` 头文件 | 安装树须额外安装 `glfw3.dll` | 仍须声明系统库依赖且带 `LNK4098` 隐患 |
| **未来 Linux（X11/Wayland）扩展** | **零切换成本**（保留 `deps/wayland/`，同一套源码直接编译） | 须切回源码入库 | 须切回源码入库 |
| **入库体积** | **`1,998,826` B（约 `1.91 MB`）** | 仅 `include/` + `lib-vc2022/` 约 `1.2 MB` | 同左 |

### 5.3 封装模块与公共头文件暴露边界

- **封装模块**：GLFW **严格隔离**在 `MJQPlatform` 的 `PRIVATE` 边界内，仅允许 `Source/Platform/Src/`（及 `Src/Platform/Win32/`）下的实现文件 `#include <GLFW/glfw3.h>` 与 `<GLFW/glfw3native.h>`。
- **公共头文件纯洁性**：`Source/Platform/Include/MJQ/Platform/**` **严禁**包含 `<GLFW/...>` 或 `<windows.h>`，严禁暴露 `GLFWwindow*` 等任何第三方类型。

## 6. 风险与回退路径

1. **上游选项默认开启与 `CACHE` 覆盖风险（Fact）**：实查 `glfw-3.5.1/CMakeLists.txt` 确认 `cmake_minimum_required(VERSION 3.16...3.28 FATAL_ERROR)`（无需低版本策略补丁），且 `GLFW_BUILD_DOCS`、`GLFW_INSTALL`、`GLFW_BUILD_TESTS`、`GLFW_BUILD_EXAMPLES` 均为 `option()` 缓存变量（其中 `GLFW_BUILD_DOCS` 与 `GLFW_INSTALL` 默认 `ON`）。必须在 `CMake/Dependencies.cmake` 的 `if(NOT TARGET glfw)` + `block(SCOPE_FOR VARIABLES)` 内**一律使用 `CACHE ... FORCE`**（不能仅用局部普通 `set()`）：
   - `set(BUILD_SHARED_LIBS OFF)`、`set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)`
   - `set(GLFW_LIBRARY_TYPE "OBJECT" CACHE STRING "" FORCE)`
   - `set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)`、`set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)`、`set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)`、`set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)`、`set(USE_MSVC_RUNTIME_LIBRARY_DLL ON CACHE BOOL "" FORCE)`
   - 再调用 `add_subdirectory("${PROJECT_SOURCE_DIR}/ThirdParty/GLFW" "${CMAKE_CURRENT_BINARY_DIR}/_third_party/GLFW" SYSTEM)`。
2. **双模式聚合与静态 `OBJECT` 导出闭环风险（Inference → 阶段 3 任务 1 实测门禁）**：动态模式下 `MJQEngine` 在保留现有 `MJQCore` 对象合入及 `Core/Include`、`GeneratedInclude` 的 `PUBLIC` include 基础上，追加合入 `$<TARGET_OBJECTS:MJQPlatform>` 与 `$<TARGET_OBJECTS:glfw>` 并追加暴露 `Platform/Include`，链接 `Threads::Threads` 与 Windows 系统库（`user32`/`gdi32`/`shell32`）；静态模式下由 `MJQPlatform` 归并 `$<TARGET_OBJECTS:glfw>` 并与 `MJQCore` 一同加入 `MJQEngineTargets` 导出集，同时在 `CMake/MJQEngineConfig.cmake.in` 增加 `include(CMakeFindDependencyMacro)` + `find_dependency(Threads)`。阶段 3 任务 1 以 `cmake --install` + 独立 `ConsumerTest`（仅 `find_package(MJQEngine REQUIRED)`，实际调用 `PlatformSystem::Create({Null})`、`Window::Create`、`Clock` 与 `NormalizePath`）以及动态库 `dumpbin /EXPORTS` 零 `glfw*` 导出符号核验作为必过门槛。
   - **回退路径（Fallback）**：若 `GLFW_LIBRARY_TYPE=OBJECT` 在阶段 3 试配置或静态导出中受限，则在不改动任何 C++ 公共 API/ABI 的前提下，回退为 `GLFW_LIBRARY_TYPE=STATIC`：静态模式下 `glfw` 仅作为 `MJQPlatform` 内部的 `PRIVATE`（导出为 `$<LINK_ONLY:...>`）静态归档随 `MJQEngineTargets` 导出，继续强制 `GLFW_INSTALL=OFF`，严禁安装 `ThirdParty/GLFW/include` 或 `glfw3Config.cmake`，消费者仍仅通过 `find_package(MJQEngine REQUIRED)` + `MJQ::Engine` 使用；若仍受阻则提请负责人裁定是否切换备选方案 I2。
3. **双提交与补丁留痕**：阶段 3 须先原样提交裁剪后的上游源码（含 `LICENSE.md`），再单独提交任何必要的本地补丁（如无本地补丁则保持零补丁）。

## 7. 结论

**推荐引入 GLFW `3.5.1`（`Zlib` License，Commit `d9d6f0f1f967807ffade6598ea9a631ebaf37a56`）** 作为 MJQEngine Layer 1 `Platform` 模块的窗口与输入底层后端，并推荐采用 **形态 I1（精简源码入库 + `GLFW_LIBRARY_TYPE=OBJECT` 归并编译）**：

- 经一手下载实核官方 `glfw-3.5.1.bin.WIN64.zip` 的 `lib-vc2022/`，确认其仅提供 Release 构型二进制（无 Debug `/MDd` 静态库与 `.pdb`）：静态库 `glfw3.lib`（形态 I3）在 Debug 下触发 `LNK4098`，予以否决；动态库 `glfw3dll.lib` + `glfw3.dll`（形态 I2）打破单聚合 `MJQEngine.dll` 与纯静态 SDK 体验、无源码级调试且无法平滑扩展 Linux。
- 形态 I1 裁剪后仅 `84` 个文件、`1.91 MB`（保留 `deps/wayland/` 兼容 Linux），在零警告、单聚合 DLL、F5 源码调试、安装树零泄漏与跨平台扩展五个维度全面胜出，并具备清晰的静态导出回退路径。

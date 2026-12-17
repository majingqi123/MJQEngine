---
ID: PROP-0005
Version: 3
Title: 引擎总体架构与模块依赖设计方案
Summary: 确定 MJQEngine 8 模块严格单向 DAG（数据-渲染解耦拓扑）、无 C4251 风险的 C++20 ABI 边界、方式 A 主循环生命周期及多线程/管线扩展预留，推荐方案 A1/B1/C1 组合
Status: Approved
ReadWhen: 审批本方案时；实施 REQ-0005 转写 ADR-0004 与 SystemArchitecture.md 时
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Level: L
Related: REQ-0005, ADR-0001, ADR-0002, ADR-0003, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md
---

# PROP-0005 引擎总体架构与模块依赖设计方案

## 1. 问题

- **对应需求**：`REQ-0005`（版本 2，已通过关卡 1，`Status: Confirmed`）
- **要解决的问题**：MJQEngine 即将进入阶段 2 运行时核心模块开发，当前尚无正式的总体架构蓝图。需要确立全引擎 8 个运行时模块（`Core`、`Platform`、`RHI`、`Renderer`、`Resource`、`Scene`、`Runtime`、`Debug`）的职责边界、严格单向依赖（DAG）、CMake 目标映射、公共 API 与单聚合动态库 ABI 约定、方式 A（回调托管）主循环生命周期与线程归属模型，以及满足 `Scope.md` 的可切换渲染管线与多线程扩展预留边界。
- **已确认范围边界**：关卡 1 及阶段 2 前已确认采用**方式 A（应用回调托管主循环）**、**8 模块划分**，且**组件级生命周期（如 `Start`/`Update` 等）依据需求第 3 节排除项留待阶段 2 `Scene` 模块单独设计**，不在本方案中展开。
- **决策点**：本方案需要负责人最终拍板以下 3 个正交架构决策点：
  1. **决策点 A（模块分层与依赖拓扑）**：`Resource` 是否与 `RHI` 解耦？`Platform` 与 `RHI` 如何解耦？`Debug` 处于低层数据收集层还是高层消费层？
  2. **决策点 B（公共 API 与单聚合动态库 ABI 边界）**：采用严格隔离 MSVC `C4251` 的 C++20 句柄/值类型/纯虚接口边界，还是纯 C ABI 包装层？
  3. **决策点 C（上下文、帧数据桥接与生命周期机制）**：采用显式 `EngineContext`（仅存于 `Runtime` 内，零隐式全局单例）+ `Runtime` 桥接 `Scene → Renderer` 帧快照提取，还是允许全局单例或 `Renderer` 直连 `Scene`？

## 2. 现状分析

- **代码与构建现状**：
  - 仓库已完成阶段 0 与阶段 1 的工程骨架（`CMakeLists.txt`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`），目前仅有 `Source/Core/Include/MJQ/Core/EngineInfo.h` 与 `Source/Core/Src/EngineInfo.cpp` 占位实现，尚无正式业务模块。
  - 当前 `PackageConfig.cmake` 安装面导出 `MJQ::Engine`（静态模式另加 `MJQCore`）；当前 `Source/CMakeLists.txt` 中 `MJQCore` 仍以 `PRIVATE` 链接 `MJQPlatformOptions`。
  - `ADR-0001` 第 5.4 节规定：内部模块目标为 `MJQ::<Module>`，对外聚合入口为 `MJQ::Engine`；静态模式直接聚合，动态模式（`MJQ_BUILD_SHARED=ON`）内部模块以 `OBJECT` 库构建并合成为单一 `MJQEngine.dll`，且内部模块间禁止互相链接全量 `MJQ::Engine`。
  - `ADR-0001` 第 5.4 节与 `CodingStandards.md` 第 3 节要求：动态库公共 ABI 避免直接暴露 STL 成员（不全局屏蔽 `C4251`）；公共头文件（`Include/`）限纯 ASCII，禁止包含 `<windows.h>`、`<GL/...>` 等平台原生头文件。
  - `ADR-0002` 第 5 节、`CodingStandards.md` 第 4～5 节与 `NamingConventions.md` 第 1 节规定：E1 契约（`Source/` 禁用异常与 RTTI，公共 API 一律 `noexcept`，用户回调须为 `noexcept`）；类/结构体/接口**不使用 `C`/`F`/`I` 前缀**；跨 ABI `enum class` 须显式指定底层类型并防宏冲突。
- **需求与范围约束**：
  - `ProjectOverview.md` 第 6 节：纯运行时架构，渲染分层为 `Renderer → RHI → 图形 API 后端`（OpenGL → Vulkan → DirectX 12），RHI 必须按现代显式 API（Vulkan/DX12）概念设计，不能按 OpenGL 状态机风格设计。
  - `Scope.md` 第 2 节：1.0 包含 `Platform`、`Core`、`RHI`、`Renderer`、`Resource`、`Scene`、`Runtime`、`Debug` 8 个模块（及 `SDK`）；`Debug` 不含调试界面；强制要求预留**可切换渲染管线**（启动时可配置，1.0 实现前向、预留延迟）与**多线程渲染**（逻辑与渲染数据分离、RHI 命令录制与提交分离、线程归属明确、无隐式可变全局状态）。

## 3. 调研

| 结论 | 来源 | 可信度 |
|---|---|---|
| RHI 必须按显式图形 API（命令缓冲录制与队列统一提交、显式管线状态与资源屏障）设计，才能兼容 Vulkan/DX12 并避免 OpenGL 状态机耦合 | `ProjectOverview.md` §6；Khronos Vulkan 1.3 Specification（Chapter 6: Command Buffers，https://registry.khronos.org/vulkan/specs/1.3/html/chap6.html ）；Microsoft Direct3D 12 Programming Guide（Recording Command Lists and Bundles，https://learn.microsoft.com/en-us/windows/win32/direct3d12/recording-command-lists-and-bundles ） | A |
| 逻辑与渲染数据分离（每帧提取渲染快照）与命令录制/提交分离是支持多线程渲染的核心架构前提，可避免渲染线程直接读写场景对象 | `Scope.md` §2（本项目权威约束）；Godot 4 `RenderingDevice` 文档（显式渲染设备与命令列表抽象，https://docs.godotengine.org/en/stable/classes/class_renderingdevice.html ） | A / B |
| 跨平台窗口与图形抽象解耦时，可通过无图形 API 窗口表面（`GLFW_NO_API`）与原生窗口句柄分离窗口创建与图形上下文管理，使 RHI 不反向依赖窗口事件/输入模块 | GLFW 3.4 Window Guide（`GLFW_CLIENT_API` / `GLFW_NO_API`，https://www.glfw.org/docs/3.4/window_guide.html ） | A |
| 资产加载（磁盘 I/O、格式解码、CPU 缓存）与 GPU 对象创建解耦后，资产模块可在无图形上下文环境中独立进行单元测试与多线程异步解码 | 基于 `ProjectOverview.md` §4（易于自动化测试）与 `Scope.md` §2（线程归属区分）的项目架构设计推断 | D |
| 在 MSVC `/W4` 与 `CMAKE_COMPILE_WARNING_AS_ERROR=ON` 下，若类带有任何 `dllexport`（`MJQ_ENGINE_API`）函数（无论标在类还是方法上），其非导出 STL 模板成员均会触发 `C4251`，须通过仅含 POD/原始不透明指针/句柄的类型隔离 ABI | `ADR-0001` §5.4（禁止全局屏蔽 `C4251`）；Microsoft C++ Compiler Warning C4251 文档（https://learn.microsoft.com/en-us/cpp/error-messages/compiler-warnings/compiler-warning-level-1-c4251 ） | A |

## 4. 推荐架构总体设计与候选方案对比

> 本节先就 3 个正交决策点分别给出候选方案与客观对比，随后在“推荐组合详细设计”中完整给出 8 模块职责、DAG 图、CMake 映射、ABI 边界、接口闭环与线程模型。

### 4.1 决策点 A：模块分层与依赖拓扑（候选 A1 vs A2）

- **方案 A1：数据-渲染解耦拓扑（推荐）**
  - **做法**：
    - Layer 0：`Core`（零内部依赖）。
    - Layer 1：`Platform`（依赖 `Core`）、`RHI`（仅依赖 `Core`，通过下沉至 `Core` 的纯 POD `NativeWindowHandle` 接收窗口表面，不依赖 `Platform`）。
    - Layer 2：`Resource`（依赖 `Core`、`Platform`，**不依赖 `RHI`**，仅负责 CPU 资产加载与缓存）、`Debug`（依赖 `Core`，纯数据收集层，**不依赖 `Renderer`/`RHI`**）。
    - Layer 3：`Scene`（依赖 `Core`、`Resource`、`Debug`）、`Renderer`（依赖 `Core`、`RHI`、`Resource`、`Debug`）。
    - Layer 4：`Runtime`（依赖全部 7 个模块，负责生命周期编排与 `Scene → Renderer` 帧快照桥接）。
  - **优点**：`Core`、`Platform`、`Resource`、`Scene`、`Debug` 均可脱离图形上下文独立无头单测；`Resource` 天然支持后台线程解码；`Debug` 不与 `Renderer`/`Scene` 循环依赖。
  - **缺点**：`Renderer` 须维护“资产句柄 → GPU 资源”映射表与卸载/变更同步逻辑，增加一层间接管理；`Platform` 须使用 `GLFW_NO_API` 创建纯 OS 窗口，而 `RHI`（OpenGL 后端）须自行通过 WGL（及原生句柄）创建与管理 GL 上下文，相比直接用 `glfwCreateWindow` 默认创建 GL 上下文增加了平台上下文初始化代码。

- **方案 A2：传统一体化对照基线（故意捆绑：`Resource` 依赖 `RHI`，`Debug` 依赖 `Renderer`，`Platform`/`RHI` 耦合默认 GL 上下文）**
  - **做法**：`Resource` 在加载纹理/模型时直接调用 `RHI` 创建 GPU 对象；`Debug` 位于高层直接调用 `Renderer` 绘制调试图元；`Platform` 直接用 GLFW 默认路径创建 OpenGL 上下文。
  - **优点**：资产加载后即可直接渲染，无需 `Renderer` 维护 GPU 资源映射表；省去独立 WGL 上下文初始化代码。
  - **缺点**：`Resource` 被强绑定到 `RHI` 线程归属（OpenGL 上下文绑定线程），后续接入多线程异步加载必须重构接口；`Resource`/`Scene` 单元测试须依赖或 mock `RHI`；`Debug` 位于高层时无法被 `Scene`/`Resource` 直接上报统计。

| 维度（决策点 A） | 方案 A1（数据-渲染解耦拓扑） | 方案 A2（传统一体化对照基线） |
|---|---|---|
| 1.0 开发成本 | 中（需维护 GPU 资源映射表与 WGL 上下文管理） | 低（资源直接创建 GPU 对象，复用 GLFW 默认上下文） |
| 无头单元测试便利性 | 极佳（`Resource`/`Scene`/`Debug` 零图形依赖） | 差（`Resource`/`Scene` 需依赖或 mock `RHI`） |
| 多线程与多后端扩展性 | 极佳（CPU 解码、RHI 录制、渲染线程天然分离） | 较差（`Resource` 耦合 `RHI` 上下文线程） |

### 4.2 决策点 B：公共 API 与单聚合动态库 ABI 边界（候选 B1 vs B2）

- **方案 B1：C++20 句柄/值类型/纯虚接口 + `C4251` 严格隔离（推荐）**
  - **做法**：保留 `MJQ::<Module>` 命名空间与分模块头文件 + `<MJQ/Engine.h>` 聚合入口；**凡类型带有任一 `MJQ_ENGINE_API` 函数（无论标在类声明还是成员方法上），其数据成员只能是 POD、原始不透明指针（`Impl*`，`.cpp` 内成对分配释放）或强类型句柄，严禁包含任何 STL 成员（包括 `std::vector`、`std::unique_ptr`、`std::span`、`std::string_view`）**；`std::span` / `std::string_view` 仅作函数参数，且约定仅在同步调用期间有效；全公共 API `noexcept`；管线选择仅通过 `EngineConfig` 枚举与对应工厂函数完成，公共接口与实现均禁止 `dynamic_cast` 或 `typeid`（E1）；跨 ABI `enum class` 指定底层类型。
  - **优点**：完全对齐 `ADR-0001` §5.4、`ADR-0002` E1 与 `CodingStandards.md`，兼具现代 C++20 易用性与单聚合 DLL 下零 `C4251` 警告。
  - **缺点**：头文件不能在导出类中直接持有 `std::vector` 或 `std::unique_ptr`，需额外编写工厂函数、不透明句柄或 `Impl*` 样板代码。

- **方案 B2：纯 C 风格 ABI 包装层（`extern "C"` + Header-only C++ 包装）**
  - **做法**：`MJQEngine.dll` 仅导出 `extern "C"` 函数与不透明 C 句柄，另附一套 Header-only C++20 包装层。
  - **优点**：彻底消除不同编译器/标准库版本间的 C++ ABI 耦合。
  - **缺点**：与 `ADR-0001`（统一 `/MD[d]`、静态与单聚合动态库同源 C++20 API）及 `ProjectOverview.md`（面向 AI 简洁一致的 API）不匹配，双层包装显著增加维护成本与 Doxygen 文档复杂度。

| 维度（决策点 B） | 方案 B1（C++20 句柄/接口 + `C4251` 隔离） | 方案 B2（纯 C ABI + Header-only C++ 包装） |
|---|---|---|
| 维护成本与 AI 可读性 | 优（单套 C++20 API 与 Doxygen 文档） | 差（双层封装与双份文档） |
| 与 `ADR-0001` / `ADR-0002` 兼容性 | 完全兼容 | 过度包装，偏离既有约定 |
| 跨编译器二进制兼容性 | 依赖同源工具链与 `/MD[d]`（已由 `ADR-0001` 约定） | 极高（可跨编译器） |

### 4.3 决策点 C：上下文持有与 `Scene → Renderer` 桥接机制（候选 C1 vs C2）

- **方案 C1：显式 `EngineContext`（仅存于 `Runtime`）+ 帧快照桥接（推荐）**
  - **做法**：`Runtime` 持有唯一显式 `EngineContext`（引擎对象图禁止隐式全局可变状态或单例），托管方式 A `Application` 回调主循环。`EngineContext` **绝不**作为公共参数传入低层模块头文件（否则低层将包含 `Runtime` 导致头文件环）；低层模块只接收其已依赖的具体对象（如 `Core` 日志器、分配器接口）；`DebugContext` 仅注入给 DAG 中已依赖 `Debug` 的 `Scene`、`Renderer` 和 `Runtime`，绝不注入 `Platform`/`RHI`/`Resource`。`Scene` 与 `Renderer` 互不依赖，`Runtime` 在每帧逻辑更新后从 `Scene` 只读遍历视图与 `Debug` 绘制缓冲提取管线无关的 `RenderSceneView` 快照喂给 `Renderer`。
  - **优点**：严格满足 `Scope.md` §2（逻辑与渲染数据分离、无隐式全局可变状态）且头文件包含严格无环；支持多实例隔离测试与未来独立渲染线程消费快照。
  - **缺点**：每帧构建 `RenderSceneView` 快照存在一次只读遍历与轻量 POD 拷贝开销；无全局单例时模块接口须显式传入所依赖对象，参数列表略长。

- **方案 C2：`Renderer` 直接读取 `Scene`（或全局服务定位器）**
  - **做法**：`Renderer` 直接依赖并遍历 `Scene` 对象（或通过全局 `Engine::Get()` 服务定位器获取各子系统）。
  - **优点**：无提取阶段拷贝开销，省去 `RenderSceneView` 转换代码与显式注入参数。
  - **缺点**：直接违反 `Scope.md` §2“Renderer 不直接读写场景对象”与“避免可变的全局状态和隐式的单例依赖”，未来引入多线程渲染时存在数据竞争，必须推倒重写。

| 维度（决策点 C） | 方案 C1（显式 `EngineContext` + 帧快照桥接） | 方案 C2（`Renderer` 直读 `Scene` / 全局单例） |
|---|---|---|
| 帧提取开销 | 每帧一次只读遍历和轻量 POD 拷贝 | 无提取阶段拷贝 |
| 多线程渲染就绪度 | 高（逻辑与渲染物理隔离） | 不兼容（直接读写同一场景树） |
| 测试隔离性 | 高（无全局状态污染） | 低（测试间易受全局状态残留影响） |

---

### 4.4 推荐组合详细设计（方案 A1 + B1 + C1）

#### 1. 模块依赖有向无环图（DAG）

```mermaid
flowchart TD
    Runtime["Layer 4: Runtime (编排 / 方式 A 主循环 / EngineContext)"]
    Scene["Layer 3: Scene (场景 / 实体 / 数据组件 / 变换层级)"]
    Renderer["Layer 3: Renderer (管线 / GPU 缓存映射 / 帧渲染)"]
    Resource["Layer 2: Resource (CPU 资产加载 / 缓存 / 生命周期)"]
    Debug["Layer 2: Debug (性能统计 / 调试几何收集)"]
    Platform["Layer 1: Platform (GLFW_NO_API 窗口 / 输入 / 时间 / FS)"]
    RHI["Layer 1: RHI (显式图形抽象 / OpenGL 后端)"]
    Core["Layer 0: Core (数学 / 容器 / 日志 / Result / NativeWindowHandle)"]

    Runtime --> Scene
    Runtime --> Renderer
    Runtime --> Resource
    Runtime --> Debug
    Runtime --> Platform
    Runtime --> RHI
    Runtime --> Core

    Scene --> Resource
    Scene --> Debug
    Scene --> Core

    Renderer --> RHI
    Renderer --> Resource
    Renderer --> Debug
    Renderer --> Core

    Resource --> Platform
    Resource --> Core

    Platform --> Core
    RHI --> Core
    Debug --> Core
```

#### 2. 8 模块职责边界、负面清单与 CMake 目标映射

| 模块 | 内部目标 / `ALIAS` | 直接依赖（严格单向） | 核心职责（做什么） | 明确边界（不做什么） |
|---|---|---|---|---|
| `Core` | `MJQCore` / `MJQ::Core` | 无（`PRIVATE`: `MJQBuildOptions`） | 数学类型、基础容器/视图、内存与分配器接口、日志器（显式注入）、断言、`Result`/错误码、POD `NativeWindowHandle` | 不包含窗口、图形 API、文件 I/O、业务资产或全局可变单例 |
| `Platform` | `MJQPlatform` / `MJQ::Platform` | `PUBLIC`: `Core`（`PRIVATE`: `MJQPlatformOptions`、GLFW） | 无 API 窗口（`GLFW_NO_API`）与 `NativeWindowHandle` 提取、键盘/鼠标输入、高精度时间、文件系统读取 | 不创建 OpenGL 上下文，不调用图形 API，不管理资产语义 |
| `RHI` | `MJQRHI` / `MJQ::RHI` | `PUBLIC`: `Core`（`PRIVATE`: GL 加载器/WGL 等） | 显式图形抽象（`Device`、`SwapChain`、`Buffer`、`Texture`、`PipelineState`、`CommandList`、`Fence`）及 1.0 OpenGL 后端（通过 `NativeWindowHandle` 创建/管理 WGL 上下文与 `Present`/`Resize`） | 不依赖 `Platform`（不碰窗口事件/输入），不理解材质/相机/场景 |
| `Resource` | `MJQResource` / `MJQ::Resource` | `PUBLIC`: `Core`；`PRIVATE`: `Platform` | 资产加载（模型/图片/着色器等统一定义为“字节块 + 格式标签”）、CPU 侧资产数据与世代句柄缓存、卸载与变更事件队列 | **不依赖 `RHI`**，不创建 GPU 对象，不做场景管理 |
| `Debug` | `MJQDebug` / `MJQ::Debug` | `PUBLIC`: `Core` | 显式 `DebugContext`（仅注入 `Scene`/`Renderer`/`Runtime`）、帧性能统计汇总、调试线框/文本收集缓冲（`Scope.md` 的调试绘制由 `Debug` 收集、`Renderer` 消费快照绘制） | **不包含调试界面（UI）**，不反向依赖 `Renderer` 或 `RHI` 进行绘制 |
| `Scene` | `MJQScene` / `MJQ::Scene` | `PUBLIC`: `Core`、`Resource`、`Debug` | 场景、实体、变换层级、引用 `ResourceHandle` 与 POD 参数的基础数据组件，提供只读遍历视图供帧提取 | 不依赖 `RHI`/`Renderer`/`Platform`（输入仅由应用在 `OnUpdate` 中读取 `Platform`）；**组件生命周期（`Start`/`Update`）留待阶段 2 `Scene` 模块单独设计** |
| `Renderer` | `MJQRenderer` / `MJQ::Renderer` | `PUBLIC`: `Core`、`RHI`、`Resource`、`Debug` | 管线无关的 `RenderSceneView` 定义、资产句柄到 `RHI` GPU 资源的映射缓存、可切换 `RenderPipeline` 抽象（1.0 实现 `ForwardPipeline`）、相机/材质/天空盒/基础光照、`Shaders/` 经 `Resource` 获取、消费 `Debug` 几何快照 | **不依赖 `Scene`**，不直接读取 `Scene` 对象，不直接调用 `Platform` 文件系统 |
| `Runtime` | `MJQRuntime` / `MJQ::Runtime` | `Core`、`Platform`、`RHI`、`Resource`、`Debug`、`Scene`、`Renderer` | 持有显式 `EngineContext`、按序初始化与逆序销毁、方式 A `Application` 回调托管主循环、帧内 5 阶段调度与 `Scene → RenderSceneView` 提取桥接 | 不包含游戏业务逻辑或编辑器功能；`EngineContext` 不得透出至低层模块头文件 |

- **CMake 目标、安装面与单测规则（对齐 `ADR-0001` §5.4，本任务不修改 CMake）**：
  - 所有模块源码置于 `Source/<Module>/{Include/MJQ/<Module>/,Src/}`；聚合头文件 `<MJQ/Engine.h>` 置于 `Source/Runtime/Include/MJQ/Engine.h`。
  - **应用安装面维持单一对外入口 `MJQ::Engine`**（沿用 `PackageConfig.cmake` 现行策略，不向外部 SDK 消费者导出 8 个独立模块目标以免将内部 DAG 暴露为公共 ABI）；静态模式下仓库内 `Tests/` 单元测试链接所需模块的**完整依赖闭包**（例如测 `Resource` 须同时链接 `MJQ::Resource` 与 `MJQ::Platform`，测 `Scene` 须链接 `MJQ::Scene`、`MJQ::Resource` 与 `MJQ::Platform`）。
  - `MJQ_BUILD_SHARED=ON` 时，8 个模块均以 `OBJECT` 库构建，最终由 `MJQEngine` 目标统一链接各模块的私有第三方依赖（如 GLFW、GL 加载器），合成为单一 `MJQEngine.dll`（对外仅 `MJQ::Engine`），继续禁止任何内部模块链接 `MJQ::Engine`；动态模式下 Catch2 测试链接 `MJQ::Engine` 并测试 `MJQ_ENGINE_API` 导出符号。
  - **阶段 2 迁移目标**（当前骨架中 `MJQCore` 仍 `PRIVATE` 链接 `MJQPlatformOptions`）：阶段 2 新增 `Platform`/`RHI` 模块时，将 `MJQPlatformOptions` 从 `MJQCore` 迁至 `Platform` 与 `RHI` 后端的 `PRIVATE` 链接，同时将所有第三方头文件严格隔离在 `Source/<Module>/Src/`（或 `ThirdPartyAdapters/`），严禁进入 `Include/`。

#### 3. 跨模块关键接口闭环约定

1. **`Platform` 与 `RHI` 表面闭环**：`Core` 定义纯 POD `NativeWindowHandle`（平台原生窗口指针/句柄，`void*`/`std::uintptr_t`）。`Platform` 以 `GLFW_NO_API` 创建窗口并提供只读 `NativeWindowHandle`；`Runtime` 将其传入 `RHI::SwapChainDesc` 创建交换链。窗口尺寸变化由 `Platform` 事件传回 `Runtime`，再调用 `RHI::SwapChain::Resize()`。
2. **`Resource` 与 `Renderer` 同步闭环**：`ResourceHandle` 采用带世代（Generation）的强类型句柄，资产负载统一定义为“字节块 + 格式标签”（1.0 着色器源码文本为其中一种格式，兼容后续 SPIR-V/DXIL）。CPU 资产加载完成后对渲染消费侧保持逻辑不可变；卸载或重载资产时写入“失效/更新句柄事件队列”。该队列**仅由 `Renderer` 在渲染线程的帧初消费**，按安全时机释放/重建对应 `RHI` 资源；若刚提取的 `RenderSceneView` 中仍带有世代不匹配的句柄，直接跳过录制绘制调用，GPU 对象仅在渲染线程释放。
3. **`Scene → Renderer` 帧提取与输入/着色器归属**：`Scene` 仅存储 `Core` 数学类型、`ResourceHandle` 及轻量 POD 渲染属性，通过只读遍历接口暴露；`Renderer` 独立定义管线无关的 `RenderSceneView`，零依赖 `Scene`。`Runtime` 在帧提取阶段完成映射填充；`Renderer` 所需内置着色器统一通过 `Resource` 从 `Shaders/` 读取；用户输入仅由应用层在 `Application::OnUpdate` 中通过 `Platform` 读取，`Scene` 不依赖 `Platform`。

#### 4. 方式 A 生命周期、主循环与管线预留

- **配置与入口**：应用层构造 `EngineConfig`（含窗口参数、资源根目录、**预留启动渲染管线类型枚举 `PipelineType` 配置槽**，1.0 仅开放前向并由对应工厂创建，延迟管线保持未实现，本方案不描述运行期切换/回退/资源重建机制）与继承 `Application`（无 `I` 前缀，`OnInitialize` 返回 `Core::Result<void>`、`OnUpdate(float dt)` 返回 `void`、`OnShutdown()` 返回 `void`，全部 `noexcept`），调用 `Runtime::Run(config, app)`（返回 `Core::Result<int>`）。
- **初始化与逆序销毁序列**：
  - 初始化：`Core`（日志/分配器）→ `Debug` → `Platform`（创建 `GLFW_NO_API` 窗口）→ `RHI`（绑定 `NativeWindowHandle` 创建 `Device` 与 `SwapChain`）→ `Resource` → `Scene` → `Renderer`（按 `PipelineType` 创建默认 `ForwardPipeline`）→ `app.OnInitialize()`。
  - **失败处理规则（定稿）**：若引擎模块初始化或 `app.OnInitialize()` 返回失败，则**不进入主循环、不调用 `OnUpdate`、不调用 `OnShutdown`**（`OnInitialize` 须在返回错误前自行清理已构造的应用局部半成品），引擎立即按已初始化模块的逆序回滚销毁并返回该 `Core::Result<int>` 错误。
  - **正常销毁序列**：退出主循环后，依次执行 `app.OnShutdown()` → **停止并汇合 `Resource` 工作线程** → **`RHI::WaitIdle()`** → 逆序销毁 `Renderer` → `Scene` → `Resource` → `RHI` → `Platform` → `Debug` → `Core`。
- **帧内 5 阶段流**：
  1. **输入与窗口事件**：`Platform` 轮询事件、采样输入/时间；若窗口请求关闭则结束循环，若窗口最小化/尺寸变更则通知 `RHI::SwapChain::Resize()`。
  2. **逻辑更新**：调用 `app.OnUpdate(dt)`（应用可读取 `Platform` 输入、更新 `Scene` 并向 `Debug` 提交本帧调试图元）。
  3. **帧数据提取（隔离边界）**：`Runtime` 从 `Scene` 只读遍历视图与 `Debug` 缓冲提取管线无关的 `RenderSceneView` 快照。
  4. **渲染录制与提交**：`Renderer` 在帧初消费失效句柄队列、跳过世代不匹配项、驱动当前 `RenderPipeline` 消费 `RenderSceneView` 录制 `RHI::CommandList`，并统一提交至 `RHI` 队列执行。
  5. **呈现与统计归档**：`RHI::SwapChain::Present()`；`Runtime` 收集各模块只读 `GetStats()` 写入 `Debug` 完成帧统计。

#### 5. 线程归属模型（1.0 单线程运行 + 多线程扩展预留）

| 线程角色 | 1.0 实际执行线程 | 归属模块与接口约束 |
|---|---|---|
| 主线程（Window/Input） | 主线程 | `Platform` 窗口创建、事件轮询与输入状态更新（GLFW 线程全局状态由 `Platform` 独占封装） |
| 渲染线程（Render/GPU） | 1.0 同主线程（独立逻辑阶段） | `RHI` 上下文绑定、`CommandList` 录制与提交（`Submit`）、`SwapChain::Present`/`Resize`、`Renderer` 失效队列消费与 GPU 资源创建/销毁（OpenGL 上下文线程全局状态由 `RHI` 独占封装，其他模块不得触碰） |
| 逻辑线程（Simulation） | 1.0 同主线程（独立逻辑阶段） | `Application::OnUpdate`、`Scene` 实体/层级读写、`Debug` 调试图元写入（通过快照与渲染隔离） |
| 工作线程（Worker） | 1.0 可选/未来独立线程池 | `Core` 无状态工具、`Resource` 磁盘 I/O 与 CPU 解码（生成不可变资产数据）；**1.0 明确 `RHI::CommandList` 采用 CPU 侧延迟命令录制（录制期不调用 OpenGL，仅在 `Submit` 时于渲染线程回放）**，1.0 仅在渲染阶段单一线程录制和提交，未来多线程阶段可开放多工作线程并行录制 |

> 注：本架构的“零可变全局状态”指**引擎自身对象图禁止隐式单例**（所有引擎状态由 `EngineContext` 显式持有）；底层 GLFW 与 OpenGL 上下文固有的进程/线程级全局状态由 `Platform` 与 `RHI` 独占封装，禁止跨模块直接访问。

## 5. 方案对比

见第 4.1～4.3 节各正交决策维度对比表。综合评估，**方案组合 A1 + B1 + C1** 在测试隔离性、多线程与多后端扩展性、以及与 `ADR-0001`/`ADR-0002` 的一致性上全面胜出，且 1.0 开发成本完全可控。

## 6. 推荐方案

- **推荐**：采用 **A1（数据-渲染解耦 8 模块 DAG）+ B1（C++20 句柄/接口 ABI 隔离）+ C1（显式 `EngineContext` + 帧快照桥接 + 方式 A 主循环）**。
- **风险及应对**：
  - **风险 1**：`RenderSceneView` 快照与 `Renderer` GPU 资源映射表增加 1.0 初期胶水代码。
    - **应对**：在 `SystemArchitecture.md` 中约定 1.0 最小化数据结构，仅提取网格/材质/光源/相机/天空盒/调试线段，不过度设计 Render Graph。
  - **风险 2**：`Platform` 使用 `GLFW_NO_API` 后，`RHI` OpenGL 后端需自行管理 WGL 上下文与像素格式。
    - **应对**：在阶段 2 `RHI` 方案中明确 WGL 最小初始化封装（仅位于 `RHI/Src/Platform/Windows/`），保持 `Platform` 与 `RHI` 彻底解耦。
  - **风险 3**：后续导出头文件中误放 STL 成员触发 `C4251`。
    - **应对**：由 `ADR-0001` 开启的 `/W4` + `CMAKE_COMPILE_WARNING_AS_ERROR=ON` 在编译期自动拦截。

## 7. 实施概要

- **涉及的模块和文件**：
  - 新增 `Docs/Decisions/ADR-0004-SystemArchitecture.md`（方案批准后由本方案转写，`Status: Approved`，并简述方式 B 已于关卡 1 关闭）。
  - 新增 `Docs/Architecture/SystemArchitecture.md`（`Status: Approved`，保持篇幅精炼不超过 500 行）。
  - 更新 `Docs/Project/Glossary.md`（若新增架构术语，需在关卡 2 纳入授权范围）。
  - 确认 `Docs/Project/FeatureCapabilities.md` 不变（1.0 业务模块仍为“未实现”）。
  - 更新 `AGENTS.md`（通过 `Scripts/GenerateDocIndex.py` 自动更新索引，并同步任务状态）。
  - 产出 `Work/Tasks/SystemArchitecture/ImplementationPlan.md`、`Work/Tasks/SystemArchitecture/TaskList.md` 与 `Work/Deliveries/SystemArchitecture/` 交付报告。
  - **不修改** `Source/`、`Tests/`、`CMakeLists.txt` 或任何 C++ 代码。
- **对公共 API 的影响**：确立未来模块头文件目录（`Source/<Module>/Include/MJQ/<Module>/`）、`<MJQ/Engine.h>` 聚合入口及 `MJQ_ENGINE_API` + `noexcept` 规范；不修改现有 `Source/Core/Include/MJQ/Core/EngineInfo.h`。
- **是否引入第三方库**：否。
- **测试思路**：纯文档与架构决策交付，运行 `Scripts/CheckDocs.py`、`Scripts/CheckDocs.py --self-test`、`Scripts/GenerateDocIndex.py --check`、`Scripts/GenerateDocIndex.py --self-test`，人工核对 UTF-8（无 BOM）、LF 换行及审批记录表，并由 CI `docs-check` 门禁验证。
- **预计工作量**：方案审批后约 1 个工作单元完成 `ADR-0004`、`SystemArchitecture.md`、索引更新与交付验收。

## 8. 交叉评审意见（L 级）

- **第一轮（同源独立只读子代理）**：Gemini Pro（结论：**修改后通过**，R01–R15），已于 v2 中全部采纳修订。
- **第二轮（外部异构模型独立评审）**：**Grok 4.7**（结论：**修改后通过**，共提出 R01–R09）：
  - **必须修改（R01–R05）**：限定 `EngineContext` 仅存于 `Runtime` 内且 `DebugContext` 仅注入 `Scene`/`Renderer`/`Runtime`，防止头文件包含成环（R01）；维持应用安装面仅导出 `MJQ::Engine`，明确静态测试须链接完整依赖闭包、`MJQPlatformOptions` 迁移为阶段 2 目标（R02）；收紧“只要类型含任一 `MJQ_ENGINE_API` 函数即禁放任何 STL 成员”与禁 RTTI 管线工厂规则（R03）；定死 `OnInitialize` 失败不调 `OnShutdown`、销毁前先汇合 `Resource` 工作线程再 `WaitIdle`、跳过世代不匹配绘制项（R04）；修正 §3 调研表 Vulkan 具体章节链接、移除未核对的 Filament/Godot 类名并改引 Godot `RenderingDevice`、`Resource` 解耦测试推断改标 D 级（R05）。
  - **建议修改与参考（R06–R09）**：注明 A2 为故意捆绑对照基线、去除对比表“极低/零”等未实测用词、澄清 1.0 单线程录制提交及 GLFW/GL 全局状态独占封装（R06）；定义资源负载为“字节块 + 格式标签”、明确 `Debug` 收集/`Renderer` 绘制与输入归属（R07）；统一实施计划路径至 `Work/Tasks/SystemArchitecture/`、修正 `REQ-0005` AC3 状态笔误与组件生命周期记录并纳入 `Glossary.md` 授权（R08）；明确仅保留 `PipelineType` 配置槽且 `ADR-0004` 简述方式 B 关闭（R09）。
- **对意见的处理**：**全部采纳**，已于本 v3 中逐项修订落实。

## 9. 审批结论（负责人）

- **结论**：批准（2026-12-17，通过关卡 2）
- **意见**：通过关卡 2，继续执行
- **授权**：L2 权限，允许修改 `Docs/Decisions/ADR-0004-SystemArchitecture.md`、`Docs/Architecture/SystemArchitecture.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 及 `Work/` 下本任务记录文件（不修改任何 C++/CMake/脚本文件）

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-17 | 初版 | 基于已确认的 REQ-0005（v2）起草阶段 2 架构方案，待交叉评审 |
| 2 | 2026-12-17 | 吸收第一轮审查 R01–R14 全面修订 | 解决 `NativeWindowHandle` 与 WGL 上下文归属、去除 `I` 前缀、完善 ABI 边界、补齐线程归属表与跨模块闭环 |
| 3 | 2026-12-17 | 吸收外部模型 Grok 4.7 评审 R01–R09 | 收紧 `EngineContext`/`DebugContext` 注入防包含环、对齐 `MJQ::Engine` 唯一安装出口与 `C4251` 规则、定死失败与线程汇合销毁序、修正调研表来源与可信度 |

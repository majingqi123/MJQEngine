---
ID: REQ-0007
Version: 2
Title: Platform 模块设计与实现
Summary: 引入 GLFW 并设计实现 MJQEngine Layer 1 Platform 运行时模块（GLFW_NO_API 窗口与 NativeWindowHandle 提取、键盘/鼠标输入、高精度时间与帧计时、UTF-8 文件系统读写与目录操作）
ReadWhen: 处理 REQ-0007 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-21
Level: L
Related: ADR-0001, ADR-0002, ADR-0004, ADR-0005, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Architecture/Modules/Core.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/ThirdPartyPolicy.md
---

# REQ-0007 Platform 模块设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 承接 `AGENTS.md` 当前任务登记（“REQ-0007（Platform 模块设计与实现），级别 L（暂定，待启动）”）及负责人指令“继续下一个任务”，启动阶段 2 第二个运行时模块 `Platform` 的需求理解、第三方库 GLFW 评估、方案设计与后续实现。

## 2. 需求理解（AI 复述）

- **要解决的问题**：目前项目已完成 Layer 0 `Core` 模块（`ADR-0005`），但上层 `RHI`（需要 `Core::NativeWindowHandle` 创建交换链表面）、`Resource`（需要跨平台文件系统读取资产字节块）与 `Runtime`/应用层（需要窗口事件、键盘/鼠标输入与帧 `deltaTime`）均依赖 Layer 1 `Platform` 模块提供与图形 API 完全解耦的操作系统抽象。
- **背景**：
  - `ProjectOverview.md` 第 6 节确定首个平台为 Windows（架构上保留跨平台能力），窗口与输入采用 **GLFW**。
  - `Scope.md` 第 2 节规定 1.0 `Platform` 模块包含：窗口（GLFW）、输入（键盘、鼠标）、时间、文件系统。
  - `SystemArchitecture.md` / `ADR-0004` 确立 `Platform` 为 Layer 1 模块（CMake 目标 `MJQPlatform` / `MJQ::Platform`，`PUBLIC` 依赖 `Core`，`PRIVATE` 隔离 GLFW 与 `MJQPlatformOptions`），强制要求使用 `GLFW_NO_API` 创建纯 OS 窗口并输出只读 `Core::NativeWindowHandle`，不得创建 OpenGL 上下文或调用任何图形 API。
  - `ADR-0005` 已提供 `Core::Result`/`Error`（预留 `ErrorCode::PlatformBase = 256` 码段）、显式注入 `Core::Logger` 与纯 POD `Core::NativeWindowHandle`，供 `Platform` 直接复用。
  - `ThirdPartyPolicy.md` 与 `ADR-0001` 第 5.1 节要求：引入第三方库 GLFW 属于 **L 级**决策，须在阶段 2 附第三方库评估文档 `Work/Proposals/PROP-0007-ThirdParty-GLFW.md`，并在 `ThirdParty/GLFW/` 做好裁剪、补丁、`Upstream.md` 与 `block(SCOPE_FOR VARIABLES)` 作用域隔离。
- **目标**：完成 GLFW 引入评估与仓库内隔离接入，设计并实现符合 E1 `noexcept` 与零 `C4251` 动态库 ABI 规范的 `MJQ::Platform` 模块，通过静态/动态双模式单元测试、`ConsumerTest` 及代码/文档门禁，并同步交付 `ADR-0006`、`Docs/Architecture/Modules/Platform.md` 与台账更新。

## 3. 范围

- **包含**：
  1. **第三方库 GLFW 引入评估与隔离接入**：评估并按 `ThirdPartyPolicy.md` 在 `ThirdParty/GLFW/` 接入 GLFW（含 `Upstream.md`、`.gitattributes` `linguist-vendored`、`block(SCOPE_FOR VARIABLES)` 隔离），严禁任何 GLFW 或平台原生头泄漏进 `Include/`。
  2. **平台生命周期与 `GLFW_NO_API` 窗口管理**：显式平台上下文/系统对象封装 GLFW 初始化与终止（零隐式全局可变单例），支持窗口创建/销毁、标题/尺寸/位置/显示控制（含 `visible = false` 隐藏窗口）、事件轮询、关闭请求、尺寸变化与最小化状态查询，以及只读 `Core::NativeWindowHandle` 提取。
  3. **键盘与鼠标输入状态**：定义自有 `KeyCode`、`MouseButton`、`CursorMode` 强类型 `enum class`（显式底层类型、避开平台宏冲突词）；维护帧级输入快照（按下、刚按下、刚释放）、光标位置与帧位移、滚轮偏移，支持常规/隐藏/锁定捕获三种光标模式。
  4. **高精度时间与帧计时器**：单调高精度时钟查询、帧计时器（`DeltaTime`、`ElapsedTime`、帧计数及异常大 `dt` 钳制保护）。
  5. **文件系统基础能力**：UTF-8 路径规范化/拼接与存在性/大小/修改时间查询、二进制与文本读取，以及基础二进制/文本覆写、单文件删除与递归创建目录能力（供后续 `Resource` 加载器、`Debug` 输出及测试复用）。
  6. **CMake 目标、测试与文档**：在 `Source/CMakeLists.txt` 新增 `MJQPlatform` / `MJQ::Platform`（挂载 `MJQPlatformOptions` 与 `glfw` `PRIVATE` 依赖，动态模式下以 `OBJECT` 库合入单一 `MJQEngine.dll` 并妥善处理静态/动态安装导出闭环）；编写 `Tests/Platform/**` Catch2 单元测试；验证双模式构建与 `ConsumerTest`；交付 `Docs/Architecture/Modules/Platform.md`、`ADR-0006` 并更新台账。
- **不包含**：
  1. OpenGL / Vulkan / DirectX 12 上下文创建、交换链管理或任何图形 API 调用（属于 `RHI`）。
  2. 模型、纹理、着色器等业务资产语义解码与缓存（属于 `Resource`）。
  3. 游戏手柄、触摸屏、多点触控、系统原生文件弹窗/编辑器对话框、富文本剪贴板或 IME 文本输入 UI（1.0 不做 UI 与编辑器）。
  4. 应用主循环与 5 阶段帧调度编排本身（属于 `Runtime`）。
- **是否在 `Scope.md` 范围内**：是。严格落在 `Scope.md` 第 2 节定义的 1.0 `Platform` 职责范围内，并遵守 `SystemArchitecture.md` Layer 1 边界。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0007-PlatformModule.md` 与 `Work/Proposals/PROP-0007-ThirdParty-GLFW.md`，对关键技术决策给出 2～3 个候选方案及客观对比，经外部独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-0006-PlatformModule.md`。
3. `ThirdParty/GLFW/` 严格遵守 `ThirdPartyPolicy.md`（试配置后裁剪、记录 `Upstream.md` 上游 URL/Tag/Commit/SHA-256、在 `CMake/Dependencies.cmake` 中以 `block(SCOPE_FOR VARIABLES)` 隔离编译选项与警告开关），且 `Source/Platform/Include/` 零 GLFW 与 `<windows.h>` 泄漏。
4. 在 `Source/Platform/` 实现全部已批准的 `Platform` 子系统，保持严格单向 DAG（`MJQPlatform` 仅 `PUBLIC` 依赖 `MJQCore`，`PRIVATE` 依赖 `glfw` 与 `MJQPlatformOptions`），无隐式全局可变单例违例。
5. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release 构型下零警告编译通过（零 MSVC `C4251` 警告，无异常/RTTI 违例）。
6. 公共头文件（`Source/Platform/Include/MJQ/Platform/`）纯 ASCII、自包含，且全部公共 API 具备符合规范的英文 Doxygen 注释。
7. 静态与动态 Catch2 单元测试及安装后 `ConsumerTest` 全部通过（覆盖时间、文件系统、输入状态机确定性单测及隐藏窗口 `NativeWindowHandle` 烟雾测试）；`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过。
8. 交付 `Docs/Architecture/Modules/Platform.md`、更新 `Docs/Project/FeatureCapabilities.md`、`AGENTS.md` 与 `Work/Deliveries/PlatformModule/` 交付报告，并通过关卡 4（交付关卡）验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`（`ThirdParty/` 归档、`block(SCOPE_FOR VARIABLES)` 隔离、单聚合 DLL、`MJQ::Engine` 唯一安装出口、`MJQPlatformOptions` 挂载至 `Platform` 私有链接）。
  - 遵循 `ADR-0002` 与 `CodingStandards.md` / `NamingConventions.md`（C++20、`MJQ::Platform` 零缩进命名空间、Allman、E1 无异常/RTTI、`noexcept`、跨 ABI `enum class` 显式底层类型与宏冲突防护、英文 Doxygen 注释）。
  - 遵循 `ADR-0004` / `SystemArchitecture.md`（Layer 1 仅依赖 `Core`、GLFW 全局状态由 `Platform` 独占封装、凡含任一 `MJQ_ENGINE_API` 函数的类型成员仅限 POD/不透明指针/句柄、`std::span`/`std::string_view` 仅作调用期参数、无 `I` 前缀）。
  - 遵循 `ADR-0005`（使用 `Core::ErrorCode::PlatformBase = 256` 码段、`Core::Result<T>`、`Core::Logger` 显式注入、`Core::NativeWindowHandle`）。
- **受影响的模块**：`ThirdParty/GLFW/`、`CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`Source/Platform/`、`Source/CMakeLists.txt`、`Tests/`、`Docs/Architecture/Modules/Platform.md`、`Docs/Decisions/`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` 与 `Work/`（注：当前阶段 1 仅写入 `Work/Requests/`，待关卡 2/3 批准授权后再改动其余目录）。
- **性能要求**：输入状态查询与高精度时间查询须为 O(1)、零堆分配；文件系统读取返回明确字节缓冲与错误码，避免异常开销。
- **任务级别**：L（暂定）。理由：新增 Layer 1 核心运行时模块、引入首个运行时第三方库（GLFW）、修改 `CMake/` 安装与导出闭环并确立窗口/输入/时间/文件系统公共 API/ABI，按 `AI/Workflow.md` 第 3 节应执行完整四道关卡与外部交叉评审。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认维持 L 级**（完整四道关卡 + `PROP-0007-ThirdParty-GLFW.md` 第三方评估 + 外部独立模型交叉评审 + 转写 `ADR-0006`）。
2. **GLFW 接入形态偏好**：**已确认在阶段 2 专项评估官方预编译包**，并与精简源码入库方案客观对比后在关卡 2 决策。
3. **输入外设边界**：**已确认仅聚焦鼠标 + 键盘**（含 3D 相机漫游所需的锁定捕获模式与原始鼠标输入，不含手柄与 IME 文本输入流）。
4. **文件系统读写边界**：**已确认读写与建目录都提供**（只读 + 元数据查询 + 基础二进制/文本覆写、文件删除与创建目录）。
5. **窗口数量定位**：**已确认聚焦单主窗口**（对象化 `Window` 实例、无隐式全局单例，API 自然兼容多窗口，1.0 聚焦单主窗口生命周期与事件验收）。
6. **无界面/CI 环境下的窗口测试策略**：**已确认认可**（时间/文件系统/输入状态机纯逻辑确定性单测 + 无头/隐藏 `GLFW_NO_API` 窗口与 `NativeWindowHandle` 烟雾测试，无桌面环境优雅返回错误码并按环境跳过桌面断言）。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-21
- **意见**：1. L 级；2. 评估官方预编译包；3. 仅聚焦鼠标+键盘；4. 文件系统读写与建目录都提供；5. 聚焦单主窗口；6. 认可无界面/CI 隐藏窗口测试策略。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-21 | 初版 | 启动阶段 2 REQ-0007，按模板起草 Platform 模块需求卡并提交关卡 1 确认 |
| 2 | 2026-12-21 | 记录关卡 1 确认结论，明确评估 GLFW 官方预编译包及文件系统包含读写与建目录，状态设为 Confirmed | 负责人回复确认 6 项澄清问题，通过需求关卡 |

---
ID: REQ-0006
Version: 2
Title: Core 模块设计与实现
Summary: 设计并实现 MJQEngine Layer 0 Core 运行时模块（数学库、错误处理、断言、日志、内存与分配器接口、基础容器与工具及 POD NativeWindowHandle）
ReadWhen: 处理 REQ-0006 及其方案、任务时
Status: Confirmed
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Level: L
Related: ADR-0001, ADR-0002, ADR-0004, ../../Docs/Architecture/SystemArchitecture.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md, ../../Docs/Standards/CodingStandards.md, ../../Docs/Standards/NamingConventions.md, ../../Docs/Standards/ThirdPartyPolicy.md
---

# REQ-0006 Core 模块设计与实现

> 第 1 节由负责人填写，可以很简短。第 2～6 节由 AI 填写，用于需求关卡确认。S 级任务不强制使用本模板。

## 1. 原始需求（负责人）

> 承接 `AGENTS.md` 当前任务登记（“REQ-0006（Core 模块设计与实现），级别 L（暂定，待启动）”）及负责人指令“继续执行当前任务”，启动阶段 2 首个运行时模块 `Core` 的需求理解、方案设计与后续实现。

## 2. 需求理解（AI 复述）

- **要解决的问题**：目前仓库仅完成了阶段 0～1 的工程骨架、`EngineInfo` 最小占位、编码规范与总体架构蓝图，尚无任何正式引擎业务模块实现。全引擎其余 7 个运行时模块（`Platform`、`RHI`、`Resource`、`Debug`、`Scene`、`Renderer`、`Runtime`）均直接或间接依赖 Layer 0 `Core` 提供的基础设施；若 `Core` 的公共 API、ABI 边界、错误处理与数学约定未先定型，后续模块将无法推进。
- **背景**：
  - `ProjectOverview.md` 第 7 节将阶段 2（运行时核心）的目标定为实现平台层、核心库、RHI + OpenGL 后端、基础渲染、资源与场景，直至天空盒模板项目可运行。
  - `Scope.md` 第 2 节规定 1.0 `Core` 模块包含：日志、断言、内存管理、数学库、基础容器与工具、错误处理；同时要求避免可变全局状态和隐式单例依赖。
  - `SystemArchitecture.md` 与 `ADR-0004` 确立 `Core` 为 Layer 0 模块（CMake 目标 `MJQCore` / `MJQ::Core`，无其他引擎模块依赖），要求提供数学类型、基础容器/视图、内存与分配器接口、显式注入日志器、断言、`Result`/错误码及纯 POD `NativeWindowHandle`，并严格遵守无异常/RTTI（E1 `noexcept`）及零 `C4251` 风险的动态库 ABI 约束。
  - `CodingStandards.md` 第 5.5 节明确标志位枚举的位运算辅助宏或模板由 `Core` 模块统一提供。
- **目标**：通过阶段 1 需求确认、阶段 2 技术调研/候选方案对比/外部交叉评审及 `ADR` 转写，在阶段 3～5 设计并交付完整可编译、通过静态与动态单元测试、`ConsumerTest` 及代码/文档检查的 `MJQ::Core` 模块，并同步交付 `Docs/Architecture/Modules/Core.md` 与台账更新。

## 3. 范围

- **包含**：
  1. **3D 数学库**：标量常量/角度转换/插值/近似比较、向量（`Vec2`、`Vec3`、`Vec4`）、矩阵（`Mat3`、`Mat4`）、四元数（`Quat`）、基础几何与变换构造（平移、旋转、缩放、`LookAt`、透视/正交投影及包围盒等）。
  2. **错误处理**：`ErrorCode` / `Error` 模型与无异常 `Result<T>` / `Result<void>` 类型，满足 E1 `noexcept` 契约与单聚合动态库 ABI 约定。
  3. **断言与诊断宏**：分级断言（Debug 断言、Verify/Check、不可达标记）及可显式注入的断言失败处理器，不引入隐式全局可变单例违例。
  4. **日志系统**：显式注入的 `Logger` / `LogSink` 接口与日志级别控制，明确线程安全说明与动态库 ABI 隔离，不含隐式全局可变单例。
  5. **内存管理与分配器接口**：`Allocator` 抽象接口、默认系统分配器及常用轻量分配器（如对齐分配、Linear/Arena 或 Pool 分配器，具体取舍在阶段 2 方案中论证确定）。
  6. **基础容器与实用工具**：强类型世代句柄模板（支撑 `Resource`/`RHI`/`Scene`）、标志位枚举位运算模板（`CodingStandards.md` §5.5）、非拷贝/非移动语义工具、哈希/对齐/字节大小辅助及必要的轻量容器/视图工具。
  7. **跨模块原生窗口句柄**：纯 POD `NativeWindowHandle`（仅含 `void*`/`std::uintptr_t` 原生句柄，供 `Platform` 输出与 `RHI` 消费，对齐 `SystemArchitecture.md` §2 与 §5.1）。
  8. **兼容性、测试与文档**：现有 `EngineInfo` 最小占位的保留或平滑演进；静态库与单聚合动态库（`MJQEngine.dll`）Catch2 单元测试与 `ConsumerTest` 验证；`Docs/Architecture/Modules/Core.md`、`FeatureCapabilities.md` 与 `AGENTS.md` 更新。
- **不包含**：
  1. 窗口创建、键盘/鼠标输入、高精度时钟与文件系统 I/O（属于 `Platform`）。
  2. 图形 API 抽象、上下文管理、着色器或 GPU 对象（属于 `RHI` / `Renderer`）。
  3. 资产加载、格式解码与资产缓存语义（属于 `Resource`）。
  4. 帧性能统计汇总与调试几何收集缓冲（属于 `Debug`）。
  5. 完整任务系统与线程池（属于 1.0 之后候选方向，见 `Scope.md` §3）。
  6. 任何隐式全局可变单例。
- **是否在 `Scope.md` 范围内**：是。严格落在 `Scope.md` 第 2 节定义的 1.0 `Core` 职责范围内，并遵守 `SystemArchitecture.md` Layer 0 边界。

## 4. 验收标准

1. 本需求卡经负责人确认，通过关卡 1（需求关卡）。
2. 产出 `Work/Proposals/PROP-0006-CoreModule.md`（如涉及引入第三方库，另附 `Work/Proposals/PROP-0006-ThirdParty-<Lib>.md`），对关键技术决策点给出 2～3 个候选方案及客观对比，经外部独立模型交叉评审与负责人批准（关卡 2），并转写为 `Docs/Decisions/ADR-xxxx-CoreModule.md`。
3. 完成实施计划（`ImplementationPlan.md`、`TaskList.md`、`TestPlan.md`）并获得关卡 3 授权后，在 `Source/Core/` 实现全部已批准的 `Core` 子系统，且不破坏 `SystemArchitecture.md` 单向 DAG（`MJQCore` 零引擎内部模块依赖）。
4. 在 `windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库 `MJQEngine.dll`）的 Debug/Release 构型下无警告编译通过（零 MSVC `C4251` 警告，无异常/RTTI 违例）。
5. 公共头文件（`Source/Core/Include/MJQ/Core/`）保持纯 ASCII、自包含、无 `<windows.h>` 等平台原生头或第三方头污染，且所有公共 API 具备符合规范的英文 Doxygen 注释。
6. 静态模式与动态模式 Catch2 单元测试及 `ConsumerTest` 安装端到端测试全部通过；`Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 全部通过。
7. 交付 `Docs/Architecture/Modules/Core.md`、更新 `Docs/Project/FeatureCapabilities.md` 与 `Work/Deliveries/CoreModule/` 交付报告，并通过关卡 4（交付关卡）验收。

## 5. 约束与影响

- **技术约束**：
  - 遵循 `ADR-0001`（`MJQCore` / `MJQ::Core` 目标结构、`ThirdParty/` 源码管理与作用域隔离、`MJQ::Engine` 对外安装面）。
  - 遵循 `ADR-0002` 与 `CodingStandards.md` / `NamingConventions.md`（C++20、`MJQ::Core` 零缩进命名空间、Allman 大括号、E1 无异常/RTTI、`noexcept`、跨 ABI `enum class` 显式底层类型与宏冲突规避、英文 Doxygen 注释）。
  - 遵循 `ADR-0004` 与 `SystemArchitecture.md`（Layer 0 零依赖、凡含任一 `MJQ_ENGINE_API` 函数的类型成员仅限 POD/不透明指针/句柄、`std::span`/`std::string_view` 仅作调用期参数、无 `I` 前缀、无隐式全局可变状态）。
  - 遵循 `ThirdPartyPolicy.md`（若阶段 2 方案拟引入任何第三方库，须按 `AI/Templates/ThirdPartyEvaluation.md` 专项评估并随方案一并审批）。
- **受影响的模块**：`Source/Core/`、`Source/CMakeLists.txt`、`Tests/`、`Docs/Architecture/Modules/Core.md`、`Docs/Decisions/`、`Docs/Project/FeatureCapabilities.md`、`AGENTS.md` 与 `Work/`（注：当前阶段 1 仅在 `Work/Requests/` 起草需求卡，待后续关卡批准授权后再改动其余目录）。
- **性能要求**：数学库与基础工具应尽量支持 `constexpr` 与内联，避免不必要的虚函数与堆分配；`Result`/错误传递零异常开销；日志低于当前级别或未启用时避免不必要的字符串格式化开销。
- **任务级别**：L（暂定）。理由：`Core` 是阶段 2 首个运行时模块，其数学约定、错误处理模型、内存/日志/句柄接口将作为全引擎 7 个上层模块的公共基础与 ABI 契约，且可能涉及第三方库选型评估，按 `AI/Workflow.md` 第 3 节应执行完整四道关卡与外部交叉评审。

## 6. 待澄清的问题

1. **任务级别确认**：**已确认维持 L 级**（完整四道关卡 + 外部独立模型交叉评审 + 转写 `ADR`）。
2. **数学库策略偏好**：**已确认全自研轻量 C++20 数学库**（零第三方依赖）。
3. **日志系统策略偏好**：**已确认自研轻量可注入日志系统**（零第三方依赖）。
4. **内存与容器深度定位**：**已确认轻量版**（`Allocator` 接口 + 常用轻量分配器 + 世代句柄/标志位/工具，不自研全套 STL 替代容器）。
5. **3D 数学坐标系与矩阵约定偏好**：**已确认交由阶段 2 调研对比后推荐**。
6. **现有 `EngineInfo.h` 占位接口去留**：**已确认在重构中整合/替换**。

## 7. 需求确认结论（负责人）

- **结论**：Confirmed（通过关卡 1）
- **日期**：2026-12-18
- **意见**：1. L 级；2. 自研数学库；3. 自研日志；4. 轻量版；5. 后续调研对比后推荐；6. 在重构中整合/替换。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-18 | 初版 | 启动阶段 2 REQ-0006，按模板起草需求卡并提交关卡 1 确认 |
| 2 | 2026-12-18 | 记录关卡 1 确认结论，状态设为 Confirmed | 负责人确认 L 级、全自研数学与日志、轻量内存/容器、数学约定后续推荐及重构整合替换 `EngineInfo.h` |

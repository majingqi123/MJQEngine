---
Title: Platform 模块 实施计划
Summary: 按 PROP-0007 v5 与 ADR-0006 分步实施 GLFW 3.5.1 隔离接入、Layer 1 Platform 模块、双模式构建测试、独立七维度代码审查及文档交付
ReadWhen: 实施 Platform 模块时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-22
Related: REQ-0007, PROP-0007, ADR-0006
---

# Platform 模块 实施计划

## 1. 依据

- **需求**：`REQ-0007`（版本 2，Confirmed）
- **方案**：`PROP-0007`（版本 5，Approved）、`PROP-0007-ThirdParty-GLFW`（Final）与 `ADR-0006`（Approved）
- **授权**：2026-12-21 负责人确认通过关卡 3（“继续开发”），授予权限等级 **L2 开发**；允许修改的范围严格限于第 3 节清单。

## 2. 实施步骤

按顺序列出主要步骤，具体拆分、依赖与验收标准见 `Work/Tasks/PlatformModule/TaskList.md`：

1. **GLFW `3.5.1` 裁剪入库与双模式 CMake 闭环（T01）**：先用上游原始 `CMakeLists.txt` 试配置，再裁剪保留 84 个必需文件（含 `deps/wayland/` 与 `LICENSE.md`）入库 `ThirdParty/GLFW/` 并编写 `Upstream.md`；更新 `CMake/{Dependencies,PackageConfig,MJQEngineConfig.cmake.in}` 与 `Source/CMakeLists.txt`，完成 `Platform` 最小空壳的静态/动态编译、`cmake --install` 与导出闭环验证。
2. **错误码与高精度时间（T02）**：实现 `PlatformError.h`/`.cpp`（`256..263` 错误码映射）与 `Time.h`/`.cpp`/`Platform/Win32/TimeWin32.cpp`（独立于 `glfwInit()` 的 `Clock` 与默认 `0.25s` 钳制的 `FrameTimer`）。
3. **零异常 UTF-8 文件系统（T03）**：实现 `FileSystem.h`/`.cpp`/`Platform/Win32/FileSystemWin32.cpp`（无状态默认 `Core::SystemAllocator`、4 成员 `ByteBuffer`/`Utf8String` ABI、UTF-8 校验与可选 BOM 剥离、Win32 `\\?\`/`\\?\UNC\` 长路径 I/O、读写删/幂等建目录与路径运算）。
4. **冻结键鼠枚举与帧级输入状态机（T04）**：实现 `InputTypes.h`（121 项冻结 `KeyCode`、`MouseButton`、`KeyModifiers`、`CursorMode`）与 `InputState.h`/`.cpp`（定长 POD 3 比特边沿状态机、越界/`Unknown` 防护、`GLFW_REPEAT` 过滤、失焦与重获焦锚点重置）。
5. **`PlatformSystem` 与 `GLFW_NO_API` `Window`（T05）**：实现 `PlatformSystem.h`/`.cpp`（CAS 单实例守卫、16 字节对齐头 `GLFWallocator` 桥接、`Logger` 错误回调、`Null`/`Win32` 后端）与 `Window.h`/`.cpp`（`Impl*` 稳定地址、`GWLP_HINSTANCE` 原生句柄、单次 `PollEvents()` 驱动、Raw Motion `Locked` 光标模式）及聚合头 `Platform.h`。
6. **测试矩阵、`ConsumerTest` 与导出符号核验（T06）**：编写 `Tests/Platform/{TimeTests,FileSystemTests,InputTests,WindowTests}.cpp`，扩展 `Tests/ConsumerTest/Main.cpp`，完成 Static/Shared × Debug/Release/RelWithDebInfo 全量构建、`ctest`、`ConsumerTest` 及动态 `MJQEngine[d].dll` `dumpbin /EXPORTS` 零 `glfw*` 导出符号核验。
7. **门禁清零、独立七维度代码审查与交付（T07）**：通过 `Scripts/CheckCode.py --all` 全部检查；交由独立上下文审查者按 `AI/Roles/Reviewer.md` 七维度标准执行代码审查与整改闭环（最多 3 轮）；编写 `Docs/Architecture/Modules/Platform.md`，更新 `FeatureCapabilities.md`、`Glossary.md`、`AGENTS.md` 及 `Work/Deliveries/PlatformModule/` 交付报告提交关卡 4 验收。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `ThirdParty/GLFW/**` | 裁剪后 GLFW `3.5.1` 上游源码（84 个文件）与 `Upstream.md`（如需本地补丁含 `Patches/*.patch`） |
| 新增 | `Source/Platform/Include/MJQ/Platform/{PlatformError.h,PlatformSystem.h,InputTypes.h,InputState.h,Window.h,Time.h,FileSystem.h,Platform.h}` | `Platform` 全部公共头文件（纯 ASCII、自包含、零 `<GLFW/...>`/`<windows.h>`） |
| 新增 | `Source/Platform/Src/{PlatformError.cpp,PlatformSystem.cpp,Window.cpp,InputState.cpp,Time.cpp,FileSystem.cpp}`、`Source/Platform/Src/Platform/Win32/{TimeWin32.cpp,FileSystemWin32.cpp}` | `Platform` 实现文件（如需内部私有头仅置于 `Source/Platform/Src/`） |
| 新增 | `Tests/Platform/{TimeTests.cpp,FileSystemTests.cpp,InputTests.cpp,WindowTests.cpp}` | `Platform` 各子系统 Catch2 单元测试 |
| 新增 | `Docs/Architecture/Modules/Platform.md` | `Platform` 模块架构与 API 说明文档 |
| 新增 | `Work/Deliveries/PlatformModule/{DevelopmentReport.md,AutomatedTestReport.md,ManualTestGuide.md}` | 阶段 5 交付报告、测试报告与人工验证指南 |
| 修改 | `CMake/Dependencies.cmake`、`CMake/PackageConfig.cmake`、`CMake/MJQEngineConfig.cmake.in` | 隔离接入 GLFW（`CACHE ... FORCE`）、安装 `Platform/Include`、静态导出三目标与 `find_dependency(Threads)` |
| 修改 | `Source/CMakeLists.txt` | 新增 `MJQPlatform` / `MJQ::Platform` 并合入双模式 `MJQEngine` |
| 修改 | `Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp` | 注册 `MJQPlatformTests` 并扩展端到端消费测试 |
| 修改 | `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md` | 同步模块状态、术语与文档索引 |
| 修改 | `Work/Tasks/PlatformModule/{ImplementationPlan.md,TaskList.md,TestPlan.md}` | 实施过程中同步真实任务状态 |

**明确禁止修改**：`Source/Core/**`（零修改 `Core` 模块）、`.clang-format`、`.clang-tidy`、`.github/workflows/CI.yml`。不在此表中的文件不得修改；确需修改时先停下来说明原因。

## 4. 接口变化

- 新增 `MJQ::Platform` 全套正式公共 API（`ADR-0006`、`PROP-0007` v5 §5.1–§5.4）；
- 零修改 `MJQ::Core` 现有公共 API；
- 公共头文件零 `<GLFW/...>`、零 `<windows.h>`、零 `std::string_view`/`std::span` 成员或导出返回值。

## 5. 测试

覆盖 Static/Shared × Debug/Release/RelWithDebInfo 全量构建与 `ctest`、双模式 `GWLP_HINSTANCE` 断言、`Null` 后端全量必跑、安装后 `ConsumerTest`、`dumpbin /EXPORTS` 零 `glfw*` 核验及 `CheckCode.py` / `CheckDocs.py` 全量门禁，详细用例见 `Work/Tasks/PlatformModule/TestPlan.md`。

## 6. 风险与回退

- **静态 `OBJECT` 导出受限**：按 `ADR-0006` §5.1 回退为 `GLFW_LIBRARY_TYPE=STATIC`，静态模式下 `glfw` 仅作 `MJQPlatform` 的 `$<LINK_ONLY:...>` 内部导出依赖，禁装 GLFW 头文件或 `glfw3Config.cmake`。
- **双模式聚合或 `clang-tidy` 告警**：遵循 `AI/Workflow.md` §7.2，同一根因问题自动修复最多 **3 次**、独立审查整改最多 **3 轮**；达到上限仍未解决则立即停止并输出 `FailureReport.md`。
- **第三方双提交留痕**：若需提交，按 `ThirdPartyPolicy.md` §2.2 先原样保留未改动上游裁剪源码，再单独记录本地补丁（L3 须经负责人同意）。

## 7. 文档影响预估

- 新增 `Docs/Architecture/Modules/Platform.md`；
- 更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`AGENTS.md`（进度与文档索引）。

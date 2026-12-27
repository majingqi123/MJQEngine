---
Title: Runtime 模块实施计划
Summary: REQ-0013 Runtime 模块分阶段实施步骤、允许修改文件范围、风险控制与回退思路
ReadWhen: 实施 REQ-0013 Runtime 模块或中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0013, PROP-0013, ADR-0012
---

# Runtime 模块实施计划

## 1. 目标与基准

- **需求**：[REQ-0013](../../Requests/REQ-0013-RuntimeModule.md)（Version 2，Confirmed）
- **方案与决策**：[PROP-0013](../../Proposals/PROP-0013-RuntimeModule.md)（Version 3，Approved）、[ADR-0012](../../../Docs/Decisions/ADR-0012-RuntimeModule.md)（Approved）
- **授权等级**：L2 开发权限（不含提交/推送）。

## 2. 允许修改的文件范围

- `Source/Runtime/**`（新增）
- `Source/CMakeLists.txt`
- `CMake/PackageConfig.cmake`
- `Examples/SkyboxApp/**`（新增）、`Examples/CMakeLists.txt`
- `Tests/Runtime/**`（新增）、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp`
- `Docs/Decisions/ADR-0012-RuntimeModule.md`（新增）
- `Docs/Architecture/Modules/Runtime.md`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`（交付前更新）
- `AGENTS.md`（文档索引自动更新；验收后更新当前任务）
- `Work/**`

**严禁修改**：`Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Renderer/` 全部文件。

## 3. 实施步骤

1. **阶段 A（决策与计划）**：批准 `PROP-0013`、转写 `ADR-0012`、建立 `ImplementationPlan.md` 与 `TaskList.md`。
2. **阶段 B（核心实现与构建接入）**：编写 6 个公共头文件与 5 个实现文件，接入 `Source/CMakeLists.txt` 与 `CMake/PackageConfig.cmake`。
3. **阶段 C（示例与测试）**：新增 `Examples/SkyboxApp`、`Tests/Runtime/{RuntimeCpuTests,RuntimeLifecycleTests}.cpp`，注册 `MJQRuntimeTests`，更新 `Tests/ConsumerTest/Main.cpp`。
4. **阶段 D（全套门禁验证）**：执行静态与共享多构型（Debug/Release/RelWithDebInfo）编译、全量 `ctest`、安装 + `ConsumerTest`、`CheckCode.py`、`GenerateDocIndex.py`、`CheckDocs.py`。
5. **阶段 E（独立代码审查与交付）**：向负责人请示发起阶段 4 异源模型独立代码审查，闭环后补齐 `Docs/Architecture/Modules/Runtime.md` 与 `Work/Deliveries/RuntimeModule/`，提交关卡 4 验收。

## 4. 风险与回退思路

- **风险 1**：MSVC 静态/共享构建下 `MJQ_ENGINE_API` 导出或 `C4251` 警告。应对：`EngineContext` 仅含 `Impl*`，公共头文件无 STL 成员，所有跨 ABI 枚举显式底层类型。
- **风险 2**：最小化/销毁顺序倒置。应对：复用统一逆序清理函数，`RenderFrame` 早退前消费 `DrainEvents` 且无论成败均执行 `FlushRetired()`。
- **风险 3**：无显示/OpenGL 4.3 环境测试失败。应对：GPU/Headless 与最小化 Win32 窗口用例沿用项目既有 `ContextCreationFailed`/`UnsupportedVersion` SKIP 策略。
- **回退思路**：因零修改下层 7 个模块源码，若出现阻断性问题可精确回退 `Source/Runtime/` 及 CMake/Tests/Examples 增量改动，不影响已有模块基线。

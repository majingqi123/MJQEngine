---
Title: Runtime 模块任务列表
Summary: REQ-0013 Runtime 模块的任务拆分、依赖、允许修改范围与实时进度
ReadWhen: 实施 REQ-0013 Runtime 模块或中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0013, PROP-0013, ADR-0012, ImplementationPlan.md
---

# Runtime 模块任务列表

| 编号 | 任务 | 依赖 | 允许修改范围 | 验收标准 | 状态 |
|---|---|---|---|---|---|
| T01 | 批准 `PROP-0013`、转写 `ADR-0012`、建立计划与任务列表 | — | `Work/Proposals/PROP-0013-RuntimeModule.md`, `Docs/Decisions/ADR-0012-RuntimeModule.md`, `Work/Tasks/RuntimeModule/*` | 文件就绪且元数据符合规范 | 已完成 |
| T02 | 编写 `Source/Runtime/Include/` 6 个公共头文件（含 `<MJQ/Engine.h>`） | T01 | `Source/Runtime/Include/**` | 纯 ASCII、自包含、英文 Doxygen、零 `C4251`、E1 `noexcept` | 已完成 |
| T03 | 编写 `Source/Runtime/Src/` 实现文件（错误码、帧提取器、`EngineContext`、方式 A `Run`） | T02 | `Source/Runtime/Src/**` | 严格遵守 `ADR-0012` 生命周期、防重入、提取映射与零堆分配 | 已完成 |
| T04 | 接入 `Source/CMakeLists.txt` 与 `CMake/PackageConfig.cmake` | T03 | `Source/CMakeLists.txt`, `CMake/PackageConfig.cmake` | 静态/共享目标与头文件安装规则完整 | 已完成 |
| T05 | 新增 `Examples/SkyboxApp` 并更新 `Examples/CMakeLists.txt` | T04 | `Examples/SkyboxApp/**`, `Examples/CMakeLists.txt` | 使用 `<MJQ/Engine.h>`，纯色天空盒+相机+调试线+ESC 退出 | 已完成 |
| T06 | 新增 `Tests/Runtime/` 测试并更新 `Tests/CMakeLists.txt` 与 `Tests/ConsumerTest/Main.cpp` | T04 | `Tests/Runtime/**`, `Tests/CMakeLists.txt`, `Tests/ConsumerTest/Main.cpp` | 覆盖配置、错误码、提取映射、生命周期、重入、最小化、`Cubemap` 与 SDK 消费 | 已完成 |
| T07 | 执行静态/共享 3 构型构建、`ctest`、安装+`ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py` | T05, T06 | 只读验证（如有修复限本任务范围） | 除已知 `TD-0004` 外零警告零失败 | 已完成 |
| T08 | 请示发起阶段 4 异源模型独立代码审查与整改闭环，补齐文档交付物 | T07 | `Docs/**`, `AGENTS.md`, `Work/Deliveries/RuntimeModule/**` | 审查通过、文档同步完成、提交关卡 4 验收 | 已完成 |

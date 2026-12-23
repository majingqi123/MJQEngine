---
Title: Debug 模块任务列表
Summary: REQ-0009（Debug 模块设计与实现）的任务拆分、依赖和当前进度
ReadWhen: 实施 Debug 模块时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0009, PROP-0009, ADR-0008
---

# Debug 模块任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 公共头文件与错误码定义（7 个纯 ASCII 头文件） | 无 | Done |
| T02 | `DebugError`、`DebugContext` 与 `DebugStats` 实现 | T01 | Done |
| T03 | `DebugDraw` 实现（双深度桶、定时衰减、9 类图元与冻结快照） | T01, T02 | Done |
| T04 | CMake 构建与 `PackageConfig` 接入（静态+动态聚合） | T01, T02, T03 | Done |
| T05 | Catch2 单元测试与 `ConsumerTest` 验证 | T04 | Done |
| T06 | 静态/动态构建、`ctest`、`ConsumerTest` 与 `CheckCode.py` 门禁 | T05 | Done |
| T07 | 编写 `Docs/Architecture/Modules/Debug.md` 并停在独立审查前 | T06 | Done |

## 任务详情

### T01 公共头文件与错误码定义

- **输入**：`PROP-0009` v2 §6.1–6.5、`ADR-0008`、`CodingStandards.md`、`NamingConventions.md`
- **输出**：`Source/Debug/Include/MJQ/Debug/{DebugError,DebugTypes,DebugDrawTypes,DebugStatsTypes,ScopedTimer,DebugContext,Debug}.h`
- **允许修改的文件**：上述 7 个头文件
- **验收标准**：100% 纯 ASCII、自包含、全英文 Doxygen、零 STL 导出成员、零 `C4251` 风险、全 `noexcept`、`DebugLineVertex` 含 `is_trivially_copyable`/`sizeof == 16`/`offsetof` 静态断言。
- **备注**：可参照 `Source/RHI/Include/MJQ/RHI/RhiError.h` 风格编写 `DebugError.h`。

### T02 `DebugError`、`DebugContext` 与 `DebugStats` 实现

- **输入**：T01 产出、`PROP-0009` v2 §6.2–6.4
- **输出**：`Source/Debug/Src/{DebugError,DebugContext,DebugStats}.cpp`
- **允许修改的文件**：上述 3 个 `.cpp` 及必要的内部头（若需）
- **验收标准**：`Create()` 检查配置上限与乘积溢出，失败完整回滚零泄漏；帧状态机（`Uninitialized/MovedFrom`、`Idle`、`InFrame`）与 `frameIndex` 自 `1` 起严格合规；`ignoredScopeDepth` 保持溢出栈平衡；时钟回退钳制 `0.0` 并计数；可见 ASCII 过滤；`FormatSummary` 返回值不含 `'\0'`；`LogSummary` 走 `Core::FormatBuffer<1024U>` + `Logger::LogMessage`。
- **备注**：可抽取共享的 `Source/Debug/Src/DebugInternal.h` 放置内部 struct `DebugContext::Impl` 与 `DebugDrawState`/`DebugStatsState` 声明。

### T03 `DebugDraw` 实现

- **输入**：T01、T02 产出、`PROP-0009` v2 §6.4–6.5
- **输出**：`Source/Debug/Src/DebugDraw.cpp`
- **允许修改的文件**：`Source/Debug/Src/DebugDraw.cpp`（及 `DebugInternal.h`）
- **验收标准**：`depthTested`/`overlay` 双桶分离单帧与定时数组（共享配额）；定时线先显示后衰减且使用稳定前移压实（禁用 swap-remove）；整体图元原子写入/丢弃；完整实现 9 类图元（含 `DrawBox` 双重载、`DrawFrustum` 三模式 `ClipDepthMode`）与非有限/非法输入防护；冻结快照仅拷贝当前有效线段且指针稳定至下次 `ExtractDrawSnapshot()`/`Reset()`/销毁。
- **备注**：—

### T04 CMake 构建与 `PackageConfig` 接入

- **输入**：T01–T03 产出、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`
- **输出**：`MJQDebug` / `MJQ::Debug` 目标（静态 `STATIC` / 动态 `OBJECT` 聚合进 `MJQEngine.dll`，`PUBLIC` 仅依赖 `MJQCore`）及安装规则
- **允许修改的文件**：`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`
- **验收标准**：严格沿用现有 `Source/CMakeLists.txt` 统一文件列表风格；`MJQDebug` 零依赖 `Platform`/`RHI`。
- **备注**：—

### T05 Catch2 单元测试与 `ConsumerTest` 验证

- **输入**：T04 产出、`TestPlan.md`
- **输出**：`Tests/Debug/{DebugLifecycleAndOutputTests,DebugStatsTests,DebugDrawTests}.cpp`、`Tests/CMakeLists.txt`（及按需更新 `Tests/ConsumerTest/`）
- **允许修改的文件**：上述测试文件与 `Tests/CMakeLists.txt`、`Tests/ConsumerTest/*`
- **验收标准**：完整覆盖 `TestPlan.md` 中全部自动化用例，无 `sleep`、100% 确定性。
- **备注**：—

### T06 静态/动态构建、`ctest`、`ConsumerTest` 与 `CheckCode.py` 门禁

- **输入**：T05 产出
- **输出**：全部构建、测试与检查零错误零告警通过日志
- **允许修改的文件**：若发现编译警告或 `clang-tidy` 告警，仅在本次授权文件范围内修复
- **验收标准**：`windows-msvc`（静态 Debug/Release/RelWithDebInfo）与 `windows-msvc-shared`（动态 Debug/Release/RelWithDebInfo）零警告编译、`ctest` 全通过、安装后 `ConsumerTest` 通过、`Scripts/CheckCode.py --all` 通过、`Scripts/CheckDocs.py` 与 `Scripts/GenerateDocIndex.py --check` 通过。
- **备注**：—

### T07 编写 `Docs/Architecture/Modules/Debug.md` 并停在独立审查前

- **输入**：T06 全部通过
- **输出**：`Docs/Architecture/Modules/Debug.md`（若按团队分工留至验收后定稿，可先写为 Draft 或在汇报中说明）
- **允许修改的文件**：`Docs/Architecture/Modules/Debug.md`、`Work/Tasks/DebugModule/TaskList.md`
- **验收标准**：文档与实际实现严格一致，通过 `CheckDocs.py` 与 `GenerateDocIndex.py --check`；**停止并等待负责人组织独立代码审查，严禁自行 `git commit` 或 `git push`**。
- **备注**：第 1 轮独立审查结论为不通过；已按 `.CodeReview-DebugModule.md` 完成 R01/R02 必须修改与 R03–R05 建议项整改，等待第 2 轮独立复审。

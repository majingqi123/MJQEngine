---
Title: RHI 显式 Resource Barrier 任务列表
Summary: REQ-0015 的任务拆分、依赖关系与当前实施进度
ReadWhen: 实施 REQ-0015 时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-31
Updated: 2027-01-01
Related: REQ-0015, PROP-0015, ADR-0014
---

# RHI 显式 Resource Barrier 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 新增 `Barrier.h`、错误码 `InvalidBarrier = 526`、`CommandList::ResourceBarrier` 声明与 CMake 登记 | 无 | Done |
| T02 | 升级 `CommandHeader` 编码、实现 `WriteResourceBarrier` 与 `CommandList::ResourceBarrier` | T01 | Done |
| T03 | 实现 `OpenGLSubmit.cpp` 预校验白名单、逐元素 `memcpy` 解码与保守 `glMemoryBarrier` 映射（含编译期 `static_assert` 真值表） | T02 | Done |
| T04 | 补充 `Tests/RHI/RhiCPUUnitTests.cpp` 与 `Tests/RHI/RhiOpenGLTests.cpp` 全部正负面用例 | T03 | Done |
| T05 | 执行静态/共享双形态构建、`ctest`、`ConsumerTest`、`CheckCode.py`、`CheckDocs.py` 与 `GenerateDocIndex.py --check` | T04 | Done |

## 任务详情

### T01 新增公共头文件与错误码

- **输入**：`PROP-0015` v2 §6.1、`ADR-0014`
- **输出**：`Barrier.h`、`RHI.h`、`RhiError.h`、`RhiError.cpp`、`CommandList.h`、`Source/CMakeLists.txt`
- **允许修改的文件**：上述 6 个文件
- **验收标准**：纯 ASCII、零 STL 成员、无宏冲突、`noexcept`、布局 `static_assert` 完整
- **备注**：

### T02 字节流编码升级与 `CommandList::ResourceBarrier`

- **输入**：T01
- **输出**：`CommandEncoder.h`、`CommandList.cpp`
- **允许修改的文件**：上述 2 个文件
- **验收标准**：`CommandHeader` 8 字节且 `reserved == 0`、`WriteCommand` 升为 `uint32_t`、除法防溢出、状态检查先于空 span 判断
- **备注**：

### T03 `OpenGLSubmit` 预校验与保守 `glMemoryBarrier` 映射

- **输入**：T02
- **输出**：`Source/RHI/Src/OpenGL/OpenGLSubmit.cpp`
- **允许修改的文件**：`Source/RHI/Src/OpenGL/OpenGLSubmit.cpp`
- **验收标准**：显式 `switch` 白名单、逐元素 `memcpy` 解码、`Compute*BarrierBits` 编译期 `static_assert` 真值表通过、双路径统一调 `gl.MemoryBarrier`
- **备注**：

### T04 补充 CPU 与 OpenGL 测试

- **输入**：T03
- **输出**：`Tests/RHI/RhiCPUUnitTests.cpp`、`Tests/RHI/RhiOpenGLTests.cpp`
- **允许修改的文件**：上述 2 个文件
- **验收标准**：覆盖 `TestPlan.md` 全部正负面用例，GL 4.3/4.5+ 双路径无 GL 错误
- **备注**：

### T05 全量构建与自动化门禁验证

- **输入**：T04
- **输出**：所有构建、测试与检查日志汇总
- **允许修改的文件**：无（如发现问题回对应任务修复）
- **验收标准**：静态/共享双形态构建与 `ctest`、`ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部 0 错误通过
- **备注**：

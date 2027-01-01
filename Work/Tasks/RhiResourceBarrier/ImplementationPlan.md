---
Title: RHI 显式 Resource Barrier 实施计划
Summary: 按 ADR-0014 在 Source/RHI 与 Tests/RHI 落地 Barrier.h、CommandList::ResourceBarrier、字节流编码升级、O(n) 白名单预校验与保守 glMemoryBarrier 映射
ReadWhen: 实施 REQ-0015 时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-31
Updated: 2027-01-01
Related: REQ-0015, PROP-0015, ADR-0014
---

# RHI 显式 Resource Barrier 实施计划

## 1. 依据

- **需求**：`REQ-0015`（Version 2，`Confirmed`）
- **方案**：`PROP-0015`（Version 2，`Approved`）
- **决策**：`ADR-0014`（`Approved`）
- **授权**：权限等级 L2；允许修改范围见第 3 节。

## 2. 实施步骤

具体任务与验收标准见 `TaskList.md`：

1. **T01 公共头文件与错误码**：新增 `Barrier.h`，更新 `RHI.h`、`RhiError.h`、`RhiError.cpp`、`CommandList.h`、`Source/CMakeLists.txt`。
2. **T02 字节流编码升级与录制接口**：升级 `CommandHeader::payloadBytes` 至 `uint32_t`（含 `reserved == 0U`）、新增 `CommandOpcode::ResourceBarrier`、`WriteResourceBarrier` 与 `CommandList::ResourceBarrier`。
3. **T03 `OpenGLSubmit` 预校验与保守映射**：实现显式 `switch` 白名单校验、逐元素 `memcpy` 解码、`ComputeTextureBarrierBits` / `ComputeBufferBarrierBits` 及编译期 `static_assert` 真值表。
4. **T04 自动化测试编写**：补充 `Tests/RHI/RhiCPUUnitTests.cpp` 与 `Tests/RHI/RhiOpenGLTests.cpp`。
5. **T05 全量构建与门禁验证**：静态/共享双形态构建与 `ctest`、`ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py --check`。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/RHI/Include/MJQ/RHI/Barrier.h` | 纯 POD Barrier 公共头 |
| 新增 | `Docs/Decisions/ADR-0014-RhiResourceBarrier.md` | 已批准 ADR |
| 新增 | `Work/Tasks/RhiResourceBarrier/*` | 实施计划、任务列表、测试计划 |
| 修改 | `Source/RHI/Include/MJQ/RHI/RHI.h` | 聚合 `Barrier.h` |
| 修改 | `Source/RHI/Include/MJQ/RHI/RhiError.h` | 新增 `RhiError::InvalidBarrier = 526` |
| 修改 | `Source/RHI/Include/MJQ/RHI/CommandList.h` | 声明 `CommandList::ResourceBarrier` |
| 修改 | `Source/RHI/Src/RhiError.cpp` | 补充 `InvalidBarrier` 错误字符串 |
| 修改 | `Source/RHI/Src/CommandEncoder.h` | `CommandHeader` 升级与 `WriteResourceBarrier` 声明 |
| 修改 | `Source/RHI/Src/CommandList.cpp` | 实现 `WriteResourceBarrier` 与 `CommandList::ResourceBarrier` |
| 修改 | `Source/RHI/Src/OpenGL/OpenGLSubmit.cpp` | `DecodeHeader`、`PrevalidateSubmit`、`ReplaySubmit` 与映射辅助函数 |
| 修改 | `Source/CMakeLists.txt` | `_mjq_rhi_headers` 增列 `Barrier.h` |
| 修改 | `Tests/RHI/RhiCPUUnitTests.cpp` | CPU 录制、边界、状态错误与错误码单测 |
| 修改 | `Tests/RHI/RhiOpenGLTests.cpp` | GL 4.3/4.5+ 端到端与全量负面预校验测试 |
| 修改 | `AGENTS.md` | 更新当前任务与自动生成的文档索引 |

严禁修改 `Source/Core/`、`Source/Platform/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Renderer/`、`Source/Runtime/`。

## 4. 接口变化

新增公共头文件 `<MJQ/RHI/Barrier.h>`、`RhiError::InvalidBarrier = 526`、`CommandList::ResourceBarrier(...)`；所有既有公共 API 与行为 100% 向后兼容。

## 5. 测试

详见 `TestPlan.md`。

## 6. 风险与回退

仅增量修改 `Source/RHI/` 与 `Tests/RHI/`；如出现重大问题可直接回滚当前分支 `feat/req-0015-rhi-resource-barrier`，不影响 1.0 任何既有模块。

## 7. 文档影响预估

阶段 4/5 验收通过后需同步更新：`Docs/Architecture/Modules/RHI.md`、`Docs/Project/FeatureCapabilities.md`（按需）、`AGENTS.md` 与 `Work/Deliveries/RhiResourceBarrier/`。

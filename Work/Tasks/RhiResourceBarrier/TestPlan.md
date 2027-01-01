---
Title: RHI 显式 Resource Barrier 测试计划
Summary: REQ-0015 的 CPU 单元测试、OpenGL 4.3/4.5+ GPU 集成测试与全量工程门禁范围
ReadWhen: 编写或执行 REQ-0015 的测试时
Status: Completed
Owner: MJQ
Created: 2026-12-31
Updated: 2027-01-01
Related: REQ-0015, PROP-0015, ADR-0014
---

# RHI 显式 Resource Barrier 测试计划

## 1. 测试范围

覆盖 `REQ-0015` v2 验收标准 3～6 及 `PROP-0015` v2 §6～§7 全部契约。

## 2. 自动化测试（AI 独立完成）

| 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| `RHI.BarrierTypesAndError` | 单元（CPU） | `Barrier.h` 常量、布局/POD 断言、`RhiError::InvalidBarrier` 错误码与字符串 | 3, 5 |
| `RHI.CommandListBarrierEncoding` | 单元（CPU） | 混合 Texture+Buffer 批量录制、仅 Buffer 调用、跨 64 KB（`payloadBytes >= 65536`）载荷录制、空 span 合法 no-op、未 `Begin()` / Pass 内调用（含空 span）置粘性错误、`Reset()` 恢复 | 5 |
| `Compute*BarrierBits` `static_assert` | 编译期 | `Undefined -> *`、只读→只读、同态（含写态 WAW）均为 `0U`，写态→不同合法态精确匹配目标 `GL_*_BARRIER_BIT` | 5 |
| `RHI.OpenGL.ResourceBarrierValidPaths` | 集成（GL 4.3 / 4.5+） | 离屏 `ColorAttachment` → `ResourceBarrier` → `ShaderRead` 采样读回像素与零 GL 错误；覆盖 `DepthStencilWrite`/`Read`、`TexCube` 子面、`BufferBarrier` 全范围与子范围、同态/只读 no-op、同 batch 混含 Texture+Buffer（注：OpenGL 对 FBO→采样隐式同步，本用例验证端到端契约而非证明 barrier 同步效果） | 4, 5 |
| `RHI.OpenGL.ResourceBarrierValidation` | 集成（GL 4.3 / 4.5+） | 悬空/销毁后/跨设备句柄、`afterState == Undefined`、`Present`、Buffer `ShaderRead`、`0xFFFFU` 非法枚举、深度/颜色格式错配、Usage 不匹配、mip/layer 越界（含 `0xFFFFFFFF`/`UINT32_MAX-1`/`count==0`）、buffer offset/size 越界与溢出边界、Pass 内禁调 | 5 |
| 静态/共享双形态构建与 `ctest` | 回归 | `windows-msvc` / `windows-msvc-shared` 全量编译与单测通过 | 4, 6 |
| `Tests/ConsumerTest` | 端到端 | SDK 安装与消费端链接 `Barrier.h` 验证 | 3, 6 |
| `CheckCode.py` / `CheckDocs.py` / `GenerateDocIndex.py --check` | 门禁 | 格式、E1 词法禁令、`clang-tidy`、文档元数据与索引零错误 | 3, 6 |

## 3. 自动化辅助测试（AI 执行并分析）

无（`REQ-0015` 不涉及新增可视化场景，仅通过 `RHI` 离屏像素读回验证）。

## 4. 人工测试（负责人）

无需专门人工视觉验收；交付时随 `DevelopmentReport.md` 提交关卡 4 复核。

## 5. 性能测试

无专项基准测试要求；通过代码审查确认稳态录制零堆分配、`Submit` 预校验保持 O(n)。

## 6. 测试环境

Windows 10/11 x64，VS 2022（MSVC 14.44+），Ninja Multi-Config，支持 OpenGL 4.3 / 4.5+ Core 的 GPU 驱动。

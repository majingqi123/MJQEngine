---
Title: RHI 显式 Resource Barrier 开发报告
Summary: REQ-0015 实际完成内容、改动清单、与方案的非实质偏差、两轮独立代码审查记录及文档影响评估
ReadWhen: 验收 REQ-0015 时；追溯 RHI 显式 Resource Barrier 实施过程时
Status: Accepted
Owner: MJQ
Created: 2027-01-01
Updated: 2027-01-01
Related: REQ-0015, PROP-0015, ADR-0014
---

# RHI 显式 Resource Barrier 开发报告

## 1. 完成情况

| 验收标准（`REQ-0015` v2） | 结果 | 证据 |
|---|---|---|
| 1. 需求卡经负责人确认，通过关卡 1 | 满足 | `Work/Requests/REQ-0015-RhiResourceBarrier.md` v2（`Confirmed`） |
| 2. 完成技术方案（含成熟引擎对标与异源交叉评审）并获批，转写 `ADR-0014` | 满足 | `Work/Proposals/PROP-0015-RhiResourceBarrier.md` v2（经 `Claude Sonnet 5.5` 交叉评审并获批准）、`Docs/Decisions/ADR-0014-RhiResourceBarrier.md`（`Approved`） |
| 3. 公共头文件 100% 纯 ASCII、零平台/第三方头泄漏、零 STL 成员（零 `C4251`）、全 `noexcept` 且符合 `ADR-0002` E1 | 满足 | 独立代码审查维度 2 字节级核查确认 0 非 ASCII 字节；`Barrier.h` 含 `is_trivially_copyable_v` / `is_standard_layout_v` / `sizeof` 静态断言；`CheckCode.py --all` 0 issues |
| 4. 其他 7 个运行时模块均零修改，1.0 现有渲染与示例行为向后兼容 | 满足 | `git diff --stat` 确认仅修改 `Source/RHI/`、`Source/CMakeLists.txt`、`Tests/RHI/`；静态与共享双形态全量 `ctest` 均 116/116 通过 |
| 5. CPU 单元测试与 OpenGL 4.3/4.5+ 双路径 GPU 测试覆盖全部正常/负面/边界场景并全部通过 | 满足 | `RHI.BarrierTypesAndError`、`RHI.CommandListBarrierEncoding`、`RHI.OpenGL.ResourceBarrierValidPaths`（GL 4.3/4.5+ 真实采样读回 + 零 GL 错误）、`RHI.OpenGL.ResourceBarrierValidation`（全量白名单/句柄/边界负面断言）双形态全部通过；见 `AutomatedTestReport.md` |
| 6. 静态/共享双形态构建与 `ctest`、`Tests/ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部通过，并完成阶段 4 独立代码审查闭环 | 满足 | 见 `AutomatedTestReport.md` 与本文档 §4 |

## 2. 改动内容

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/RHI/Include/MJQ/RHI/Barrier.h` | 纯 POD 公共头文件（`kAllMipLevels`、`kAllArrayLayers`、`kWholeBufferSize`、`ResourceState`、`TextureSubresourceRange`、`TextureBarrier`、`BufferBarrier` 及布局 `static_assert`） |
| 新增 | `Docs/Decisions/ADR-0014-RhiResourceBarrier.md` | 已批准 ADR，沉淀 `PROP-0015` v2 决策与交叉评审结论 |
| 新增 | `Work/Tasks/RhiResourceBarrier/{ImplementationPlan,TaskList,TestPlan}.md` | 实施计划、任务列表与测试计划 |
| 新增 | `Work/Deliveries/RhiResourceBarrier/{DevelopmentReport,AutomatedTestReport}.md` | 交付报告与自动测试报告 |
| 修改 | `Source/RHI/Include/MJQ/RHI/RHI.h` | 按字母序聚合 `<MJQ/RHI/Barrier.h>` |
| 修改 | `Source/RHI/Include/MJQ/RHI/RhiError.h` | 新增 `RhiError::InvalidBarrier = 526` |
| 修改 | `Source/RHI/Include/MJQ/RHI/CommandList.h` | 声明批量 `CommandList::ResourceBarrier(...)` |
| 修改 | `Source/RHI/Src/RhiError.cpp` | 补充 `InvalidBarrier` 错误字符串 |
| 修改 | `Source/RHI/Src/CommandEncoder.h` | `CommandOpcode::ResourceBarrier = 13`、`CommandHeader` 升为 8 字节（`reserved == 0` + `uint32_t payloadBytes`）、声明 `WriteResourceBarrier` |
| 修改 | `Source/RHI/Src/CommandList.cpp` | `WriteCommand` 升为 `uint32_t`、实现除法防溢出的 `WriteResourceBarrier` 与 `CommandList::ResourceBarrier`（状态检查先于空 span 判断） |
| 修改 | `Source/RHI/Src/OpenGL/OpenGLSubmit.cpp` | `DecodeHeader` 校验 `reserved == 0U`、显式 `switch` 白名单校验、逐元素 `std::memcpy` 解码、`Compute*BarrierBits` 编译期 `static_assert` 真值表与保守 `gl.MemoryBarrier` 发射 |
| 修改 | `Source/CMakeLists.txt` | `_mjq_rhi_headers` 增列 `Barrier.h` |
| 修改 | `Tests/RHI/RhiCPUUnitTests.cpp` | 新增 `RHI.BarrierTypesAndError`、`RHI.CommandListBarrierEncoding`（含跨 64 KB、空 span 与粘性错误） |
| 修改 | `Tests/RHI/RhiOpenGLTests.cpp` | 新增 `RHI.OpenGL.ResourceBarrierValidPaths`（GL 4.3/4.5+ 采样读回 + 零 GL 错误）与 `RHI.OpenGL.ResourceBarrierValidation`（全量正负面边界） |
| 修改 | `AGENTS.md` | 更新“当前任务”与自动生成文档索引（56 entries） |

**零修改模块**：`Source/Core/`、`Source/Platform/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Renderer/`、`Source/Runtime/`。

## 3. 与方案的偏差

- **无实质性偏离**（公共 API/ABI、模块依赖、生命周期与验收标准均严格对齐 `PROP-0015` v2 与 `ADR-0014`）。
- **内部非实质实现细节**：`ComputeTextureBarrierBits` 与 `ComputeBufferBarrierBits` 放在 `OpenGLSubmit.cpp` 匿名命名空间内，以 `constexpr` + 编译期 `static_assert` 直接验证全量真值表，避免为单元测试向外暴露私有符号而影响 `MJQEngine.dll` 导出边界。

## 4. 独立代码审查记录

- **审查方式**：独立只读新会话（Antigravity，严格按 `AI/Roles/Reviewer.md` 七维度清单执行）
- **审查基准与范围**：`REQ-0015` v2、`PROP-0015` v2、`ADR-0014`、`ADR-0002`、`ADR-0004`、`ADR-0007`；实际核查 `feat/req-0015-rhi-resource-barrier` 相对 `main`（`e49d7b5`）的全部 11 个修改文件及新增文件，共 **2 轮**
- **审查结论**：第 1 轮 `不通过`（生产代码零缺陷，阻断项为新增测试未复用 `CreateDeviceOrSkip`）→ 第 2 轮复审 **`修改后通过`**（`R01`–`R06` 全部真实闭环，无新缺陷）
- **问题与整改记录**：

| 编号 | 维度 | 严重程度 | 问题摘要 | 处理结果 |
|---|---|---|---|---|
| `R01` | 维度 3 / 7 | 必须修改 | 新增 2 个 GPU 测试未复用 `CreateDeviceOrSkip`，无 GPU CI 下会直接失败 | 已修复并复验（改为 `GENERATE(GL43, GL45)` + `CreateDeviceOrSkip`） |
| `R02` | 维度 7 | 建议修改 | 新增用例标签为 `[RHI][OpenGL]`，与同文件其余用例 `[RHI][GPU]` 不一致 | 已修复并复验（统一为 `[RHI][GPU]`） |
| `R03` | 维度 1 / 7 | 建议修改 | `ResourceBarrierValidPaths` 未挂载 `CountingLogSink` 断言零 GL 错误，且 Pass 2 未实际采样 `colorTex` | 已修复并复验（开启 validation 并断言 `sink.GetErrorCount() == 0U`，Pass 2 真实采样 `colorTex` 读回绿色像素） |
| `R04` | 维度 7 | 建议修改 | `ResourceBarrierValidation` 遗漏 `BufferHandle` 校验、`beforeState` 非法值及 `arrayLayerCount` 边界 | 已修复并复验（补齐全部三类负面断言） |
| `R05` | 维度 6 | 建议修改 | `TaskList.md` `T05` 标为 `Done` 时 `Tests/ConsumerTest` 尚未执行 | 已修复并复验（已补跑静态/共享双形态 `cmake --install` + `ConsumerTest` 并确认 `Barrier.h` 安装存在） |
| `R06` | 维度 6 / 7 | 可选 | 两处大批量测试使用函数内 `static TextureBarrier largeBatch[2048]` | 已修复并复验（改用 `const std::vector<TextureBarrier>(2048U, ...)`） |

## 5. 文档影响评估

- **结论**：需要更新文档。
- **已更新**：
  - `Docs/Decisions/ADR-0014-RhiResourceBarrier.md`（方案批准后转写生效）
  - `Docs/Architecture/Modules/RHI.md`（补充 `Barrier.h`、`RhiError::InvalidBarrier = 526`、`CommandList::ResourceBarrier(...)` 与保守 `glMemoryBarrier` 契约说明）
  - `Docs/Project/FeatureCapabilities.md`（新增阶段 4 演进能力表并登记 Layer 1 `RHI` 显式 Resource Barrier）
  - `AGENTS.md`（自动刷新文档索引至 56 项，并更新“当前任务”为“等待负责人提出下一个需求”）

## 6. 遗留问题

无新增技术债务。按 `ADR-0014`：
- `CopySrc` / `CopyDst` 的端到端测试待后续 `CopyBuffer`/`CopyTexture` 指令需求落地时补充；
- `Present` 枚举值预留给未来 `SwapChain` 屏障扩展；
- Buffer `ShaderRead` 待未来 Compute / SSBO 需求引入。

## 7. 其他交付物

- 自动测试报告：`AutomatedTestReport.md`
- 人工测试说明：不适用（本需求不涉及可视化交互变化）
- 截图：不适用
- 性能报告：不适用（稳态录制零堆分配、`Submit` 预校验保持 O(n)）

## 验收结论（负责人）

- **结论**：通过
- **日期**：2027-01-01
- **意见**：验收通过

---
ID: ADR-0014
Title: RHI 显式 Resource Barrier 与资源状态抽象
Summary: 确定在 Layer 1 RHI 引入高层语义 ResourceState、独立 Barrier.h 与批量 CommandList::ResourceBarrier 原语，在 OpenGL 4.3/4.5+ 双路径以 O(n) 白名单预校验与保守 glMemoryBarrier 落地，零隐式状态机
ReadWhen: 设计或实现 RHI Barrier、Render Graph、Vulkan 或 DirectX 12 后端同步与资源状态转换时
Status: Approved
Owner: MJQ
Created: 2026-12-31
Updated: 2026-12-31
Related: PROP-0015, REQ-0015, ADR-0002, ADR-0004, ADR-0007, ../Architecture/Modules/RHI.md, ../Project/Roadmap.md
Supersedes:
SupersededBy:
---

# ADR-0014 RHI 显式 Resource Barrier 与资源状态抽象

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

MJQEngine 1.0 已完成 Layer 1 `RHI`（`ADR-0007`），具备显式 `Device`、`CommandList`、动态 `RenderPass`、`4×8 BindGroup` 与 OpenGL 4.3/4.5+ 双路径后端。按已批准的 `Docs/Project/Roadmap.md` §3.1，将 `v1.1` 渲染底座拆分为两个衔接需求：先在 Layer 1 `RHI` 补齐显式 `Resource Barrier` 与资源状态抽象（`REQ-0015`），再在 Layer 3 `Renderer` 实现轻量 `Render Graph`（`REQ-0016`）。

## 2. 要解决的问题

1. 定义纯 POD、零 STL、零异常、向后兼容且语义对齐 Vulkan `Synchronization2` / DX12 `Enhanced Barriers` 的资源状态枚举与批量 `TextureBarrier`/`BufferBarrier` 录制契约。
2. 确立 `CommandList` 录制期约束（Pass 外调用与粘性错误）、内部字节流大批量编码安全性，以及 `Device::Submit` 的 O(n) 预校验规则。
3. 明确 OpenGL 4.3/4.5+ 双路径下 `glMemoryBarrier` 的真实规范定位与保守映射语义，避免引入重型隐式状态机。

## 3. 候选方案

详细对比与成熟引擎对标（Diligent Engine v2.5、Wicked Engine、Godot 4.3）见 [PROP-0015](../../Work/Proposals/PROP-0015-RhiResourceBarrier.md)（Version 2）：

- **方案 A**：高层语义 `ResourceState : std::uint32_t` + 独立公共头 `Barrier.h` + 批量 `CommandList::ResourceBarrier` + `RhiError::InvalidBarrier = 526` + 内部 `CommandHeader::payloadBytes` 升为 `uint32_t` + 显式白名单预校验 + OpenGL 4.3/4.5+ 保守 `glMemoryBarrier`（零隐式状态机）。
- **方案 B**：Vulkan `Synchronization2` 风格低层分离位掩码（`PipelineStageFlags` + `AccessFlags` + `TextureLayout`）。
- **方案 C**：RHI 层内置全资源自动状态机追踪并隐藏显式 Barrier。

## 4. 方案对比

- 方案 A 在分层清晰度（Layer 1 显式原语 + Layer 3 `Render Graph` 自动推导）、跨后端映射、多线程命令录制友好度、性能与开发维护成本之间取得最优平衡，且 100% 向后兼容 1.0 既有代码。
- 方案 B 将 Vulkan 复杂性泄漏至公共 API 且在 OpenGL/DX12 Legacy 上难以对齐；方案 C 违背 `ADR-0004` 与 `Roadmap.md` 的职责分工，严重阻碍多线程并行命令录制。

## 5. 决策

- **采用**：**方案 A**，冻结以下核心契约：
  1. **公共头文件与 API（`Source/RHI/Include/MJQ/RHI/Barrier.h`，聚合至 `RHI.h`）**：
     - 哨兵常量：`kAllMipLevels = 0xFFFFFFFFU`、`kAllArrayLayers = 0xFFFFFFFFU`、`kWholeBufferSize = 0xFFFFFFFFFFFFFFFFULL`（均表示从 `base*` / `offset` 起覆盖所有剩余级别、层或字节）。
     - `enum class ResourceState : std::uint32_t`：`Undefined = 0`、`ColorAttachment = 1`、`DepthStencilWrite = 2`、`DepthStencilRead = 3`、`ShaderRead = 4`、`CopySrc = 5`、`CopyDst = 6`、`Present = 7`、`VertexBuffer = 8`、`IndexBuffer = 9`、`UniformBuffer = 10`（未来 Compute/UAV 可在末尾追加不重排）。
     - 纯 POD 描述体：`TextureSubresourceRange`（`sizeof == 16`，不含 aspect 字段，后端按 `Format` 自动推导）、`TextureBarrier`（`sizeof == 32`）、`BufferBarrier`（`sizeof == 32`），全部带 `is_trivially_copyable_v`、`is_standard_layout_v` 与 `sizeof` 静态断言。
     - `RhiError::InvalidBarrier = 526`（复用 `Core::ErrorCode::RhiBase`）。
     - `CommandList::ResourceBarrier(std::span<const TextureBarrier> textureBarriers, std::span<const BufferBarrier> bufferBarriers = {}) noexcept`：单一签名避免 `{}` 重载歧义；状态检查（`Recording` 且不在 Pass 内）**先于**空 span 判断，误用一律置粘性 `CommandListInvalidState`；状态合法且双空 span 为安全 no-op。
  2. **关键状态语义约定**：
     - `Undefined`：仅允许作为 `beforeState`，表示不关心/可丢弃旧内容；调用方须保证 `beforeState` 与资源真实状态一致。
     - `DepthStencilRead`：表示深度/模板只读（含深度测试只读；纹理同时具备 `RenderAttachment` 与 `Sampled` 时兼容只读采样，对齐 Vulkan `DEPTH_STENCIL_READ_ONLY_OPTIMAL` / DX12 `DEPTH_READ`）。
     - `Present`：因 `SwapChain` 使用独立 `SwapChainHandle`，本期 `Present` 仅预留给未来 `SwapChain` 屏障扩展，当前 `TextureBarrier` 传入 `Present` 返回 `InvalidBarrier`。
     - Buffer `ShaderRead`：1.1 期暂无 SSBO Usage，禁止在 `BufferBarrier` 中使用 `ShaderRead`（返回 `InvalidBarrier`），待 Compute/SSBO 需求再引入。
     - `CopySrc` / `CopyDst`：为后续 Copy 指令与 `Render Graph` 预留，本期仅做预校验与映射单测。
  3. **内部字节流与解码安全（`CommandEncoder.h` / `CommandList.cpp`）**：
     - `CommandOpcode::ResourceBarrier = 13`；`CommandHeader` 升级为 `{opcode, uint16_t reserved = 0, uint32_t payloadBytes}`（`sizeof == 8`），解码校验 `reserved == 0U`。
     - `WriteCommand` 升级为 `uint32_t` 形参；`WriteSetBindGroup` 与 `WriteBeginDebugGroup` 保持既有 65535 语义上限。
     - `WriteResourceBarrier` 使用除法形式防溢出校验；超限或 `Reserve` 失败置粘性错误。
     - 预校验与重放解码 Barrier 数组必须**逐元素 `std::memcpy`**，严禁 `reinterpret_cast`（防可变长 debug label 导致的未对齐 UB）。
  4. **`Device::Submit` O(n) 白名单预校验**：
     - 纹理与缓冲各自使用显式 `switch` 白名单 + `default: return false`，任何越界或非法状态值均返回 `InvalidBarrier`。
     - 严格校验 Pass 外约束、载荷精确长度、句柄有效性、格式（深度/非深度）与 Usage 匹配、子资源范围（`GetArrayLayerCount` 完整 `switch`）与缓冲字节范围（减法防溢出）；失败记录 `SetDiagnostic` 并保证整条 `Submit` 零 GL 调用。
  5. **OpenGL 4.3/4.5+ 保守 `glMemoryBarrier` 定位**：
     - 按 OpenGL 规范，常规 FBO 渲染后在后续 Pass 采样已由驱动隐式保证一致性；`glMemoryBarrier` 主要约束 image/atomic/SSBO 写入。因此 1.1 OpenGL 后端中 Barrier 的核心价值是校验与跨后端语义对齐，发射的 `glMemoryBarrier` 为保守 over-approximation，且**不在 GL 4.5+ 路径额外调用 `glTextureBarrier`**。
     - 仅在 `beforeState` 为潜在写态（`ColorAttachment`、`DepthStencilWrite`、`CopyDst`）且 `beforeState != afterState` 时按目标 `afterState` 累加位掩码，批次末尾仅调用一次 GL 4.2 Core `gl.MemoryBarrier`（`Undefined -> *`、只读→只读、同态在 OpenGL 下均返回 `0`；未来 Vulkan/DX12 可将同态写→写翻译为 WAW 执行依赖）。
     - 过渡期为可选显式原语，100% 向后兼容 1.0 既有代码。
- **理由**：以最小改动与零额外第三方依赖奠定跨 OpenGL / Vulkan / DX12 与 `Render Graph` 的稳定同步契约。

## 6. 后果

- **带来的约束**：后续 `REQ-0016`（`Render Graph`）与 `v1.3` Vulkan / `v2.0` DX12 后端均须遵守 `Barrier.h` 契约与状态白名单语义；未来新增 `TextureDimension`、Compute/UAV、SSBO 或 `SwapChain` 屏障时，在现有枚举末尾追加或扩展新结构体，不重排已有值。
- **风险**：1.1 过渡期允许未转换直接绘制，可能掩盖上层遗漏的 Barrier；将通过 `REQ-0016` 由 `Render Graph` 统一接管自动推导来缓解。
- **以后可能需要重新评估的条件**：引入 Compute Pipeline / SSBO / UAV、需要同 Pass 反馈环路同步（`glTextureBarrier`）、或 Vulkan/DX12 后端需要更细粒度的管线阶段/aspect 控制时。

## 7. 交叉评审意见摘要

- **评审模型**：`Claude Sonnet 5.5`（独立只读会话，2026-12-31），结论：**修改后通过**。
- **核心采纳**：明确 OpenGL FBO→采样隐式一致与保守 `glMemoryBarrier` 定位、禁用 1.1 Buffer `ShaderRead` 与 `TextureBarrier` `Present`、显式 `switch` 状态白名单、内部编码升级细节（`reserved == 0`、逐元素 `memcpy`、除法防溢出、布局 `static_assert`）、`DepthStencilRead`/`Undefined`/WAW 语义约定，并补充边界与真值表测试。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-31
- **取代的 ADR**：无

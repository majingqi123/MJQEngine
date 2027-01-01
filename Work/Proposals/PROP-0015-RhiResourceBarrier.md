---
ID: PROP-0015
Version: 2
Title: RHI 显式 Resource Barrier 与资源状态抽象技术方案
Summary: 为 Layer 1 RHI 引入高层语义 ResourceState、独立 Barrier.h 与批量 CommandList::ResourceBarrier 原语，在 OpenGL 4.3/4.5+ 双路径以 O(n) 预校验与保守 glMemoryBarrier 落地，零隐式状态机
ReadWhen: 审批 PROP-0015 时；实施 REQ-0015 或设计 Render Graph / Vulkan / DX12 后端同步契约时
Status: Approved
Owner: MJQ
Created: 2026-12-31
Updated: 2026-12-31
Level: L
Related: REQ-0015, ADR-0002, ADR-0004, ADR-0007, ../../Docs/Architecture/Modules/RHI.md, ../../Docs/Project/Roadmap.md
---

# PROP-0015 RHI 显式 Resource Barrier 与资源状态抽象技术方案

## 1. 问题

- **对应需求**：`REQ-0015`（Version 2，`Confirmed`）
- **要解决的问题**：MJQEngine 1.0 的 Layer 1 `RHI`（`ADR-0007`）已提供显式 `Device`、`CommandList`、动态 `RenderPass` 与 `4×8 BindGroup`，但缺少跨后端语义对齐的资源状态（`ResourceState`）与显式屏障（`ResourceBarrier`）录制原语。为支撑后续 `REQ-0016`（Layer 3 轻量 `Render Graph`）以及 `v1.3` Vulkan / `v2.0` DirectX 12 后端，必须在 `RHI` 层建立纯 POD、零 STL、零异常、向后兼容且无隐式全局状态机的显式 Barrier 契约，并在现有 OpenGL 4.3 / 4.5+ 双路径后端落实严密预校验与保守的 `glMemoryBarrier` 映射。
- **决策点**（负责人初审已全部按推荐方向锁定，经异源交叉评审确认无异议）：
  1. **状态抽象层级**：采用高层语义 `ResourceState : std::uint32_t` 枚举。
  2. **头文件组织**：新增独立公共头文件 `Source/RHI/Include/MJQ/RHI/Barrier.h` 并由 `RHI.h` 聚合。
  3. **预校验错误码策略**：新增 `RhiError::InvalidBarrier = 526`（精确区分参数/范围/状态非法与一般命令流状态错误）。
  4. **内部字节流载荷上限**：将内部 `CommandHeader::payloadBytes`（`Source/RHI/Src/CommandEncoder.h`，非公共 ABI）从 `std::uint16_t` 升级为 `std::uint32_t`。
  5. **空操作 / 同态转换语义**：允许空 span（在状态合法前提下为安全 no-op）以及只读→只读 / 同态转换在 OpenGL 端跳过 `glMemoryBarrier` 发射。

## 2. 现状分析

以下陈述严格区分 **事实（Fact）**、**推断（Inference）** 与 **建议（Recommendation）**：

- **`[Fact]` 公共头文件与双模式构建**：`Source/RHI/Include/MJQ/RHI/` 现有 10 个纯 ASCII 头文件，由 `RHI.h` 统一聚合。`Source/CMakeLists.txt` 通过 `_mjq_rhi_headers` 与 `_mjq_rhi_sources` 同时驱动静态库（`STATIC`）与共享聚合库（`OBJECT` 并入 `MJQEngine.dll`）双目标。`Pipeline.h` 现有常量命名风格为 `inline constexpr std::uint32_t kMaxBindGroups` / `kMaxBindingsPerGroup`。
- **`[Fact]` 错误码空间**：`Source/RHI/Include/MJQ/RHI/RhiError.h` 定义 `enum class RhiError : std::uint32_t`（当前 `512..525`），映射至 `Core::ErrorCode::RhiBase`（预留范围 `512..767`），扩展 `526` 无需修改 `Source/Core/`。
- **`[Fact]` 资源元数据完备性**：`Resources.h` 已定义 `BufferUsage`（`Vertex`、`Index`、`Uniform`、`CopySrc`、`CopyDst`）、`TextureUsage`（`Sampled`、`RenderAttachment`、`CopySrc`、`CopyDst`）、`TextureDimension`（`Tex2D`、`TexCube`，6 面顺序 `0:+X..5:-Z`）。`Source/RHI/Src/OpenGL/OpenGLDevice.h` 中的 `BufferSlot`（含 `sizeBytes`、`usage`）与 `TextureSlot`（含 `TextureDesc`：`mipLevels`、`dimension`、`format`、`usage`）已完整持有预校验所需字段。
- **`[Fact]` 命令录制器与既有测试影响面**：`Source/RHI/Src/CommandEncoder.h` 与 `CommandList.cpp` 现有 12 个指令（`CommandOpcode` `1..12`），`CommandHeader` 为 `{CommandOpcode opcode; std::uint16_t payloadBytes;}`（`sizeof == 4`）。`WriteCommand` 形参为 `std::uint16_t payloadBytes`，`WriteSetBindGroup` 含 `numeric_limits<uint16_t>` 检查，`WriteBeginDebugGroup` 含 `label.size() > numeric_limits<uint16_t>::max()` 检查。经实查 `Tests/RHI/` 中无任何断言 `sizeof(CommandHeader)` 或内部字节流偏移的测试。
- **`[Fact]` `Submit` 预校验与重放**：`Source/RHI/Src/OpenGL/OpenGLSubmit.cpp` 中的 `Device::Submit` 先执行 `PrevalidateSubmit`（O(n) 全流校验，任何失败整条拒绝且零 GL 调用），通过后才执行 `MakeCurrentDummy()` 与 `ReplaySubmit`。
- **`[Fact]` OpenGL 4.3/4.5+ `glMemoryBarrier` 可用性**：`Source/RHI/Src/OpenGL/OpenGLDevice.cpp`（第 58–148 行）中，`IsolateOpenGL43Pointers` 显式置空了 GL 4.5 的 `gl.MemoryBarrierByRegion = nullptr`，但属于 GL 4.2 Core 的 `gl.MemoryBarrier` 在 GL 4.3（默认非 DSA）与 GL 4.5+（可选 DSA）双路径下均保持有效；`ThirdParty/Glad/include/glad/gl.h` 已提供全部 16 个 `GL_*_BARRIER_BIT` 常量。
- **`[Fact]` 向后兼容面**：`Source/Renderer/`、`Source/Scene/`、`Source/Runtime/` 均未调用 Barrier；`REQ-0015` v2 已确认 1.0→1.1 过渡期 Barrier 为可选显式原语，`Submit` 不强制拒绝未转换的既有绘制路径。
- **`[Inference]` 内部指令头升级安全性**：`CommandHeader` 仅存在于 `Source/RHI/Src/CommandEncoder.h` 私有实现内，不跨越公共头文件或 `MJQEngine.dll` 导出边界，将其 `payloadBytes` 从 `uint16_t` 扩为 `uint32_t` 不破坏公共 ABI。

## 3. 调研

### 3.1 标准规范与成熟技术方案

| 结论 | 来源 | 可信度 |
|---|---|---|
| OpenGL `glMemoryBarrier(GLbitfield barriers)` 自 **OpenGL 4.2 Core** 起纳入核心规范，主要用于约束 **image load/store、atomic counter 与 SSBO** 写入对后续访问的可见性；而常规 FBO 渲染后再在后续 Pass 采样，OpenGL 驱动已隐式保证内存一致性。同 Pass 内的纹理反馈环路需要 `glTextureBarrier`（GL 4.5 / `ARB_texture_barrier`），并非 `glMemoryBarrier`。 | Khronos OpenGL 4.3 / 4.5 Core Profile Specification (§7.12.2 Shader Memory Access, §9.3.1 Feedback Loops) | A |
| OpenGL 4.5 引入的 `glMemoryBarrierByRegion` 仅适用于片段着色器间的局部区域同步，且已在 `OpenGLDevice.cpp` 的 `GL43` 隔离路径中置空；使用 `glMemoryBarrier` 可在 GL 4.3 / 4.5+ 双路径保持一致行为。 | Khronos OpenGL 4.5 Core Profile Specification；仓库实查 `OpenGLDevice.cpp:148` | A |
| Vulkan 1.3 Core / `VK_KHR_synchronization2` 通过 `vkCmdPipelineBarrier2` 提交批量 `VkImageMemoryBarrier2` / `VkBufferMemoryBarrier2`，支持 Subresource Range；非自依赖的通用外部转换须在 Render Pass 实例外录制。 | Khronos Vulkan 1.3 Specification (§7 Synchronization and Cache Control) | A |
| DirectX 12 Legacy `ID3D12GraphicsCommandList::ResourceBarrier` 及 Enhanced Barriers（`ID3D12GraphicsCommandList7::Barrier`、`D3D12_TEXTURE_BARRIER`、`D3D12_BUFFER_BARRIER`）显式区分 `Before`/`After` 状态与子资源范围，且要求在 Render Pass 外执行。 | Microsoft Direct3D 12 Graphics Documentation (Enhanced Barriers & Resource Barriers) | A |

### 3.2 成熟引擎对标分析

| 引擎（含版本） | 核心做法（接口 / 数据 / 生命周期） | 优缺点与适用前提 | 对本项目的借鉴与不照搬边界 | 来源与可信度 |
|---|---|---|---|---|
| **Diligent Engine（v2.5.x）** | 通过 `StateTransitionDesc` 批量数组调用 `TransitionResourceStates`；提供高层 `RESOURCE_STATE` 枚举，并同时支持 `TRANSITION`、`VERIFY` 与内部自动追踪。 | 优点：对 DX12/Vulkan/GL 语义映射清晰、API 简洁；缺点：在 RHI 内部同时维护自动追踪与显式模式会显著增加复杂性与运行时分支。 | **借鉴**：纯 POD 批量描述体 + 高层 `ResourceState` 枚举 + 清晰的使用场景校验。**不照搬**：RHI 层内部隐式重型状态机与自动追踪分支（自动追踪上移至 `REQ-0016` Layer 3 `Render Graph`）。 | Diligent Engine 官方源码 `StateTransitionDesc` / `IDeviceContext.h`（v2.5） | A |
| **Wicked Engine（2024–2025）** | `CommandList::Barrier(const GPUBarrier*, uint32_t)`，使用高层 `RESOURCE_STATE` 表达 `Image` / `Buffer` / `Memory` 三类显式 Barrier，DX12 与 Vulkan 1:1 映射。 | 优点：极轻量、零隐式 RHI 状态追踪、天然适配多线程 CommandList 录制与上层 Render Graph；缺点：未接入的后端特性枚举容易过早膨胀。 | **借鉴**：高层语义状态枚举 + 批量显式录制 + 零 RHI 层隐式状态追踪。**不照搬**：宽泛的联合体设计以及当前阶段未规划的 RayTracing/Compute 专属状态（以 `uint32_t` 预留未来扩展）。 | Wicked Engine 官方源码 `wiGraphics.h` / `wiGraphicsDevice` | B |
| **Godot 4（v4.3）** | `RenderingDevice` 在 RHI 层内部维护全资源状态表，自动推导并在 Vulkan 上插入 Pipeline Barrier，对外隐藏显式 Barrier 接口。 | 优点：降低普通业务上层调用者的同步心智负担；缺点：状态追踪锁死在 RHI 单体层，多线程并行命令录制与精细跨 Pass 优化受限，调试隐式同步困难。 | **借鉴**：明确认识到“人工手写 Barrier 易错”，因此通过 `REQ-0016` 的 `Render Graph` 在上层自动推导。**不照搬**：在 Layer 1 `RHI` 隐藏显式 Barrier（与 `ADR-0004` 和 `Roadmap.md` 分层设计相悖）。 | Godot 4.3 官方 `RenderingDevice` 文档与源码 | A |

## 4. 候选方案

### 方案 A：高层语义 `ResourceState` + 独立 `Barrier.h` + 批量显式原语 + OpenGL 校验与保守 `glMemoryBarrier`

- **做法**：
  - 新增纯 POD 公共头 `Source/RHI/Include/MJQ/RHI/Barrier.h`（聚合至 `RHI.h`），定义强类型 `ResourceState : std::uint32_t`、`TextureSubresourceRange`、`TextureBarrier`、`BufferBarrier`。
  - `CommandList` 新增批量录制接口 `ResourceBarrier(std::span<const TextureBarrier>, std::span<const BufferBarrier> = {}) noexcept`，写入连续 CPU 字节流，仅允许在 Render Pass 外录制。
  - 内部 `CommandHeader::payloadBytes` 升级为 `uint32_t`，消除大批量 Barrier 的 64 KB 限制。
  - `Device::Submit` 在 `PrevalidateSubmit` 中执行 O(n) 全量校验（句柄、设备标签、白名单状态合法性、格式/Usage 匹配、子资源/字节范围不越界），失败整条拒绝且零 GL 调用。
  - OpenGL 4.3 / 4.5+ `ReplaySubmit` 按批次合并计算保守的 `GLbitfield`，仅在 `beforeState` 属于潜在写入态且状态变化时发射一次 `gl.MemoryBarrier(barriers)`，不维护隐式全局状态机。
- **优点**：
  - 公共 API 简洁、零 STL、零异常，1:1 衔接 `REQ-0016` `Render Graph`、Vulkan `Synchronization2` 与 DX12 `Enhanced Barriers`。
  - 稳态录制零堆分配，多线程录制友好；OpenGL 端零重型隐式状态机负担。
  - 预校验严密且与既有 1.0 代码 100% 向后兼容。
- **缺点**：
  - 相比 Vulkan 原始三元组（`Stage + Access + Layout`），极少数超细粒度管线阶段同步表达力略粗，未来若确有需求可按新 ADR 扩展。
  - 在 1.0→1.1 过渡期为可选原语，若上层手写 Barrier 时遗漏，OpenGL 侧不强制报错（由后续 `Render Graph` 统一接管自动推导来缓解）。

### 方案 B：Vulkan `Synchronization2` 风格低层分离位掩码

- **做法**：直接暴露 `PipelineStageFlags`、`AccessFlags`、`TextureLayout` 三套位掩码/枚举。
- **优点**：在 Vulkan 后端上可实现几乎零转换的精确表达。
- **缺点**：将 Vulkan 心智负担泄漏至 Layer 1 公共 API，在 OpenGL 与 DirectX 12 Legacy 上大量字段无法精准映射；组合空间大，增加 `PrevalidateSubmit` 与 `Render Graph` 复杂度；违背“与当前阶段复杂度相称”原则。

### 方案 C：RHI 层内置全资源自动状态机追踪

- **做法**：不在公共 API 暴露显式 Barrier，在 `Device::Submit` 阶段追踪全资源状态并自动插入屏障。
- **优点**：短期内对简单场景上层调用者心智负担小。
- **缺点**：跨 `CommandList` 多线程并行录制时状态追踪复杂度剧增；职责倒置，与已批准的 `Roadmap.md` §3.1 冲突；在 OpenGL 上引入无收益的状态表成本。

## 5. 方案对比

| 维度 | 方案 A（推荐） | 方案 B（低层三元组） | 方案 C（RHI 自动状态机） |
|---|---|---|---|
| 性能 | 优秀：CPU 连续字节流零堆分配，按批次合并发射一次 `glMemoryBarrier` | 优秀：底层精准，但上层组装描述体更繁琐 | 一般：每帧额外维护与查询全资源状态表，提交期开销更高 |
| 开发成本 | 低～中：仅改动 `Source/RHI/` 与 `Tests/RHI/`，接口清晰 | 高：需定义大量阶段/访问标志与跨后端映射矩阵 | 高：需设计子资源粒度状态表与合并/回滚逻辑 |
| 维护成本 | 低：职责边界清晰，RHI 无隐式状态机 | 中～高：组合爆炸，各后端校验规则难以一致 | 高：多线程录制与跨队列同步时极易引入隐蔽 Bug |
| 与现有架构的兼容性 | 极佳：完全遵循 `ADR-0004`/`ADR-0007`，100% 向后兼容 1.0 | 一般：API 风格比现有 `RHI` 更低层、更啰嗦 | 差：违背显式 `RHI` + 上层 `Render Graph` 分层原则 |
| 对后续扩展的影响（Vulkan/DX12、Render Graph、多线程） | 极佳：与 `Render Graph`、Vulkan `Synchronization2`、DX12 `Enhanced Barriers` 天然对齐 | 好（仅偏 Vulkan）：DX12 与上层 `Render Graph` 适配成本高 | 差：严重阻碍多线程并行命令录制与未来 `Render Graph` 接管 |

## 6. 推荐方案

- **推荐**：**方案 A**
- **理由**：在职责分层（Layer 1 轻量显式原语 + Layer 3 `Render Graph` 自动推导）、跨后端可映射性、多线程友好度与 1.1 阶段复杂度控制之间取得最优平衡；完全复用现有 `CommandEncoder`、`PrevalidateSubmit` 与 GL 4.2 Core `gl.MemoryBarrier`，零新增第三方依赖，零修改其他模块。

### 6.1 公共 API 契约设计（`Source/RHI/Include/MJQ/RHI/Barrier.h`）

保持 100% 纯 ASCII、自包含、零平台/第三方头泄漏、零 STL 成员、无 Windows/X11 宏冲突（已核实 `ResourceBarrier` 为 D3D12 成员方法名，不构成宏冲突）、`noexcept`：

```cpp
#pragma once

#include <MJQ/RHI/RhiHandles.h>

#include <cstdint>
#include <type_traits>

namespace MJQ::RHI
{
/** @brief Sentinel meaning all remaining mip levels from baseMipLevel. */
inline constexpr std::uint32_t kAllMipLevels = 0xFFFFFFFFU;
/** @brief Sentinel meaning all remaining array layers or cube faces from baseArrayLayer. */
inline constexpr std::uint32_t kAllArrayLayers = 0xFFFFFFFFU;
/** @brief Sentinel meaning all remaining bytes from offset to the end of the buffer. */
inline constexpr std::uint64_t kWholeBufferSize = 0xFFFFFFFFFFFFFFFFULL;

/**
 * @brief Cross-backend semantic resource usage state for explicit barriers.
 *
 * Valid resource kinds:
 * - Undefined: beforeState only (Texture or Buffer); discards/ignores previous contents.
 * - ColorAttachment, DepthStencilWrite, DepthStencilRead, ShaderRead: Texture.
 * - CopySrc, CopyDst: Texture or Buffer (reserved for upcoming Copy commands and Render Graph).
 * - Present: reserved for future SwapChain barriers (rejected for TextureBarrier in 1.1).
 * - VertexBuffer, IndexBuffer, UniformBuffer: Buffer.
 *
 * Callers are responsible for matching beforeState with the resource's actual prior state.
 * Future Compute/UAV milestones may append new enumerators without renumbering existing values.
 */
enum class ResourceState : std::uint32_t
{
    Undefined = 0U,
    ColorAttachment = 1U,
    DepthStencilWrite = 2U,
    DepthStencilRead = 3U,
    ShaderRead = 4U,
    CopySrc = 5U,
    CopyDst = 6U,
    Present = 7U,
    VertexBuffer = 8U,
    IndexBuffer = 9U,
    UniformBuffer = 10U
};

/**
 * @brief Mip level and array layer (or cube face) range targeted by a TextureBarrier.
 *
 * When mipLevelCount is kAllMipLevels or arrayLayerCount is kAllArrayLayers, all remaining
 * levels or layers starting from baseMipLevel / baseArrayLayer are covered.
 * Aspect is inferred automatically from the texture format by backends (no aspect field in 1.1).
 */
struct TextureSubresourceRange
{
    std::uint32_t baseMipLevel = 0U;
    std::uint32_t mipLevelCount = kAllMipLevels;
    std::uint32_t baseArrayLayer = 0U;
    std::uint32_t arrayLayerCount = kAllArrayLayers;
};

/**
 * @brief State transition descriptor for a texture or texture subresource range.
 */
struct TextureBarrier
{
    TextureHandle texture{};
    ResourceState beforeState = ResourceState::Undefined;
    ResourceState afterState = ResourceState::Undefined;
    TextureSubresourceRange subresourceRange{};
};

/**
 * @brief State transition descriptor for a buffer or buffer byte range.
 */
struct BufferBarrier
{
    BufferHandle buffer{};
    ResourceState beforeState = ResourceState::Undefined;
    ResourceState afterState = ResourceState::Undefined;
    std::uint64_t offset = 0U;
    std::uint64_t sizeBytes = kWholeBufferSize;
};

static_assert(std::is_trivially_copyable_v<TextureSubresourceRange>);
static_assert(std::is_standard_layout_v<TextureSubresourceRange>);
static_assert(sizeof(TextureSubresourceRange) == 16U);

static_assert(std::is_trivially_copyable_v<TextureBarrier>);
static_assert(std::is_standard_layout_v<TextureBarrier>);
static_assert(sizeof(TextureBarrier) == 32U);

static_assert(std::is_trivially_copyable_v<BufferBarrier>);
static_assert(std::is_standard_layout_v<BufferBarrier>);
static_assert(sizeof(BufferBarrier) == 32U);
} // namespace MJQ::RHI
```

- `Source/RHI/Include/MJQ/RHI/RHI.h`：按字母序新增 `#include <MJQ/RHI/Barrier.h>`。
- `Source/RHI/Include/MJQ/RHI/RhiError.h`：新增 `InvalidBarrier = 526`，并在 `Source/RHI/Src/RhiError.cpp` 补充 `"InvalidBarrier"` 字符串映射。
- `Source/RHI/Include/MJQ/RHI/CommandList.h`：包含 `<MJQ/RHI/Barrier.h>` 并新增单一批量方法（避免空花括号 `{}` 重载歧义）：
  ```cpp
  /**
   * @brief Records a batch of explicit texture and buffer state transitions outside a render pass.
   *
   * For buffer-only barriers, pass an empty first span: ResourceBarrier({}, bufferBarriers).
   * Calling outside Recording state or inside a render pass sets sticky CommandListInvalidState,
   * even when both spans are empty.
   */
  void ResourceBarrier(std::span<const TextureBarrier> textureBarriers,
                       std::span<const BufferBarrier> bufferBarriers = {}) noexcept;
  ```
  - 状态检查（`m_impl != nullptr && m_impl->EnsureRecording() && !m_impl->inRenderPass`）**先于**空 span 判断执行：未 `Begin()` 或 Pass 内调用空 span 同样触发粘性 `CommandListInvalidState`。
  - 仅在状态合法且 `textureBarriers.empty() && bufferBarriers.empty()` 时为安全 no-op（不写字节流，不递增已录制指令计数）。

- **语义约定补充**：
  - `DepthStencilRead` 表示深度/模板只读状态（对齐 Vulkan `DEPTH_STENCIL_READ_ONLY_OPTIMAL` / DX12 `DEPTH_READ`，当纹理同时具备 `RenderAttachment` 与 `Sampled` 时也兼容只读采样语义；若未来需更细区分，可在枚举末尾追加 `DepthStencilReadShaderRead`）。
  - `Present = 7U` 仅预留给未来 `SwapChain` 屏障扩展；因 `SwapChain` 使用独立 `SwapChainHandle` 而非 `TextureHandle`，本期 `TextureBarrier` 传入 `Present` 返回 `InvalidBarrier`。

### 6.2 内部字节流编码（`Source/RHI/Src/CommandEncoder.h` & `CommandList.cpp`）

- `CommandOpcode` 新增 `ResourceBarrier = 13`。
- `CommandHeader` 调整为（仅内部使用，零公共 ABI 影响）：
  ```cpp
  struct CommandHeader
  {
      CommandOpcode opcode = CommandOpcode::EndRenderPass;
      std::uint16_t reserved = 0U;
      std::uint32_t payloadBytes = 0U;
  };
  static_assert(sizeof(CommandHeader) == 8U);
  ```
  `DecodeHeader` 须额外校验 `header.reserved == 0U`。
- `CommandEncoder::WriteCommand` 形参升级为 `std::uint32_t payloadBytes`，既有固定载荷调用点全部同步改为 `static_cast<std::uint32_t>(sizeof(...))`。
  - `WriteSetBindGroup` 保持原有防溢出检查与语义上限（`numeric_limits<uint16_t>::max()`）；
  - `WriteBeginDebugGroup` 保持原有 `label.size() <= 65535` 语义上限（仅写 `CommandHeader` 时使用 `uint32_t`）。
- 新增 `ResourceBarrierPayload`：
  ```cpp
  struct ResourceBarrierPayload
  {
      std::uint32_t textureBarrierCount = 0U;
      std::uint32_t bufferBarrierCount = 0U;
  };
  ```
- 字节流布局：`[CommandHeader][ResourceBarrierPayload][TextureBarrier * texCount][BufferBarrier * bufCount]`。
- **编码溢出与超限处理**：`WriteResourceBarrier` 依次使用除法形式校验：
  1. `textureBarriers.size() <= std::numeric_limits<std::uint32_t>::max()` 且 `bufferBarriers.size() <= std::numeric_limits<std::uint32_t>::max()`；
  2. `texCount <= maxPayload / sizeof(TextureBarrier)`；
  3. `bufCount <= (maxPayload - texBytes) / sizeof(BufferBarrier)`（其中 `maxPayload = std::numeric_limits<std::uint32_t>::max() - sizeof(ResourceBarrierPayload)`）。
  任一超限或 `Reserve` 分配失败均返回 `false`，并由 `CommandList::ResourceBarrier` 置 `m_impl->stickyInvalid = true`（`End()` 返回 `CommandListInvalidState`，与现有 `Reserve` 失败语义一致）。
- **未对齐解码防护**：因可变长 debug label 会导致指令流内 payload 偏移不保证 8 字节对齐，`PrevalidateSubmit` 与 `ReplaySubmit` 解码 `TextureBarrier` / `BufferBarrier` 数组时**必须逐元素 `std::memcpy` 到局部对象**，严禁 `reinterpret_cast<const TextureBarrier*>`。

### 6.3 `Device::Submit` O(n) 预校验规则（`Source/RHI/Src/OpenGL/OpenGLSubmit.cpp`）

任一项失败立即通过 `SetDiagnostic(...)` 记录具体子项原因（不改变错误码），终止预校验并返回对应错误，保证整条 `Submit` **零 GL 调用**：

1. **Pass 外约束与长度校验**：`state.inPass == true` → `CommandListInvalidState`；`header.payloadBytes < sizeof(ResourceBarrierPayload)` 或使用除法/减法确认 `sizeof(ResourceBarrierPayload) + texCount * sizeof(TextureBarrier) + bufCount * sizeof(BufferBarrier) != header.payloadBytes` → `CommandListInvalidState`。
2. **显式白名单枚举判定（防越界值）**：
   - `IsValidTextureBarrierState(ResourceState)`（显式 `switch` + `default: return false`）：仅允许 `ColorAttachment`、`DepthStencilWrite`、`DepthStencilRead`、`ShaderRead`、`CopySrc`、`CopyDst`（**不含 `Undefined` 与 `Present`**）。
   - `IsValidBufferBarrierState(ResourceState)`（显式 `switch` + `default: return false`）：仅允许 `VertexBuffer`、`IndexBuffer`、`UniformBuffer`、`CopySrc`、`CopyDst`（**1.1 期不含 `ShaderRead`、`Undefined` 与 `Present`**）。
   - 任何不在白名单内的值（包括 `static_cast<ResourceState>(0xFFFFU)` 等越界数值）一律返回 `InvalidBarrier`。
3. **`TextureBarrier` 校验**：
   - `FindSlot<TextureSlot, TextureTag>(textures, barrier.texture)` 为空 → `InvalidHandle`；
   - `beforeState` 须为 `Undefined` 或满足 `IsValidTextureBarrierState`，否则 → `InvalidBarrier`；
   - `afterState` 须满足 `IsValidTextureBarrierState`，否则 → `InvalidBarrier`；
   - 对 `afterState` 及非 `Undefined` 的 `beforeState` 逐一校验格式与 Usage：
     - `ColorAttachment`：须 `!isDepth` 且含 `TextureUsage::RenderAttachment`；
     - `DepthStencilWrite` / `DepthStencilRead`：须 `isDepth` 且含 `TextureUsage::RenderAttachment`；
     - `ShaderRead`：须含 `TextureUsage::Sampled`；
     - `CopySrc`：须含 `TextureUsage::CopySrc`（预留）；
     - `CopyDst`：须含 `TextureUsage::CopyDst`（预留）。
   - **子资源范围校验**（抽离 `GetArrayLayerCount(const TextureDesc&)`，`switch (desc.dimension)` 覆盖全部枚举）：
     - `baseMipLevel >= desc.mipLevels` → `InvalidBarrier`；
     - 若 `mipLevelCount != kAllMipLevels`，则 `mipLevelCount == 0U` 或 `mipLevelCount > (desc.mipLevels - baseMipLevel)` → `InvalidBarrier`；
     - `baseArrayLayer >= layerCount` → `InvalidBarrier`；
     - 若 `arrayLayerCount != kAllArrayLayers`，则 `arrayLayerCount == 0U` 或 `arrayLayerCount > (layerCount - baseArrayLayer)` → `InvalidBarrier`。
4. **`BufferBarrier` 校验**：
   - `FindSlot<BufferSlot, BufferTag>(buffers, barrier.buffer)` 为空 → `InvalidHandle`；
   - `beforeState` 须为 `Undefined` 或满足 `IsValidBufferBarrierState`，否则 → `InvalidBarrier`；
   - `afterState` 须满足 `IsValidBufferBarrierState`，否则 → `InvalidBarrier`；
   - 对 `afterState` 及非 `Undefined` 的 `beforeState` 逐一校验 Usage：
     - `VertexBuffer` → 含 `BufferUsage::Vertex`；
     - `IndexBuffer` → 含 `BufferUsage::Index`；
     - `UniformBuffer` → 含 `BufferUsage::Uniform`；
     - `CopySrc` → 含 `BufferUsage::CopySrc`（预留）；
     - `CopyDst` → 含 `BufferUsage::CopyDst`（预留）。
   - **字节范围校验**：
     - `slot.sizeBytes == 0U` 或 `offset >= slot.sizeBytes` → `InvalidBarrier`；
     - 若 `sizeBytes != kWholeBufferSize`，则 `sizeBytes == 0U` 或 `sizeBytes > (slot.sizeBytes - offset)` → `InvalidBarrier`。

### 6.4 OpenGL 4.3 / 4.5+ 映射语义（保守 Over-Approximation）

- **规范定位**：按 OpenGL 4.3/4.5 核心规范，常规 FBO 渲染后在后续 Pass 采样已由驱动隐式保证一致性；`glMemoryBarrier` 规范针对 image load/store、atomic counter 与 SSBO 写入。因此 1.1 的 OpenGL 后端（尚无 image/SSBO 写入路径）中，**Barrier 的核心价值是严密预校验与跨后端语义对齐**，所发射的 `glMemoryBarrier` 为保守的 over-approximation。本期**不在 GL 4.5+ 路径额外调用 `glTextureBarrier`**（后者针对同 Pass 反馈环路且不属于 GL 4.3 核心）。
- **纯映射函数**：抽离内部纯函数 `ComputeTextureBarrierBits(beforeState, afterState)` 与 `ComputeBufferBarrierBits(beforeState, afterState)`，供 CPU 单元测试直接断言真值表。
- **触发真值表**：

| 转换类型 | OpenGL 4.3/4.5+ 行为 | 未来 Vulkan / DX12 语义备注 |
|---|---|---|
| `Undefined -> *` | 返回 `0`（不发射） | 布局/内容初始化转换 |
| 只读 → 只读（如 `ShaderRead -> CopySrc`） | 返回 `0`（不发射） | 仅做必要的 layout/state 转换 |
| 同态转换（如 `ColorAttachment -> ColorAttachment`、`CopyDst -> CopyDst`） | 返回 `0`（不发射） | WAW 场景下 Vulkan/DX12 可翻译为写后写执行依赖 |
| 潜在写态（`ColorAttachment` / `DepthStencilWrite` / `CopyDst`）→ 不同态 | 按目标 `afterState` 累加位掩码，批次末尾仅调用一次 `gl.MemoryBarrier(barriers)` | 1:1 映射对应阶段/访问掩码 |

- **目标访问位映射**：
  - Texture `afterState`：
    - `ShaderRead` → `GL_TEXTURE_FETCH_BARRIER_BIT`
    - `ColorAttachment` / `DepthStencilWrite` / `DepthStencilRead` → `GL_FRAMEBUFFER_BARRIER_BIT`
    - `CopySrc` / `CopyDst` → `GL_TEXTURE_UPDATE_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT`
  - Buffer `afterState`：
    - `VertexBuffer` → `GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT`
    - `IndexBuffer` → `GL_ELEMENT_ARRAY_BARRIER_BIT`
    - `UniformBuffer` → `GL_UNIFORM_BARRIER_BIT`
    - `CopySrc` / `CopyDst` → `GL_BUFFER_UPDATE_BARRIER_BIT`
- **双路径一致性**：GL 4.3 与 GL 4.5+ 均统一调用 GL 4.2 Core 函数 `gl.MemoryBarrier`，不依赖已被 `IsolateOpenGL43Pointers` 置空的 `gl.MemoryBarrierByRegion`。

### 6.5 风险、应对与回退思路

| 风险 | 影响 | 应对措施 |
|---|---|---|
| `TextureUsage`/`BufferUsage` 校验随未来新能力扩展 | 后续引入 SSBO/Compute/UAV 时需增补白名单 | 本期严格对齐现有 Usage；未来按新需求追加枚举值与对应校验分支 |
| 过渡期允许未转换直接绘制可能掩盖遗漏 Barrier | 未来切换 Vulkan/DX12 时集中暴露转换缺失 | 在 `Barrier.h` Doxygen 与 `Docs/Architecture/Modules/RHI.md` 明示 Vulkan/DX12 与 `Render Graph` 必须显式转换；在 `REQ-0016` 中由 `Render Graph` 统一接管 |
| OpenGL 后端本身对 FBO→采样隐式同步，GPU 读回测试无法反证 `glMemoryBarrier` 缺失 | 误以为读回通过即证明同步映射正确 | 通过 CPU 单元测试直接断言 `Compute*BarrierBits` 真值表与发射条件；GPU 集成测试仅验证 `Submit` 成功、无 GL 错误及流程像素结果正确 |
| **回退思路** | — | 本方案仅增量修改 `Source/RHI/`、`Source/CMakeLists.txt`（增列 `Barrier.h`）与 `Tests/RHI/`；如遇重大问题可直接回滚分支，不影响 1.0 任何既有模块 |

## 7. 实施概要

- **涉及的模块和文件**：
  - `Source/RHI/Include/MJQ/RHI/Barrier.h`（新增）
  - `Source/RHI/Include/MJQ/RHI/RHI.h`、`RhiError.h`、`CommandList.h`（修改）
  - `Source/RHI/Src/RhiError.cpp`、`CommandEncoder.h`、`CommandList.cpp`（修改）
  - `Source/RHI/Src/OpenGL/OpenGLSubmit.cpp`（修改）
  - `Source/CMakeLists.txt`（`_mjq_rhi_headers` 增列 `Barrier.h`）
  - `Tests/RHI/RhiCPUUnitTests.cpp`、`Tests/RHI/RhiOpenGLTests.cpp`（新增测试）
  - 验收后同步：`Docs/Architecture/Modules/RHI.md`、`Docs/Decisions/ADR-0014-RhiResourceBarrier.md`（方案批准后创建）、`Docs/Project/FeatureCapabilities.md`、`AGENTS.md`、`Work/Deliveries/RhiResourceBarrier/`
  - **零修改**：`Source/Core/`、`Source/Platform/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`Source/Renderer/`、`Source/Runtime/`
- **对公共 API 的影响**：新增 `Barrier.h`（`ResourceState`、`TextureSubresourceRange`、`TextureBarrier`、`BufferBarrier` 及哨兵常量）、`RhiError::InvalidBarrier = 526` 与 `CommandList::ResourceBarrier(...)`；所有既有公共签名与行为 100% 向后兼容。
- **是否引入第三方库**：否（纯 C++20，复用已接入的 `glad v2.0.8` 现有 `glMemoryBarrier` 常量与入口）。
- **测试思路**：
  1. CPU 单元测试（`Tests/RHI/RhiCPUUnitTests.cpp`）：正常批量录制计数（含同 batch 混含 Texture+Buffer）、`payloadBytes == 65536` 大批量跨 64 KB 边界、空 span 合法 no-op、未 `Begin()` / `BeginRenderPass` 内调用（含空 span）触发粘性 `CommandListInvalidState`、`Reset()` 恢复、内部 `ComputeTextureBarrierBits` / `ComputeBufferBarrierBits` 全量真值表断言。
  2. OpenGL 4.3 / 4.5+ GPU 集成测试（`Tests/RHI/RhiOpenGLTests.cpp`）：正常 `RenderPass -> ResourceBarrier -> RenderPass` 流程 `Submit` 成功且无 GL 错误、读回像素正确（注：如实记录 OpenGL 对 FBO→采样隐式同步，本用例验证端到端契约而非证明 barrier 同步效果）；覆盖 `DepthStencilWrite`/`Read`、`TexCube` 子面范围、`BufferBarrier` 全范围与子范围、以及全部负面预校验路径（悬空/销毁后句柄、跨设备句柄、手工构造 Pass 内 Barrier 字节流、`afterState == Undefined`、`Present`、Buffer `ShaderRead`、`static_cast<ResourceState>(0xFFFFU)`、深度/颜色格式错配、Usage 不匹配、`0xFFFFFFFF` / `UINT32_MAX - 1` mip/layer 边界、offset/size 越界）。注：`CopySrc`/`CopyDst` 暂无 Copy 指令消费者，本期仅覆盖预校验与位掩码单测。
  3. 全量门禁：静态与共享双形态构建 + `ctest --preset test-debug` + `ctest --preset test-shared-debug` + `Tests/ConsumerTest` + `CheckCode.py` + `CheckDocs.py` + `GenerateDocIndex.py --check`。
- **预计工作量**：约 1～2 个开发迭代（含独立代码审查闭环与交付文档）。

## 8. 交叉评审意见（L 级）

- **评审模型**：`Claude Sonnet 5.5`（独立只读会话，2026-12-31）
- **总体结论**：**修改后通过**（5 个已锁定决策点无异议；建议修订 M1–M5 并在 `ADR-0014` 固化 S1–S3 语义约定）
- **对意见的处理**：
  - **M1（OpenGL 屏障依据与测试定位）**：**采纳**。已在 §3.1、§6.4、§6.5、§7 明确 OpenGL FBO→采样隐式一致、`glMemoryBarrier` 为保守 over-approximation、GL 4.5+ 不额外调 `glTextureBarrier`，并将掩码验证与 GPU 端到端契约验证解耦。
  - **M2（Buffer `ShaderRead` Usage 规则）**：**采纳**。1.1 期禁止 Buffer `ShaderRead`（判 `InvalidBarrier`），待未来 SSBO/Compute 需求再引入。
  - **M3（状态白名单与非法枚举值）**：**采纳**。§6.3 改为显式 `switch` 白名单 + `default`，并在 `Barrier.h` Doxygen 标注适用资源类型与增补 `0xFFFFU` 负面测试。
  - **M4（内部编码细节 A–E）**：**采纳**。§6.2 补齐 `WriteCommand` 升级、`SetBindGroup`/`BeginDebugGroup` 上限策略、`reserved == 0U` 校验、逐元素 `memcpy` 防未对齐、除法防溢出与超限粘性错误、`Barrier.h` `static_assert` 布局断言。
  - **M5（`Present` 与 `SwapChainHandle` 关系）**：**采纳（选项 2）**。保留 `Present = 7U` 仅作未来 `SwapChain` 屏障预留，本期 `TextureBarrier` 传入 `Present` 返回 `InvalidBarrier` 并移除 GL 映射。
  - **S1（`DepthStencilRead` 组合语义）**：**采纳**。已在 §6.1 Doxygen 与 §6.3 明确其语义与 Usage 规则。
  - **S2（WAW 与同态转换）**：**采纳**。已在 §6.4 补齐真值表并说明未来 Vulkan/DX12 的 WAW 处理。
  - **S3（`Undefined` 语义）**：**采纳**。已在 §6.1 Doxygen 与 §6.3 明确调用方责任。
  - **S4（`ResourceBarrier` 签名）**：**说明不拆重载**。保留单一函数避免 `{}` 空花括号重载歧义，已在 Doxygen 给出仅 Buffer 调用示例。
  - **S5（空 span 与录制状态顺序）**：**采纳**。明确状态检查先于空 span 判断。
  - **S6（`GetArrayLayerCount` 与剩余全部语义）**：**采纳**。已在 §6.1、§6.3 明确。
  - **S7（深度/模板 aspect）**：**采纳**。已在 §6.1 明确本期按格式自动推导。
  - **S8（`CopySrc`/`CopyDst` 衔接）**：**采纳**。已在 §6.1、§6.3、§7 明确为预留状态。
  - **N1–N4**：**全部采纳**（修正 `REQ-0015` 状态引用为 `Confirmed`、核实无宏冲突、补充 `SetDiagnostic` 诊断说明与 6 项边界测试）。

## 9. 审批结论（负责人）

- **结论**：批准
- **意见**：批准 v2 方案，同步转写 `ADR-0014` 并进入实施
- **授权**：L2 开发权限，允许修改 `Source/RHI/`、`Source/CMakeLists.txt`、`Tests/RHI/`、`Docs/Decisions/ADR-0014-RhiResourceBarrier.md`、`Work/Tasks/RhiResourceBarrier/` 及验收后同步文档

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-31 | 初版草案：完成现状实查、多 API 规范调研、3 个成熟引擎对标、候选方案对比与推荐方案详细设计 | `REQ-0015` 关卡 1 通过后，进入阶段 2 设计 |
| 2 | 2026-12-31 | 吸收 Claude Sonnet 5.5 异源交叉评审意见（M1–M5、S1–S8、N1–N4），收紧 OpenGL 映射论证、白名单校验、内部编码细节与测试契约 | 闭环 L 级交叉评审并提交关卡 2 审批 |
| 2 | 2026-12-31 | 负责人批准 `PROP-0015` v2，状态置为 `Approved`，同步转写 `ADR-0014` 并授予 L2 开发权限 | 通过关卡 2（设计关卡）与关卡 3（实施关卡） |

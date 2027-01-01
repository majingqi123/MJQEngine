#pragma once

#include <MJQ/RHI/RhiHandles.h>

#include <cstdint>
#include <type_traits>

namespace MJQ::RHI
{
/** @brief Sentinel meaning all remaining mip levels starting from baseMipLevel. */
inline constexpr std::uint32_t kAllMipLevels = 0xFFFFFFFFU;
/** @brief Sentinel meaning all remaining array layers or cube faces starting from baseArrayLayer. */
inline constexpr std::uint32_t kAllArrayLayers = 0xFFFFFFFFU;
/** @brief Sentinel meaning all remaining bytes starting from offset to the end of the buffer. */
inline constexpr std::uint64_t kWholeBufferSize = 0xFFFFFFFFFFFFFFFFULL;

/**
 * @brief Cross-backend semantic resource usage state for explicit barriers.
 *
 * Valid resource kinds:
 * - Undefined: beforeState only (Texture or Buffer); discards or ignores previous contents.
 * - ColorAttachment, DepthStencilWrite, DepthStencilRead, ShaderRead: Texture.
 * - CopySrc, CopyDst: Texture or Buffer (reserved for upcoming Copy commands and Render Graph).
 * - Present: reserved for future SwapChain barriers (rejected for TextureBarrier in 1.1).
 * - VertexBuffer, IndexBuffer, UniformBuffer: Buffer.
 *
 * DepthStencilRead represents depth-stencil read-only usage (compatible with sampling when the
 * texture also carries TextureUsage::Sampled, matching Vulkan DEPTH_STENCIL_READ_ONLY_OPTIMAL and
 * D3D12 DEPTH_READ). Callers are responsible for matching beforeState with the resource's actual
 * prior state. Future Compute/UAV milestones may append new enumerators without renumbering.
 *
 * Identifier note: ResourceBarrier matches the D3D12 member method name and has no Windows/X11
 * macro conflict.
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

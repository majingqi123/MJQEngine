#pragma once

#include <MJQ/Core/Math/Vector.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace MJQ::Debug
{
/**
 * @brief Packs 8-bit RGBA channels into a little-endian [R, G, B, A] memory layout.
 * @param r Red channel.
 * @param g Green channel.
 * @param b Blue channel.
 * @param a Alpha channel (defaults to 255).
 * @return Packed color matching RHI::Format::Rgba8Unorm byte order.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr std::uint32_t PackColorRgba8(std::uint8_t r, std::uint8_t g, std::uint8_t b,
                                                     std::uint8_t a = 255U) noexcept
{
    return static_cast<std::uint32_t>(r) | (static_cast<std::uint32_t>(g) << 8U) |
           (static_cast<std::uint32_t>(b) << 16U) | (static_cast<std::uint32_t>(a) << 24U);
}

/**
 * @brief Per-primitive debug draw options.
 *
 * durationSeconds <= 0 submits a single-frame primitive. durationSeconds > 0 submits a timed
 * primitive that remains visible for at least one frame before decaying.
 * Non-finite durationSeconds values are ignored and do not increment droppedLines.
 * depthTest selects the depth-tested bucket when true and the overlay bucket when false.
 */
struct DebugDrawOptions
{
    std::uint32_t colorRgba8 = 0xFFFFFFFFU;
    float durationSeconds = 0.0F;
    bool depthTest = true;
};

/**
 * @brief Compact 16-byte LineList vertex (position + packed RGBA8 color).
 */
struct DebugLineVertex
{
    Core::Math::Vec3 position{};
    std::uint32_t colorRgba8 = 0xFFFFFFFFU;
};

static_assert(std::is_trivially_copyable_v<DebugLineVertex>);
static_assert(sizeof(DebugLineVertex) == 16U);
static_assert(offsetof(DebugLineVertex, position) == 0U);
static_assert(offsetof(DebugLineVertex, colorRgba8) == 12U);

/**
 * @brief Frozen LineList snapshot of debug geometry.
 *
 * Topology: every 2 consecutive vertices form one line segment; vertex counts are always even.
 * Pointers remain valid until the next ExtractDrawSnapshot(), Reset(), or DebugContext destruction.
 */
struct DebugDrawSnapshot
{
    const DebugLineVertex* depthTestedVertices = nullptr;
    std::size_t depthTestedVertexCount = 0U;
    const DebugLineVertex* overlayVertices = nullptr;
    std::size_t overlayVertexCount = 0U;
    std::uint64_t frameIndex = 0U;
    std::uint32_t droppedLines = 0U;
};
} // namespace MJQ::Debug

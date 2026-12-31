#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Renderer
{
/**
 * @brief Renderer-layer error codes occupying the Core::ErrorCode::RendererBase range (1536..1548).
 */
enum class RendererError : std::uint32_t
{
    InvalidArgument = 1536,
    NotInitialized = 1537,
    UnsupportedPipeline = 1538,
    ShaderLoadFailed = 1539,
    ShaderCompileFailed = 1540,
    PipelineCreationFailed = 1541,
    GpuResourceCreationFailed = 1542,
    InvalidHandle = 1543,
    CapacityExceeded = 1544,
    InvalidRenderTarget = 1545,
    SubmitFailed = 1546,
    OutOfMemory = 1547,
    InternalFailure = 1548
};

/**
 * @brief Converts a RendererError code into the unified Core::ErrorCode domain.
 * @param error Renderer-specific error code.
 * @return Equivalent Core::ErrorCode value.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Core::ErrorCode ToErrorCode(RendererError error) noexcept
{
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- RendererBase reserves 1536..1791 for Renderer.
    return static_cast<Core::ErrorCode>(static_cast<std::uint32_t>(error));
}

/**
 * @brief Maps a RendererError to a static null-terminated ASCII description.
 * @param error Renderer error code.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* RendererErrorToString(RendererError error) noexcept;

/**
 * @brief Constructs a Core::Error from a RendererError using its default static message.
 * @param error Renderer error code.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Error MakeRendererError(RendererError error) noexcept;

/**
 * @brief Constructs a Core::Error from a RendererError and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param error Renderer error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N>
[[nodiscard]] consteval Core::Error MakeRendererError(RendererError error, const char (&literal)[N]) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = literal};
}
} // namespace MJQ::Renderer

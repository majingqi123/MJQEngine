#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::RHI
{
/**
 * @brief RHI-layer error codes occupying the Core::ErrorCode::RhiBase range (512..767).
 */
enum class RhiError : std::uint32_t
{
    BackendUnavailable = 512,
    ContextCreationFailed = 513,
    UnsupportedVersion = 514,
    UnsupportedFormat = 515,
    InvalidHandle = 516,
    ShaderCompileFailed = 517,
    PipelineCreationFailed = 518,
    SwapChainCreationFailed = 519,
    SwapChainResizeFailed = 520,
    CommandListInvalidState = 521,
    ResourceLimitExceeded = 522,
    DeviceLost = 523,
    UnsupportedClipDepthMode = 524,
    IncompatiblePipeline = 525,
    InvalidBarrier = 526
};

/**
 * @brief Converts an RhiError code into the unified Core::ErrorCode domain.
 * @param error RHI-specific error code.
 * @return Equivalent Core::ErrorCode value.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Core::ErrorCode ToErrorCode(RhiError error) noexcept
{
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- RhiBase reserves 512..767 for RHI.
    return static_cast<Core::ErrorCode>(static_cast<std::uint32_t>(error));
}

/**
 * @brief Maps an RhiError to a static null-terminated ASCII description.
 * @param error RHI error code.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* RhiErrorToString(RhiError error) noexcept;

/**
 * @brief Constructs a Core::Error from an RhiError using its default static message.
 * @param error RHI error code.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Error MakeRhiError(RhiError error) noexcept;

/**
 * @brief Constructs a Core::Error from an RhiError and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param error RHI error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N>
[[nodiscard]] consteval Core::Error MakeRhiError(RhiError error, const char (&literal)[N]) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = literal};
}
} // namespace MJQ::RHI

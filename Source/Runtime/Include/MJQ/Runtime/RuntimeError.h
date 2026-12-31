#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Runtime
{
/**
 * @brief Runtime-layer error codes occupying the Core::ErrorCode::RuntimeBase range (1792..1797).
 */
enum class RuntimeError : std::uint32_t
{
    InvalidConfig = 1792,
    NotInitialized = 1793,
    AlreadyRunning = 1794,
    OffscreenTargetFailed = 1795,
    OutOfMemory = 1796,
    InternalFailure = 1797
};

/**
 * @brief Converts a RuntimeError code into the unified Core::ErrorCode domain.
 * @param error Runtime-specific error code.
 * @return Equivalent Core::ErrorCode value.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Core::ErrorCode ToErrorCode(RuntimeError error) noexcept
{
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- RuntimeBase reserves 1792..2047 for Runtime.
    return static_cast<Core::ErrorCode>(static_cast<std::uint32_t>(error));
}

/**
 * @brief Maps a RuntimeError to a static null-terminated ASCII description.
 * @param error Runtime error code.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* RuntimeErrorToString(RuntimeError error) noexcept;

/**
 * @brief Constructs a Core::Error from a RuntimeError using its default static message.
 * @param error Runtime error code.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Error MakeRuntimeError(RuntimeError error) noexcept;

/**
 * @brief Constructs a Core::Error from a RuntimeError and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param error Runtime error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N>
[[nodiscard]] consteval Core::Error MakeRuntimeError(RuntimeError error, const char (&literal)[N]) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = literal};
}
} // namespace MJQ::Runtime

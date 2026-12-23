#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Debug
{
/**
 * @brief Debug-layer error codes occupying the Core::ErrorCode::DebugBase range (1024..1279).
 */
enum class DebugError : std::uint32_t
{
    InvalidConfig = 1024,
    InvalidArgument = 1025,
    InvalidState = 1026,
    OutOfMemory = 1027,
    NotInitialized = 1028
};

/**
 * @brief Converts a DebugError code into the unified Core::ErrorCode domain.
 * @param error Debug-specific error code.
 * @return Equivalent Core::ErrorCode value.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Core::ErrorCode ToErrorCode(DebugError error) noexcept
{
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- DebugBase reserves 1024..1279 for Debug.
    return static_cast<Core::ErrorCode>(static_cast<std::uint32_t>(error));
}

/**
 * @brief Maps a DebugError to a static null-terminated ASCII description.
 * @param error Debug error code.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* DebugErrorToString(DebugError error) noexcept;

/**
 * @brief Constructs a Core::Error from a DebugError using its default static message.
 * @param error Debug error code.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Error MakeDebugError(DebugError error) noexcept;

/**
 * @brief Constructs a Core::Error from a DebugError and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param error Debug error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N>
[[nodiscard]] consteval Core::Error MakeDebugError(DebugError error, const char (&literal)[N]) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = literal};
}
} // namespace MJQ::Debug

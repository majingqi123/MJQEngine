#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Scene
{
/**
 * @brief Scene-layer error codes occupying the Core::ErrorCode::SceneBase range (1280..1291).
 */
enum class SceneError : std::uint32_t
{
    InvalidArgument = 1280,
    NotInitialized = 1281,
    InvalidEntity = 1282,
    ComponentNotFound = 1283,
    ComponentAlreadyExists = 1284,
    HierarchyCycle = 1285,
    HierarchyTooDeep = 1286,
    CapacityExceeded = 1287,
    InvalidResource = 1288,
    OutOfMemory = 1289,
    InternalFailure = 1290,
    SingularTransform = 1291
};

/**
 * @brief Converts a SceneError code into the unified Core::ErrorCode domain.
 * @param error Scene-specific error code.
 * @return Equivalent Core::ErrorCode value.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Core::ErrorCode ToErrorCode(SceneError error) noexcept
{
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- SceneBase reserves 1280..1535 for Scene.
    return static_cast<Core::ErrorCode>(static_cast<std::uint32_t>(error));
}

/**
 * @brief Maps a SceneError to a static null-terminated ASCII description.
 * @param error Scene error code.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* SceneErrorToString(SceneError error) noexcept;

/**
 * @brief Constructs a Core::Error from a SceneError using its default static message.
 * @param error Scene error code.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Error MakeSceneError(SceneError error) noexcept;

/**
 * @brief Constructs a Core::Error from a SceneError and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param error Scene error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N>
[[nodiscard]] consteval Core::Error MakeSceneError(SceneError error, const char (&literal)[N]) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = literal};
}
} // namespace MJQ::Scene

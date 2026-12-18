#pragma once

#include <cmath>
#include <cstdint>

namespace MJQ::Core::Math
{
inline constexpr float kPi = 3.14159265358979323846F;
inline constexpr float kTwoPi = 6.28318530717958647692F;
inline constexpr float kHalfPi = 1.57079632679489661923F;
inline constexpr float kDegToRad = kPi / 180.0F;
inline constexpr float kRadToDeg = 180.0F / kPi;
inline constexpr float kEpsilon = 1.0e-5F;

/**
 * @brief Clip-space Z depth mapping convention for projection matrices.
 */
enum class ClipDepthMode : std::uint8_t
{
    ZeroToOne = 0,
    ReversedZeroToOne = 1,
    MinusOneToOne = 2
};

/**
 * @brief Converts an angle from degrees to radians.
 * @param degrees Angle in degrees.
 * @return Angle in radians.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr float Radians(float degrees) noexcept
{
    return degrees * kDegToRad;
}

/**
 * @brief Converts an angle from radians to degrees.
 * @param radians Angle in radians.
 * @return Angle in degrees.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr float Degrees(float radians) noexcept
{
    return radians * kRadToDeg;
}

/**
 * @brief Returns the absolute value of a float.
 * @param value Input value.
 * @return Non-negative magnitude.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr float Abs(float value) noexcept
{
    return value < 0.0F ? -value : value;
}

/**
 * @brief Returns the minimum of two values.
 * @param a First value.
 * @param b Second value.
 * @return Smaller value.
 * @note Errors: Never fails; noexcept.
 */
template <typename T> [[nodiscard]] constexpr T Min(T a, T b) noexcept
{
    return (a < b) ? a : b;
}

/**
 * @brief Returns the maximum of two values.
 * @param a First value.
 * @param b Second value.
 * @return Larger value.
 * @note Errors: Never fails; noexcept.
 */
template <typename T> [[nodiscard]] constexpr T Max(T a, T b) noexcept
{
    return (a > b) ? a : b;
}

/**
 * @brief Clamps a value into the inclusive range [minValue, maxValue].
 * @param value Input value.
 * @param minValue Lower bound.
 * @param maxValue Upper bound.
 * @return Clamped value.
 * @note Errors: Never fails; noexcept.
 */
template <typename T> [[nodiscard]] constexpr T Clamp(T value, T minValue, T maxValue) noexcept
{
    if (value < minValue)
    {
        return minValue;
    }
    if (value > maxValue)
    {
        return maxValue;
    }
    return value;
}

/**
 * @brief Linearly interpolates between a and b by t.
 * @param a Start value (t = 0).
 * @param b End value (t = 1).
 * @param t Interpolation factor.
 * @return Interpolated value.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr float Lerp(float a, float b, float t) noexcept
{
    return a + (b - a) * t;
}

/**
 * @brief Checks whether two floats are within epsilon of each other.
 * @param a First value.
 * @param b Second value.
 * @param epsilon Maximum allowed absolute difference.
 * @return True if |a - b| <= epsilon.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr bool NearlyEqual(float a, float b, float epsilon = kEpsilon) noexcept
{
    return Abs(a - b) <= epsilon;
}

/**
 * @brief Checks whether a float is within epsilon of zero.
 * @param value Input value.
 * @param epsilon Maximum allowed magnitude.
 * @return True if |value| <= epsilon.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr bool NearlyZero(float value, float epsilon = kEpsilon) noexcept
{
    return Abs(value) <= epsilon;
}

/**
 * @brief Computes square root safely (returns 0 for non-positive inputs).
 * @param value Input value.
 * @return Square root of value, or 0 if value <= 0.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] inline float SafeSqrt(float value) noexcept
{
    return value > 0.0F ? std::sqrt(value) : 0.0F;
}
} // namespace MJQ::Core::Math

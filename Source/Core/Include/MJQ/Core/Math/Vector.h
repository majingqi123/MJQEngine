#pragma once

#include <MJQ/Core/Math/MathCommon.h>

#include <cstdint>

namespace MJQ::Core::Math
{
/**
 * @brief 2D single-precision floating-point vector.
 */
struct Vec2
{
    float x = 0.0F;
    float y = 0.0F;

    [[nodiscard]] static constexpr Vec2 Zero() noexcept
    {
        return Vec2{0.0F, 0.0F};
    }

    [[nodiscard]] static constexpr Vec2 One() noexcept
    {
        return Vec2{1.0F, 1.0F};
    }

    [[nodiscard]] constexpr Vec2 operator+() const noexcept
    {
        return *this;
    }

    [[nodiscard]] constexpr Vec2 operator-() const noexcept
    {
        return Vec2{-x, -y};
    }

    [[nodiscard]] constexpr Vec2 operator+(const Vec2& rhs) const noexcept
    {
        return Vec2{x + rhs.x, y + rhs.y};
    }

    [[nodiscard]] constexpr Vec2 operator-(const Vec2& rhs) const noexcept
    {
        return Vec2{x - rhs.x, y - rhs.y};
    }

    [[nodiscard]] constexpr Vec2 operator*(float scalar) const noexcept
    {
        return Vec2{x * scalar, y * scalar};
    }

    [[nodiscard]] constexpr Vec2 operator*(const Vec2& rhs) const noexcept
    {
        return Vec2{x * rhs.x, y * rhs.y};
    }

    [[nodiscard]] constexpr Vec2 operator/(float scalar) const noexcept
    {
        return Vec2{x / scalar, y / scalar};
    }

    constexpr Vec2& operator+=(const Vec2& rhs) noexcept
    {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }

    constexpr Vec2& operator-=(const Vec2& rhs) noexcept
    {
        x -= rhs.x;
        y -= rhs.y;
        return *this;
    }

    constexpr Vec2& operator*=(float scalar) noexcept
    {
        x *= scalar;
        y *= scalar;
        return *this;
    }

    constexpr Vec2& operator/=(float scalar) noexcept
    {
        x /= scalar;
        y /= scalar;
        return *this;
    }

    [[nodiscard]] constexpr bool operator==(const Vec2& other) const noexcept = default;
};

[[nodiscard]] constexpr Vec2 operator*(float scalar, const Vec2& v) noexcept
{
    return v * scalar;
}

/**
 * @brief 3D single-precision floating-point vector (left-handed: +X right, +Y up, +Z forward).
 */
struct Vec3
{
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;

    [[nodiscard]] static constexpr Vec3 Zero() noexcept
    {
        return Vec3{0.0F, 0.0F, 0.0F};
    }

    [[nodiscard]] static constexpr Vec3 One() noexcept
    {
        return Vec3{1.0F, 1.0F, 1.0F};
    }

    [[nodiscard]] static constexpr Vec3 UnitX() noexcept
    {
        return Vec3{1.0F, 0.0F, 0.0F};
    }

    [[nodiscard]] static constexpr Vec3 UnitY() noexcept
    {
        return Vec3{0.0F, 1.0F, 0.0F};
    }

    [[nodiscard]] static constexpr Vec3 UnitZ() noexcept
    {
        return Vec3{0.0F, 0.0F, 1.0F};
    }

    [[nodiscard]] constexpr Vec3 operator+() const noexcept
    {
        return *this;
    }

    [[nodiscard]] constexpr Vec3 operator-() const noexcept
    {
        return Vec3{-x, -y, -z};
    }

    [[nodiscard]] constexpr Vec3 operator+(const Vec3& rhs) const noexcept
    {
        return Vec3{x + rhs.x, y + rhs.y, z + rhs.z};
    }

    [[nodiscard]] constexpr Vec3 operator-(const Vec3& rhs) const noexcept
    {
        return Vec3{x - rhs.x, y - rhs.y, z - rhs.z};
    }

    [[nodiscard]] constexpr Vec3 operator*(float scalar) const noexcept
    {
        return Vec3{x * scalar, y * scalar, z * scalar};
    }

    [[nodiscard]] constexpr Vec3 operator*(const Vec3& rhs) const noexcept
    {
        return Vec3{x * rhs.x, y * rhs.y, z * rhs.z};
    }

    [[nodiscard]] constexpr Vec3 operator/(float scalar) const noexcept
    {
        return Vec3{x / scalar, y / scalar, z / scalar};
    }

    constexpr Vec3& operator+=(const Vec3& rhs) noexcept
    {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }

    constexpr Vec3& operator-=(const Vec3& rhs) noexcept
    {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }

    constexpr Vec3& operator*=(float scalar) noexcept
    {
        x *= scalar;
        y *= scalar;
        z *= scalar;
        return *this;
    }

    constexpr Vec3& operator/=(float scalar) noexcept
    {
        x /= scalar;
        y /= scalar;
        z /= scalar;
        return *this;
    }

    [[nodiscard]] constexpr bool operator==(const Vec3& other) const noexcept = default;
};

[[nodiscard]] constexpr Vec3 operator*(float scalar, const Vec3& v) noexcept
{
    return v * scalar;
}

/**
 * @brief 4D single-precision floating-point vector.
 */
struct Vec4
{
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float w = 0.0F;

    [[nodiscard]] static constexpr Vec4 Zero() noexcept
    {
        return Vec4{0.0F, 0.0F, 0.0F, 0.0F};
    }

    [[nodiscard]] static constexpr Vec4 One() noexcept
    {
        return Vec4{1.0F, 1.0F, 1.0F, 1.0F};
    }

    [[nodiscard]] constexpr float& operator[](std::uint32_t index) noexcept
    {
        switch (index)
        {
            case 0U:
                return x;
            case 1U:
                return y;
            case 2U:
                return z;
            default:
                return w;
        }
    }

    [[nodiscard]] constexpr float operator[](std::uint32_t index) const noexcept
    {
        switch (index)
        {
            case 0U:
                return x;
            case 1U:
                return y;
            case 2U:
                return z;
            default:
                return w;
        }
    }

    [[nodiscard]] constexpr Vec4 operator+() const noexcept
    {
        return *this;
    }

    [[nodiscard]] constexpr Vec4 operator-() const noexcept
    {
        return Vec4{-x, -y, -z, -w};
    }

    [[nodiscard]] constexpr Vec4 operator+(const Vec4& rhs) const noexcept
    {
        return Vec4{x + rhs.x, y + rhs.y, z + rhs.z, w + rhs.w};
    }

    [[nodiscard]] constexpr Vec4 operator-(const Vec4& rhs) const noexcept
    {
        return Vec4{x - rhs.x, y - rhs.y, z - rhs.z, w - rhs.w};
    }

    [[nodiscard]] constexpr Vec4 operator*(float scalar) const noexcept
    {
        return Vec4{x * scalar, y * scalar, z * scalar, w * scalar};
    }

    [[nodiscard]] constexpr Vec4 operator*(const Vec4& rhs) const noexcept
    {
        return Vec4{x * rhs.x, y * rhs.y, z * rhs.z, w * rhs.w};
    }

    [[nodiscard]] constexpr Vec4 operator/(float scalar) const noexcept
    {
        return Vec4{x / scalar, y / scalar, z / scalar, w / scalar};
    }

    constexpr Vec4& operator+=(const Vec4& rhs) noexcept
    {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        w += rhs.w;
        return *this;
    }

    constexpr Vec4& operator-=(const Vec4& rhs) noexcept
    {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        w -= rhs.w;
        return *this;
    }

    constexpr Vec4& operator*=(float scalar) noexcept
    {
        x *= scalar;
        y *= scalar;
        z *= scalar;
        w *= scalar;
        return *this;
    }

    [[nodiscard]] constexpr bool operator==(const Vec4& other) const noexcept = default;
};

[[nodiscard]] constexpr Vec4 operator*(float scalar, const Vec4& v) noexcept
{
    return v * scalar;
}

/**
 * @brief 2D signed integer vector.
 */
struct Int2
{
    std::int32_t x = 0;
    std::int32_t y = 0;

    [[nodiscard]] constexpr bool operator==(const Int2& other) const noexcept = default;
};

/**
 * @brief 2D unsigned integer vector.
 */
struct UInt2
{
    std::uint32_t x = 0;
    std::uint32_t y = 0;

    [[nodiscard]] constexpr bool operator==(const UInt2& other) const noexcept = default;
};

[[nodiscard]] constexpr float Dot(const Vec2& a, const Vec2& b) noexcept
{
    return (a.x * b.x) + (a.y * b.y);
}

[[nodiscard]] constexpr float Dot(const Vec3& a, const Vec3& b) noexcept
{
    return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
}

[[nodiscard]] constexpr float Dot(const Vec4& a, const Vec4& b) noexcept
{
    return (a.x * b.x) + (a.y * b.y) + (a.z * b.z) + (a.w * b.w);
}

/**
 * @brief Computes the 3D cross product (in left-handed coordinates: Cross(+X, +Y) = +Z).
 * @param a Left operand.
 * @param b Right operand.
 * @return Cross product vector.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Vec3 Cross(const Vec3& a, const Vec3& b) noexcept
{
    return Vec3{(a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x)};
}

[[nodiscard]] constexpr float LengthSquared(const Vec2& v) noexcept
{
    return Dot(v, v);
}

[[nodiscard]] constexpr float LengthSquared(const Vec3& v) noexcept
{
    return Dot(v, v);
}

[[nodiscard]] constexpr float LengthSquared(const Vec4& v) noexcept
{
    return Dot(v, v);
}

[[nodiscard]] inline float Length(const Vec2& v) noexcept
{
    return SafeSqrt(LengthSquared(v));
}

[[nodiscard]] inline float Length(const Vec3& v) noexcept
{
    return SafeSqrt(LengthSquared(v));
}

[[nodiscard]] inline float Length(const Vec4& v) noexcept
{
    return SafeSqrt(LengthSquared(v));
}

[[nodiscard]] constexpr float DistanceSquared(const Vec3& a, const Vec3& b) noexcept
{
    return LengthSquared(a - b);
}

[[nodiscard]] inline float Distance(const Vec3& a, const Vec3& b) noexcept
{
    return Length(a - b);
}

/**
 * @brief Normalizes a Vec2; returns Zero() if length <= epsilon.
 * @param v Input vector.
 * @param epsilon Minimum length threshold.
 * @return Unit vector or Zero().
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] inline Vec2 Normalize(const Vec2& v, float epsilon = kEpsilon) noexcept
{
    const float lenSq = LengthSquared(v);
    if (lenSq <= epsilon * epsilon)
    {
        return Vec2::Zero();
    }
    return v / std::sqrt(lenSq);
}

/**
 * @brief Normalizes a Vec3; returns Zero() if length <= epsilon.
 * @param v Input vector.
 * @param epsilon Minimum length threshold.
 * @return Unit vector or Zero().
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] inline Vec3 Normalize(const Vec3& v, float epsilon = kEpsilon) noexcept
{
    const float lenSq = LengthSquared(v);
    if (lenSq <= epsilon * epsilon)
    {
        return Vec3::Zero();
    }
    return v / std::sqrt(lenSq);
}

/**
 * @brief Normalizes a Vec4; returns Zero() if length <= epsilon.
 * @param v Input vector.
 * @param epsilon Minimum length threshold.
 * @return Unit vector or Zero().
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] inline Vec4 Normalize(const Vec4& v, float epsilon = kEpsilon) noexcept
{
    const float lenSq = LengthSquared(v);
    if (lenSq <= epsilon * epsilon)
    {
        return Vec4::Zero();
    }
    return v / std::sqrt(lenSq);
}

[[nodiscard]] constexpr Vec2 Lerp(const Vec2& a, const Vec2& b, float t) noexcept
{
    return a + (b - a) * t;
}

[[nodiscard]] constexpr Vec3 Lerp(const Vec3& a, const Vec3& b, float t) noexcept
{
    return a + (b - a) * t;
}

[[nodiscard]] constexpr Vec4 Lerp(const Vec4& a, const Vec4& b, float t) noexcept
{
    return a + (b - a) * t;
}

[[nodiscard]] constexpr Vec3 Min(const Vec3& a, const Vec3& b) noexcept
{
    return Vec3{Min(a.x, b.x), Min(a.y, b.y), Min(a.z, b.z)};
}

[[nodiscard]] constexpr Vec3 Max(const Vec3& a, const Vec3& b) noexcept
{
    return Vec3{Max(a.x, b.x), Max(a.y, b.y), Max(a.z, b.z)};
}

[[nodiscard]] constexpr bool NearlyEqual(const Vec2& a, const Vec2& b, float epsilon = kEpsilon) noexcept
{
    return NearlyEqual(a.x, b.x, epsilon) && NearlyEqual(a.y, b.y, epsilon);
}

[[nodiscard]] constexpr bool NearlyEqual(const Vec3& a, const Vec3& b, float epsilon = kEpsilon) noexcept
{
    return NearlyEqual(a.x, b.x, epsilon) && NearlyEqual(a.y, b.y, epsilon) && NearlyEqual(a.z, b.z, epsilon);
}

[[nodiscard]] constexpr bool NearlyEqual(const Vec4& a, const Vec4& b, float epsilon = kEpsilon) noexcept
{
    return NearlyEqual(a.x, b.x, epsilon) && NearlyEqual(a.y, b.y, epsilon) && NearlyEqual(a.z, b.z, epsilon) &&
           NearlyEqual(a.w, b.w, epsilon);
}
} // namespace MJQ::Core::Math

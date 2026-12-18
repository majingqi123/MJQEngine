#pragma once

#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Vector.h>

#include <cmath>

namespace MJQ::Core::Math
{
/**
 * @brief Hamilton quaternion (x, y, z, w) representing 3D rotations under left-handed vector anchors.
 *
 * Positive angles follow the left-hand anchors:
 * - +Z rotates +X toward +Y
 * - +Y rotates +Z toward +X
 * - +X rotates +Y toward +Z
 * Composition q1 * q2 applies q2 first, then q1 (matching M1 * M2 * v).
 */
struct Quat
{
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float w = 1.0F;

    [[nodiscard]] static constexpr Quat Identity() noexcept
    {
        return Quat{0.0F, 0.0F, 0.0F, 1.0F};
    }

    /**
     * @brief Constructs a quaternion from a rotation axis and angle in radians.
     * @param axis Rotation axis (will be normalized; falls back to Identity() if near-zero).
     * @param angleRadians Rotation angle in radians.
     * @return Unit quaternion.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static inline Quat FromAxisAngle(const Vec3& axis, float angleRadians) noexcept
    {
        const Vec3 unitAxis = Normalize(axis);
        if (NearlyZero(LengthSquared(unitAxis)))
        {
            return Identity();
        }
        const float halfAngle = angleRadians * 0.5F;
        const float sinHalf = std::sin(halfAngle);
        const float cosHalf = std::cos(halfAngle);
        return Quat{unitAxis.x * sinHalf, unitAxis.y * sinHalf, unitAxis.z * sinHalf, cosHalf};
    }

    /**
     * @brief Constructs a quaternion from Euler angles (radians) in Unity YXZ order (Ry * Rx * Rz).
     * @param pitchRadians Rotation around +X axis in radians.
     * @param yawRadians Rotation around +Y axis in radians.
     * @param rollRadians Rotation around +Z axis in radians.
     * @return Unit quaternion equivalent to Ry(yaw) * Rx(pitch) * Rz(roll).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static inline Quat FromEulerYxz(float pitchRadians, float yawRadians, float rollRadians) noexcept
    {
        const Quat qy = FromAxisAngle(Vec3::UnitY(), yawRadians);
        const Quat qx = FromAxisAngle(Vec3::UnitX(), pitchRadians);
        const Quat qz = FromAxisAngle(Vec3::UnitZ(), rollRadians);
        return qy * qx * qz;
    }

    [[nodiscard]] constexpr Quat operator*(const Quat& rhs) const noexcept
    {
        return Quat{(w * rhs.x) + (x * rhs.w) + (y * rhs.z) - (z * rhs.y),
                    (w * rhs.y) - (x * rhs.z) + (y * rhs.w) + (z * rhs.x),
                    (w * rhs.z) + (x * rhs.y) - (y * rhs.x) + (z * rhs.w),
                    (w * rhs.w) - (x * rhs.x) - (y * rhs.y) - (z * rhs.z)};
    }

    [[nodiscard]] constexpr Quat operator-() const noexcept
    {
        return Quat{-x, -y, -z, -w};
    }

    [[nodiscard]] constexpr bool operator==(const Quat& other) const noexcept = default;
};

[[nodiscard]] constexpr float Dot(const Quat& a, const Quat& b) noexcept
{
    return (a.x * b.x) + (a.y * b.y) + (a.z * b.z) + (a.w * b.w);
}

[[nodiscard]] constexpr float LengthSquared(const Quat& q) noexcept
{
    return Dot(q, q);
}

[[nodiscard]] inline float Length(const Quat& q) noexcept
{
    return SafeSqrt(LengthSquared(q));
}

[[nodiscard]] constexpr Quat Conjugate(const Quat& q) noexcept
{
    return Quat{-q.x, -q.y, -q.z, q.w};
}

/**
 * @brief Normalizes a quaternion; returns Identity() if length <= epsilon.
 * @param q Input quaternion.
 * @param epsilon Minimum length threshold.
 * @return Unit quaternion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] inline Quat Normalize(const Quat& q, float epsilon = kEpsilon) noexcept
{
    const float lenSq = LengthSquared(q);
    if (lenSq <= epsilon * epsilon)
    {
        return Quat::Identity();
    }
    const float invLen = 1.0F / std::sqrt(lenSq);
    return Quat{q.x * invLen, q.y * invLen, q.z * invLen, q.w * invLen};
}

/**
 * @brief Computes the multiplicative inverse of a quaternion (falls back to Identity() if near-zero).
 * @param q Input quaternion.
 * @return Inverse quaternion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] inline Quat Inverse(const Quat& q) noexcept
{
    const float lenSq = LengthSquared(q);
    if (NearlyZero(lenSq))
    {
        return Quat::Identity();
    }
    const float invLenSq = 1.0F / lenSq;
    return Quat{-q.x * invLenSq, -q.y * invLenSq, -q.z * invLenSq, q.w * invLenSq};
}

/**
 * @brief Rotates a 3D vector by a unit quaternion.
 * @param q Unit rotation quaternion.
 * @param v Vector to rotate.
 * @return Rotated vector.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Vec3 RotateVector(const Quat& q, const Vec3& v) noexcept
{
    const Vec3 qv{q.x, q.y, q.z};
    const Vec3 t = 2.0F * Cross(qv, v);
    return v + (q.w * t) + Cross(qv, t);
}

/**
 * @brief Spherical linear interpolation between two quaternions along the shortest arc.
 * @param a Start quaternion (t = 0).
 * @param b End quaternion (t = 1).
 * @param t Interpolation factor.
 * @return Unit interpolated quaternion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] inline Quat Slerp(const Quat& a, const Quat& b, float t) noexcept
{
    const Quat qa = Normalize(a);
    Quat qb = Normalize(b);
    float cosTheta = Dot(qa, qb);

    if (cosTheta < 0.0F)
    {
        qb = -qb;
        cosTheta = -cosTheta;
    }

    if (cosTheta > 0.9995F)
    {
        return Normalize(Quat{Lerp(qa.x, qb.x, t), Lerp(qa.y, qb.y, t), Lerp(qa.z, qb.z, t), Lerp(qa.w, qb.w, t)});
    }

    cosTheta = Clamp(cosTheta, -1.0F, 1.0F);
    const float theta = std::acos(cosTheta);
    const float sinTheta = std::sin(theta);
    if (NearlyZero(sinTheta))
    {
        return qa;
    }

    const float w0 = std::sin((1.0F - t) * theta) / sinTheta;
    const float w1 = std::sin(t * theta) / sinTheta;
    return Quat{(qa.x * w0) + (qb.x * w1), (qa.y * w0) + (qb.y * w1), (qa.z * w0) + (qb.z * w1),
                (qa.w * w0) + (qb.w * w1)};
}

[[nodiscard]] constexpr bool NearlyEqual(const Quat& a, const Quat& b, float epsilon = kEpsilon) noexcept
{
    return NearlyEqual(a.x, b.x, epsilon) && NearlyEqual(a.y, b.y, epsilon) && NearlyEqual(a.z, b.z, epsilon) &&
           NearlyEqual(a.w, b.w, epsilon);
}
} // namespace MJQ::Core::Math

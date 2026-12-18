#pragma once

#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Quaternion.h>
#include <MJQ/Core/Math/Vector.h>

#include <cmath>
#include <cstdint>

namespace MJQ::Core::Math
{
/**
 * @brief Column-major 3x3 single-precision matrix using column-vector multiplication (M * v).
 */
struct Mat3
{
    Vec3 columns[3]{Vec3::UnitX(), Vec3::UnitY(), Vec3::UnitZ()};

    [[nodiscard]] static constexpr Mat3 Identity() noexcept
    {
        return Mat3{};
    }

    /**
     * @brief Accesses element at (row, col), mapped to columns[col][row].
     * @param row Zero-based row index (0..2).
     * @param col Zero-based column index (0..2).
     * @return Reference to matrix element.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr float& At(std::uint32_t row, std::uint32_t col) noexcept
    {
        Vec3& column = columns[col];
        switch (row)
        {
            case 0U:
                return column.x;
            case 1U:
                return column.y;
            default:
                return column.z;
        }
    }

    /**
     * @brief Const access to element at (row, col), mapped to columns[col][row].
     * @param row Zero-based row index (0..2).
     * @param col Zero-based column index (0..2).
     * @return Matrix element value.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr float At(std::uint32_t row, std::uint32_t col) const noexcept
    {
        const Vec3& column = columns[col];
        switch (row)
        {
            case 0U:
                return column.x;
            case 1U:
                return column.y;
            default:
                return column.z;
        }
    }

    [[nodiscard]] constexpr Vec3 operator*(const Vec3& v) const noexcept
    {
        return (columns[0] * v.x) + (columns[1] * v.y) + (columns[2] * v.z);
    }

    [[nodiscard]] constexpr Mat3 operator*(const Mat3& rhs) const noexcept
    {
        return Mat3{{(*this) * rhs.columns[0], (*this) * rhs.columns[1], (*this) * rhs.columns[2]}};
    }

    [[nodiscard]] constexpr Mat3 Transpose() const noexcept
    {
        return Mat3{{Vec3{columns[0].x, columns[1].x, columns[2].x}, Vec3{columns[0].y, columns[1].y, columns[2].y},
                     Vec3{columns[0].z, columns[1].z, columns[2].z}}};
    }

    [[nodiscard]] constexpr float Determinant() const noexcept
    {
        return Dot(columns[0], Cross(columns[1], columns[2]));
    }

    /**
     * @brief Attempts to invert the 3x3 matrix; leaves out untouched and returns false if singular.
     * @param out Destination matrix for the inverse.
     * @param epsilon Minimum |det| threshold.
     * @return True if invertible; false if |det| <= epsilon.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool TryInverse(Mat3& out, float epsilon = kEpsilon) const noexcept
    {
        const Vec3 c01 = Cross(columns[1], columns[2]);
        const float det = Dot(columns[0], c01);
        if (NearlyZero(det, epsilon))
        {
            return false;
        }
        const float invDet = 1.0F / det;
        const Vec3 row0 = c01 * invDet;
        const Vec3 row1 = Cross(columns[2], columns[0]) * invDet;
        const Vec3 row2 = Cross(columns[0], columns[1]) * invDet;
        out = Mat3{{Vec3{row0.x, row1.x, row2.x}, Vec3{row0.y, row1.y, row2.y}, Vec3{row0.z, row1.z, row2.z}}};
        return true;
    }

    [[nodiscard]] static constexpr Mat3 FromQuat(const Quat& q) noexcept
    {
        const float xx = q.x * q.x;
        const float yy = q.y * q.y;
        const float zz = q.z * q.z;
        const float xy = q.x * q.y;
        const float xz = q.x * q.z;
        const float yz = q.y * q.z;
        const float wx = q.w * q.x;
        const float wy = q.w * q.y;
        const float wz = q.w * q.z;

        return Mat3{{Vec3{1.0F - 2.0F * (yy + zz), 2.0F * (xy + wz), 2.0F * (xz - wy)},
                     Vec3{2.0F * (xy - wz), 1.0F - 2.0F * (xx + zz), 2.0F * (yz + wx)},
                     Vec3{2.0F * (xz + wy), 2.0F * (yz - wx), 1.0F - 2.0F * (xx + yy)}}};
    }

    [[nodiscard]] constexpr bool operator==(const Mat3& other) const noexcept = default;
};

/**
 * @brief Column-major 4x4 single-precision matrix (left-handed +Y up / +Z forward, M * v).
 */
struct Mat4
{
    Vec4 columns[4]{
        Vec4{1.0F, 0.0F, 0.0F, 0.0F},
        Vec4{0.0F, 1.0F, 0.0F, 0.0F},
        Vec4{0.0F, 0.0F, 1.0F, 0.0F},
        Vec4{0.0F, 0.0F, 0.0F, 1.0F},
    };

    [[nodiscard]] static constexpr Mat4 Identity() noexcept
    {
        return Mat4{};
    }

    /**
     * @brief Accesses element at (row, col), mapped to columns[col][row].
     * @param row Zero-based row index (0..3).
     * @param col Zero-based column index (0..3).
     * @return Reference to matrix element.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr float& At(std::uint32_t row, std::uint32_t col) noexcept
    {
        return columns[col][row];
    }

    /**
     * @brief Const access to element at (row, col), mapped to columns[col][row].
     * @param row Zero-based row index (0..3).
     * @param col Zero-based column index (0..3).
     * @return Matrix element value.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr float At(std::uint32_t row, std::uint32_t col) const noexcept
    {
        return columns[col][row];
    }

    [[nodiscard]] constexpr Vec4 operator*(const Vec4& v) const noexcept
    {
        return (columns[0] * v.x) + (columns[1] * v.y) + (columns[2] * v.z) + (columns[3] * v.w);
    }

    [[nodiscard]] constexpr Mat4 operator*(const Mat4& rhs) const noexcept
    {
        return Mat4{
            {(*this) * rhs.columns[0], (*this) * rhs.columns[1], (*this) * rhs.columns[2], (*this) * rhs.columns[3]}};
    }

    /**
     * @brief Transforms a 3D point (assumes w = 1, applies translation).
     * @param point Input 3D point.
     * @return Transformed 3D point.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr Vec3 TransformPoint(const Vec3& point) const noexcept
    {
        const Vec4 r = (*this) * Vec4{point.x, point.y, point.z, 1.0F};
        return Vec3{r.x, r.y, r.z};
    }

    /**
     * @brief Transforms a 3D direction vector (assumes w = 0, ignores translation).
     * @param direction Input 3D direction.
     * @return Transformed 3D direction.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr Vec3 TransformVector(const Vec3& direction) const noexcept
    {
        const Vec4 r = (*this) * Vec4{direction.x, direction.y, direction.z, 0.0F};
        return Vec3{r.x, r.y, r.z};
    }

    [[nodiscard]] constexpr Mat4 Transpose() const noexcept
    {
        return Mat4{{
            Vec4{columns[0].x, columns[1].x, columns[2].x, columns[3].x},
            Vec4{columns[0].y, columns[1].y, columns[2].y, columns[3].y},
            Vec4{columns[0].z, columns[1].z, columns[2].z, columns[3].z},
            Vec4{columns[0].w, columns[1].w, columns[2].w, columns[3].w},
        }};
    }

    /**
     * @brief Attempts to invert the 4x4 matrix; leaves out untouched and returns false if singular.
     * @param out Destination matrix for the inverse.
     * @param epsilon Minimum |det| threshold.
     * @return True if invertible; false if |det| <= epsilon.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool TryInverse(Mat4& out, float epsilon = kEpsilon) const noexcept
    {
        const float a00 = At(0, 0);
        const float a01 = At(0, 1);
        const float a02 = At(0, 2);
        const float a03 = At(0, 3);
        const float a10 = At(1, 0);
        const float a11 = At(1, 1);
        const float a12 = At(1, 2);
        const float a13 = At(1, 3);
        const float a20 = At(2, 0);
        const float a21 = At(2, 1);
        const float a22 = At(2, 2);
        const float a23 = At(2, 3);
        const float a30 = At(3, 0);
        const float a31 = At(3, 1);
        const float a32 = At(3, 2);
        const float a33 = At(3, 3);

        const float b00 = (a00 * a11) - (a01 * a10);
        const float b01 = (a00 * a12) - (a02 * a10);
        const float b02 = (a00 * a13) - (a03 * a10);
        const float b03 = (a01 * a12) - (a02 * a11);
        const float b04 = (a01 * a13) - (a03 * a11);
        const float b05 = (a02 * a13) - (a03 * a12);
        const float b06 = (a20 * a31) - (a21 * a30);
        const float b07 = (a20 * a32) - (a22 * a30);
        const float b08 = (a20 * a33) - (a23 * a30);
        const float b09 = (a21 * a32) - (a22 * a31);
        const float b10 = (a21 * a33) - (a23 * a31);
        const float b11 = (a22 * a33) - (a23 * a32);

        const float det = (b00 * b11) - (b01 * b10) + (b02 * b09) + (b03 * b08) - (b04 * b07) + (b05 * b06);
        if (NearlyZero(det, epsilon))
        {
            return false;
        }

        const float invDet = 1.0F / det;
        Mat4 result{};
        result.At(0, 0) = ((a11 * b11) - (a12 * b10) + (a13 * b09)) * invDet;
        result.At(0, 1) = (-(a01 * b11) + (a02 * b10) - (a03 * b09)) * invDet;
        result.At(0, 2) = ((a31 * b05) - (a32 * b04) + (a33 * b03)) * invDet;
        result.At(0, 3) = (-(a21 * b05) + (a22 * b04) - (a23 * b03)) * invDet;

        result.At(1, 0) = (-(a10 * b11) + (a12 * b08) - (a13 * b07)) * invDet;
        result.At(1, 1) = ((a00 * b11) - (a02 * b08) + (a03 * b07)) * invDet;
        result.At(1, 2) = (-(a30 * b05) + (a32 * b02) - (a33 * b01)) * invDet;
        result.At(1, 3) = ((a20 * b05) - (a22 * b02) + (a23 * b01)) * invDet;

        result.At(2, 0) = ((a10 * b10) - (a11 * b08) + (a13 * b06)) * invDet;
        result.At(2, 1) = (-(a00 * b10) + (a01 * b08) - (a03 * b06)) * invDet;
        result.At(2, 2) = ((a30 * b04) - (a31 * b02) + (a33 * b00)) * invDet;
        result.At(2, 3) = (-(a20 * b04) + (a21 * b02) - (a23 * b00)) * invDet;

        result.At(3, 0) = (-(a10 * b09) + (a11 * b07) - (a12 * b06)) * invDet;
        result.At(3, 1) = ((a00 * b09) - (a01 * b07) + (a02 * b06)) * invDet;
        result.At(3, 2) = (-(a30 * b03) + (a31 * b01) - (a32 * b00)) * invDet;
        result.At(3, 3) = ((a20 * b03) - (a21 * b01) + (a22 * b00)) * invDet;

        out = result;
        return true;
    }

    [[nodiscard]] static constexpr Mat4 Translate(const Vec3& translation) noexcept
    {
        Mat4 m = Identity();
        m.columns[3] = Vec4{translation.x, translation.y, translation.z, 1.0F};
        return m;
    }

    [[nodiscard]] static constexpr Mat4 Scale(const Vec3& scale) noexcept
    {
        Mat4 m = Identity();
        m.At(0, 0) = scale.x;
        m.At(1, 1) = scale.y;
        m.At(2, 2) = scale.z;
        return m;
    }

    [[nodiscard]] static inline Mat4 RotateX(float angleRadians) noexcept
    {
        const float c = std::cos(angleRadians);
        const float s = std::sin(angleRadians);
        Mat4 m = Identity();
        m.columns[1] = Vec4{0.0F, c, s, 0.0F};
        m.columns[2] = Vec4{0.0F, -s, c, 0.0F};
        return m;
    }

    [[nodiscard]] static inline Mat4 RotateY(float angleRadians) noexcept
    {
        const float c = std::cos(angleRadians);
        const float s = std::sin(angleRadians);
        Mat4 m = Identity();
        m.columns[0] = Vec4{c, 0.0F, -s, 0.0F};
        m.columns[2] = Vec4{s, 0.0F, c, 0.0F};
        return m;
    }

    [[nodiscard]] static inline Mat4 RotateZ(float angleRadians) noexcept
    {
        const float c = std::cos(angleRadians);
        const float s = std::sin(angleRadians);
        Mat4 m = Identity();
        m.columns[0] = Vec4{c, s, 0.0F, 0.0F};
        m.columns[1] = Vec4{-s, c, 0.0F, 0.0F};
        return m;
    }

    [[nodiscard]] static constexpr Mat4 FromQuat(const Quat& q) noexcept
    {
        const Mat3 r = Mat3::FromQuat(q);
        return Mat4{{
            Vec4{r.columns[0].x, r.columns[0].y, r.columns[0].z, 0.0F},
            Vec4{r.columns[1].x, r.columns[1].y, r.columns[1].z, 0.0F},
            Vec4{r.columns[2].x, r.columns[2].y, r.columns[2].z, 0.0F},
            Vec4{0.0F, 0.0F, 0.0F, 1.0F},
        }};
    }

    [[nodiscard]] static inline Mat4 RotateAxisAngle(const Vec3& axis, float angleRadians) noexcept
    {
        return FromQuat(Quat::FromAxisAngle(axis, angleRadians));
    }

    /**
     * @brief Composes a TRS transform matrix in T * R * S order.
     * @param translation World/local translation.
     * @param rotation Unit rotation quaternion.
     * @param scale Non-uniform scale.
     * @return Composed 4x4 column-major matrix.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static constexpr Mat4 ComposeTrs(const Vec3& translation, const Quat& rotation,
                                                   const Vec3& scale) noexcept
    {
        const Mat3 r = Mat3::FromQuat(rotation);
        return Mat4{{
            Vec4{r.columns[0].x * scale.x, r.columns[0].y * scale.x, r.columns[0].z * scale.x, 0.0F},
            Vec4{r.columns[1].x * scale.y, r.columns[1].y * scale.y, r.columns[1].z * scale.y, 0.0F},
            Vec4{r.columns[2].x * scale.z, r.columns[2].y * scale.z, r.columns[2].z * scale.z, 0.0F},
            Vec4{translation.x, translation.y, translation.z, 1.0F},
        }};
    }

    /**
     * @brief Builds a left-handed world-to-view matrix looking from eye toward target (+Z forward).
     * @param eye Camera world position.
     * @param target Target world position.
     * @param worldUp World up reference vector.
     * @return View matrix (returns Identity() if target == eye; selects fallback up if parallel).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static inline Mat4 LookAt(const Vec3& eye, const Vec3& target,
                                            const Vec3& worldUp = Vec3::UnitY()) noexcept
    {
        const Vec3 delta = target - eye;
        if (NearlyZero(LengthSquared(delta)))
        {
            return Identity();
        }
        const Vec3 forward = Normalize(delta);
        Vec3 upRef = Normalize(worldUp);
        if (NearlyZero(LengthSquared(upRef)))
        {
            upRef = Vec3::UnitY();
        }

        Vec3 right = Cross(upRef, forward);
        if (NearlyZero(LengthSquared(right)))
        {
            const Vec3 fallback = Abs(forward.y) < 0.99F ? Vec3::UnitY() : Vec3::UnitZ();
            right = Cross(fallback, forward);
        }
        right = Normalize(right);
        const Vec3 up = Cross(forward, right);

        Mat4 m = Identity();
        m.columns[0] = Vec4{right.x, up.x, forward.x, 0.0F};
        m.columns[1] = Vec4{right.y, up.y, forward.y, 0.0F};
        m.columns[2] = Vec4{right.z, up.z, forward.z, 0.0F};
        m.columns[3] = Vec4{-Dot(right, eye), -Dot(up, eye), -Dot(forward, eye), 1.0F};
        return m;
    }

    /**
     * @brief Builds a left-handed column-major perspective projection matrix (w_clip = +z_view).
     * @param fovYRadians Vertical field of view in radians.
     * @param aspect Viewport width / height aspect ratio.
     * @param nearPlane Positive near clip plane distance.
     * @param farPlane Far clip plane distance (> nearPlane).
     * @param depthMode Target clip-space Z convention.
     * @return Perspective projection matrix (returns Identity() if parameters are degenerate).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static inline Mat4 Perspective(float fovYRadians, float aspect, float nearPlane, float farPlane,
                                                 ClipDepthMode depthMode = ClipDepthMode::ZeroToOne) noexcept
    {
        const float halfTan = std::tan(fovYRadians * 0.5F);
        if (NearlyZero(halfTan) || NearlyZero(aspect) || nearPlane <= 0.0F || farPlane <= nearPlane)
        {
            return Identity();
        }

        const float f = 1.0F / halfTan;
        const float invRange = 1.0F / (farPlane - nearPlane);

        Mat4 m{};
        m.columns[0] = Vec4{f / aspect, 0.0F, 0.0F, 0.0F};
        m.columns[1] = Vec4{0.0F, f, 0.0F, 0.0F};
        m.columns[2] = Vec4{0.0F, 0.0F, 0.0F, 1.0F};
        m.columns[3] = Vec4{0.0F, 0.0F, 0.0F, 0.0F};

        switch (depthMode)
        {
            case ClipDepthMode::ZeroToOne:
                m.At(2, 2) = farPlane * invRange;
                m.At(2, 3) = -(nearPlane * farPlane) * invRange;
                break;
            case ClipDepthMode::ReversedZeroToOne:
                m.At(2, 2) = -nearPlane * invRange;
                m.At(2, 3) = (nearPlane * farPlane) * invRange;
                break;
            case ClipDepthMode::MinusOneToOne:
                m.At(2, 2) = (farPlane + nearPlane) * invRange;
                m.At(2, 3) = -(2.0F * nearPlane * farPlane) * invRange;
                break;
        }
        return m;
    }

    /**
     * @brief Builds a left-handed column-major orthographic projection matrix.
     * @param left Left clip bound.
     * @param right Right clip bound.
     * @param bottom Bottom clip bound.
     * @param top Top clip bound.
     * @param nearPlane Near clip plane distance.
     * @param farPlane Far clip plane distance.
     * @param depthMode Target clip-space Z convention.
     * @return Orthographic projection matrix (returns Identity() if bounds are degenerate).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static constexpr Mat4 Orthographic(float left, float right, float bottom, float top, float nearPlane,
                                                     float farPlane,
                                                     ClipDepthMode depthMode = ClipDepthMode::ZeroToOne) noexcept
    {
        const float width = right - left;
        const float height = top - bottom;
        const float depth = farPlane - nearPlane;
        if (NearlyZero(width) || NearlyZero(height) || NearlyZero(depth))
        {
            return Identity();
        }

        Mat4 m = Identity();
        m.At(0, 0) = 2.0F / width;
        m.At(1, 1) = 2.0F / height;
        m.At(0, 3) = -(right + left) / width;
        m.At(1, 3) = -(top + bottom) / height;

        switch (depthMode)
        {
            case ClipDepthMode::ZeroToOne:
                m.At(2, 2) = 1.0F / depth;
                m.At(2, 3) = -nearPlane / depth;
                break;
            case ClipDepthMode::ReversedZeroToOne:
                m.At(2, 2) = -1.0F / depth;
                m.At(2, 3) = farPlane / depth;
                break;
            case ClipDepthMode::MinusOneToOne:
                m.At(2, 2) = 2.0F / depth;
                m.At(2, 3) = -(farPlane + nearPlane) / depth;
                break;
        }
        return m;
    }

    [[nodiscard]] constexpr bool operator==(const Mat4& other) const noexcept = default;
};

[[nodiscard]] constexpr bool NearlyEqual(const Mat3& a, const Mat3& b, float epsilon = kEpsilon) noexcept
{
    return NearlyEqual(a.columns[0], b.columns[0], epsilon) && NearlyEqual(a.columns[1], b.columns[1], epsilon) &&
           NearlyEqual(a.columns[2], b.columns[2], epsilon);
}

[[nodiscard]] constexpr bool NearlyEqual(const Mat4& a, const Mat4& b, float epsilon = kEpsilon) noexcept
{
    return NearlyEqual(a.columns[0], b.columns[0], epsilon) && NearlyEqual(a.columns[1], b.columns[1], epsilon) &&
           NearlyEqual(a.columns[2], b.columns[2], epsilon) && NearlyEqual(a.columns[3], b.columns[3], epsilon);
}
} // namespace MJQ::Core::Math

#include <MJQ/Core/Math/Math.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Quaternion.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Scene/SceneComponents.h>

#include <cmath>
#include <cstdint>

#include "SceneInternal.h"

namespace MJQ::Scene
{
namespace
{
[[nodiscard]] Core::Math::Vec3 ColumnXyz(const Core::Math::Mat4& matrix, std::uint32_t column) noexcept
{
    return Core::Math::Vec3{matrix.columns[column].x, matrix.columns[column].y, matrix.columns[column].z};
}

void SetColumnXyz(Core::Math::Mat3& matrix, std::uint32_t column, const Core::Math::Vec3& value) noexcept
{
    matrix.columns[column] = value;
}

[[nodiscard]] Core::Math::Vec3 MakePerpendicular(const Core::Math::Vec3& axis) noexcept
{
    const Core::Math::Vec3 candidate =
        Core::Math::Abs(axis.x) < 0.9F ? Core::Math::Vec3::UnitX() : Core::Math::Vec3::UnitY();
    return Core::Math::Normalize(Core::Math::Cross(axis, candidate));
}

void OrthonormalizeBasis(Core::Math::Vec3& xAxis, Core::Math::Vec3& yAxis, Core::Math::Vec3& zAxis) noexcept
{
    xAxis = Core::Math::Normalize(xAxis);
    if (Core::Math::NearlyZero(Core::Math::LengthSquared(xAxis)))
    {
        xAxis = Core::Math::Vec3::UnitX();
    }
    yAxis = yAxis - (xAxis * Core::Math::Dot(xAxis, yAxis));
    yAxis = Core::Math::Normalize(yAxis);
    if (Core::Math::NearlyZero(Core::Math::LengthSquared(yAxis)))
    {
        yAxis = MakePerpendicular(xAxis);
    }
    zAxis = Core::Math::Cross(xAxis, yAxis);
    zAxis = Core::Math::Normalize(zAxis);
    if (Core::Math::NearlyZero(Core::Math::LengthSquared(zAxis)))
    {
        zAxis = Core::Math::Vec3::UnitZ();
    }
    yAxis = Core::Math::Cross(zAxis, xAxis);
    yAxis = Core::Math::Normalize(yAxis);
}
} // namespace

bool IsFiniteFloat(float value) noexcept
{
    return std::isfinite(value);
}

bool IsFiniteVec3(const Core::Math::Vec3& value) noexcept
{
    return IsFiniteFloat(value.x) && IsFiniteFloat(value.y) && IsFiniteFloat(value.z);
}

bool IsFiniteVec4(const Core::Math::Vec4& value) noexcept
{
    return IsFiniteFloat(value.x) && IsFiniteFloat(value.y) && IsFiniteFloat(value.z) && IsFiniteFloat(value.w);
}

bool IsFiniteQuat(const Core::Math::Quat& value) noexcept
{
    return IsFiniteFloat(value.x) && IsFiniteFloat(value.y) && IsFiniteFloat(value.z) && IsFiniteFloat(value.w);
}

bool IsFiniteMat4(const Core::Math::Mat4& value) noexcept
{
    for (std::uint32_t col = 0U; col < 4U; ++col)
    {
        for (std::uint32_t row = 0U; row < 4U; ++row)
        {
            if (!IsFiniteFloat(value.At(row, col)))
            {
                return false;
            }
        }
    }
    return true;
}

float LinearDeterminant(const Core::Math::Mat4& matrix) noexcept
{
    const float a00 = matrix.At(0, 0);
    const float a01 = matrix.At(0, 1);
    const float a02 = matrix.At(0, 2);
    const float a10 = matrix.At(1, 0);
    const float a11 = matrix.At(1, 1);
    const float a12 = matrix.At(1, 2);
    const float a20 = matrix.At(2, 0);
    const float a21 = matrix.At(2, 1);
    const float a22 = matrix.At(2, 2);
    return a00 * (a11 * a22 - a12 * a21) - a01 * (a10 * a22 - a12 * a20) + a02 * (a10 * a21 - a11 * a20);
}

Core::Math::Quat QuatFromRotationMatrix(const Core::Math::Mat3& rotation) noexcept
{
    const float m00 = rotation.At(0, 0);
    const float m11 = rotation.At(1, 1);
    const float m22 = rotation.At(2, 2);
    const float trace = m00 + m11 + m22;
    Core::Math::Quat q{};
    if (trace > 0.0F)
    {
        const float s = std::sqrt(trace + 1.0F) * 2.0F;
        q.w = 0.25F * s;
        q.x = (rotation.At(2, 1) - rotation.At(1, 2)) / s;
        q.y = (rotation.At(0, 2) - rotation.At(2, 0)) / s;
        q.z = (rotation.At(1, 0) - rotation.At(0, 1)) / s;
    }
    else if (m00 > m11 && m00 > m22)
    {
        const float s = std::sqrt(1.0F + m00 - m11 - m22) * 2.0F;
        q.w = (rotation.At(2, 1) - rotation.At(1, 2)) / s;
        q.x = 0.25F * s;
        q.y = (rotation.At(0, 1) + rotation.At(1, 0)) / s;
        q.z = (rotation.At(0, 2) + rotation.At(2, 0)) / s;
    }
    else if (m11 > m22)
    {
        const float s = std::sqrt(1.0F + m11 - m00 - m22) * 2.0F;
        q.w = (rotation.At(0, 2) - rotation.At(2, 0)) / s;
        q.x = (rotation.At(0, 1) + rotation.At(1, 0)) / s;
        q.y = 0.25F * s;
        q.z = (rotation.At(1, 2) + rotation.At(2, 1)) / s;
    }
    else
    {
        const float s = std::sqrt(1.0F + m22 - m00 - m11) * 2.0F;
        q.w = (rotation.At(1, 0) - rotation.At(0, 1)) / s;
        q.x = (rotation.At(0, 2) + rotation.At(2, 0)) / s;
        q.y = (rotation.At(1, 2) + rotation.At(2, 1)) / s;
        q.z = 0.25F * s;
    }
    return Core::Math::Normalize(q);
}

void DecomposeTrs(const Core::Math::Mat4& matrix, TransformData& outTransform, bool* outHadShear) noexcept
{
    outTransform.position = ColumnXyz(matrix, 3U);
    if (outHadShear != nullptr)
    {
        *outHadShear = false;
    }

    Core::Math::Vec3 columns[3]{ColumnXyz(matrix, 0U), ColumnXyz(matrix, 1U), ColumnXyz(matrix, 2U)};
    float scales[3]{Core::Math::Length(columns[0]), Core::Math::Length(columns[1]), Core::Math::Length(columns[2])};
    const bool nearZero[3]{scales[0] <= Core::Math::kEpsilon, scales[1] <= Core::Math::kEpsilon,
                           scales[2] <= Core::Math::kEpsilon};
    const std::uint32_t nearZeroCount = (nearZero[0] ? 1U : 0U) + (nearZero[1] ? 1U : 0U) + (nearZero[2] ? 1U : 0U);

    outTransform.scale = Core::Math::Vec3{scales[0], scales[1], scales[2]};

    if (nearZeroCount >= 2U)
    {
        outTransform.rotation = Core::Math::Quat::Identity();
        return;
    }

    Core::Math::Vec3 basis[3]{columns[0], columns[1], columns[2]};
    if (nearZeroCount == 1U)
    {
        if (nearZero[0])
        {
            basis[1] = Core::Math::Normalize(columns[1]);
            basis[2] = Core::Math::Normalize(columns[2]);
            basis[0] = Core::Math::Normalize(Core::Math::Cross(basis[1], basis[2]));
        }
        else if (nearZero[1])
        {
            basis[0] = Core::Math::Normalize(columns[0]);
            basis[2] = Core::Math::Normalize(columns[2]);
            basis[1] = Core::Math::Normalize(Core::Math::Cross(basis[2], basis[0]));
        }
        else
        {
            basis[0] = Core::Math::Normalize(columns[0]);
            basis[1] = Core::Math::Normalize(columns[1]);
            basis[2] = Core::Math::Normalize(Core::Math::Cross(basis[0], basis[1]));
        }
        Core::Math::Mat3 rotation{};
        SetColumnXyz(rotation, 0U, basis[0]);
        SetColumnXyz(rotation, 1U, basis[1]);
        SetColumnXyz(rotation, 2U, basis[2]);
        outTransform.rotation = QuatFromRotationMatrix(rotation);
        return;
    }

    basis[0] = columns[0] / scales[0];
    basis[1] = columns[1] / scales[1];
    basis[2] = columns[2] / scales[2];

    const float scaleProduct = scales[0] * scales[1] * scales[2];
    const float det = Core::Math::Dot(Core::Math::Cross(basis[0], basis[1]), basis[2]);
    const float normDet = scaleProduct > 0.0F ? (det) : 0.0F;
    if (normDet < 0.0F)
    {
        outTransform.scale.x = -outTransform.scale.x;
        basis[0] = -basis[0];
    }

    const float maxAbsDot = Core::Math::Max(Core::Math::Abs(Core::Math::Dot(basis[0], basis[1])),
                                            Core::Math::Max(Core::Math::Abs(Core::Math::Dot(basis[0], basis[2])),
                                                            Core::Math::Abs(Core::Math::Dot(basis[1], basis[2]))));
    if (maxAbsDot > kShearDotTolerance)
    {
        if (outHadShear != nullptr)
        {
            *outHadShear = true;
        }
        OrthonormalizeBasis(basis[0], basis[1], basis[2]);
    }

    Core::Math::Mat3 rotation{};
    SetColumnXyz(rotation, 0U, basis[0]);
    SetColumnXyz(rotation, 1U, basis[1]);
    SetColumnXyz(rotation, 2U, basis[2]);
    outTransform.rotation = QuatFromRotationMatrix(rotation);
}

bool ValidateCamera(const CameraComponent& camera) noexcept
{
    if (!IsFiniteFloat(camera.verticalFovRadians) || !IsFiniteFloat(camera.orthoHalfHeight) ||
        !IsFiniteFloat(camera.aspectRatio) || !IsFiniteFloat(camera.nearPlane) || !IsFiniteFloat(camera.farPlane) ||
        !IsFiniteVec4(camera.clearColor))
    {
        return false;
    }
    if (camera.nearPlane <= 0.0F || camera.farPlane <= camera.nearPlane)
    {
        return false;
    }
    if (camera.projection == CameraProjection::Perspective)
    {
        return camera.verticalFovRadians > 0.0F && camera.verticalFovRadians < Core::Math::kPi;
    }
    if (camera.projection == CameraProjection::Orthographic)
    {
        return camera.orthoHalfHeight > 0.0F;
    }
    return false;
}

bool ValidateLight(const LightComponent& light) noexcept
{
    if (!IsFiniteVec3(light.color) || !IsFiniteFloat(light.intensity) || !IsFiniteFloat(light.range) ||
        !IsFiniteFloat(light.innerConeAngleRadians) || !IsFiniteFloat(light.outerConeAngleRadians))
    {
        return false;
    }
    if (light.color.x < 0.0F || light.color.y < 0.0F || light.color.z < 0.0F || light.intensity < 0.0F)
    {
        return false;
    }
    if (light.type == LightType::Point || light.type == LightType::Spot)
    {
        if (light.range <= 0.0F)
        {
            return false;
        }
    }
    if (light.type == LightType::Spot)
    {
        return light.innerConeAngleRadians > 0.0F && light.innerConeAngleRadians <= light.outerConeAngleRadians &&
               light.outerConeAngleRadians < Core::Math::kHalfPi;
    }
    return light.type == LightType::Directional || light.type == LightType::Point;
}

bool ValidateEnvironment(const SceneEnvironment& environment) noexcept
{
    if (!IsFiniteVec4(environment.solidBackgroundColor) || !IsFiniteVec3(environment.ambientColor) ||
        !IsFiniteFloat(environment.ambientIntensity) || !IsFiniteFloat(environment.skyboxExposure))
    {
        return false;
    }
    if (environment.ambientIntensity < 0.0F)
    {
        return false;
    }
    return environment.skyboxMode == SkyboxMode::None || environment.skyboxMode == SkyboxMode::SolidColor ||
           environment.skyboxMode == SkyboxMode::Cubemap;
}

bool NormalizeRotation(Core::Math::Quat& rotation) noexcept
{
    if (!IsFiniteQuat(rotation))
    {
        return false;
    }
    const float lengthSq = Core::Math::LengthSquared(rotation);
    if (lengthSq <= Core::Math::kEpsilon * Core::Math::kEpsilon)
    {
        return false;
    }
    rotation = Core::Math::Normalize(rotation);
    return true;
}
} // namespace MJQ::Scene

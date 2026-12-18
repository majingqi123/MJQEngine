#pragma once

#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>

#include <limits>

namespace MJQ::Core::Math
{
/**
 * @brief Axis-aligned bounding box defined by minimum and maximum corners.
 */
struct Aabb
{
    Vec3 min{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Vec3 max{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(),
             std::numeric_limits<float>::lowest()};

    [[nodiscard]] static constexpr Aabb Empty() noexcept
    {
        return Aabb{};
    }

    [[nodiscard]] static constexpr Aabb FromMinMax(const Vec3& minCorner, const Vec3& maxCorner) noexcept
    {
        return Aabb{minCorner, maxCorner};
    }

    [[nodiscard]] static constexpr Aabb FromCenterExtents(const Vec3& center, const Vec3& extents) noexcept
    {
        return Aabb{center - extents, center + extents};
    }

    [[nodiscard]] constexpr bool IsValid() const noexcept
    {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    [[nodiscard]] constexpr Vec3 Center() const noexcept
    {
        return (min + max) * 0.5F;
    }

    [[nodiscard]] constexpr Vec3 Extents() const noexcept
    {
        return (max - min) * 0.5F;
    }

    [[nodiscard]] constexpr Vec3 Size() const noexcept
    {
        return max - min;
    }

    constexpr void Expand(const Vec3& point) noexcept
    {
        min = Min(min, point);
        max = Max(max, point);
    }

    [[nodiscard]] constexpr Aabb Merge(const Aabb& other) const noexcept
    {
        if (!IsValid())
        {
            return other;
        }
        if (!other.IsValid())
        {
            return *this;
        }
        return Aabb{Min(min, other.min), Max(max, other.max)};
    }

    [[nodiscard]] constexpr bool Contains(const Vec3& point) const noexcept
    {
        return point.x >= min.x && point.x <= max.x && point.y >= min.y && point.y <= max.y && point.z >= min.z &&
               point.z <= max.z;
    }

    [[nodiscard]] constexpr bool Intersects(const Aabb& other) const noexcept
    {
        return min.x <= other.max.x && max.x >= other.min.x && min.y <= other.max.y && max.y >= other.min.y &&
               min.z <= other.max.z && max.z >= other.min.z;
    }

    /**
     * @brief Computes a conservative world-space AABB after transforming by a 4x4 matrix.
     * @param transform 4x4 affine transform matrix.
     * @return Transformed AABB.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr Aabb Transform(const Mat4& transform) const noexcept
    {
        if (!IsValid())
        {
            return *this;
        }
        const Vec3 center = Center();
        const Vec3 extents = Extents();
        const Vec3 newCenter = transform.TransformPoint(center);
        const Vec3 newExtents{
            (Abs(transform.At(0, 0)) * extents.x) + (Abs(transform.At(0, 1)) * extents.y) +
                (Abs(transform.At(0, 2)) * extents.z),
            (Abs(transform.At(1, 0)) * extents.x) + (Abs(transform.At(1, 1)) * extents.y) +
                (Abs(transform.At(1, 2)) * extents.z),
            (Abs(transform.At(2, 0)) * extents.x) + (Abs(transform.At(2, 1)) * extents.y) +
                (Abs(transform.At(2, 2)) * extents.z),
        };
        return FromCenterExtents(newCenter, newExtents);
    }

    [[nodiscard]] constexpr bool operator==(const Aabb& other) const noexcept = default;
};

/**
 * @brief 3D ray defined by an origin and a unit direction vector.
 */
struct Ray
{
    Vec3 origin = Vec3::Zero();
    Vec3 direction = Vec3::UnitZ();

    /**
     * @brief Evaluates a point along the ray at parameter t.
     * @param t Distance along direction from origin.
     * @return Point origin + direction * t.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr Vec3 PointAt(float t) const noexcept
    {
        return origin + (direction * t);
    }

    /**
     * @brief Tests intersection against an Aabb using the slab method.
     * @param box Target bounding box.
     * @param outDistance Hit distance (>= 0) written when returning true.
     * @return True if the ray intersects the box at t >= 0.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool IntersectsAabb(const Aabb& box, float& outDistance) const noexcept
    {
        if (!box.IsValid())
        {
            return false;
        }
        float tMin = 0.0F;
        float tMax = std::numeric_limits<float>::max();

        const float origins[3]{origin.x, origin.y, origin.z};
        const float dirs[3]{direction.x, direction.y, direction.z};
        const float mins[3]{box.min.x, box.min.y, box.min.z};
        const float maxs[3]{box.max.x, box.max.y, box.max.z};

        for (int axis = 0; axis < 3; ++axis)
        {
            if (NearlyZero(dirs[axis], 1.0e-8F))
            {
                if (origins[axis] < mins[axis] || origins[axis] > maxs[axis])
                {
                    return false;
                }
            }
            else
            {
                const float invDir = 1.0F / dirs[axis];
                float t0 = (mins[axis] - origins[axis]) * invDir;
                float t1 = (maxs[axis] - origins[axis]) * invDir;
                if (t0 > t1)
                {
                    const float tmp = t0;
                    t0 = t1;
                    t1 = tmp;
                }
                tMin = Max(tMin, t0);
                tMax = Min(tMax, t1);
                if (tMin > tMax)
                {
                    return false;
                }
            }
        }

        outDistance = tMin;
        return true;
    }

    [[nodiscard]] constexpr bool operator==(const Ray& other) const noexcept = default;
};
} // namespace MJQ::Core::Math

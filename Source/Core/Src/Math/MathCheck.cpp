#include <MJQ/Core/Math/Math.h>

#include <type_traits>

namespace MJQ::Core::Math
{
static_assert(std::is_standard_layout_v<Vec2> && sizeof(Vec2) == 8U);
static_assert(std::is_standard_layout_v<Vec3> && sizeof(Vec3) == 12U);
static_assert(std::is_standard_layout_v<Vec4> && sizeof(Vec4) == 16U);
static_assert(std::is_standard_layout_v<Quat> && sizeof(Quat) == 16U);
static_assert(std::is_standard_layout_v<Mat3> && sizeof(Mat3) == 36U);
static_assert(std::is_standard_layout_v<Mat4> && sizeof(Mat4) == 64U);
static_assert(std::is_standard_layout_v<Aabb> && std::is_standard_layout_v<Ray>);
static_assert(Cross(Vec3::UnitX(), Vec3::UnitY()) == Vec3::UnitZ());
} // namespace MJQ::Core::Math

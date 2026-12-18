#include <MJQ/Core/Math/Math.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace MJQ::Core::Math;

TEST_CASE("Vector arithmetic and cross product follow left-handed rules", "[core][math][vector]")
{
    const Vec3 x = Vec3::UnitX();
    const Vec3 y = Vec3::UnitY();
    const Vec3 z = Vec3::UnitZ();

    REQUIRE(Cross(x, y) == z);
    REQUIRE(Cross(y, z) == x);
    REQUIRE(Cross(z, x) == y);

    const Vec3 v{3.0F, 4.0F, 0.0F};
    CHECK_THAT(Length(v), Catch::Matchers::WithinAbs(5.0F, 1.0e-5F));
    REQUIRE(NearlyEqual(Normalize(v), Vec3{0.6F, 0.8F, 0.0F}));
    REQUIRE(Normalize(Vec3::Zero()) == Vec3::Zero());
}

TEST_CASE("Quaternion and rotation matrices match left-handed anchors and Unity YXZ order", "[core][math][quat]")
{
    // Anchor 1: +Z rotates +X toward +Y
    const Quat qz = Quat::FromAxisAngle(Vec3::UnitZ(), kHalfPi);
    REQUIRE(NearlyEqual(RotateVector(qz, Vec3::UnitX()), Vec3::UnitY()));
    REQUIRE(NearlyEqual((Mat4::RotateZ(kHalfPi) * Vec4{1.0F, 0.0F, 0.0F, 1.0F}), Vec4{0.0F, 1.0F, 0.0F, 1.0F}));

    // Anchor 2: +Y rotates +Z toward +X
    const Quat qy = Quat::FromAxisAngle(Vec3::UnitY(), kHalfPi);
    REQUIRE(NearlyEqual(RotateVector(qy, Vec3::UnitZ()), Vec3::UnitX()));
    REQUIRE(NearlyEqual((Mat4::RotateY(kHalfPi) * Vec4{0.0F, 0.0F, 1.0F, 1.0F}), Vec4{1.0F, 0.0F, 0.0F, 1.0F}));

    // Anchor 3: +X rotates +Y toward +Z
    const Quat qx = Quat::FromAxisAngle(Vec3::UnitX(), kHalfPi);
    REQUIRE(NearlyEqual(RotateVector(qx, Vec3::UnitY()), Vec3::UnitZ()));
    REQUIRE(NearlyEqual((Mat4::RotateX(kHalfPi) * Vec4{0.0F, 1.0F, 0.0F, 1.0F}), Vec4{0.0F, 0.0F, 1.0F, 1.0F}));

    // FromEulerYxz equals Ry * Rx * Rz
    const Quat euler = Quat::FromEulerYxz(0.3F, 0.7F, -0.2F);
    const Mat4 mEuler = Mat4::FromQuat(euler);
    const Mat4 mComposed = Mat4::RotateY(0.7F) * Mat4::RotateX(0.3F) * Mat4::RotateZ(-0.2F);
    REQUIRE(NearlyEqual(mEuler, mComposed, 1.0e-4F));

    // Slerp shortest path (negative dot product)
    const Quat qStart = Quat::Identity();
    const Quat qEnd = -Quat::FromAxisAngle(Vec3::UnitY(), kHalfPi);
    const Quat qMid = Slerp(qStart, qEnd, 0.5F);
    const Vec3 midRotated = RotateVector(qMid, Vec3::UnitZ());
    REQUIRE(midRotated.x > 0.0F);
    REQUIRE(midRotated.z > 0.0F);
}

TEST_CASE("Matrix TRS, LookAt, TryInverse, and ClipDepthMode projections match specification", "[core][math][matrix]")
{
    const Vec3 translation{1.0F, 2.0F, 3.0F};
    const Quat rotation = Quat::FromAxisAngle(Vec3::UnitY(), kHalfPi);
    const Vec3 scale{2.0F, 2.0F, 2.0F};
    const Mat4 trs = Mat4::ComposeTrs(translation, rotation, scale);
    const Mat4 manual = Mat4::Translate(translation) * Mat4::FromQuat(rotation) * Mat4::Scale(scale);
    REQUIRE(NearlyEqual(trs, manual, 1.0e-4F));

    Mat4 inv{};
    REQUIRE(trs.TryInverse(inv));
    REQUIRE(NearlyEqual(trs * inv, Mat4::Identity(), 1.0e-4F));

    Mat4 singular{};
    singular.columns[0] = Vec4::Zero();
    Mat4 untouched = Mat4::Translate(Vec3{5.0F, 6.0F, 7.0F});
    const Mat4 before = untouched;
    REQUIRE(!singular.TryInverse(untouched));
    REQUIRE(untouched == before);

    // LookAt: eye at (0, 0, -5), looking at origin (+Z forward)
    const Mat4 view = Mat4::LookAt(Vec3{0.0F, 0.0F, -5.0F}, Vec3::Zero(), Vec3::UnitY());
    REQUIRE(NearlyEqual(view.TransformPoint(Vec3::Zero()), Vec3{0.0F, 0.0F, 5.0F}));

    // Degenerate LookAt (parallel up and identical eye/target)
    const Mat4 viewParallel = Mat4::LookAt(Vec3::Zero(), Vec3::UnitY(), Vec3::UnitY());
    REQUIRE(NearlyEqual(viewParallel.TransformPoint(Vec3::UnitY()), Vec3{0.0F, 0.0F, 1.0F}));
    REQUIRE(Mat4::LookAt(Vec3::One(), Vec3::One()) == Mat4::Identity());

    // Numeric acceptance points from ADR-0005 / PROP-0006 §6.2:
    // fovY = 90 deg, aspect = 1, near = 1, far = 100
    auto projectZ = [](const Mat4& proj, float zView) -> float
    {
        const Vec4 clip = proj * Vec4{0.0F, 0.0F, zView, 1.0F};
        return clip.z / clip.w;
    };

    const Mat4 pZeroToOne = Mat4::Perspective(kHalfPi, 1.0F, 1.0F, 100.0F, ClipDepthMode::ZeroToOne);
    CHECK_THAT(projectZ(pZeroToOne, 1.0F), Catch::Matchers::WithinAbs(0.0F, 1.0e-5F));
    CHECK_THAT(projectZ(pZeroToOne, 100.0F), Catch::Matchers::WithinAbs(1.0F, 1.0e-5F));

    const Mat4 pRevZ = Mat4::Perspective(kHalfPi, 1.0F, 1.0F, 100.0F, ClipDepthMode::ReversedZeroToOne);
    CHECK_THAT(projectZ(pRevZ, 1.0F), Catch::Matchers::WithinAbs(1.0F, 1.0e-5F));
    CHECK_THAT(projectZ(pRevZ, 100.0F), Catch::Matchers::WithinAbs(0.0F, 1.0e-5F));

    const Mat4 pNegOneToOne = Mat4::Perspective(kHalfPi, 1.0F, 1.0F, 100.0F, ClipDepthMode::MinusOneToOne);
    CHECK_THAT(projectZ(pNegOneToOne, 1.0F), Catch::Matchers::WithinAbs(-1.0F, 1.0e-5F));
    CHECK_THAT(projectZ(pNegOneToOne, 100.0F), Catch::Matchers::WithinAbs(1.0F, 1.0e-5F));

    const Mat4 orthoRev = Mat4::Orthographic(-1.0F, 1.0F, -1.0F, 1.0F, 1.0F, 100.0F, ClipDepthMode::ReversedZeroToOne);
    CHECK_THAT(projectZ(orthoRev, 1.0F), Catch::Matchers::WithinAbs(1.0F, 1.0e-5F));
    CHECK_THAT(projectZ(orthoRev, 100.0F), Catch::Matchers::WithinAbs(0.0F, 1.0e-5F));

    const Mat4 orthoZero = Mat4::Orthographic(-1.0F, 1.0F, -1.0F, 1.0F, 1.0F, 100.0F, ClipDepthMode::ZeroToOne);
    CHECK_THAT(projectZ(orthoZero, 1.0F), Catch::Matchers::WithinAbs(0.0F, 1.0e-5F));
    CHECK_THAT(projectZ(orthoZero, 100.0F), Catch::Matchers::WithinAbs(1.0F, 1.0e-5F));

    const Mat4 orthoNegOne = Mat4::Orthographic(-1.0F, 1.0F, -1.0F, 1.0F, 1.0F, 100.0F, ClipDepthMode::MinusOneToOne);
    CHECK_THAT(projectZ(orthoNegOne, 1.0F), Catch::Matchers::WithinAbs(-1.0F, 1.0e-5F));
    CHECK_THAT(projectZ(orthoNegOne, 100.0F), Catch::Matchers::WithinAbs(1.0F, 1.0e-5F));

    const Mat3 rot3 = Mat3::FromQuat(rotation);
    Mat3 inv3{};
    REQUIRE(rot3.TryInverse(inv3));
    REQUIRE(NearlyEqual(rot3 * inv3, Mat3::Identity(), 1.0e-4F));
}

TEST_CASE("Aabb and Ray geometry operations work", "[core][math][geometry]")
{
    const Aabb box = Aabb::FromCenterExtents(Vec3{0.0F, 0.0F, 5.0F}, Vec3{1.0F, 1.0F, 1.0F});
    REQUIRE(box.IsValid());
    REQUIRE(box.Contains(Vec3{0.0F, 0.0F, 5.0F}));
    REQUIRE(!box.Contains(Vec3{2.0F, 0.0F, 5.0F}));

    const Aabb moved = box.Transform(Mat4::Translate(Vec3{10.0F, 0.0F, 0.0F}));
    REQUIRE(NearlyEqual(moved.Center(), Vec3{10.0F, 0.0F, 5.0F}));

    const Aabb merged = box.Merge(moved);
    REQUIRE(merged.Intersects(box));
    REQUIRE(merged.Intersects(moved));
    REQUIRE(!box.Intersects(moved));

    const Ray ray{Vec3::Zero(), Vec3::UnitZ()};
    float hitDist = 0.0F;
    REQUIRE(ray.IntersectsAabb(box, hitDist));
    CHECK_THAT(hitDist, Catch::Matchers::WithinAbs(4.0F, 1.0e-5F));
}

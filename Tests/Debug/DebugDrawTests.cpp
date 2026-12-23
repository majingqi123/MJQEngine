#include <MJQ/Core/Math/Math.h>
#include <MJQ/Debug/Debug.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace
{
[[nodiscard]] MJQ::Debug::DebugConfig DrawConfig() noexcept
{
    MJQ::Debug::DebugConfig config{};
    config.frameHistoryCapacity = 4U;
    config.maxMetricsPerFrame = 4U;
    config.maxScopesPerFrame = 4U;
    config.maxScopeDepth = 4U;
    config.maxDepthTestedLines = 256U;
    config.maxOverlayLines = 32U;
    return config;
}

[[nodiscard]] bool NearlyVec3(const MJQ::Core::Math::Vec3& a, const MJQ::Core::Math::Vec3& b) noexcept
{
    return MJQ::Core::Math::NearlyEqual(a, b, 1.0e-4F);
}
} // namespace

TEST_CASE("D12 color endianness and vertex layout", "[debug][draw]")
{
    REQUIRE(sizeof(MJQ::Debug::DebugLineVertex) == 16U);
    REQUIRE(offsetof(MJQ::Debug::DebugLineVertex, position) == 0U);
    REQUIRE(offsetof(MJQ::Debug::DebugLineVertex, colorRgba8) == 12U);
    REQUIRE(std::is_trivially_copyable_v<MJQ::Debug::DebugLineVertex>);

    const std::uint32_t packed = MJQ::Debug::PackColorRgba8(0x11U, 0x22U, 0x33U, 0x44U);
    std::uint8_t bytes[4]{};
    std::memcpy(bytes, &packed, sizeof(packed));
    REQUIRE(bytes[0] == 0x11U);
    REQUIRE(bytes[1] == 0x22U);
    REQUIRE(bytes[2] == 0x33U);
    REQUIRE(bytes[3] == 0x44U);
}

TEST_CASE("D10 nine primitives and non-finite guards", "[debug][draw]")
{
    auto created = MJQ::Debug::DebugContext::Create(DrawConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    context.BeginFrame(0.016);

    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    context.DrawRay(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitY(), 2.0F);
    context.DrawAabb(MJQ::Core::Math::Aabb::FromMinMax(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::One()));
    context.DrawBox(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::One(), MJQ::Core::Math::Quat::Identity());
    context.DrawBox(MJQ::Core::Math::Mat4::Identity());
    context.DrawSphere(MJQ::Core::Math::Vec3::Zero(), 1.0F, 8U);
    context.DrawCircle(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitY(), 1.0F, 8U);
    context.DrawAxes(MJQ::Core::Math::Mat4::Identity(), 1.0F);
    context.DrawGrid(MJQ::Core::Math::Vec3::Zero(), 1.0F, 1U);
    context.DrawFrustum(MJQ::Core::Math::Mat4::Identity(), MJQ::Core::Math::ClipDepthMode::ZeroToOne);

    const auto snapshot = context.ExtractDrawSnapshot();
    const std::size_t expectedLines = 1U + 1U + 12U + 12U + 12U + 24U + 8U + 3U + 6U + 12U;
    REQUIRE(snapshot.depthTestedVertexCount == expectedLines * 2U);
    REQUIRE(NearlyVec3(snapshot.depthTestedVertices[0].position, MJQ::Core::Math::Vec3::Zero()));
    REQUIRE(NearlyVec3(snapshot.depthTestedVertices[1].position, MJQ::Core::Math::Vec3::UnitX()));
    REQUIRE(NearlyVec3(snapshot.depthTestedVertices[3].position, MJQ::Core::Math::Vec3{0.0F, 2.0F, 0.0F}));

    const std::size_t axesStart = static_cast<std::size_t>(1U + 1U + 12U + 12U + 12U + 24U + 8U) * 2U;
    REQUIRE(snapshot.depthTestedVertices[axesStart].colorRgba8 == MJQ::Debug::PackColorRgba8(255U, 0U, 0U));
    REQUIRE(snapshot.depthTestedVertices[axesStart + 2U].colorRgba8 == MJQ::Debug::PackColorRgba8(0U, 255U, 0U));
    REQUIRE(snapshot.depthTestedVertices[axesStart + 4U].colorRgba8 == MJQ::Debug::PackColorRgba8(0U, 0U, 255U));

    const std::size_t beforeInvalid = snapshot.depthTestedVertexCount;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    context.DrawLine(MJQ::Core::Math::Vec3{nan, 0.0F, 0.0F}, MJQ::Core::Math::Vec3::UnitX());
    context.DrawRay(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::Zero(), 1.0F);
    context.DrawRay(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX(), -1.0F);
    context.DrawAabb(MJQ::Core::Math::Aabb::Empty());
    context.DrawBox(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3{-1.0F, 1.0F, 1.0F},
                    MJQ::Core::Math::Quat::Identity());
    context.DrawSphere(MJQ::Core::Math::Vec3::Zero(), -1.0F);
    context.DrawCircle(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::Zero(), 1.0F);
    context.DrawAxes(MJQ::Core::Math::Mat4::Identity(), 0.0F);
    context.DrawGrid(MJQ::Core::Math::Vec3::Zero(), 0.0F, 1U);
    const auto afterInvalid = context.ExtractDrawSnapshot();
    REQUIRE(afterInvalid.depthTestedVertexCount == beforeInvalid);
    REQUIRE(afterInvalid.droppedLines == 0U);

    MJQ::Debug::DebugDrawOptions infDuration{};
    infDuration.durationSeconds = std::numeric_limits<float>::infinity();
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX(), infDuration);
    MJQ::Debug::DebugDrawOptions nanDuration{};
    nanDuration.durationSeconds = nan;
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitY(), nanDuration);
    context.DrawBox(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::One(),
                    MJQ::Core::Math::Quat{0.0F, 0.0F, 0.0F, 0.0F});
    const float huge = std::numeric_limits<float>::max();
    context.DrawGrid(MJQ::Core::Math::Vec3{huge, 0.0F, 0.0F}, huge, 1U);
    context.DrawSphere(MJQ::Core::Math::Vec3{huge, 0.0F, 0.0F}, huge, 8U);
    const auto afterNonFinite = context.ExtractDrawSnapshot();
    REQUIRE(afterNonFinite.depthTestedVertexCount == beforeInvalid);
    REQUIRE(afterNonFinite.droppedLines == 0U);
    context.EndFrame();

    context.BeginFrame(1.0);
    const auto afterTimedLeakCheck = context.ExtractDrawSnapshot();
    REQUIRE(afterTimedLeakCheck.depthTestedVertexCount == 0U);
    REQUIRE(afterTimedLeakCheck.droppedLines == 0U);
    context.EndFrame();

    context.BeginFrame(0.016);
    context.DrawBox(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::One(), MJQ::Core::Math::Quat::Identity());
    const auto identityBox = context.ExtractDrawSnapshot();
    REQUIRE(identityBox.depthTestedVertexCount == 24U);
    MJQ::Core::Math::Vec3 identityPositions[24]{};
    for (std::size_t i = 0U; i < 24U; ++i)
    {
        identityPositions[i] = identityBox.depthTestedVertices[i].position;
    }
    context.EndFrame();

    context.BeginFrame(0.016);
    context.DrawBox(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::One(),
                    MJQ::Core::Math::Quat{0.0F, 0.0F, 0.0F, 2.0F});
    const auto scaledBox = context.ExtractDrawSnapshot();
    REQUIRE(scaledBox.depthTestedVertexCount == 24U);
    REQUIRE(scaledBox.droppedLines == 0U);
    for (std::size_t i = 0U; i < 24U; ++i)
    {
        REQUIRE(NearlyVec3(scaledBox.depthTestedVertices[i].position, identityPositions[i]));
    }
    context.EndFrame();
}

TEST_CASE("D11 frustum clip depth modes", "[debug][draw]")
{
    auto created = MJQ::Debug::DebugContext::Create(DrawConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());

    const auto checkMode = [&](MJQ::Core::Math::ClipDepthMode mode, float zNear, float zFar)
    {
        context.BeginFrame(0.016);
        context.DrawFrustum(MJQ::Core::Math::Mat4::Identity(), mode);
        const auto snapshot = context.ExtractDrawSnapshot();
        REQUIRE(snapshot.depthTestedVertexCount == 24U);
        REQUIRE_THAT(snapshot.depthTestedVertices[0].position.z, Catch::Matchers::WithinAbs(zNear, 1.0e-5F));
        REQUIRE_THAT(snapshot.depthTestedVertices[8].position.z, Catch::Matchers::WithinAbs(zFar, 1.0e-5F));
        context.EndFrame();
    };

    checkMode(MJQ::Core::Math::ClipDepthMode::ZeroToOne, 0.0F, 1.0F);
    checkMode(MJQ::Core::Math::ClipDepthMode::ReversedZeroToOne, 1.0F, 0.0F);
    checkMode(MJQ::Core::Math::ClipDepthMode::MinusOneToOne, -1.0F, 1.0F);
}

TEST_CASE("D13 dual buckets timed decay and stable compaction", "[debug][draw]")
{
    auto created = MJQ::Debug::DebugContext::Create(DrawConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());

    MJQ::Debug::DebugDrawOptions depthOptions{};
    depthOptions.depthTest = true;
    MJQ::Debug::DebugDrawOptions overlayOptions{};
    overlayOptions.depthTest = false;
    MJQ::Debug::DebugDrawOptions timedA{};
    timedA.durationSeconds = 0.20F;
    MJQ::Debug::DebugDrawOptions timedB{};
    timedB.durationSeconds = 0.05F;
    MJQ::Debug::DebugDrawOptions timedC{};
    timedC.durationSeconds = 0.20F;

    context.BeginFrame(0.016);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX(), depthOptions);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitY(), overlayOptions);
    auto snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 2U);
    REQUIRE(snapshot.overlayVertexCount == 2U);

    context.BeginFrame(0.0);
    context.DrawLine({0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, timedA);
    context.DrawLine({0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, timedB);
    context.DrawLine({0.0F, 2.0F, 0.0F}, {1.0F, 2.0F, 0.0F}, timedC);
    snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 6U);
    context.EndFrame();

    context.BeginFrame(0.0);
    snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 6U);
    context.EndFrame();

    context.BeginFrame(0.10);
    snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 4U);
    REQUIRE(NearlyVec3(snapshot.depthTestedVertices[0].position, MJQ::Core::Math::Vec3{0.0F, 0.0F, 0.0F}));
    REQUIRE(NearlyVec3(snapshot.depthTestedVertices[2].position, MJQ::Core::Math::Vec3{0.0F, 2.0F, 0.0F}));
    context.EndFrame();
}

TEST_CASE("D14 atomic whole-primitive drop", "[debug][draw]")
{
    MJQ::Debug::DebugConfig config = DrawConfig();
    config.maxDepthTestedLines = 10U;
    auto created = MJQ::Debug::DebugContext::Create(config);
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    context.BeginFrame(0.016);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    context.DrawBox(MJQ::Core::Math::Mat4::Identity());
    const auto snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 2U);
    REQUIRE(snapshot.droppedLines == 12U);
    context.EndFrame();
}

TEST_CASE("D15 frozen snapshot stability", "[debug][draw]")
{
    auto created = MJQ::Debug::DebugContext::Create(DrawConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    context.BeginFrame(0.016);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    const auto first = context.ExtractDrawSnapshot();
    const MJQ::Debug::DebugLineVertex* frozen = first.depthTestedVertices;
    const MJQ::Core::Math::Vec3 frozenEnd = first.depthTestedVertices[1].position;
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitY());
    const auto stillFrozen = context.GetDrawSnapshot();
    REQUIRE(stillFrozen.depthTestedVertices == frozen);
    REQUIRE(stillFrozen.depthTestedVertexCount == 2U);
    REQUIRE(NearlyVec3(stillFrozen.depthTestedVertices[1].position, frozenEnd));

    context.EndFrame();
    const auto stats = context.GetStatsSnapshot();
    const MJQ::Debug::DebugFrameSample* history = stats.history;
    context.BeginFrame(0.016);
    const auto afterNextBegin = context.GetDrawSnapshot();
    REQUIRE(afterNextBegin.depthTestedVertices == frozen);
    REQUIRE(context.GetStatsSnapshot().history == history);
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().history != nullptr);
}

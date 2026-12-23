#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/Math.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Quaternion.h>
#include <MJQ/Debug/DebugContext.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "DebugInternal.h"

namespace MJQ::Debug
{
namespace
{
constexpr std::uint32_t kMinCircleSegments = 8U;
constexpr std::uint32_t kMaxCircleSegments = 64U;
constexpr std::uint32_t kMinGridHalfCells = 1U;
constexpr std::uint32_t kMaxGridHalfCells = 128U;
constexpr std::uint32_t kMaxExpandedLines = 1024U;

[[nodiscard]] bool IsFiniteFloat(float value) noexcept
{
    return std::isfinite(value);
}

[[nodiscard]] bool IsFiniteVec3(const Core::Math::Vec3& value) noexcept
{
    return IsFiniteFloat(value.x) && IsFiniteFloat(value.y) && IsFiniteFloat(value.z);
}

[[nodiscard]] bool IsFiniteQuat(const Core::Math::Quat& value) noexcept
{
    return IsFiniteFloat(value.x) && IsFiniteFloat(value.y) && IsFiniteFloat(value.z) && IsFiniteFloat(value.w);
}

[[nodiscard]] bool IsFiniteMat4(const Core::Math::Mat4& value) noexcept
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

[[nodiscard]] bool IsFiniteAabb(const Core::Math::Aabb& aabb) noexcept
{
    return IsFiniteVec3(aabb.min) && IsFiniteVec3(aabb.max);
}

[[nodiscard]] bool AreFiniteVertices(const DebugLineVertex* vertices, std::uint32_t lineCount) noexcept
{
    if (vertices == nullptr)
    {
        return false;
    }
    const std::uint32_t vertexCount = lineCount * 2U;
    for (std::uint32_t i = 0U; i < vertexCount; ++i)
    {
        if (!IsFiniteVec3(vertices[i].position))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::uint32_t ClampSegments(std::uint32_t segments) noexcept
{
    return Core::Math::Clamp(segments, kMinCircleSegments, kMaxCircleSegments);
}

void WriteLine(DebugLineVertex* dest, const Core::Math::Vec3& start, const Core::Math::Vec3& end,
               std::uint32_t colorRgba8) noexcept
{
    dest[0].position = start;
    dest[0].colorRgba8 = colorRgba8;
    dest[1].position = end;
    dest[1].colorRgba8 = colorRgba8;
}

void AppendLine(DebugLineVertex* vertices, std::uint32_t& lineCount, const Core::Math::Vec3& start,
                const Core::Math::Vec3& end, std::uint32_t colorRgba8) noexcept
{
    WriteLine(vertices + (static_cast<std::size_t>(lineCount) * 2U), start, end, colorRgba8);
    ++lineCount;
}

void BuildBoxCornersFromAabb(const Core::Math::Aabb& aabb, Core::Math::Vec3 corners[8]) noexcept
{
    corners[0] = Core::Math::Vec3{aabb.min.x, aabb.min.y, aabb.min.z};
    corners[1] = Core::Math::Vec3{aabb.max.x, aabb.min.y, aabb.min.z};
    corners[2] = Core::Math::Vec3{aabb.max.x, aabb.max.y, aabb.min.z};
    corners[3] = Core::Math::Vec3{aabb.min.x, aabb.max.y, aabb.min.z};
    corners[4] = Core::Math::Vec3{aabb.min.x, aabb.min.y, aabb.max.z};
    corners[5] = Core::Math::Vec3{aabb.max.x, aabb.min.y, aabb.max.z};
    corners[6] = Core::Math::Vec3{aabb.max.x, aabb.max.y, aabb.max.z};
    corners[7] = Core::Math::Vec3{aabb.min.x, aabb.max.y, aabb.max.z};
}

void ExpandBoxEdges(const Core::Math::Vec3 corners[8], DebugLineVertex* vertices, std::uint32_t colorRgba8) noexcept
{
    constexpr std::uint32_t kEdges[12][2] = {{0U, 1U}, {1U, 2U}, {2U, 3U}, {3U, 0U}, {4U, 5U}, {5U, 6U},
                                             {6U, 7U}, {7U, 4U}, {0U, 4U}, {1U, 5U}, {2U, 6U}, {3U, 7U}};
    for (std::uint32_t i = 0U; i < 12U; ++i)
    {
        WriteLine(vertices + (static_cast<std::size_t>(i) * 2U), corners[kEdges[i][0]], corners[kEdges[i][1]],
                  colorRgba8);
    }
}

[[nodiscard]] bool BuildCircleBasis(const Core::Math::Vec3& normal, Core::Math::Vec3& tangent,
                                    Core::Math::Vec3& bitangent) noexcept
{
    const Core::Math::Vec3 unitNormal = Core::Math::Normalize(normal);
    if (Core::Math::LengthSquared(unitNormal) < (Core::Math::kEpsilon * Core::Math::kEpsilon))
    {
        return false;
    }
    const Core::Math::Vec3 helper =
        Core::Math::Abs(unitNormal.y) < 0.999F ? Core::Math::Vec3::UnitY() : Core::Math::Vec3::UnitX();
    tangent = Core::Math::Normalize(Core::Math::Cross(unitNormal, helper));
    if (Core::Math::LengthSquared(tangent) < (Core::Math::kEpsilon * Core::Math::kEpsilon))
    {
        return false;
    }
    bitangent = Core::Math::Cross(unitNormal, tangent);
    return true;
}

void ExpandCircle(const Core::Math::Vec3& center, const Core::Math::Vec3& tangent, const Core::Math::Vec3& bitangent,
                  float radius, std::uint32_t segments, DebugLineVertex* vertices, std::uint32_t& lineCount,
                  std::uint32_t colorRgba8) noexcept
{
    for (std::uint32_t i = 0U; i < segments; ++i)
    {
        const float a0 = (static_cast<float>(i) * Core::Math::kTwoPi) / static_cast<float>(segments);
        const float a1 = (static_cast<float>(i + 1U) * Core::Math::kTwoPi) / static_cast<float>(segments);
        const Core::Math::Vec3 p0 = center + ((tangent * std::cos(a0)) + (bitangent * std::sin(a0))) * radius;
        const Core::Math::Vec3 p1 = center + ((tangent * std::cos(a1)) + (bitangent * std::sin(a1))) * radius;
        AppendLine(vertices, lineCount, p0, p1, colorRgba8);
    }
}

[[nodiscard]] bool UnprojectCorner(const Core::Math::Mat4& inverseViewProjection, float x, float y, float z,
                                   Core::Math::Vec3& outPoint) noexcept
{
    const Core::Math::Vec4 clip = inverseViewProjection * Core::Math::Vec4{x, y, z, 1.0F};
    if (!IsFiniteFloat(clip.x) || !IsFiniteFloat(clip.y) || !IsFiniteFloat(clip.z) || !IsFiniteFloat(clip.w) ||
        Core::Math::Abs(clip.w) < Core::Math::kEpsilon)
    {
        return false;
    }
    const float invW = 1.0F / clip.w;
    outPoint = Core::Math::Vec3{clip.x * invW, clip.y * invW, clip.z * invW};
    return IsFiniteVec3(outPoint);
}

void DecayTimedBucket(DebugDrawBucket& bucket, float clampedDeltaSeconds) noexcept
{
    if (bucket.timedLineCount == 0U || bucket.timedVertices == nullptr || bucket.timedRemainingSeconds == nullptr)
    {
        return;
    }
    if (clampedDeltaSeconds == 0.0F)
    {
        return;
    }

    std::uint32_t writeIndex = 0U;
    for (std::uint32_t readIndex = 0U; readIndex < bucket.timedLineCount; ++readIndex)
    {
        const float remaining = bucket.timedRemainingSeconds[readIndex] - clampedDeltaSeconds;
        if (remaining <= 0.0F)
        {
            continue;
        }
        if (writeIndex != readIndex)
        {
            const std::size_t writeVertex = static_cast<std::size_t>(writeIndex) * 2U;
            const std::size_t readVertex = static_cast<std::size_t>(readIndex) * 2U;
            bucket.timedVertices[writeVertex] = bucket.timedVertices[readVertex];
            bucket.timedVertices[writeVertex + 1U] = bucket.timedVertices[readVertex + 1U];
        }
        bucket.timedRemainingSeconds[writeIndex] = remaining;
        ++writeIndex;
    }
    bucket.timedLineCount = writeIndex;
}

void CopyBucketSnapshot(DebugDrawBucket& bucket, bool includeSingleFrame) noexcept
{
    bucket.snapshotVertexCount = 0U;
    if (bucket.snapshotVertices == nullptr)
    {
        return;
    }

    std::uint32_t writtenVertices = 0U;
    if (bucket.timedVertices != nullptr && bucket.timedLineCount > 0U)
    {
        const std::uint32_t timedVertices = bucket.timedLineCount * 2U;
        std::memcpy(bucket.snapshotVertices, bucket.timedVertices,
                    static_cast<std::size_t>(timedVertices) * sizeof(DebugLineVertex));
        writtenVertices = timedVertices;
    }
    if (includeSingleFrame && bucket.singleFrameVertices != nullptr && bucket.singleFrameLineCount > 0U)
    {
        const std::uint32_t singleVertices = bucket.singleFrameLineCount * 2U;
        std::memcpy(bucket.snapshotVertices + writtenVertices, bucket.singleFrameVertices,
                    static_cast<std::size_t>(singleVertices) * sizeof(DebugLineVertex));
        writtenVertices += singleVertices;
    }
    bucket.snapshotVertexCount = writtenVertices;
}

} // namespace

void ClearDrawBucket(DebugDrawBucket& bucket, bool includeTimed) noexcept
{
    bucket.singleFrameLineCount = 0U;
    if (includeTimed)
    {
        bucket.timedLineCount = 0U;
    }
}

bool DebugContext::Impl::TrySubmitLines(DebugDrawBucket& bucket, const DebugLineVertex* vertices,
                                        std::uint32_t lineCount, float durationSeconds) noexcept
{
    if (lineCount == 0U || vertices == nullptr)
    {
        return true;
    }
    if (!IsFiniteFloat(durationSeconds) || !AreFiniteVertices(vertices, lineCount))
    {
        return true;
    }

    const std::uint32_t used = bucket.singleFrameLineCount + bucket.timedLineCount;
    const std::uint32_t remaining = (bucket.maxLines > used) ? (bucket.maxLines - used) : 0U;
    if (lineCount > remaining)
    {
        droppedLines += lineCount;
        return false;
    }

    const bool timed = durationSeconds > 0.0F;
    if (timed)
    {
        if (bucket.timedVertices == nullptr || bucket.timedRemainingSeconds == nullptr)
        {
            droppedLines += lineCount;
            return false;
        }
        const std::size_t destVertex = static_cast<std::size_t>(bucket.timedLineCount) * 2U;
        std::memcpy(bucket.timedVertices + destVertex, vertices,
                    static_cast<std::size_t>(lineCount) * 2U * sizeof(DebugLineVertex));
        for (std::uint32_t i = 0U; i < lineCount; ++i)
        {
            bucket.timedRemainingSeconds[bucket.timedLineCount + i] = durationSeconds;
        }
        bucket.timedLineCount += lineCount;
        return true;
    }

    if (bucket.singleFrameVertices == nullptr)
    {
        droppedLines += lineCount;
        return false;
    }
    const std::size_t destVertex = static_cast<std::size_t>(bucket.singleFrameLineCount) * 2U;
    std::memcpy(bucket.singleFrameVertices + destVertex, vertices,
                static_cast<std::size_t>(lineCount) * 2U * sizeof(DebugLineVertex));
    bucket.singleFrameLineCount += lineCount;
    return true;
}

void DebugContext::Impl::BeginDrawFrame(float clampedDeltaSeconds) noexcept
{
    DecayTimedBucket(depthTested, clampedDeltaSeconds);
    DecayTimedBucket(overlay, clampedDeltaSeconds);
    ClearDrawBucket(depthTested, false);
    ClearDrawBucket(overlay, false);
}

void DebugContext::Impl::ExtractDrawSnapshot(bool includeSingleFrame) noexcept
{
    CopyBucketSnapshot(depthTested, includeSingleFrame);
    CopyBucketSnapshot(overlay, includeSingleFrame);
    drawSnapshotFrameIndex = frameIndex;
    drawSnapshotDroppedLines = droppedLines;
    hasDrawSnapshot = true;
}

DebugDrawSnapshot DebugContext::Impl::MakeDrawSnapshot() const noexcept
{
    DebugDrawSnapshot snapshot{};
    snapshot.depthTestedVertices = depthTested.snapshotVertices;
    snapshot.depthTestedVertexCount = depthTested.snapshotVertexCount;
    snapshot.overlayVertices = overlay.snapshotVertices;
    snapshot.overlayVertexCount = overlay.snapshotVertexCount;
    snapshot.frameIndex = drawSnapshotFrameIndex;
    snapshot.droppedLines = drawSnapshotDroppedLines;
    return snapshot;
}

DebugDrawSnapshot MakeEmptyDrawSnapshot() noexcept
{
    return DebugDrawSnapshot{};
}

void DebugContext::DrawLine(const Core::Math::Vec3& start, const Core::Math::Vec3& end,
                            const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteVec3(start) || !IsFiniteVec3(end))
    {
        return;
    }
    DebugLineVertex vertices[2]{};
    WriteLine(vertices, start, end, options.colorRgba8);
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, 1U, options.durationSeconds));
}

void DebugContext::DrawRay(const Core::Math::Vec3& origin, const Core::Math::Vec3& direction, float length,
                           const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteVec3(origin) || !IsFiniteVec3(direction) || !IsFiniteFloat(length) || length <= 0.0F)
    {
        return;
    }
    if (Core::Math::Length(direction) < Core::Math::kEpsilon)
    {
        return;
    }
    const Core::Math::Vec3 end = origin + (Core::Math::Normalize(direction) * length);
    DrawLine(origin, end, options);
}

void DebugContext::DrawAabb(const Core::Math::Aabb& aabb, const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !aabb.IsValid() || !IsFiniteAabb(aabb))
    {
        return;
    }
    Core::Math::Vec3 corners[8]{};
    BuildBoxCornersFromAabb(aabb, corners);
    DebugLineVertex vertices[24]{};
    ExpandBoxEdges(corners, vertices, options.colorRgba8);
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, 12U, options.durationSeconds));
}

void DebugContext::DrawBox(const Core::Math::Vec3& center, const Core::Math::Vec3& halfExtents,
                           const Core::Math::Quat& rotation, const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteVec3(center) || !IsFiniteVec3(halfExtents) || !IsFiniteQuat(rotation) || halfExtents.x < 0.0F ||
        halfExtents.y < 0.0F || halfExtents.z < 0.0F)
    {
        return;
    }
    const float rotationLengthSq = Core::Math::LengthSquared(rotation);
    if (!IsFiniteFloat(rotationLengthSq) || rotationLengthSq < (Core::Math::kEpsilon * Core::Math::kEpsilon))
    {
        return;
    }
    const Core::Math::Quat unitRotation = Core::Math::Normalize(rotation);

    Core::Math::Vec3 corners[8]{};
    std::uint32_t index = 0U;
    for (std::int32_t z = -1; z <= 1; z += 2)
    {
        for (std::int32_t y = -1; y <= 1; y += 2)
        {
            for (std::int32_t x = -1; x <= 1; x += 2)
            {
                const Core::Math::Vec3 local{halfExtents.x * static_cast<float>(x),
                                             halfExtents.y * static_cast<float>(y),
                                             halfExtents.z * static_cast<float>(z)};
                corners[index] = center + Core::Math::RotateVector(unitRotation, local);
                ++index;
            }
        }
    }

    // Remap generated corner order to the AABB edge convention used by ExpandBoxEdges.
    Core::Math::Vec3 ordered[8]{corners[0], corners[1], corners[3], corners[2],
                                corners[4], corners[5], corners[7], corners[6]};
    DebugLineVertex vertices[24]{};
    ExpandBoxEdges(ordered, vertices, options.colorRgba8);
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, 12U, options.durationSeconds));
}

void DebugContext::DrawBox(const Core::Math::Mat4& worldTransform, const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteMat4(worldTransform))
    {
        return;
    }

    Core::Math::Vec3 corners[8]{};
    std::uint32_t index = 0U;
    for (std::int32_t z = -1; z <= 1; z += 2)
    {
        for (std::int32_t y = -1; y <= 1; y += 2)
        {
            for (std::int32_t x = -1; x <= 1; x += 2)
            {
                const Core::Math::Vec3 local{0.5F * static_cast<float>(x), 0.5F * static_cast<float>(y),
                                             0.5F * static_cast<float>(z)};
                corners[index] = worldTransform.TransformPoint(local);
                ++index;
            }
        }
    }
    Core::Math::Vec3 ordered[8]{corners[0], corners[1], corners[3], corners[2],
                                corners[4], corners[5], corners[7], corners[6]};
    DebugLineVertex vertices[24]{};
    ExpandBoxEdges(ordered, vertices, options.colorRgba8);
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, 12U, options.durationSeconds));
}

void DebugContext::DrawSphere(const Core::Math::Vec3& center, float radius, std::uint32_t segments,
                              const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteVec3(center) || !IsFiniteFloat(radius) || radius <= 0.0F)
    {
        return;
    }
    const std::uint32_t clamped = ClampSegments(segments);
    DebugLineVertex vertices[kMaxCircleSegments * 3U * 2U]{};
    std::uint32_t lineCount = 0U;
    ExpandCircle(center, Core::Math::Vec3::UnitX(), Core::Math::Vec3::UnitY(), radius, clamped, vertices, lineCount,
                 options.colorRgba8);
    ExpandCircle(center, Core::Math::Vec3::UnitX(), Core::Math::Vec3::UnitZ(), radius, clamped, vertices, lineCount,
                 options.colorRgba8);
    ExpandCircle(center, Core::Math::Vec3::UnitY(), Core::Math::Vec3::UnitZ(), radius, clamped, vertices, lineCount,
                 options.colorRgba8);
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, lineCount, options.durationSeconds));
}

void DebugContext::DrawCircle(const Core::Math::Vec3& center, const Core::Math::Vec3& normal, float radius,
                              std::uint32_t segments, const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteVec3(center) || !IsFiniteVec3(normal) || !IsFiniteFloat(radius) || radius <= 0.0F)
    {
        return;
    }
    Core::Math::Vec3 tangent{};
    Core::Math::Vec3 bitangent{};
    if (!BuildCircleBasis(normal, tangent, bitangent))
    {
        return;
    }
    const std::uint32_t clamped = ClampSegments(segments);
    DebugLineVertex vertices[kMaxCircleSegments * 2U]{};
    std::uint32_t lineCount = 0U;
    ExpandCircle(center, tangent, bitangent, radius, clamped, vertices, lineCount, options.colorRgba8);
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, lineCount, options.durationSeconds));
}

void DebugContext::DrawAxes(const Core::Math::Mat4& transform, float axisLength, float durationSeconds,
                            bool depthTest) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteMat4(transform) || !IsFiniteFloat(axisLength) || axisLength <= 0.0F || !IsFiniteFloat(durationSeconds))
    {
        return;
    }
    const Core::Math::Vec3 origin = transform.TransformPoint(Core::Math::Vec3::Zero());
    const Core::Math::Vec3 xAxis = origin + (transform.TransformVector(Core::Math::Vec3::UnitX()) * axisLength);
    const Core::Math::Vec3 yAxis = origin + (transform.TransformVector(Core::Math::Vec3::UnitY()) * axisLength);
    const Core::Math::Vec3 zAxis = origin + (transform.TransformVector(Core::Math::Vec3::UnitZ()) * axisLength);
    if (!IsFiniteVec3(origin) || !IsFiniteVec3(xAxis) || !IsFiniteVec3(yAxis) || !IsFiniteVec3(zAxis))
    {
        return;
    }

    DebugLineVertex vertices[6]{};
    WriteLine(vertices, origin, xAxis, PackColorRgba8(255U, 0U, 0U));
    WriteLine(vertices + 2U, origin, yAxis, PackColorRgba8(0U, 255U, 0U));
    WriteLine(vertices + 4U, origin, zAxis, PackColorRgba8(0U, 0U, 255U));
    DebugDrawOptions options{};
    options.durationSeconds = durationSeconds;
    options.depthTest = depthTest;
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, 3U, options.durationSeconds));
}

void DebugContext::DrawGrid(const Core::Math::Vec3& origin, float cellSize, std::uint32_t halfCellCount,
                            const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteVec3(origin) || !IsFiniteFloat(cellSize) || cellSize <= 0.0F)
    {
        return;
    }
    const std::uint32_t halfCells = Core::Math::Clamp(halfCellCount, kMinGridHalfCells, kMaxGridHalfCells);
    const std::uint32_t lineCount = 2U * ((2U * halfCells) + 1U);
    DebugLineVertex vertices[kMaxExpandedLines * 2U]{};
    std::uint32_t written = 0U;
    const float extent = static_cast<float>(halfCells) * cellSize;
    for (std::int32_t i = -static_cast<std::int32_t>(halfCells); i <= static_cast<std::int32_t>(halfCells); ++i)
    {
        const float offset = static_cast<float>(i) * cellSize;
        AppendLine(vertices, written, origin + Core::Math::Vec3{-extent, 0.0F, offset},
                   origin + Core::Math::Vec3{extent, 0.0F, offset}, options.colorRgba8);
        AppendLine(vertices, written, origin + Core::Math::Vec3{offset, 0.0F, -extent},
                   origin + Core::Math::Vec3{offset, 0.0F, extent}, options.colorRgba8);
    }
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, lineCount, options.durationSeconds));
}

void DebugContext::DrawFrustum(const Core::Math::Mat4& inverseViewProjection, Core::Math::ClipDepthMode depthMode,
                               const DebugDrawOptions& options) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame || !m_impl->enabled || !m_impl->drawEnabled ||
        !IsFiniteMat4(inverseViewProjection))
    {
        return;
    }

    float zNear = 0.0F;
    float zFar = 1.0F;
    switch (depthMode)
    {
        case Core::Math::ClipDepthMode::ZeroToOne:
            zNear = 0.0F;
            zFar = 1.0F;
            break;
        case Core::Math::ClipDepthMode::ReversedZeroToOne:
            zNear = 1.0F;
            zFar = 0.0F;
            break;
        case Core::Math::ClipDepthMode::MinusOneToOne:
            zNear = -1.0F;
            zFar = 1.0F;
            break;
        default:
            return;
    }

    Core::Math::Vec3 corners[8]{};
    std::uint32_t index = 0U;
    const float zValues[2]{zNear, zFar};
    for (float z : zValues)
    {
        for (float y : {-1.0F, 1.0F})
        {
            for (float x : {-1.0F, 1.0F})
            {
                if (!UnprojectCorner(inverseViewProjection, x, y, z, corners[index]))
                {
                    return;
                }
                ++index;
            }
        }
    }

    // corners: nearBL, nearBR, nearTL, nearTR, farBL, farBR, farTL, farTR
    Core::Math::Vec3 ordered[8]{corners[0], corners[1], corners[3], corners[2],
                                corners[4], corners[5], corners[7], corners[6]};
    DebugLineVertex vertices[24]{};
    ExpandBoxEdges(ordered, vertices, options.colorRgba8);
    DebugDrawBucket& bucket = options.depthTest ? m_impl->depthTested : m_impl->overlay;
    static_cast<void>(m_impl->TrySubmitLines(bucket, vertices, 12U, options.durationSeconds));
}

void DebugContext::ClearDrawPrimitives(bool includeTimed) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame)
    {
        return;
    }
    ClearDrawBucket(m_impl->depthTested, includeTimed);
    ClearDrawBucket(m_impl->overlay, includeTimed);
}
} // namespace MJQ::Debug

#pragma once

#include <MJQ/Debug/DebugContext.h>
#include <MJQ/Debug/DebugDrawTypes.h>
#include <MJQ/Debug/DebugStatsTypes.h>
#include <MJQ/Debug/DebugTypes.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MJQ::Debug
{
inline constexpr std::uint32_t kInvalidScopeIndex = 0xFFFFFFFFU;
inline constexpr std::uint32_t kMaxAllocations = 24U;

enum class DebugFrameState : std::uint8_t
{
    Idle = 0,
    InFrame = 1
};

struct AllocationRecord
{
    void* ptr = nullptr;
    std::size_t size = 0U;
    std::size_t alignment = 0U;
};

struct DebugDrawBucket
{
    DebugLineVertex* singleFrameVertices = nullptr;
    std::uint32_t singleFrameLineCount = 0U;
    DebugLineVertex* timedVertices = nullptr;
    float* timedRemainingSeconds = nullptr;
    std::uint32_t timedLineCount = 0U;
    DebugLineVertex* snapshotVertices = nullptr;
    std::uint32_t snapshotVertexCount = 0U;
    std::uint32_t maxLines = 0U;
};

struct ActiveScope
{
    std::uint32_t sampleIndex = 0U;
    std::uint64_t beginNs = 0U;
};

struct DebugContext::Impl
{
    DebugConfig config{};
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    DebugClockFn clockFn = nullptr;
    void* clockUserData = nullptr;

    bool enabled = true;
    bool drawEnabled = true;
    bool statsEnabled = true;

    DebugFrameState state = DebugFrameState::Idle;
    std::uint64_t frameIndex = 0U;
    double currentDeltaSeconds = 0.0;

    DebugMetricSample* metrics = nullptr;
    std::uint32_t metricCount = 0U;
    DebugScopeSample* scopes = nullptr;
    std::uint32_t scopeCount = 0U;
    ActiveScope* scopeStack = nullptr;
    std::uint32_t scopeStackCount = 0U;
    std::uint32_t ignoredScopeDepth = 0U;

    DebugFrameSample* history = nullptr;
    std::uint32_t historyCount = 0U;
    std::uint32_t historyWriteIndex = 0U;

    DebugFrameStatsSummary archivedSummary{};
    DebugMetricSample* archivedMetrics = nullptr;
    std::uint32_t archivedMetricCount = 0U;
    DebugScopeSample* archivedScopes = nullptr;
    std::uint32_t archivedScopeCount = 0U;
    DebugFrameSample* archivedHistory = nullptr;
    std::uint32_t archivedHistoryCount = 0U;

    std::uint32_t droppedLines = 0U;
    std::uint32_t droppedMetrics = 0U;
    std::uint32_t droppedScopes = 0U;
    std::uint32_t unclosedScopeCount = 0U;
    std::uint32_t clockRollbackCount = 0U;

    DebugDrawBucket depthTested{};
    DebugDrawBucket overlay{};
    std::uint64_t drawSnapshotFrameIndex = 0U;
    std::uint32_t drawSnapshotDroppedLines = 0U;
    bool hasDrawSnapshot = false;

    AllocationRecord allocations[kMaxAllocations]{};
    std::uint32_t allocationCount = 0U;

    [[nodiscard]] void* AllocateTracked(std::size_t size, std::size_t alignment) noexcept;
    [[nodiscard]] bool AllocateBucket(DebugDrawBucket& bucket, std::uint32_t maxLines) noexcept;
    void ReleaseAllocations() noexcept;
    void ResetRuntimeState() noexcept;
    [[nodiscard]] std::uint64_t ReadClockNs() const noexcept;

    void BeginStatsFrame() noexcept;
    void EndStatsFrame() noexcept;
    void BeginScope(std::string_view name) noexcept;
    void EndScope() noexcept;
    void RecordMetric(std::string_view category, std::string_view name, double value, DebugMetricKind kind) noexcept;
    [[nodiscard]] DebugStatsSnapshot MakeStatsSnapshot() const noexcept;

    void BeginDrawFrame(float clampedDeltaSeconds) noexcept;
    void ExtractDrawSnapshot(bool includeSingleFrame) noexcept;
    [[nodiscard]] DebugDrawSnapshot MakeDrawSnapshot() const noexcept;
    [[nodiscard]] bool TrySubmitLines(DebugDrawBucket& bucket, const DebugLineVertex* vertices, std::uint32_t lineCount,
                                      float durationSeconds) noexcept;
};

[[nodiscard]] bool CheckedMulSize(std::size_t a, std::size_t b, std::size_t& out) noexcept;
[[nodiscard]] Core::Allocator* ResolveAllocator(Core::Allocator* allocator) noexcept;
[[nodiscard]] double ClampDeltaSeconds(double deltaSeconds, double maxDeltaSeconds) noexcept;
void SanitizeAscii(char* dest, std::size_t destSize, std::string_view src) noexcept;
void ClearDrawBucket(DebugDrawBucket& bucket, bool includeTimed) noexcept;
[[nodiscard]] DebugDrawSnapshot MakeEmptyDrawSnapshot() noexcept;
[[nodiscard]] DebugStatsSnapshot MakeEmptyStatsSnapshot() noexcept;
} // namespace MJQ::Debug

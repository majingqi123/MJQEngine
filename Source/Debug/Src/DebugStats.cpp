#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Debug/DebugContext.h>

#include <cstdint>
#include <cstring>

#include "DebugInternal.h"

namespace MJQ::Debug
{
namespace
{
[[nodiscard]] double ComputeFps(double deltaSeconds) noexcept
{
    return deltaSeconds > 0.0 ? (1.0 / deltaSeconds) : 0.0;
}

void CopyHistoryOldestToNewest(const DebugFrameSample* history, std::uint32_t historyCount, std::uint32_t writeIndex,
                               std::uint32_t capacity, DebugFrameSample* dest, std::uint32_t& outCount) noexcept
{
    outCount = 0U;
    if (dest == nullptr || history == nullptr || capacity == 0U)
    {
        return;
    }

    const std::uint32_t start = (historyCount < capacity) ? 0U : writeIndex;
    for (std::uint32_t i = 0U; i < historyCount; ++i)
    {
        dest[i] = history[(start + i) % capacity];
    }
    outCount = historyCount;
}
} // namespace

void SanitizeAscii(char* dest, std::size_t destSize, std::string_view src) noexcept
{
    if (dest == nullptr || destSize == 0U)
    {
        return;
    }
    dest[0] = '\0';
    std::size_t written = 0U;
    for (const char ch : src)
    {
        if (written + 1U >= destSize)
        {
            break;
        }
        const auto byte = static_cast<unsigned char>(ch);
        dest[written] = (byte >= 0x20U && byte <= 0x7EU) ? ch : '?';
        ++written;
    }
    dest[written] = '\0';
}

void DebugContext::Impl::BeginStatsFrame() noexcept
{
    metricCount = 0U;
    scopeCount = 0U;
    scopeStackCount = 0U;
    ignoredScopeDepth = 0U;
    droppedMetrics = 0U;
    droppedScopes = 0U;
    unclosedScopeCount = 0U;
    clockRollbackCount = 0U;
}

void DebugContext::Impl::EndStatsFrame() noexcept
{
    unclosedScopeCount = scopeStackCount;
    scopeStackCount = 0U;
    ignoredScopeDepth = 0U;

    DebugFrameSample sample{};
    sample.frameIndex = frameIndex;
    sample.deltaSeconds = currentDeltaSeconds;
    sample.fps = ComputeFps(currentDeltaSeconds);
    sample.metricCount = metricCount;
    sample.scopeCount = scopeCount;
    sample.depthTestedLineCount = depthTested.singleFrameLineCount + depthTested.timedLineCount;
    sample.overlayLineCount = overlay.singleFrameLineCount + overlay.timedLineCount;
    sample.droppedLines = droppedLines;
    sample.droppedMetrics = droppedMetrics;
    sample.droppedScopes = droppedScopes;
    sample.unclosedScopeCount = unclosedScopeCount;
    sample.clockRollbackCount = clockRollbackCount;

    if (history != nullptr && config.frameHistoryCapacity > 0U)
    {
        history[historyWriteIndex] = sample;
        historyWriteIndex = (historyWriteIndex + 1U) % config.frameHistoryCapacity;
        if (historyCount < config.frameHistoryCapacity)
        {
            ++historyCount;
        }
    }

    DebugFrameStatsSummary summary{};
    summary.frameIndex = frameIndex;
    summary.lastDeltaSeconds = currentDeltaSeconds;
    summary.fps = sample.fps;
    summary.depthTestedLineCount = sample.depthTestedLineCount;
    summary.overlayLineCount = sample.overlayLineCount;
    summary.droppedLines = sample.droppedLines;
    summary.droppedMetrics = sample.droppedMetrics;
    summary.droppedScopes = sample.droppedScopes;
    summary.unclosedScopeCount = sample.unclosedScopeCount;
    summary.clockRollbackCount = sample.clockRollbackCount;
    summary.historyCount = historyCount;
    if (config.frameHistoryCapacity == 0U || historyCount == 0U || history == nullptr)
    {
        summary.averageDeltaSeconds = currentDeltaSeconds;
        summary.minDeltaSeconds = currentDeltaSeconds;
        summary.maxDeltaSeconds = currentDeltaSeconds;
        summary.historyCount = 0U;
    }
    else
    {
        const std::uint32_t capacity = config.frameHistoryCapacity;
        const std::uint32_t start = (historyCount < capacity) ? 0U : historyWriteIndex;
        double sum = 0.0;
        double minValue = history[start].deltaSeconds;
        double maxValue = minValue;
        for (std::uint32_t i = 0U; i < historyCount; ++i)
        {
            const double value = history[(start + i) % capacity].deltaSeconds;
            sum += value;
            minValue = Core::Math::Min(minValue, value);
            maxValue = Core::Math::Max(maxValue, value);
        }
        summary.averageDeltaSeconds = sum / static_cast<double>(historyCount);
        summary.minDeltaSeconds = minValue;
        summary.maxDeltaSeconds = maxValue;
    }
    archivedSummary = summary;

    archivedMetricCount = 0U;
    if (archivedMetrics != nullptr && metrics != nullptr && metricCount > 0U)
    {
        std::memcpy(archivedMetrics, metrics, static_cast<std::size_t>(metricCount) * sizeof(DebugMetricSample));
        archivedMetricCount = metricCount;
    }

    archivedScopeCount = 0U;
    if (archivedScopes != nullptr && scopes != nullptr && scopeCount > 0U)
    {
        std::memcpy(archivedScopes, scopes, static_cast<std::size_t>(scopeCount) * sizeof(DebugScopeSample));
        archivedScopeCount = scopeCount;
    }

    CopyHistoryOldestToNewest(history, historyCount, historyWriteIndex, config.frameHistoryCapacity, archivedHistory,
                              archivedHistoryCount);
}

void DebugContext::Impl::BeginScope(std::string_view name) noexcept
{
    const bool scopesEnabled =
        config.maxScopesPerFrame > 0U && config.maxScopeDepth > 0U && scopes != nullptr && scopeStack != nullptr;
    if (!scopesEnabled || scopeStackCount >= config.maxScopeDepth || scopeCount >= config.maxScopesPerFrame)
    {
        ++droppedScopes;
        ++ignoredScopeDepth;
        return;
    }

    const std::uint32_t sampleIndex = scopeCount;
    DebugScopeSample& sample = scopes[sampleIndex];
    sample = DebugScopeSample{};
    SanitizeAscii(sample.name, sizeof(sample.name), name);
    sample.depth = scopeStackCount;
    sample.parentIndex = (scopeStackCount == 0U) ? kInvalidScopeIndex : scopeStack[scopeStackCount - 1U].sampleIndex;
    sample.durationMs = 0.0;

    scopeStack[scopeStackCount] = ActiveScope{.sampleIndex = sampleIndex, .beginNs = ReadClockNs()};
    ++scopeStackCount;
    ++scopeCount;
}

void DebugContext::Impl::EndScope() noexcept
{
    if (ignoredScopeDepth > 0U)
    {
        --ignoredScopeDepth;
        return;
    }
    if (scopeStackCount == 0U || scopes == nullptr)
    {
        return;
    }

    --scopeStackCount;
    const ActiveScope active = scopeStack[scopeStackCount];
    const std::uint64_t endNs = ReadClockNs();
    DebugScopeSample& sample = scopes[active.sampleIndex];
    if (endNs < active.beginNs)
    {
        sample.durationMs = 0.0;
        ++clockRollbackCount;
        return;
    }
    sample.durationMs = static_cast<double>(endNs - active.beginNs) / 1000000.0;
}

void DebugContext::Impl::RecordMetric(std::string_view category, std::string_view name, double value,
                                      DebugMetricKind kind) noexcept
{
    if (config.maxMetricsPerFrame == 0U || metrics == nullptr || metricCount >= config.maxMetricsPerFrame)
    {
        ++droppedMetrics;
        return;
    }

    DebugMetricSample& sample = metrics[metricCount];
    sample = DebugMetricSample{};
    SanitizeAscii(sample.category, sizeof(sample.category), category);
    SanitizeAscii(sample.name, sizeof(sample.name), name);
    sample.value = value;
    sample.kind = kind;
    ++metricCount;
}

DebugStatsSnapshot DebugContext::Impl::MakeStatsSnapshot() const noexcept
{
    DebugStatsSnapshot snapshot{};
    snapshot.summary = archivedSummary;
    snapshot.metrics = archivedMetrics;
    snapshot.metricCount = archivedMetricCount;
    snapshot.scopes = archivedScopes;
    snapshot.scopeCount = archivedScopeCount;
    snapshot.history = archivedHistory;
    snapshot.historyCount = archivedHistoryCount;
    return snapshot;
}

DebugStatsSnapshot MakeEmptyStatsSnapshot() noexcept
{
    return DebugStatsSnapshot{};
}
} // namespace MJQ::Debug

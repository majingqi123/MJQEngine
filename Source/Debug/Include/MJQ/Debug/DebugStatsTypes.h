#pragma once

#include <cstddef>
#include <cstdint>

namespace MJQ::Debug
{
/**
 * @brief Named metric classification recorded for a single frame.
 */
enum class DebugMetricKind : std::uint8_t
{
    Counter = 0,
    Gauge = 1,
    TimingMs = 2
};

/**
 * @brief One named metric sample with fixed printable-ASCII category and name buffers.
 *
 * Null or empty input becomes an empty string. Bytes outside [0x20, 0x7E] are replaced with '?'.
 * Strings are truncated at buffer capacity - 1 and always null-terminated.
 */
struct DebugMetricSample
{
    char category[32]{};
    char name[48]{};
    double value = 0.0;
    DebugMetricKind kind = DebugMetricKind::Gauge;
};

/**
 * @brief One CPU scope timing sample recorded in preorder.
 *
 * parentIndex is an index into DebugStatsSnapshot::scopes, or 0xFFFFFFFF when the scope has no parent.
 */
struct DebugScopeSample
{
    char name[48]{};
    double durationMs = 0.0;
    std::uint32_t depth = 0U;
    std::uint32_t parentIndex = 0xFFFFFFFFU;
};

/**
 * @brief Per-frame history record stored in the bounded ring buffer.
 */
struct DebugFrameSample
{
    std::uint64_t frameIndex = 0U;
    double deltaSeconds = 0.0;
    double fps = 0.0;
    std::uint32_t metricCount = 0U;
    std::uint32_t scopeCount = 0U;
    std::uint32_t depthTestedLineCount = 0U;
    std::uint32_t overlayLineCount = 0U;
    std::uint32_t droppedLines = 0U;
    std::uint32_t droppedMetrics = 0U;
    std::uint32_t droppedScopes = 0U;
    std::uint32_t unclosedScopeCount = 0U;
    std::uint32_t clockRollbackCount = 0U;
};

/**
 * @brief Aggregated frame statistics for the last archived frame and history window.
 */
struct DebugFrameStatsSummary
{
    std::uint64_t frameIndex = 0U;
    double lastDeltaSeconds = 0.0;
    double averageDeltaSeconds = 0.0;
    double minDeltaSeconds = 0.0;
    double maxDeltaSeconds = 0.0;
    double fps = 0.0;
    std::uint32_t historyCount = 0U;
    std::uint32_t depthTestedLineCount = 0U;
    std::uint32_t overlayLineCount = 0U;
    std::uint32_t droppedLines = 0U;
    std::uint32_t droppedMetrics = 0U;
    std::uint32_t droppedScopes = 0U;
    std::uint32_t unclosedScopeCount = 0U;
    std::uint32_t clockRollbackCount = 0U;
};

/**
 * @brief Read-only archived statistics snapshot.
 *
 * Pointers are backed by dedicated archive buffers updated only in EndFrame().
 * They remain valid until the next EndFrame(), Reset(), or DebugContext destruction.
 */
struct DebugStatsSnapshot
{
    DebugFrameStatsSummary summary{};
    const DebugMetricSample* metrics = nullptr;
    std::size_t metricCount = 0U;
    const DebugScopeSample* scopes = nullptr;
    std::size_t scopeCount = 0U;
    const DebugFrameSample* history = nullptr;
    std::size_t historyCount = 0U;
};
} // namespace MJQ::Debug

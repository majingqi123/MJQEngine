#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Memory.h>

#include <cstdint>

namespace MJQ::Debug
{
/**
 * @brief Optional injected clock returning a monotonically increasing timestamp in nanoseconds.
 * @param userData Opaque pointer supplied by DebugConfig::clockUserData.
 * @return Timestamp in nanoseconds.
 * @note Thread safety: Must be safe to call from the DebugContext owner thread.
 * @note Errors: Never fails; noexcept.
 */
using DebugClockFn = std::uint64_t (*)(void* userData) noexcept;

/**
 * @brief Creation parameters and bounded capacities for a DebugContext.
 *
 * Non-owning allocator and logger pointers, when non-null, must outlive the DebugContext.
 * Default capacities are tunable implementation defaults and are not part of the ABI.
 * Setting a capacity to 0 disables that buffer:
 * - frameHistoryCapacity == 0: historyCount stays 0; avg/min/max equal lastDeltaSeconds.
 * - maxScopesPerFrame == 0 or maxScopeDepth == 0: scope timing is disabled (no allocation).
 * - maxMetricsPerFrame == 0: metric recording is disabled.
 * - maxDepthTestedLines == 0 / maxOverlayLines == 0: the corresponding bucket drops all lines.
 */
struct DebugConfig
{
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    DebugClockFn clockFn = nullptr;
    void* clockUserData = nullptr;

    double maxDeltaSeconds = 0.25;

    std::uint32_t frameHistoryCapacity = 120U;
    std::uint32_t maxMetricsPerFrame = 256U;
    std::uint32_t maxScopesPerFrame = 512U;
    std::uint32_t maxScopeDepth = 32U;
    std::uint32_t maxDepthTestedLines = 8192U;
    std::uint32_t maxOverlayLines = 4096U;

    bool enabled = true;
    bool drawEnabled = true;
    bool statsEnabled = true;
};
} // namespace MJQ::Debug

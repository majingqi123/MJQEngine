#include <MJQ/Debug/Debug.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace
{
struct TestClock
{
    std::uint64_t nowNs = 0U;
};

std::uint64_t ReadTestClock(void* userData) noexcept
{
    return static_cast<TestClock*>(userData)->nowNs;
}

[[nodiscard]] MJQ::Debug::DebugConfig StatsConfig(TestClock& clock) noexcept
{
    MJQ::Debug::DebugConfig config{};
    config.clockFn = &ReadTestClock;
    config.clockUserData = &clock;
    config.frameHistoryCapacity = 3U;
    config.maxMetricsPerFrame = 4U;
    config.maxScopesPerFrame = 4U;
    config.maxScopeDepth = 2U;
    config.maxDepthTestedLines = 4U;
    config.maxOverlayLines = 4U;
    config.maxDeltaSeconds = 0.25;
    return config;
}
} // namespace

TEST_CASE("D06 virtual clock rollback and delta clamp", "[debug][stats]")
{
    TestClock clock;
    auto created = MJQ::Debug::DebugContext::Create(StatsConfig(clock));
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());

    clock.nowNs = 1000000U;
    context.BeginFrame(0.016);
    context.BeginScope("work");
    clock.nowNs = 3500000U;
    context.EndScope();
    context.EndFrame();
    REQUIRE_THAT(context.GetStatsSnapshot().scopes[0].durationMs, Catch::Matchers::WithinAbs(2.5, 1.0e-9));

    clock.nowNs = 5000000U;
    context.BeginFrame(0.016);
    context.BeginScope("rollback");
    clock.nowNs = 4000000U;
    context.EndScope();
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().scopes[0].durationMs == 0.0);
    REQUIRE(context.GetStatsSnapshot().summary.clockRollbackCount == 1U);

    context.BeginFrame(-1.0);
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().summary.lastDeltaSeconds == 0.0);

    context.BeginFrame(std::numeric_limits<double>::quiet_NaN());
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().summary.lastDeltaSeconds == 0.0);

    context.BeginFrame(std::numeric_limits<double>::infinity());
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().summary.lastDeltaSeconds == 0.0);

    context.BeginFrame(1.0);
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().summary.lastDeltaSeconds == 0.25);
}

TEST_CASE("D07 nested scopes overflow balance and unclosed reset", "[debug][stats]")
{
    TestClock clock;
    auto created = MJQ::Debug::DebugContext::Create(StatsConfig(clock));
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());

    clock.nowNs = 0U;
    context.BeginFrame(0.016);
    context.BeginScope("parent");
    clock.nowNs = 1000000U;
    context.BeginScope("child");
    clock.nowNs = 2000000U;
    context.EndScope();
    clock.nowNs = 3000000U;
    context.EndScope();
    context.EndFrame();

    auto stats = context.GetStatsSnapshot();
    REQUIRE(stats.scopeCount == 2U);
    REQUIRE(stats.scopes[0].depth == 0U);
    REQUIRE(stats.scopes[0].parentIndex == 0xFFFFFFFFU);
    REQUIRE(stats.scopes[1].depth == 1U);
    REQUIRE(stats.scopes[1].parentIndex == 0U);

    context.BeginFrame(0.016);
    context.BeginScope("p");
    context.BeginScope("c");
    context.BeginScope("overflowDepth");
    context.EndScope();
    context.EndScope();
    context.EndScope();
    context.EndFrame();
    stats = context.GetStatsSnapshot();
    REQUIRE(stats.scopeCount == 2U);
    REQUIRE(stats.summary.droppedScopes == 1U);
    REQUIRE(stats.scopes[0].depth == 0U);
    REQUIRE(stats.scopes[1].parentIndex == 0U);

    context.BeginFrame(0.016);
    context.BeginScope("a");
    context.BeginScope("b");
    context.BeginScope("c");
    context.BeginScope("d");
    context.BeginScope("e");
    context.EndFrame();
    stats = context.GetStatsSnapshot();
    REQUIRE(stats.summary.droppedScopes >= 1U);
    REQUIRE(stats.summary.unclosedScopeCount == 2U);

    context.BeginFrame(0.016);
    context.BeginScope("unclosed");
    context.BeginFrame(0.016);
    REQUIRE(context.GetStatsSnapshot().summary.unclosedScopeCount == 1U);
    context.EndFrame();

    context.BeginFrame(0.016);
    context.BeginScope("outer");
    context.SetStatsEnabled(false);
    context.EndScope();
    context.EndFrame();
    stats = context.GetStatsSnapshot();
    REQUIRE(stats.scopeCount == 1U);
    REQUIRE(stats.summary.unclosedScopeCount == 0U);
    REQUIRE(std::strcmp(stats.scopes[0].name, "outer") == 0);

    context.SetStatsEnabled(true);
    context.BeginFrame(0.016);
    context.BeginScope("outer");
    context.SetStatsEnabled(false);
    context.BeginScope("inner");
    context.SetStatsEnabled(true);
    context.EndScope();
    context.EndScope();
    context.EndFrame();
    stats = context.GetStatsSnapshot();
    REQUIRE(stats.scopeCount == 1U);
    REQUIRE(stats.summary.unclosedScopeCount == 0U);
    REQUIRE(std::strcmp(stats.scopes[0].name, "outer") == 0);

    context.BeginFrame(0.016);
    context.BeginScope("outer");
    context.SetEnabled(false);
    context.EndScope();
    context.EndFrame();
    stats = context.GetStatsSnapshot();
    REQUIRE(stats.scopeCount == 1U);
    REQUIRE(stats.summary.unclosedScopeCount == 0U);
    context.SetEnabled(true);
}

TEST_CASE("D08 metric append and ring history", "[debug][stats]")
{
    TestClock clock;
    auto created = MJQ::Debug::DebugContext::Create(StatsConfig(clock));
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());

    context.BeginFrame(0.010);
    context.RecordCounter("mod", "same", 1);
    context.RecordCounter("mod", "same", 2);
    context.RecordGauge("mod", "g", 3.5);
    context.RecordTimingMs("mod", "t", 4.0);
    context.RecordGauge("mod", "overflow", 5.0);
    context.EndFrame();

    auto stats = context.GetStatsSnapshot();
    REQUIRE(stats.metricCount == 4U);
    REQUIRE(stats.summary.droppedMetrics == 1U);
    REQUIRE(stats.metrics[0].kind == MJQ::Debug::DebugMetricKind::Counter);
    REQUIRE(stats.metrics[0].value == 1.0);
    REQUIRE(stats.metrics[1].value == 2.0);
    REQUIRE(stats.historyCount == 1U);

    context.BeginFrame(0.020);
    context.EndFrame();
    context.BeginFrame(0.030);
    context.EndFrame();
    context.BeginFrame(0.040);
    context.EndFrame();

    stats = context.GetStatsSnapshot();
    REQUIRE(stats.historyCount == 3U);
    REQUIRE(stats.history[0].frameIndex == 2U);
    REQUIRE(stats.history[1].frameIndex == 3U);
    REQUIRE(stats.history[2].frameIndex == 4U);
    REQUIRE_THAT(stats.history[0].deltaSeconds, Catch::Matchers::WithinAbs(0.020, 1.0e-12));
    REQUIRE_THAT(stats.summary.averageDeltaSeconds, Catch::Matchers::WithinAbs(0.030, 1.0e-12));
    REQUIRE_THAT(stats.summary.minDeltaSeconds, Catch::Matchers::WithinAbs(0.020, 1.0e-12));
    REQUIRE_THAT(stats.summary.maxDeltaSeconds, Catch::Matchers::WithinAbs(0.040, 1.0e-12));
    REQUIRE_THAT(stats.summary.fps, Catch::Matchers::WithinAbs(25.0, 1.0e-9));
}

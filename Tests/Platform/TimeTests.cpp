#include <MJQ/Platform/Time.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdint>

TEST_CASE("Clock provides monotonic high-resolution timestamps", "[Platform][Time]")
{
    const std::uint64_t frequency = MJQ::Platform::Clock::GetFrequency();
    REQUIRE(frequency > 0U);

    const std::uint64_t t1 = MJQ::Platform::Clock::GetMonotonicNanoseconds();
    const double s1 = MJQ::Platform::Clock::GetMonotonicSeconds();
    const std::uint64_t t2 = MJQ::Platform::Clock::GetMonotonicNanoseconds();
    const double s2 = MJQ::Platform::Clock::GetMonotonicSeconds();

    REQUIRE(t2 >= t1);
    REQUIRE(s2 >= s1);
}

TEST_CASE("FrameTimer deterministic tick, clamping, and monotonicity", "[Platform][Time]")
{
    MJQ::Platform::FrameTimer timer;
    REQUIRE(timer.GetMaxDeltaSeconds() == Catch::Approx(MJQ::Platform::FrameTimer::kDefaultMaxDeltaSeconds));

    constexpr std::uint64_t kNsPerMs = 1'000'000ULL;
    timer.ResetWithTimestampNs(1'000ULL * kNsPerMs);
    REQUIRE(timer.GetFrameCount() == 0U);
    REQUIRE(timer.GetElapsedSeconds() == Catch::Approx(0.0));

    // Normal 16 ms frame.
    const float dt1 = timer.TickWithTimestampNs(1'016ULL * kNsPerMs);
    REQUIRE(dt1 == Catch::Approx(0.016F).margin(1e-6F));
    REQUIRE(timer.GetUnclampedDeltaSeconds() == Catch::Approx(0.016).margin(1e-9));
    REQUIRE(timer.GetFrameCount() == 1U);

    // Oversized 5000 ms frame (e.g. debugger pause) must clamp to default 0.25 s.
    const float dt2 = timer.TickWithTimestampNs(6'016ULL * kNsPerMs);
    REQUIRE(dt2 == Catch::Approx(0.25F).margin(1e-6F));
    REQUIRE(timer.GetUnclampedDeltaSeconds() == Catch::Approx(5.0).margin(1e-9));
    REQUIRE(timer.GetElapsedSeconds() == Catch::Approx(0.266).margin(1e-9));
    REQUIRE(timer.GetFrameCount() == 2U);

    // Non-monotonic timestamp yields 0 delta without going negative.
    const float dt3 = timer.TickWithTimestampNs(5'000ULL * kNsPerMs);
    REQUIRE(dt3 == 0.0F);
    REQUIRE(timer.GetUnclampedDeltaSeconds() == 0.0);

    // Disabling clamp allows full delta.
    timer.SetMaxDeltaSeconds(0.0);
    const float dt4 = timer.TickWithTimestampNs(6'000ULL * kNsPerMs);
    REQUIRE(dt4 == Catch::Approx(1.0F).margin(1e-6F));
}

#include <MJQ/Platform/Time.h>

namespace MJQ::Platform
{
namespace
{
constexpr double kNanosecondsPerSecond = 1'000'000'000.0;
} // namespace

double Clock::GetMonotonicSeconds() noexcept
{
    const std::uint64_t frequency = GetFrequency();
    if (frequency == 0U)
    {
        return 0.0;
    }
    const std::uint64_t ticks = GetTicks();
    const std::uint64_t whole = ticks / frequency;
    const std::uint64_t remainder = ticks % frequency;
    return static_cast<double>(whole) + (static_cast<double>(remainder) / static_cast<double>(frequency));
}

void FrameTimer::Reset() noexcept
{
    ResetWithTimestampNs(Clock::GetMonotonicNanoseconds());
}

void FrameTimer::ResetWithTimestampNs(std::uint64_t timestampNs) noexcept
{
    m_lastTimestampNs = timestampNs;
    m_frameCount = 0U;
    m_deltaSeconds = 0.0;
    m_unclampedDeltaSeconds = 0.0;
    m_elapsedSeconds = 0.0;
    m_isInitialized = true;
}

float FrameTimer::Tick() noexcept
{
    return TickWithTimestampNs(Clock::GetMonotonicNanoseconds());
}

float FrameTimer::TickWithTimestampNs(std::uint64_t timestampNs) noexcept
{
    if (!m_isInitialized)
    {
        ResetWithTimestampNs(timestampNs);
        return 0.0F;
    }

    double rawDelta = 0.0;
    if (timestampNs > m_lastTimestampNs)
    {
        const std::uint64_t diffNs = timestampNs - m_lastTimestampNs;
        rawDelta = static_cast<double>(diffNs) / kNanosecondsPerSecond;
    }
    m_lastTimestampNs = timestampNs;
    m_unclampedDeltaSeconds = rawDelta;

    double clampedDelta = rawDelta;
    if (m_maxDeltaSeconds > 0.0 && clampedDelta > m_maxDeltaSeconds)
    {
        clampedDelta = m_maxDeltaSeconds;
    }
    m_deltaSeconds = clampedDelta;
    m_elapsedSeconds += clampedDelta;
    ++m_frameCount;
    return static_cast<float>(clampedDelta);
}

float FrameTimer::GetDeltaSeconds() const noexcept
{
    return static_cast<float>(m_deltaSeconds);
}

double FrameTimer::GetDeltaSecondsDouble() const noexcept
{
    return m_deltaSeconds;
}

double FrameTimer::GetUnclampedDeltaSeconds() const noexcept
{
    return m_unclampedDeltaSeconds;
}

double FrameTimer::GetElapsedSeconds() const noexcept
{
    return m_elapsedSeconds;
}

std::uint64_t FrameTimer::GetFrameCount() const noexcept
{
    return m_frameCount;
}

double FrameTimer::GetMaxDeltaSeconds() const noexcept
{
    return m_maxDeltaSeconds;
}

void FrameTimer::SetMaxDeltaSeconds(double maxDeltaSeconds) noexcept
{
    m_maxDeltaSeconds = maxDeltaSeconds > 0.0 ? maxDeltaSeconds : 0.0;
}
} // namespace MJQ::Platform

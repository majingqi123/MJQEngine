#include <MJQ/Platform/Time.h>

#include <windows.h>

#if defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#include <intrin.h>
#endif

namespace MJQ::Platform
{
namespace
{
constexpr std::uint64_t kNsPerSecond = 1'000'000'000ULL;
constexpr std::uint64_t kSafeSplitFrequency = 10'000'000'000ULL;

[[nodiscard]] std::uint64_t ConvertTicksToNanoseconds(std::uint64_t ticks, std::uint64_t frequency) noexcept
{
    if (frequency == 0U)
    {
        return 0U;
    }
    const std::uint64_t whole = ticks / frequency;
    const std::uint64_t remainder = ticks % frequency;
    if (frequency <= kSafeSplitFrequency)
    {
        return (whole * kNsPerSecond) + ((remainder * kNsPerSecond) / frequency);
    }
#if defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
    std::uint64_t high = 0U;
    const std::uint64_t low = _umul128(remainder, kNsPerSecond, &high);
    std::uint64_t unusedRemainder = 0U;
    const std::uint64_t subNs = _udiv128(high, low, frequency, &unusedRemainder);
    return (whole * kNsPerSecond) + subNs;
#elif defined(__SIZEOF_INT128__)
    const unsigned __int128 product =
        static_cast<unsigned __int128>(remainder) * static_cast<unsigned __int128>(kNsPerSecond);
    return (whole * kNsPerSecond) + static_cast<std::uint64_t>(product / frequency);
#else
    const long double scaled = (static_cast<long double>(remainder) * static_cast<long double>(kNsPerSecond)) /
                               static_cast<long double>(frequency);
    return (whole * kNsPerSecond) + static_cast<std::uint64_t>(scaled);
#endif
}
} // namespace

std::uint64_t Clock::GetTicks() noexcept
{
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);
    return static_cast<std::uint64_t>(counter.QuadPart);
}

std::uint64_t Clock::GetFrequency() noexcept
{
    static const std::uint64_t cachedFrequency = []() noexcept -> std::uint64_t
    {
        LARGE_INTEGER freq{};
        if (QueryPerformanceFrequency(&freq) == FALSE || freq.QuadPart <= 0)
        {
            return 0U;
        }
        return static_cast<std::uint64_t>(freq.QuadPart);
    }();
    return cachedFrequency;
}

std::uint64_t Clock::GetMonotonicNanoseconds() noexcept
{
    return ConvertTicksToNanoseconds(GetTicks(), GetFrequency());
}
} // namespace MJQ::Platform

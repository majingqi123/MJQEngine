#pragma once

#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Platform
{
/**
 * @brief High-resolution monotonic clock independent of GLFW initialization state.
 *
 * @note Thread safety: Thread-safe; stateless OS monotonic counter queries.
 * @note Errors: Never fails; noexcept.
 */
class MJQ_ENGINE_API Clock
{
public:
    /**
     * @brief Reads the raw monotonic counter value.
     * @return Current tick count.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static std::uint64_t GetTicks() noexcept;

    /**
     * @brief Reads the monotonic counter frequency in ticks per second.
     * @return Frequency in Hz (always > 0 on supported systems).
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static std::uint64_t GetFrequency() noexcept;

    /**
     * @brief Returns the current monotonic timestamp in nanoseconds.
     * @return Timestamp in nanoseconds using overflow-safe conversion.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static std::uint64_t GetMonotonicNanoseconds() noexcept;

    /**
     * @brief Returns the current monotonic timestamp in seconds.
     * @return Timestamp in seconds as double precision.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static double GetMonotonicSeconds() noexcept;
};

/**
 * @brief Pure POD frame timer with maximum delta-time clamping and deterministic test entry points.
 *
 * @note Thread safety: Not thread-safe; intended for main-thread frame updates.
 */
class MJQ_ENGINE_API FrameTimer
{
public:
    static constexpr double kDefaultMaxDeltaSeconds = 0.25;

    /**
     * @brief Constructs a FrameTimer with default maximum delta clamp.
     * @note Errors: Never fails; noexcept.
     */
    FrameTimer() noexcept = default;

    /**
     * @brief Resets the timer baseline to the current monotonic clock timestamp.
     * @note Errors: Never fails; noexcept.
     */
    void Reset() noexcept;

    /**
     * @brief Resets the timer baseline to an explicit nanosecond timestamp.
     * @param timestampNs Explicit monotonic timestamp in nanoseconds.
     * @note Errors: Never fails; noexcept.
     */
    void ResetWithTimestampNs(std::uint64_t timestampNs) noexcept;

    /**
     * @brief Advances the timer using the current monotonic clock timestamp.
     * @return Clamped frame delta time in seconds.
     * @note Errors: Never fails; noexcept.
     */
    float Tick() noexcept;

    /**
     * @brief Advances the timer using an explicit nanosecond timestamp.
     * @param timestampNs Explicit monotonic timestamp in nanoseconds.
     * @return Clamped frame delta time in seconds.
     * @note Errors: Never fails; noexcept.
     */
    float TickWithTimestampNs(std::uint64_t timestampNs) noexcept;

    /**
     * @brief Returns the last clamped frame delta time in seconds (float).
     * @return Clamped delta seconds.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] float GetDeltaSeconds() const noexcept;

    /**
     * @brief Returns the last clamped frame delta time in seconds (double).
     * @return Clamped delta seconds.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] double GetDeltaSecondsDouble() const noexcept;

    /**
     * @brief Returns the last unclamped frame delta time in seconds.
     * @return Unclamped non-negative delta seconds.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] double GetUnclampedDeltaSeconds() const noexcept;

    /**
     * @brief Returns accumulated clamped elapsed time in seconds since Reset().
     * @return Elapsed seconds.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] double GetElapsedSeconds() const noexcept;

    /**
     * @brief Returns the number of ticks completed since Reset().
     * @return Frame count.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::uint64_t GetFrameCount() const noexcept;

    /**
     * @brief Returns the configured maximum delta-time clamp in seconds.
     * @return Max delta seconds (0 means clamping disabled).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] double GetMaxDeltaSeconds() const noexcept;

    /**
     * @brief Sets the maximum delta-time clamp in seconds.
     * @param maxDeltaSeconds Upper bound in seconds (values <= 0 disable clamping).
     * @note Errors: Never fails; noexcept.
     */
    void SetMaxDeltaSeconds(double maxDeltaSeconds) noexcept;

private:
    std::uint64_t m_lastTimestampNs = 0U;
    std::uint64_t m_frameCount = 0U;
    double m_deltaSeconds = 0.0;
    double m_unclampedDeltaSeconds = 0.0;
    double m_elapsedSeconds = 0.0;
    double m_maxDeltaSeconds = kDefaultMaxDeltaSeconds;
    bool m_isInitialized = false;
};
} // namespace MJQ::Platform

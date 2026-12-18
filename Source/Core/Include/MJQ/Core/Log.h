#pragma once

#include <MJQ/Core/Format.h>
#include <MJQ/EngineExport.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MJQ::Core
{
/**
 * @brief Severity levels for engine logging (avoids Windows/X11 macro collision words).
 */
enum class LogLevel : std::uint8_t
{
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warning = 3,
    Critical = 4,
    Fatal = 5,
    Off = 6
};

/**
 * @brief Returns a static ASCII label for a LogLevel.
 * @param level Log severity level.
 * @return Null-terminated static string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* LogLevelToString(LogLevel level) noexcept;

/**
 * @brief Pure POD log record passed synchronously to LogSink::Write.
 *
 * @note All pointer fields (category, message, file) are only guaranteed valid until LogSink::Write returns.
 *       Asynchronous sinks must copy the bytes they wish to retain.
 */
struct LogRecord
{
    LogLevel level = LogLevel::Info;
    const char* category = nullptr;
    std::size_t categoryLength = 0U;
    const char* message = nullptr;
    std::size_t messageLength = 0U;
    const char* file = nullptr;
    std::uint32_t line = 0U;
    std::uint64_t sequence = 0U;
};

/**
 * @brief Pure virtual log output sink interface (non-owned by Logger).
 */
class MJQ_ENGINE_API LogSink
{
public:
    virtual ~LogSink() noexcept = default;

    LogSink(const LogSink&) = delete;
    LogSink& operator=(const LogSink&) = delete;
    LogSink(LogSink&&) = delete;
    LogSink& operator=(LogSink&&) = delete;

    /**
     * @brief Receives a formatted log record synchronously.
     * @param record POD log record valid for the duration of this call only.
     * @pre Must not re-enter the calling Logger instance.
     * @note Errors: Never fails; noexcept.
     */
    virtual void Write(const LogRecord& record) noexcept = 0;

    /**
     * @brief Flushes any buffered output held by this sink.
     * @note Errors: Never fails; noexcept.
     */
    virtual void Flush() noexcept = 0;

protected:
    LogSink() noexcept = default;
};

/**
 * @brief Built-in stateless console sink writing formatted records to stdout/stderr.
 */
class MJQ_ENGINE_API ConsoleLogSink final : public LogSink
{
public:
    ConsoleLogSink() noexcept = default;
    ~ConsoleLogSink() noexcept override = default;

    ConsoleLogSink(const ConsoleLogSink&) = delete;
    ConsoleLogSink& operator=(const ConsoleLogSink&) = delete;
    ConsoleLogSink(ConsoleLogSink&&) = delete;
    ConsoleLogSink& operator=(ConsoleLogSink&&) = delete;

    void Write(const LogRecord& record) noexcept override;
    void Flush() noexcept override;
};

/**
 * @brief Explicitly injected, thread-safe logger using lock-free/spinlock sink snapshots and zero-exception I/O.
 *
 * @note Ownership and lifetime contract:
 * - Logger does NOT own registered LogSink pointers.
 * - Callers must RemoveSink() before destroying a sink and ensure no concurrent Write() overlaps sink destruction.
 * - Logger destruction must not race with any concurrent Logger method call.
 * - LogSink::Write() must not re-enter the same Logger.
 */
class MJQ_ENGINE_API Logger final
{
public:
    static constexpr std::size_t kMaxSinks = 16U;

    Logger() noexcept;
    ~Logger() noexcept;

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;

    /**
     * @brief Sets the minimum severity level required for log records to be emitted.
     * @param level Minimum LogLevel threshold.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    void SetLevel(LogLevel level) noexcept;

    /**
     * @brief Returns the current minimum severity level threshold.
     * @return Current LogLevel threshold.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] LogLevel GetLevel() const noexcept;

    /**
     * @brief Checks whether a message at the given level would be emitted.
     * @param level Candidate severity level.
     * @return True if level is enabled and not LogLevel::Off.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsEnabled(LogLevel level) const noexcept;

    /**
     * @brief Registers a non-owned sink (up to kMaxSinks, rejects nullptr or duplicates).
     * @param sink Pointer to LogSink.
     * @return True if added; false if null, duplicate, or full.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    bool AddSink(LogSink* sink) noexcept;

    /**
     * @brief Unregisters a previously added sink.
     * @param sink Pointer to LogSink.
     * @return True if found and removed; otherwise false.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    bool RemoveSink(LogSink* sink) noexcept;

    /**
     * @brief Dispatches a pre-formatted log message to a snapshot of registered sinks outside the lock.
     * @param level Severity level.
     * @param category Short subsystem label.
     * @param message Formatted message bytes.
     * @param file Optional source file path.
     * @param line Optional source line number.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    void LogMessage(LogLevel level, std::string_view category, std::string_view message, const char* file = nullptr,
                    std::uint32_t line = 0U) noexcept;

    /**
     * @brief Flushes all currently registered sinks outside the lock.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    void Flush() noexcept;

    /**
     * @brief Formats and logs a message using FormatBuffer<512> if level is enabled.
     * @tparam Args Format argument types supporting FormatAppend.
     * @param level Severity level.
     * @param category Subsystem category.
     * @param file Source file path.
     * @param line Source line number.
     * @param format Format template with "{}" placeholders.
     * @param args Arguments to substitute.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    template <typename... Args>
    void Log(LogLevel level, std::string_view category, const char* file, std::uint32_t line, std::string_view format,
             const Args&... args) noexcept
    {
        if (!IsEnabled(level))
        {
            return;
        }
        FormatBuffer<512U> buffer;
        FormatTo(buffer, format, args...);
        LogMessage(level, category, buffer.View(), file, line);
    }

private:
    struct Impl;
    Impl* m_impl = nullptr;
};
} // namespace MJQ::Core

#define MJQ_LOG_IMPL(loggerPtr, levelValue, categoryText, formatText, ...)                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        ::MJQ::Core::Logger* mjqLogTarget = (loggerPtr);                                                               \
        if (mjqLogTarget != nullptr && mjqLogTarget->IsEnabled(levelValue))                                            \
        {                                                                                                              \
            mjqLogTarget->Log((levelValue), (categoryText), __FILE__, static_cast<std::uint32_t>(__LINE__),            \
                              (formatText)__VA_OPT__(, ) __VA_ARGS__);                                                 \
        }                                                                                                              \
    } while (false)

#define MJQ_LOG_TRACE(loggerPtr, categoryText, formatText, ...)                                                        \
    MJQ_LOG_IMPL((loggerPtr), ::MJQ::Core::LogLevel::Trace, (categoryText), (formatText)__VA_OPT__(, ) __VA_ARGS__)

#define MJQ_LOG_DEBUG(loggerPtr, categoryText, formatText, ...)                                                        \
    MJQ_LOG_IMPL((loggerPtr), ::MJQ::Core::LogLevel::Debug, (categoryText), (formatText)__VA_OPT__(, ) __VA_ARGS__)

#define MJQ_LOG_INFO(loggerPtr, categoryText, formatText, ...)                                                         \
    MJQ_LOG_IMPL((loggerPtr), ::MJQ::Core::LogLevel::Info, (categoryText), (formatText)__VA_OPT__(, ) __VA_ARGS__)

#define MJQ_LOG_WARNING(loggerPtr, categoryText, formatText, ...)                                                      \
    MJQ_LOG_IMPL((loggerPtr), ::MJQ::Core::LogLevel::Warning, (categoryText), (formatText)__VA_OPT__(, ) __VA_ARGS__)

#define MJQ_LOG_CRITICAL(loggerPtr, categoryText, formatText, ...)                                                     \
    MJQ_LOG_IMPL((loggerPtr), ::MJQ::Core::LogLevel::Critical, (categoryText), (formatText)__VA_OPT__(, ) __VA_ARGS__)

#define MJQ_LOG_FATAL(loggerPtr, categoryText, formatText, ...)                                                        \
    MJQ_LOG_IMPL((loggerPtr), ::MJQ::Core::LogLevel::Fatal, (categoryText), (formatText)__VA_OPT__(, ) __VA_ARGS__)

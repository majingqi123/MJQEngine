#include <MJQ/Core/Log.h>

#include <atomic>
#include <cstdio>
#include <new>

namespace MJQ::Core
{
namespace
{
class SpinLockGuard final
{
public:
    explicit SpinLockGuard(std::atomic_flag& flag) noexcept : m_flag(flag)
    {
        while (m_flag.test_and_set(std::memory_order_acquire))
        {
        }
    }

    ~SpinLockGuard() noexcept
    {
        m_flag.clear(std::memory_order_release);
    }

    SpinLockGuard(const SpinLockGuard&) = delete;
    SpinLockGuard& operator=(const SpinLockGuard&) = delete;
    SpinLockGuard(SpinLockGuard&&) = delete;
    SpinLockGuard& operator=(SpinLockGuard&&) = delete;

private:
    std::atomic_flag& m_flag;
};
} // namespace

const char* LogLevelToString(LogLevel level) noexcept
{
    switch (level)
    {
        case LogLevel::Trace:
            return "TRACE";
        case LogLevel::Debug:
            return "DEBUG";
        case LogLevel::Info:
            return "INFO";
        case LogLevel::Warning:
            return "WARN";
        case LogLevel::Critical:
            return "CRIT";
        case LogLevel::Fatal:
            return "FATAL";
        case LogLevel::Off:
            return "OFF";
    }
    return "INFO";
}

void ConsoleLogSink::Write(const LogRecord& record) noexcept
{
    FormatBuffer<768U> line;
    const std::string_view category = record.category != nullptr
                                          ? std::string_view{record.category, record.categoryLength}
                                          : std::string_view{"Core"};
    const std::string_view message =
        record.message != nullptr ? std::string_view{record.message, record.messageLength} : std::string_view{};

    FormatTo(line, "[{}][{}] {}\n", LogLevelToString(record.level), category, message);

    FILE* stream = (record.level >= LogLevel::Critical) ? stderr : stdout;
    static_cast<void>(std::fwrite(line.Data(), 1U, line.Size(), stream));
}

void ConsoleLogSink::Flush() noexcept
{
    static_cast<void>(std::fflush(stdout));
    static_cast<void>(std::fflush(stderr));
}

struct Logger::Impl
{
    std::atomic_flag lock = ATOMIC_FLAG_INIT;
    std::atomic<LogLevel> level{LogLevel::Info};
    std::atomic<std::uint64_t> sequence{0U};
    LogSink* sinks[kMaxSinks]{};
    std::size_t sinkCount = 0U;
};

Logger::Logger() noexcept : m_impl(new (std::nothrow) Impl()) {}

Logger::~Logger() noexcept
{
    delete m_impl;
    m_impl = nullptr;
}

void Logger::SetLevel(LogLevel level) noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    m_impl->level.store(level, std::memory_order_release);
}

LogLevel Logger::GetLevel() const noexcept
{
    if (m_impl == nullptr)
    {
        return LogLevel::Off;
    }
    return m_impl->level.load(std::memory_order_acquire);
}

bool Logger::IsEnabled(LogLevel level) const noexcept
{
    if (m_impl == nullptr || level == LogLevel::Off)
    {
        return false;
    }
    const LogLevel threshold = m_impl->level.load(std::memory_order_acquire);
    return threshold != LogLevel::Off && level >= threshold;
}

bool Logger::AddSink(LogSink* sink) noexcept
{
    if (m_impl == nullptr || sink == nullptr)
    {
        return false;
    }
    const SpinLockGuard guard(m_impl->lock);
    for (std::size_t i = 0U; i < m_impl->sinkCount; ++i)
    {
        if (m_impl->sinks[i] == sink)
        {
            return false;
        }
    }
    if (m_impl->sinkCount >= kMaxSinks)
    {
        return false;
    }
    m_impl->sinks[m_impl->sinkCount] = sink;
    ++m_impl->sinkCount;
    return true;
}

bool Logger::RemoveSink(LogSink* sink) noexcept
{
    if (m_impl == nullptr || sink == nullptr)
    {
        return false;
    }
    const SpinLockGuard guard(m_impl->lock);
    for (std::size_t i = 0U; i < m_impl->sinkCount; ++i)
    {
        if (m_impl->sinks[i] == sink)
        {
            for (std::size_t j = i + 1U; j < m_impl->sinkCount; ++j)
            {
                m_impl->sinks[j - 1U] = m_impl->sinks[j];
            }
            --m_impl->sinkCount;
            m_impl->sinks[m_impl->sinkCount] = nullptr;
            return true;
        }
    }
    return false;
}

void Logger::LogMessage(LogLevel level, std::string_view category, std::string_view message, const char* file,
                        std::uint32_t line) noexcept
{
    if (!IsEnabled(level))
    {
        return;
    }

    LogSink* snapshot[kMaxSinks]{};
    std::size_t count = 0U;
    {
        const SpinLockGuard guard(m_impl->lock);
        count = m_impl->sinkCount;
        for (std::size_t i = 0U; i < count; ++i)
        {
            snapshot[i] = m_impl->sinks[i];
        }
    }

    if (count == 0U)
    {
        return;
    }

    const std::uint64_t seq = m_impl->sequence.fetch_add(1U, std::memory_order_relaxed) + 1U;
    const LogRecord record{
        .level = level,
        .category = category.data(),
        .categoryLength = category.size(),
        .message = message.data(),
        .messageLength = message.size(),
        .file = file,
        .line = line,
        .sequence = seq,
    };

    for (std::size_t i = 0U; i < count; ++i)
    {
        if (snapshot[i] != nullptr)
        {
            snapshot[i]->Write(record);
        }
    }
}

void Logger::Flush() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }

    LogSink* snapshot[kMaxSinks]{};
    std::size_t count = 0U;
    {
        const SpinLockGuard guard(m_impl->lock);
        count = m_impl->sinkCount;
        for (std::size_t i = 0U; i < count; ++i)
        {
            snapshot[i] = m_impl->sinks[i];
        }
    }

    for (std::size_t i = 0U; i < count; ++i)
    {
        if (snapshot[i] != nullptr)
        {
            snapshot[i]->Flush();
        }
    }
}
} // namespace MJQ::Core

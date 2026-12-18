#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

namespace
{
inline int g_assertHitCount = 0;

void TestAssertHook(int level, const char* /*expr*/, const char* /*msg*/, const char* /*file*/,
                    std::uint32_t /*line*/) noexcept
{
    (void)level;
    ++g_assertHitCount;
}
} // namespace

#define MJQ_ASSERT_REPORT_HOOK(level, expr, msg, file, line)                                                           \
    TestAssertHook(static_cast<int>(level), (expr), (msg), (file), static_cast<std::uint32_t>(line))

#include <MJQ/Core/Assert.h>
#include <MJQ/Core/Format.h>
#include <MJQ/Core/Log.h>

namespace
{
struct CustomPoint
{
    int x = 0;
    int y = 0;
};

template <std::size_t Capacity> void FormatAppend(MJQ::Core::FormatBuffer<Capacity>& buffer, CustomPoint pt) noexcept
{
    MJQ::Core::FormatTo(buffer, "({}, {})", pt.x, pt.y);
}

class MemoryLogSink final : public MJQ::Core::LogSink
{
public:
    MemoryLogSink() noexcept = default;
    ~MemoryLogSink() noexcept override = default;

    MemoryLogSink(const MemoryLogSink&) = delete;
    MemoryLogSink& operator=(const MemoryLogSink&) = delete;
    MemoryLogSink(MemoryLogSink&&) = delete;
    MemoryLogSink& operator=(MemoryLogSink&&) = delete;

    void Write(const MJQ::Core::LogRecord& record) noexcept override
    {
        count.fetch_add(1U, std::memory_order_relaxed);
        lastSequence.store(record.sequence, std::memory_order_relaxed);
        if (captureFirst && record.message != nullptr)
        {
            const std::size_t copyLen =
                record.messageLength < (sizeof(firstMessage) - 1U) ? record.messageLength : (sizeof(firstMessage) - 1U);
            for (std::size_t i = 0U; i < copyLen; ++i)
            {
                firstMessage[i] = record.message[i];
            }
            firstMessage[copyLen] = '\0';
            captureFirst = false;
        }
    }

    void Flush() noexcept override
    {
        flushed.store(true, std::memory_order_relaxed);
    }

    std::atomic<std::uint32_t> count{0U};
    std::atomic<std::uint64_t> lastSequence{0U};
    std::atomic<bool> flushed{false};
    bool captureFirst = true;
    char firstMessage[256]{};
};

constexpr int ConstexprAssertCheck(int x) noexcept
{
    MJQ_ASSERT(x > 0, "Positive required");
    MJQ_VERIFY(x > 0, "Positive required");
    return x * 2;
}
} // namespace

TEST_CASE("Assertions work in constexpr and compile-time test hook observes failures", "[core][assert]")
{
    STATIC_REQUIRE(ConstexprAssertCheck(3) == 6);

    g_assertHitCount = 0;
    MJQ_VERIFY(false, "Verify failed");
    REQUIRE(g_assertHitCount == 1);

#if !defined(NDEBUG)
    MJQ_ASSERT(false, "Debug assert failed");
    REQUIRE(g_assertHitCount == 2);
#endif
}

TEST_CASE("FormatBuffer handles placeholders, escaping, truncation, and ADL types", "[core][format]")
{
    MJQ::Core::FormatBuffer<64U> buf;
    MJQ::Core::FormatTo(buf, "Val={} Flag={} Pt={} {{ok}}", 42, true, CustomPoint{3, 4});
    REQUIRE(std::strcmp(buf.Data(), "Val=42 Flag=true Pt=(3, 4) {ok}") == 0);
    REQUIRE(!buf.IsTruncated());

    buf.Clear();
    MJQ::Core::FormatTo(buf, "A={} B={} C={}", 1);
    REQUIRE(std::strcmp(buf.Data(), "A=1 B={} C={}") == 0);

    MJQ::Core::FormatBuffer<10U> smallBuf;
    MJQ::Core::FormatTo(smallBuf, "0123456789ABCDEF");
    REQUIRE(smallBuf.IsTruncated());
    REQUIRE(smallBuf.Size() == 9U);
    REQUIRE(smallBuf.Data()[9] == '\0');
    REQUIRE(std::strcmp(smallBuf.Data() + 6, "...") == 0);
}

TEST_CASE("Logger supports level filtering, sink management, and concurrent writes", "[core][log]")
{
    MJQ::Core::Logger logger;
    MemoryLogSink sink;
    REQUIRE(logger.AddSink(&sink));
    REQUIRE(!logger.AddSink(&sink));

    logger.SetLevel(MJQ::Core::LogLevel::Warning);
    MJQ_LOG_INFO(&logger, "Core", "Ignored info {}", 1);
    REQUIRE(sink.count.load() == 0U);

    MJQ_LOG_WARNING(&logger, "Core", "Warning code={}", MJQ::Core::ErrorCode::NotFound);
    REQUIRE(sink.count.load() == 1U);
    REQUIRE(std::strcmp(sink.firstMessage, "Warning code=Not found") == 0);

    logger.Flush();
    REQUIRE(sink.flushed.load());

    // Multi-threaded concurrent logging (ADR-0001: worker threads use CHECK only)
    std::vector<std::thread> workers;
    workers.reserve(4);
    for (int t = 0; t < 4; ++t)
    {
        workers.emplace_back(
            [&logger, t]()
            {
                for (int i = 0; i < 25; ++i)
                {
                    MJQ_LOG_CRITICAL(&logger, "Thread", "t={} i={}", t, i);
                }
                CHECK(logger.IsEnabled(MJQ::Core::LogLevel::Critical));
            });
    }
    for (auto& w : workers)
    {
        w.join();
    }

    REQUIRE(sink.count.load() == 101U);
    REQUIRE(logger.RemoveSink(&sink));
    REQUIRE(!logger.RemoveSink(&sink));
}

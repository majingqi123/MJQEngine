#include <MJQ/Core/Log.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Debug/Debug.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>

namespace
{
class CountingAllocator final : public MJQ::Core::Allocator
{
public:
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment) noexcept override
    {
        ++m_allocateCalls;
        if (m_failAtCall != 0U && m_allocateCalls == m_failAtCall)
        {
            return nullptr;
        }
        void* ptr = m_inner.Allocate(size, alignment);
        if (ptr != nullptr)
        {
            ++m_liveAllocations;
        }
        return ptr;
    }

    void Deallocate(void* ptr, std::size_t size, std::size_t alignment) noexcept override
    {
        if (ptr != nullptr)
        {
            ++m_deallocateCalls;
            --m_liveAllocations;
        }
        m_inner.Deallocate(ptr, size, alignment);
    }

    void SetFailAtCall(std::uint32_t failAtCall) noexcept
    {
        m_failAtCall = failAtCall;
    }

    [[nodiscard]] std::uint32_t AllocateCalls() const noexcept
    {
        return m_allocateCalls;
    }

    [[nodiscard]] std::uint32_t DeallocateCalls() const noexcept
    {
        return m_deallocateCalls;
    }

    [[nodiscard]] std::int32_t LiveAllocations() const noexcept
    {
        return m_liveAllocations;
    }

private:
    MJQ::Core::SystemAllocator m_inner;
    std::uint32_t m_allocateCalls = 0U;
    std::uint32_t m_deallocateCalls = 0U;
    std::int32_t m_liveAllocations = 0;
    std::uint32_t m_failAtCall = 0U;
};

class CapturingSink final : public MJQ::Core::LogSink
{
public:
    void Write(const MJQ::Core::LogRecord& record) noexcept override
    {
        m_length = 0U;
        if (record.message != nullptr)
        {
            const std::size_t copyCount =
                record.messageLength < (sizeof(m_message) - 1U) ? record.messageLength : (sizeof(m_message) - 1U);
            std::memcpy(m_message, record.message, copyCount);
            m_length = copyCount;
        }
        m_message[m_length] = '\0';
        ++m_writeCount;
    }

    void Flush() noexcept override {}

    [[nodiscard]] std::string_view Message() const noexcept
    {
        return std::string_view{m_message, m_length};
    }

    [[nodiscard]] std::uint32_t WriteCount() const noexcept
    {
        return m_writeCount;
    }

private:
    char m_message[1024]{};
    std::size_t m_length = 0U;
    std::uint32_t m_writeCount = 0U;
};

[[nodiscard]] MJQ::Debug::DebugConfig SmallConfig(MJQ::Core::Allocator* allocator = nullptr) noexcept
{
    MJQ::Debug::DebugConfig config{};
    config.allocator = allocator;
    config.frameHistoryCapacity = 4U;
    config.maxMetricsPerFrame = 8U;
    config.maxScopesPerFrame = 8U;
    config.maxScopeDepth = 4U;
    config.maxDepthTestedLines = 16U;
    config.maxOverlayLines = 8U;
    return config;
}
} // namespace

TEST_CASE("D01 lifecycle and move safety", "[debug][lifecycle]")
{
    MJQ::Debug::DebugContext empty;
    REQUIRE_FALSE(empty.IsValid());
    empty.BeginFrame(0.016);
    empty.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    REQUIRE(empty.ExtractDrawSnapshot().depthTestedVertexCount == 0U);

    auto created = MJQ::Debug::DebugContext::Create(SmallConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    REQUIRE(context.IsValid());

    MJQ::Debug::DebugContext moved = std::move(context);
    REQUIRE(moved.IsValid());
    // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move) -- Intentionally testing moved-from DebugContext contract.
    REQUIRE_FALSE(context.IsValid());
    context.BeginFrame(0.016);
    context.EndFrame();
    REQUIRE_FALSE(context.IsValid());
    // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)

    moved.BeginFrame(0.016);
    moved.EndFrame();
    moved.Reset();
    REQUIRE(moved.IsValid());
    REQUIRE(moved.GetStatsSnapshot().summary.frameIndex == 0U);
}

TEST_CASE("D02 allocator pairing and failure injection", "[debug][lifecycle]")
{
    CountingAllocator allocator;
    std::uint32_t successfulAllocations = 0U;
    {
        auto created = MJQ::Debug::DebugContext::Create(SmallConfig(&allocator));
        REQUIRE(created.HasValue());
        successfulAllocations = allocator.AllocateCalls();
        REQUIRE(successfulAllocations > 0U);
        REQUIRE(allocator.LiveAllocations() > 0);

        MJQ::Debug::DebugContext context = std::move(created.Value());
        const std::uint32_t allocationsAfterCreate = allocator.AllocateCalls();
        context.BeginFrame(0.016);
        context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
        context.RecordGauge("cpu", "frame", 1.0);
        context.EndFrame();
        REQUIRE(allocator.AllocateCalls() == allocationsAfterCreate);
    }
    REQUIRE(allocator.LiveAllocations() == 0);
    REQUIRE(allocator.AllocateCalls() == allocator.DeallocateCalls());

    for (std::uint32_t failAt = 1U; failAt <= successfulAllocations; ++failAt)
    {
        CountingAllocator failing;
        failing.SetFailAtCall(failAt);
        auto failed = MJQ::Debug::DebugContext::Create(SmallConfig(&failing));
        REQUIRE(failed.HasError());
        REQUIRE(failed.GetError().code == MJQ::Debug::ToErrorCode(MJQ::Debug::DebugError::OutOfMemory));
        REQUIRE(failing.LiveAllocations() == 0);
        REQUIRE(failing.AllocateCalls() == failing.DeallocateCalls() + 1U);
    }
}

TEST_CASE("D03 config validation and zero-capacity degeneration", "[debug][lifecycle]")
{
    MJQ::Debug::DebugConfig invalid = SmallConfig();
    invalid.maxDeltaSeconds = 0.0;
    REQUIRE(MJQ::Debug::DebugContext::Create(invalid).GetError().code ==
            MJQ::Debug::ToErrorCode(MJQ::Debug::DebugError::InvalidConfig));

    invalid = SmallConfig();
    invalid.maxDeltaSeconds = std::numeric_limits<double>::quiet_NaN();
    REQUIRE(MJQ::Debug::DebugContext::Create(invalid).HasError());

    invalid = SmallConfig();
    invalid.maxDeltaSeconds = std::numeric_limits<double>::infinity();
    REQUIRE(MJQ::Debug::DebugContext::Create(invalid).HasError());

    invalid = SmallConfig();
    invalid.frameHistoryCapacity = 4097U;
    REQUIRE(MJQ::Debug::DebugContext::Create(invalid).HasError());

    MJQ::Debug::DebugConfig zero = SmallConfig();
    zero.frameHistoryCapacity = 0U;
    zero.maxScopesPerFrame = 0U;
    zero.maxScopeDepth = 0U;
    zero.maxMetricsPerFrame = 0U;
    zero.maxDepthTestedLines = 0U;
    zero.maxOverlayLines = 0U;
    auto created = MJQ::Debug::DebugContext::Create(zero);
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    context.BeginFrame(0.02);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    context.RecordCounter("a", "b", 1);
    context.BeginScope("scope");
    context.EndScope();
    const auto snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 0U);
    REQUIRE(snapshot.overlayVertexCount == 0U);
    REQUIRE(snapshot.droppedLines == 1U);
    context.EndFrame();
    const auto stats = context.GetStatsSnapshot();
    REQUIRE(stats.historyCount == 0U);
    REQUIRE(stats.summary.averageDeltaSeconds == stats.summary.lastDeltaSeconds);
    REQUIRE(stats.metricCount == 0U);
    REQUIRE(stats.scopeCount == 0U);
}

TEST_CASE("D04 runtime switches", "[debug][lifecycle]")
{
    auto created = MJQ::Debug::DebugContext::Create(SmallConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    REQUIRE(context.IsEnabled());
    REQUIRE(context.IsDrawEnabled());
    REQUIRE(context.IsStatsEnabled());

    context.SetDrawEnabled(false);
    REQUIRE_FALSE(context.IsDrawEnabled());
    context.BeginFrame(0.016);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    context.RecordGauge("stats", "stillOn", 3.0);
    auto snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 0U);
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().metricCount == 1U);

    context.SetDrawEnabled(true);
    context.SetStatsEnabled(false);
    context.BeginFrame(0.016);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitY());
    context.RecordGauge("stats", "off", 4.0);
    snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 2U);
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().metricCount == 0U);

    context.SetEnabled(false);
    REQUIRE_FALSE(context.IsEnabled());
    context.BeginFrame(0.016);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitZ());
    context.RecordGauge("stats", "disabled", 5.0);
    snapshot = context.ExtractDrawSnapshot();
    REQUIRE(snapshot.depthTestedVertexCount == 0U);
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().metricCount == 0U);
}

TEST_CASE("D05 frame state machine and illegal sequences", "[debug][lifecycle]")
{
    auto created = MJQ::Debug::DebugContext::Create(SmallConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());

    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    context.RecordCounter("pre", "frame", 1);
    context.BeginScope("pre");
    context.EndScope();
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().summary.frameIndex == 0U);

    context.BeginFrame(0.016);
    REQUIRE(context.GetStatsSnapshot().summary.frameIndex == 0U);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    const auto extracted = context.ExtractDrawSnapshot();
    REQUIRE(extracted.frameIndex == 1U);
    REQUIRE(extracted.depthTestedVertexCount == 2U);
    context.RecordCounter("stage5", "afterExtract", 7);
    context.BeginScope("afterExtract");
    context.EndScope();
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().summary.frameIndex == 1U);
    REQUIRE(context.GetStatsSnapshot().metricCount == 1U);
    REQUIRE(context.GetStatsSnapshot().scopeCount == 1U);

    context.BeginFrame(0.016);
    context.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitY());
    context.BeginFrame(0.016);
    REQUIRE(context.GetStatsSnapshot().summary.frameIndex == 2U);
    context.EndFrame();
    REQUIRE(context.GetStatsSnapshot().summary.frameIndex == 3U);
}

TEST_CASE("D09 ASCII filtering and truncation", "[debug][output]")
{
    auto created = MJQ::Debug::DebugContext::Create(SmallConfig());
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    context.BeginFrame(0.016);
    context.RecordGauge(std::string_view{}, "ok", 1.0);
    context.RecordGauge("cat\n", "na\tme", 2.0);

    char longCategory[40];
    char longName[60];
    std::memset(longCategory, 'C', sizeof(longCategory));
    std::memset(longName, 'N', sizeof(longName));
    context.RecordGauge(std::string_view(longCategory, sizeof(longCategory)),
                        std::string_view(longName, sizeof(longName)), 3.0);
    context.BeginScope(std::string_view(longName, sizeof(longName)));
    context.EndScope();
    context.EndFrame();

    const auto stats = context.GetStatsSnapshot();
    REQUIRE(stats.metricCount == 3U);
    REQUIRE(stats.metrics[0].category[0] == '\0');
    REQUIRE(std::strcmp(stats.metrics[1].category, "cat?") == 0);
    REQUIRE(std::strcmp(stats.metrics[1].name, "na?me") == 0);
    REQUIRE(std::strlen(stats.metrics[2].category) == 31U);
    REQUIRE(stats.metrics[2].category[31] == '\0');
    REQUIRE(std::strlen(stats.metrics[2].name) == 47U);
    REQUIRE(stats.metrics[2].name[47] == '\0');
    REQUIRE(std::strlen(stats.scopes[0].name) == 47U);
    REQUIRE(stats.scopes[0].name[47] == '\0');
}

TEST_CASE("D16 summary formatting and log safety", "[debug][output]")
{
    CapturingSink sink;
    MJQ::Core::Logger logger;
    REQUIRE(logger.AddSink(&sink));

    MJQ::Debug::DebugConfig config = SmallConfig();
    config.logger = &logger;
    auto created = MJQ::Debug::DebugContext::Create(config);
    REQUIRE(created.HasValue());
    MJQ::Debug::DebugContext context = std::move(created.Value());
    context.BeginFrame(0.016);
    context.RecordGauge("ui", "count{}", 9.0);
    context.BeginScope("scope{}");
    context.EndScope();
    context.EndFrame();

    char tiny[8]{};
    const std::size_t tinyWritten = context.FormatSummary(tiny, sizeof(tiny));
    REQUIRE(tinyWritten == 7U);
    REQUIRE(tiny[7] == '\0');
    REQUIRE(std::strcmp(tiny, "fram...") == 0);

    char buffer[256]{};
    const std::size_t written = context.FormatSummary(buffer, sizeof(buffer));
    REQUIRE(written == std::strlen(buffer));
    REQUIRE(written > 0U);
    REQUIRE(std::strstr(buffer, "count{}") != nullptr);
    REQUIRE(std::strstr(buffer, "scope{}") != nullptr);

    MJQ::Core::FormatBuffer<256U> formatBuffer;
    const std::size_t formatWritten = context.FormatSummary(formatBuffer);
    REQUIRE(formatWritten == formatBuffer.Size());
    REQUIRE(formatBuffer.Size() == written);
    REQUIRE(std::memcmp(formatBuffer.Data(), buffer, written) == 0);
    REQUIRE_FALSE(formatBuffer.IsTruncated());

    MJQ::Core::FormatBuffer<8U> tinyFormat;
    const std::size_t tinyFormatWritten = context.FormatSummary(tinyFormat);
    REQUIRE(tinyFormatWritten == 7U);
    REQUIRE(tinyFormat.Size() == 7U);
    REQUIRE(std::strcmp(tinyFormat.Data(), "fram...") == 0);
    REQUIRE(tinyFormat.IsTruncated());

    REQUIRE(context.FormatSummary(nullptr, 16U) == 0U);
    REQUIRE(context.FormatSummary(buffer, 0U) == 0U);

    context.LogSummary(MJQ::Core::LogLevel::Info, "Debug");
    REQUIRE(sink.WriteCount() == 1U);
    REQUIRE(sink.Message().find("count{}") != std::string_view::npos);
    REQUIRE(sink.Message().find("scope{}") != std::string_view::npos);

    REQUIRE(logger.RemoveSink(&sink));
}

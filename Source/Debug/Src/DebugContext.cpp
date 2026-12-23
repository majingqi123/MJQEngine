#include <MJQ/Debug/DebugContext.h>

#include <MJQ/Core/Format.h>
#include <MJQ/Debug/DebugError.h>
#include <MJQ/Debug/ScopedTimer.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <string_view>
#include <utility>

#include "DebugInternal.h"

namespace MJQ::Debug
{
namespace
{
constexpr std::uint32_t kMaxFrameHistoryCapacity = 4096U;
constexpr std::uint32_t kMaxMetricsOrScopes = 65536U;
constexpr std::uint32_t kMaxScopeDepth = 256U;
constexpr std::uint32_t kMaxLinesPerBucket = 1048576U;

struct DefaultAllocatorHolder
{
    static Core::SystemAllocator s_instance;
};

Core::SystemAllocator DefaultAllocatorHolder::s_instance;

[[nodiscard]] std::uint64_t DefaultClockNs(void* /*userData*/) noexcept
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

[[nodiscard]] bool ValidateConfig(const DebugConfig& config) noexcept
{
    if (!std::isfinite(config.maxDeltaSeconds) || config.maxDeltaSeconds <= 0.0)
    {
        return false;
    }
    if (config.frameHistoryCapacity > kMaxFrameHistoryCapacity || config.maxMetricsPerFrame > kMaxMetricsOrScopes ||
        config.maxScopesPerFrame > kMaxMetricsOrScopes || config.maxScopeDepth > kMaxScopeDepth ||
        config.maxDepthTestedLines > kMaxLinesPerBucket || config.maxOverlayLines > kMaxLinesPerBucket)
    {
        return false;
    }

    std::size_t bytes = 0U;
    const auto checkLines = [&bytes](std::uint32_t maxLines) noexcept -> bool
    {
        if (maxLines == 0U)
        {
            return true;
        }
        std::size_t vertexCount = 0U;
        if (!CheckedMulSize(static_cast<std::size_t>(maxLines), 2U, vertexCount) ||
            !CheckedMulSize(vertexCount, sizeof(DebugLineVertex), bytes) ||
            !CheckedMulSize(static_cast<std::size_t>(maxLines), sizeof(float), bytes))
        {
            return false;
        }
        return true;
    };

    if (!checkLines(config.maxDepthTestedLines) || !checkLines(config.maxOverlayLines))
    {
        return false;
    }
    if (config.frameHistoryCapacity > 0U &&
        !CheckedMulSize(static_cast<std::size_t>(config.frameHistoryCapacity), sizeof(DebugFrameSample), bytes))
    {
        return false;
    }
    if (config.maxMetricsPerFrame > 0U &&
        !CheckedMulSize(static_cast<std::size_t>(config.maxMetricsPerFrame), sizeof(DebugMetricSample), bytes))
    {
        return false;
    }
    const bool scopesEnabled = config.maxScopesPerFrame > 0U && config.maxScopeDepth > 0U;
    if (scopesEnabled &&
        (!CheckedMulSize(static_cast<std::size_t>(config.maxScopesPerFrame), sizeof(DebugScopeSample), bytes) ||
         !CheckedMulSize(static_cast<std::size_t>(config.maxScopeDepth), sizeof(ActiveScope), bytes)))
    {
        return false;
    }
    return true;
}

class SummaryWriter
{
public:
    SummaryWriter(char* buffer, std::size_t capacity) noexcept : m_buffer(buffer), m_capacity(capacity)
    {
        if (m_buffer != nullptr && m_capacity > 0U)
        {
            m_buffer[0] = '\0';
        }
    }

    void Append(std::string_view text) noexcept
    {
        if (m_truncated || m_buffer == nullptr || m_capacity == 0U || text.empty())
        {
            return;
        }
        const std::size_t maxWritable = (m_capacity - 1U) - m_length;
        const std::size_t copyCount = (text.size() <= maxWritable) ? text.size() : maxWritable;
        for (std::size_t i = 0U; i < copyCount; ++i)
        {
            m_buffer[m_length + i] = text[i];
        }
        m_length += copyCount;
        m_buffer[m_length] = '\0';
        if (text.size() > maxWritable)
        {
            MarkTruncated();
        }
    }

    void AppendChar(char ch) noexcept
    {
        if (m_truncated || m_buffer == nullptr || m_capacity == 0U)
        {
            return;
        }
        if (m_length + 1U >= m_capacity)
        {
            MarkTruncated();
            return;
        }
        m_buffer[m_length] = ch;
        ++m_length;
        m_buffer[m_length] = '\0';
    }

    template <typename T> void AppendNumber(T value) noexcept
    {
        Core::FormatBuffer<64U> temp;
        Core::FormatTo(temp, "{}", value);
        Append(temp.View());
    }

    [[nodiscard]] std::size_t Size() const noexcept
    {
        return m_length;
    }

private:
    void MarkTruncated() noexcept
    {
        m_truncated = true;
        if (m_buffer == nullptr || m_capacity == 0U)
        {
            return;
        }
        if (m_capacity < 5U)
        {
            m_length = m_capacity - 1U;
            m_buffer[m_length] = '\0';
            return;
        }
        constexpr std::size_t kEllipsisLen = 3U;
        const std::size_t maxContent = m_capacity - 1U;
        const std::size_t maxBase = maxContent - kEllipsisLen;
        const std::size_t base = (m_length <= maxBase) ? m_length : maxBase;
        m_buffer[base] = '.';
        m_buffer[base + 1U] = '.';
        m_buffer[base + 2U] = '.';
        m_length = base + kEllipsisLen;
        m_buffer[m_length] = '\0';
    }

    char* m_buffer = nullptr;
    std::size_t m_capacity = 0U;
    std::size_t m_length = 0U;
    bool m_truncated = false;
};

void WriteSummary(const DebugFrameStatsSummary& summary, const DebugMetricSample* metrics, std::uint32_t metricCount,
                  const DebugScopeSample* scopes, std::uint32_t scopeCount, SummaryWriter& writer) noexcept
{
    writer.Append("frame=");
    writer.AppendNumber(summary.frameIndex);
    writer.Append(" dt=");
    writer.AppendNumber(summary.lastDeltaSeconds);
    writer.Append(" fps=");
    writer.AppendNumber(summary.fps);
    writer.Append(" avg=");
    writer.AppendNumber(summary.averageDeltaSeconds);
    writer.Append(" min=");
    writer.AppendNumber(summary.minDeltaSeconds);
    writer.Append(" max=");
    writer.AppendNumber(summary.maxDeltaSeconds);
    writer.Append(" hist=");
    writer.AppendNumber(summary.historyCount);
    writer.Append(" lines=");
    writer.AppendNumber(summary.depthTestedLineCount);
    writer.AppendChar('/');
    writer.AppendNumber(summary.overlayLineCount);
    writer.Append(" dropped=");
    writer.AppendNumber(summary.droppedLines);
    writer.AppendChar('/');
    writer.AppendNumber(summary.droppedMetrics);
    writer.AppendChar('/');
    writer.AppendNumber(summary.droppedScopes);
    writer.Append(" unclosed=");
    writer.AppendNumber(summary.unclosedScopeCount);
    writer.Append(" rollback=");
    writer.AppendNumber(summary.clockRollbackCount);

    for (std::uint32_t i = 0U; i < metricCount; ++i)
    {
        const DebugMetricSample& metric = metrics[i];
        writer.Append(" metric=");
        writer.Append(metric.category);
        writer.AppendChar('/');
        writer.Append(metric.name);
        writer.AppendChar('=');
        writer.AppendNumber(metric.value);
    }
    for (std::uint32_t i = 0U; i < scopeCount; ++i)
    {
        const DebugScopeSample& scope = scopes[i];
        writer.Append(" scope=");
        writer.Append(scope.name);
        writer.AppendChar('=');
        writer.AppendNumber(scope.durationMs);
    }
}
} // namespace

bool CheckedMulSize(std::size_t a, std::size_t b, std::size_t& out) noexcept
{
    if (a != 0U && b > (std::numeric_limits<std::size_t>::max() / a))
    {
        return false;
    }
    out = a * b;
    return true;
}

Core::Allocator* ResolveAllocator(Core::Allocator* allocator) noexcept
{
    return allocator != nullptr ? allocator : &DefaultAllocatorHolder::s_instance;
}

double ClampDeltaSeconds(double deltaSeconds, double maxDeltaSeconds) noexcept
{
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0)
    {
        return 0.0;
    }
    if (deltaSeconds > maxDeltaSeconds)
    {
        return maxDeltaSeconds;
    }
    return deltaSeconds;
}

void* DebugContext::Impl::AllocateTracked(std::size_t size, std::size_t alignment) noexcept
{
    if (allocator == nullptr || size == 0U || allocationCount >= kMaxAllocations)
    {
        return nullptr;
    }
    void* ptr = allocator->Allocate(size, alignment);
    if (ptr == nullptr)
    {
        return nullptr;
    }
    allocations[allocationCount] = AllocationRecord{.ptr = ptr, .size = size, .alignment = alignment};
    ++allocationCount;
    std::memset(ptr, 0, size);
    return ptr;
}

bool DebugContext::Impl::AllocateBucket(DebugDrawBucket& bucket, std::uint32_t maxLines) noexcept
{
    bucket = DebugDrawBucket{};
    bucket.maxLines = maxLines;
    if (maxLines == 0U)
    {
        return true;
    }

    std::size_t vertexCount = 0U;
    std::size_t vertexBytes = 0U;
    std::size_t remainingBytes = 0U;
    if (!CheckedMulSize(static_cast<std::size_t>(maxLines), 2U, vertexCount) ||
        !CheckedMulSize(vertexCount, sizeof(DebugLineVertex), vertexBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(maxLines), sizeof(float), remainingBytes))
    {
        return false;
    }

    bucket.singleFrameVertices = static_cast<DebugLineVertex*>(AllocateTracked(vertexBytes, alignof(DebugLineVertex)));
    bucket.timedVertices = static_cast<DebugLineVertex*>(AllocateTracked(vertexBytes, alignof(DebugLineVertex)));
    bucket.timedRemainingSeconds = static_cast<float*>(AllocateTracked(remainingBytes, alignof(float)));
    bucket.snapshotVertices = static_cast<DebugLineVertex*>(AllocateTracked(vertexBytes, alignof(DebugLineVertex)));
    return bucket.singleFrameVertices != nullptr && bucket.timedVertices != nullptr &&
           bucket.timedRemainingSeconds != nullptr && bucket.snapshotVertices != nullptr;
}

void DebugContext::Impl::ReleaseAllocations() noexcept
{
    if (allocator == nullptr)
    {
        return;
    }
    while (allocationCount > 0U)
    {
        --allocationCount;
        const AllocationRecord record = allocations[allocationCount];
        allocator->Deallocate(record.ptr, record.size, record.alignment);
        allocations[allocationCount] = AllocationRecord{};
    }
}

void DebugContext::Impl::ResetRuntimeState() noexcept
{
    state = DebugFrameState::Idle;
    frameIndex = 0U;
    currentDeltaSeconds = 0.0;
    metricCount = 0U;
    scopeCount = 0U;
    scopeStackCount = 0U;
    ignoredScopeDepth = 0U;
    historyCount = 0U;
    historyWriteIndex = 0U;
    archivedSummary = DebugFrameStatsSummary{};
    archivedMetricCount = 0U;
    archivedScopeCount = 0U;
    archivedHistoryCount = 0U;
    droppedLines = 0U;
    droppedMetrics = 0U;
    droppedScopes = 0U;
    unclosedScopeCount = 0U;
    clockRollbackCount = 0U;
    ClearDrawBucket(depthTested, true);
    ClearDrawBucket(overlay, true);
    depthTested.snapshotVertexCount = 0U;
    overlay.snapshotVertexCount = 0U;
    drawSnapshotFrameIndex = 0U;
    drawSnapshotDroppedLines = 0U;
    hasDrawSnapshot = false;
}

std::uint64_t DebugContext::Impl::ReadClockNs() const noexcept
{
    if (clockFn != nullptr)
    {
        return clockFn(clockUserData);
    }
    return DefaultClockNs(nullptr);
}

Core::Result<DebugContext> DebugContext::Create(const DebugConfig& config) noexcept
{
    if (!ValidateConfig(config))
    {
        return MakeDebugError(DebugError::InvalidConfig);
    }

    Core::Allocator* allocator = ResolveAllocator(config.allocator);
    void* memory = allocator->Allocate(sizeof(Impl), alignof(Impl));
    if (memory == nullptr)
    {
        return MakeDebugError(DebugError::OutOfMemory);
    }

    auto* impl = new (memory) Impl();
    impl->config = config;
    impl->allocator = allocator;
    impl->logger = config.logger;
    impl->clockFn = config.clockFn;
    impl->clockUserData = config.clockUserData;
    impl->enabled = config.enabled;
    impl->drawEnabled = config.drawEnabled;
    impl->statsEnabled = config.statsEnabled;

    const bool allocated = impl->AllocateBucket(impl->depthTested, config.maxDepthTestedLines) &&
                           impl->AllocateBucket(impl->overlay, config.maxOverlayLines);
    bool statsAllocated = allocated;
    if (statsAllocated && config.frameHistoryCapacity > 0U)
    {
        std::size_t bytes = 0U;
        statsAllocated =
            CheckedMulSize(static_cast<std::size_t>(config.frameHistoryCapacity), sizeof(DebugFrameSample), bytes);
        if (statsAllocated)
        {
            impl->history = static_cast<DebugFrameSample*>(impl->AllocateTracked(bytes, alignof(DebugFrameSample)));
            impl->archivedHistory =
                static_cast<DebugFrameSample*>(impl->AllocateTracked(bytes, alignof(DebugFrameSample)));
            statsAllocated = impl->history != nullptr && impl->archivedHistory != nullptr;
        }
    }
    if (statsAllocated && config.maxMetricsPerFrame > 0U)
    {
        std::size_t bytes = 0U;
        statsAllocated =
            CheckedMulSize(static_cast<std::size_t>(config.maxMetricsPerFrame), sizeof(DebugMetricSample), bytes);
        if (statsAllocated)
        {
            impl->metrics = static_cast<DebugMetricSample*>(impl->AllocateTracked(bytes, alignof(DebugMetricSample)));
            impl->archivedMetrics =
                static_cast<DebugMetricSample*>(impl->AllocateTracked(bytes, alignof(DebugMetricSample)));
            statsAllocated = impl->metrics != nullptr && impl->archivedMetrics != nullptr;
        }
    }
    if (statsAllocated && config.maxScopesPerFrame > 0U && config.maxScopeDepth > 0U)
    {
        std::size_t scopeBytes = 0U;
        std::size_t stackBytes = 0U;
        statsAllocated =
            CheckedMulSize(static_cast<std::size_t>(config.maxScopesPerFrame), sizeof(DebugScopeSample), scopeBytes) &&
            CheckedMulSize(static_cast<std::size_t>(config.maxScopeDepth), sizeof(ActiveScope), stackBytes);
        if (statsAllocated)
        {
            impl->scopes = static_cast<DebugScopeSample*>(impl->AllocateTracked(scopeBytes, alignof(DebugScopeSample)));
            impl->archivedScopes =
                static_cast<DebugScopeSample*>(impl->AllocateTracked(scopeBytes, alignof(DebugScopeSample)));
            impl->scopeStack = static_cast<ActiveScope*>(impl->AllocateTracked(stackBytes, alignof(ActiveScope)));
            statsAllocated = impl->scopes != nullptr && impl->archivedScopes != nullptr && impl->scopeStack != nullptr;
        }
    }

    if (!statsAllocated)
    {
        impl->ReleaseAllocations();
        impl->~Impl();
        allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
        return MakeDebugError(DebugError::OutOfMemory);
    }

    DebugContext context;
    context.m_impl = impl;
    return context;
}

DebugContext::~DebugContext() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    Core::Allocator* allocator = m_impl->allocator;
    m_impl->ReleaseAllocations();
    m_impl->~Impl();
    if (allocator != nullptr)
    {
        allocator->Deallocate(m_impl, sizeof(Impl), alignof(Impl));
    }
    m_impl = nullptr;
}

DebugContext::DebugContext(DebugContext&& other) noexcept : m_impl(other.m_impl)
{
    other.m_impl = nullptr;
}

DebugContext& DebugContext::operator=(DebugContext&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    DebugContext dying(std::move(*this));
    m_impl = other.m_impl;
    other.m_impl = nullptr;
    return *this;
}

bool DebugContext::IsValid() const noexcept
{
    return m_impl != nullptr;
}

void DebugContext::SetEnabled(bool enabled) noexcept
{
    if (m_impl != nullptr)
    {
        m_impl->enabled = enabled;
    }
}

bool DebugContext::IsEnabled() const noexcept
{
    return m_impl != nullptr && m_impl->enabled;
}

void DebugContext::SetDrawEnabled(bool enabled) noexcept
{
    if (m_impl != nullptr)
    {
        m_impl->drawEnabled = enabled;
    }
}

bool DebugContext::IsDrawEnabled() const noexcept
{
    return m_impl != nullptr && m_impl->drawEnabled;
}

void DebugContext::SetStatsEnabled(bool enabled) noexcept
{
    if (m_impl != nullptr)
    {
        m_impl->statsEnabled = enabled;
    }
}

bool DebugContext::IsStatsEnabled() const noexcept
{
    return m_impl != nullptr && m_impl->statsEnabled;
}

void DebugContext::BeginFrame(double deltaSeconds) noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    if (m_impl->state == DebugFrameState::InFrame)
    {
        EndFrame();
    }

    const double clamped = ClampDeltaSeconds(deltaSeconds, m_impl->config.maxDeltaSeconds);
    m_impl->currentDeltaSeconds = clamped;
    m_impl->BeginDrawFrame(static_cast<float>(clamped));
    m_impl->BeginStatsFrame();
    m_impl->droppedLines = 0U;
    ++m_impl->frameIndex;
    m_impl->state = DebugFrameState::InFrame;
}

void DebugContext::EndFrame() noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame)
    {
        return;
    }
    m_impl->EndStatsFrame();
    m_impl->state = DebugFrameState::Idle;
}

void DebugContext::Reset() noexcept
{
    if (m_impl != nullptr)
    {
        m_impl->ResetRuntimeState();
    }
}

void DebugContext::BeginScope(std::string_view name) noexcept
{
    if (m_impl == nullptr || m_impl->state != DebugFrameState::InFrame)
    {
        return;
    }
    if (!m_impl->enabled || !m_impl->statsEnabled)
    {
        if (m_impl->scopeStackCount > 0U || m_impl->ignoredScopeDepth > 0U)
        {
            ++m_impl->ignoredScopeDepth;
        }
        return;
    }
    m_impl->BeginScope(name);
}

void DebugContext::EndScope() noexcept
{
    if (m_impl != nullptr && m_impl->state == DebugFrameState::InFrame)
    {
        m_impl->EndScope();
    }
}

void DebugContext::RecordCounter(std::string_view category, std::string_view name, std::int64_t value) noexcept
{
    if (m_impl != nullptr && m_impl->state == DebugFrameState::InFrame && m_impl->enabled && m_impl->statsEnabled)
    {
        m_impl->RecordMetric(category, name, static_cast<double>(value), DebugMetricKind::Counter);
    }
}

void DebugContext::RecordGauge(std::string_view category, std::string_view name, double value) noexcept
{
    if (m_impl != nullptr && m_impl->state == DebugFrameState::InFrame && m_impl->enabled && m_impl->statsEnabled)
    {
        m_impl->RecordMetric(category, name, value, DebugMetricKind::Gauge);
    }
}

void DebugContext::RecordTimingMs(std::string_view category, std::string_view name, double milliseconds) noexcept
{
    if (m_impl != nullptr && m_impl->state == DebugFrameState::InFrame && m_impl->enabled && m_impl->statsEnabled)
    {
        m_impl->RecordMetric(category, name, milliseconds, DebugMetricKind::TimingMs);
    }
}

DebugDrawSnapshot DebugContext::ExtractDrawSnapshot() noexcept
{
    if (m_impl == nullptr)
    {
        return MakeEmptyDrawSnapshot();
    }
    const bool includeSingleFrame = m_impl->state == DebugFrameState::InFrame;
    m_impl->ExtractDrawSnapshot(includeSingleFrame);
    return m_impl->MakeDrawSnapshot();
}

DebugDrawSnapshot DebugContext::GetDrawSnapshot() const noexcept
{
    if (m_impl == nullptr || !m_impl->hasDrawSnapshot)
    {
        return MakeEmptyDrawSnapshot();
    }
    return m_impl->MakeDrawSnapshot();
}

DebugStatsSnapshot DebugContext::GetStatsSnapshot() const noexcept
{
    if (m_impl == nullptr)
    {
        return MakeEmptyStatsSnapshot();
    }
    return m_impl->MakeStatsSnapshot();
}

std::size_t DebugContext::FormatSummary(char* outBuffer, std::size_t outCapacity) const noexcept
{
    if (outBuffer == nullptr || outCapacity == 0U)
    {
        return 0U;
    }
    outBuffer[0] = '\0';
    if (m_impl == nullptr)
    {
        return 0U;
    }
    SummaryWriter writer(outBuffer, outCapacity);
    WriteSummary(m_impl->archivedSummary, m_impl->archivedMetrics, m_impl->archivedMetricCount, m_impl->archivedScopes,
                 m_impl->archivedScopeCount, writer);
    return writer.Size();
}

void DebugContext::LogSummary(Core::LogLevel level, std::string_view category) const noexcept
{
    if (m_impl == nullptr || m_impl->logger == nullptr)
    {
        return;
    }
    Core::FormatBuffer<1024U> buffer;
    static_cast<void>(FormatSummary(buffer));
    m_impl->logger->LogMessage(level, category, buffer.View());
}

ScopedTimer::ScopedTimer(DebugContext* context, std::string_view name) noexcept : m_context(context)
{
    if (m_context != nullptr)
    {
        m_context->BeginScope(name);
        m_active = true;
    }
}

ScopedTimer::~ScopedTimer() noexcept
{
    if (m_active && m_context != nullptr)
    {
        m_context->EndScope();
    }
}
} // namespace MJQ::Debug
